#include "Common/FeedbackSubsystem.h"

#include "Test1.h"

#include "Building/BuildingBase.h"
#include "Common/EffectBurst.h"
#include "Common/GameEventsSubsystem.h"
#include "Common/NetRelayComponent.h"
#include "GameFramework/PlayerController.h"
#include "Common/Test1GameplayTags.h"
#include "Enemies/EnemyBase.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Match/Core.h"
#include "Meta/MetaProgressionSubsystem.h"
#include "Resources/ResourceNode.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Stats/StatsComponent.h"
#include "Stats/StatTypes.h"

namespace
{
	/** Sounds fade out over this distance (start fading past the inner radius). */
	constexpr float SoundInnerRadiusCm = 400.f;
	constexpr float SoundFalloffCm = 4000.f;

	/** Minimum time between two plays of the same sound, so bursts don't stack up. */
	float GetMinInterval(FName SoundName)
	{
		static const TMap<FName, float> Intervals = {
			{TEXT("PlayerHurt"), 0.35f},
			{TEXT("BuildingHit"), 0.12f},
			{TEXT("Harvest"), 0.08f},
			{TEXT("FlameWhoosh"), 0.45f},   // the flamethrower fires 10 times a second: one continuous roar
			{TEXT("UziShot"), 0.03f},
		};
		const float* Interval = Intervals.Find(SoundName);
		return Interval ? *Interval : 0.04f;
	}

	bool IsDamageOverTimeTick(const FDamageInfo& DamageInfo)
	{
		return DamageInfo.SourceTag.IsValid() && DamageInfo.SourceTag.ToString().StartsWith(TEXT("Effect."));
	}
}

UFeedbackSubsystem* UFeedbackSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UFeedbackSubsystem>() : nullptr;
}

void UFeedbackSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	Attenuation = NewObject<USoundAttenuation>(this);
	Attenuation->Attenuation.bAttenuate = true;
	Attenuation->Attenuation.bSpatialize = true;
	Attenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
	Attenuation->Attenuation.AttenuationShapeExtents = FVector(SoundInnerRadiusCm, 0.f, 0.f);
	Attenuation->Attenuation.FalloffDistance = SoundFalloffCm;

	if (UGameEventsSubsystem* GameEvents = InWorld.GetSubsystem<UGameEventsSubsystem>())
	{
		DamageHandle = GameEvents->OnDamageDealt.AddUObject(this, &UFeedbackSubsystem::HandleDamageDealt);
	}
}

void UFeedbackSubsystem::Deinitialize()
{
	if (UGameEventsSubsystem* GameEvents = GetWorld() ? GetWorld()->GetSubsystem<UGameEventsSubsystem>() : nullptr)
	{
		GameEvents->OnDamageDealt.Remove(DamageHandle);
	}
	Super::Deinitialize();
}

void UFeedbackSubsystem::PlaySound(ETest1Sound Sound, const FVector& Location, bool bAtLocation, const AActor* SourcePlayer)
{
	PlaySoundByName(FName(*StaticEnum<ETest1Sound>()->GetNameStringByValue(static_cast<int64>(Sound))), Location, bAtLocation, 1.f, SourcePlayer);
}

void UFeedbackSubsystem::PlaySoundByName(FName SoundName, const FVector& Location, bool bAtLocation, float VolumeScale, const AActor* SourcePlayer)
{
	if (SoundName.IsNone())
	{
		return;
	}
	FFeedbackEvent Event;
	Event.SoundName = SoundName;
	Event.Location = Location;
	Event.bAtLocation = bAtLocation;
	Event.Volume = VolumeScale;
	Dispatch(Event, SourcePlayer);
}

void UFeedbackSubsystem::SpawnEffect(ETest1Effect Effect, const FVector& Location, const FVector& Direction)
{
	FFeedbackEvent Event;
	Event.Effect = Effect;
	Event.Location = Location;
	Event.Direction = Direction;
	Event.bAtLocation = true;
	Dispatch(Event, nullptr);
}

void UFeedbackSubsystem::Dispatch(const FFeedbackEvent& Event, const AActor* SourcePlayer)
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const ENetMode NetMode = World->GetNetMode();
	if (NetMode != NM_ListenServer && NetMode != NM_DedicatedServer)
	{
		PlayEventLocally(Event);
		return;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PlayerController = It->Get();
		if (!PlayerController)
		{
			continue;
		}
		FFeedbackEvent ForThisPlayer = Event;
		if (SourcePlayer && !Event.bAtLocation && PlayerController->GetPawn() != SourcePlayer)
		{
			ForThisPlayer.bAtLocation = true;   // someone else's shot: heard from where they stand
			ForThisPlayer.Location = SourcePlayer->GetActorLocation();
		}
		if (PlayerController->IsLocalController())
		{
			PlayEventLocally(ForThisPlayer);
		}
		else if (UNetRelayComponent* Relay = PlayerController->FindComponentByClass<UNetRelayComponent>())
		{
			Relay->ClientPlayFeedback(ForThisPlayer);
		}
	}
}

void UFeedbackSubsystem::PlayEventLocally(const FFeedbackEvent& Event)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (Event.SoundName.IsNone())
	{
		AEffectBurst::Spawn(*World, Event.Effect, Event.Location, Event.Direction);
		return;
	}
	const FName SoundName = Event.SoundName;
	const FVector Location = Event.Location;
	const bool bAtLocation = Event.bAtLocation;
	const float VolumeScale = Event.Volume;

	const double Now = World->GetTimeSeconds();
	double& LastTime = LastPlayTime.FindOrAdd(SoundName, -1000.0);
	if (Now - LastTime < GetMinInterval(SoundName))
	{
		return;
	}
	LastTime = Now;

	const FString Name = SoundName.ToString();
	USoundBase* SoundAsset = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Art/Audio/S_%s.S_%s"), *Name, *Name));
	if (!SoundAsset)
	{
		return;
	}

	const UMetaProgressionSubsystem* Meta = World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>() : nullptr;
	const float Volume = (Meta ? Meta->GetMasterVolume() : 1.f) * VolumeScale;
	if (Volume <= 0.f)
	{
		return;
	}
	UE_LOG(LogTest1, Verbose, TEXT("Sound %s, volume %.2f."), *Name, Volume);
	const float Pitch = FMath::FRandRange(0.95f, 1.05f);
	if (bAtLocation)
	{
		UGameplayStatics::PlaySoundAtLocation(World, SoundAsset, Location, Volume, Pitch, 0.f, Attenuation);
	}
	else
	{
		UGameplayStatics::PlaySound2D(World, SoundAsset, Volume, Pitch);
	}
}

void UFeedbackSubsystem::HandleDamageDealt(const UStatsComponent* Target, const FDamageInfo& DamageInfo, float DamageTaken)
{
	// On a client this event is only a replay for the HUD; the server already sent the sounds.
	AActor* Owner = Target ? Target->GetOwner() : nullptr;
	if (!Owner || DamageTaken <= 0.f || GetWorld()->GetNetMode() == NM_Client)
	{
		return;
	}

	FVector Center;
	FVector Extent;
	Owner->GetActorBounds(true, Center, Extent);
	const AActor* Source = DamageInfo.DamageInstigator;
	const FVector TowardSource = Source ? (Source->GetActorLocation() - Center).GetSafeNormal() : FVector::UpVector;
	const FVector BurstDirection = (TowardSource + FVector::UpVector).GetSafeNormal();
	const FVector HitPoint = Center + TowardSource * FMath::Min(Extent.X, Extent.Y) * 0.8f;
	const bool bTick = IsDamageOverTimeTick(DamageInfo);
	const bool bDied = Target->IsDead() || Target->GetCurrentHealth() <= 0.f;

	if (AEnemyBase* Enemy = Cast<AEnemyBase>(Owner))
	{
		if (bDied)
		{
			PlaySound(ETest1Sound::EnemyDeath, Center, true);
			SpawnEffect(ETest1Effect::DeathPuff, Center - FVector(0.f, 0.f, Extent.Z * 0.5f));
		}
		else if (!bTick)
		{
			PlaySound(ETest1Sound::EnemyHit, Center, true);
			SpawnEffect(ETest1Effect::HitSparks, HitPoint, BurstDirection);
		}
		return;
	}

	const APawn* Pawn = Cast<APawn>(Owner);
	if (Pawn && Pawn->IsPlayerControlled())
	{
		PlaySound(ETest1Sound::PlayerHurt, FVector::ZeroVector, false, Pawn);
		return;
	}

	if (Owner->IsA<AResourceNode>())
	{
		// Only hits that do damage get here, so the spark means "you can harvest this".
		PlaySound(ETest1Sound::Harvest, HitPoint, true);
		SpawnEffect(ETest1Effect::HarvestSparks, HitPoint, BurstDirection);
		return;
	}

	if (Owner->IsA<ABuildingBase>() || Owner->IsA<ACore>())
	{
		PlaySound(ETest1Sound::BuildingHit, HitPoint, true);
		SpawnEffect(ETest1Effect::BuildingDust, HitPoint, BurstDirection);
	}
}
