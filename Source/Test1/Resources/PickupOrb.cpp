#include "Resources/PickupOrb.h"

#include "Test1.h"

#include "Common/FeedbackSubsystem.h"
#include "Common/Test1GameplayTags.h"
#include "Common/Test1Settings.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Common/PlayerQueries.h"
#include "Materials/MaterialInterface.h"
#include "Player/MatchPlayerController.h"
#include "Resources/PickupOrbTypes.h"
#include "Stats/StatsComponent.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"

namespace
{
	constexpr float RestingSize = 34.f;          // cm, the glowing orb on the ground
	constexpr float FlyingScale = 0.35f;         // the tiny ball in flight
	constexpr float RestHeight = 35.f;           // above the ground
	constexpr float BobHeight = 6.f;
	constexpr float BlinkSeconds = 5.f;
	constexpr float CheckIntervalSeconds = 0.1f;
	constexpr int32 TailLength = 10;
	constexpr float Acceleration = 500.f;        // cm/s^2
	constexpr float TurnRate = 3.5f;             // how quickly it steers toward the player (per second)
	constexpr float ArriveDistance = 60.f;
	constexpr float MaxFlightSeconds = 6.f;
	constexpr float ScatterRadius = 80.f;
}

APickupOrb::APickupOrb()
{
	PrimaryActorTick.bCanEverTick = true;
	bReplicates = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void APickupOrb::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(APickupOrb, OrbTag, COND_InitialOnly);
	DOREPLIFETIME(APickupOrb, HomingTarget);
}

void APickupOrb::OnRep_HomingTarget()
{
	if (HomingTarget.IsValid() && !bFlying && Ball)
	{
		StartFlight();
	}
}

const FPickupOrbRow* APickupOrb::FindOrbType(const FGameplayTag& InOrbTag)
{
	const UDataTable* Table = UTest1Settings::Get().OrbTypeTable.LoadSynchronous();
	if (!Table)
	{
		return nullptr;
	}
	const FPickupOrbRow* Found = nullptr;
	Table->ForeachRow<FPickupOrbRow>(TEXT("FindOrbType"), [&](const FName&, const FPickupOrbRow& Row)
	{
		if (!Found && Row.OrbTag == InOrbTag)
		{
			Found = &Row;
		}
	});
	return Found;
}

void APickupOrb::SpawnOrbs(UWorld& World, const FVector& Location, const FGameplayTag& InOrbTag, int32 Count)
{
	if (!FindOrbType(InOrbTag))
	{
		UE_LOG(LogTest1, Warning, TEXT("Pickup orb: no DT_OrbTypes row for %s."), *InOrbTag.ToString());
		return;
	}

	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector2D Offset = Count > 1 ? FVector2D(FMath::RandPointInCircle(ScatterRadius)) : FVector2D::ZeroVector;
		FVector Point = Location + FVector(Offset.X, Offset.Y, 0.f);

		// Rest on the ground below the enemy.
		FHitResult Hit;
		const FCollisionObjectQueryParams GroundQuery(ECC_WorldStatic);
		if (World.LineTraceSingleByObjectType(Hit, Point + FVector(0.f, 0.f, 100.f), Point - FVector(0.f, 0.f, 600.f), GroundQuery))
		{
			Point = Hit.ImpactPoint;
		}
		Point.Z += RestHeight;

		const FTransform SpawnTransform(Point);
		APickupOrb* Orb = World.SpawnActorDeferred<APickupOrb>(APickupOrb::StaticClass(), SpawnTransform, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Orb)
		{
			Orb->OrbTag = InOrbTag;
			Orb->FinishSpawning(SpawnTransform);
		}
	}
}

UMaterialBillboardComponent* APickupOrb::MakeSprite(UMaterialInterface* Material, float Size)
{
	UMaterialBillboardComponent* Sprite = NewObject<UMaterialBillboardComponent>(this);
	Sprite->SetupAttachment(GetRootComponent());
	Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sprite->SetCastShadow(false);
	Sprite->AddElement(Material, nullptr, false, Size * 0.5f, Size * 0.5f, nullptr);   // half sizes
	Sprite->RegisterComponent();
	return Sprite;
}

void APickupOrb::BeginPlay()
{
	Super::BeginPlay();

	RestLocation = GetActorLocation();
	const FPickupOrbRow* Type = FindOrbType(OrbTag);
	OrbMaterial = Type ? Type->Material.LoadSynchronous() : nullptr;
	if (!OrbMaterial)
	{
		Destroy();
		return;
	}
	Ball = MakeSprite(OrbMaterial, RestingSize);
	if (!HasAuthority())
	{
		OnRep_HomingTarget();   // already claimed when it replicated
		return;
	}
	GetWorldTimerManager().SetTimer(CheckTimerHandle, this, &APickupOrb::CheckPlayer, CheckIntervalSeconds, true,
		FMath::FRandRange(0.f, CheckIntervalSeconds));
}

bool APickupOrb::PlayerNeedsIt(const UStatsComponent& Stats) const
{
	const FPickupOrbRow* Type = FindOrbType(OrbTag);
	if (!Type || Stats.IsDead())
	{
		return false;
	}
	return Type->Restores == EOrbRestores::Health
		? Stats.GetCurrentHealth() < Stats.GetMaxHealth()
		: Stats.GetCurrentMana() < Stats.GetMaxMana();
}

void APickupOrb::CheckPlayer()
{
	// The nearest player in reach who needs it; full players leave it for later or for others.
	APawn* Nearest = nullptr;
	float NearestDistanceSquared = FMath::Square(PickupRadius);
	for (APawn* Player : Test1Players::GetLivingPlayerPawns(this))
	{
		const float DistanceSquared = FVector::DistSquared(Player->GetActorLocation(), GetActorLocation());
		if (DistanceSquared <= NearestDistanceSquared && PlayerNeedsIt(*Player->FindComponentByClass<UStatsComponent>()))
		{
			Nearest = Player;
			NearestDistanceSquared = DistanceSquared;
		}
	}
	if (Nearest)
	{
		HomingTarget = Nearest;
		StartFlight();
	}
}

void APickupOrb::StartFlight()
{
	bFlying = true;
	GetWorldTimerManager().ClearTimer(CheckTimerHandle);
	Ball->SetVisibility(true);
	Ball->SetRelativeScale3D(FVector(FlyingScale));

	// The tail: the same glow, smaller and smaller toward the end.
	for (int32 Index = 0; Index < TailLength; ++Index)
	{
		UMaterialBillboardComponent* Piece = MakeSprite(OrbMaterial, RestingSize);
		Piece->SetUsingAbsoluteLocation(true);
		Piece->SetRelativeScale3D(FVector(FlyingScale * (1.f - (Index + 1.f) / (TailLength + 1.f))));
		Piece->SetWorldLocation(GetActorLocation());
		Tail.Add(Piece);
	}

	// A small hop first, then it curves toward the player.
	Speed = StartSpeed;
	Velocity = (FVector::UpVector + FMath::VRand() * 0.4f).GetSafeNormal() * Speed;
	Age = 0.f;
}

void APickupOrb::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;

	if (!bFlying)
	{
		SetActorLocation(RestLocation + FVector(0.f, 0.f, FMath::Sin(Age * 3.f) * BobHeight));
		UpdateBlink();
		if (Age >= LifetimeSeconds && HasAuthority())
		{
			Destroy();
		}
		return;
	}

	const APawn* Player = HomingTarget.Get();
	if (!Player)
	{
		if (HasAuthority())
		{
			Destroy();
		}
		return;
	}

	const FVector Target = Player->GetActorLocation() + FVector(0.f, 0.f, 20.f);
	const FVector ToTarget = Target - GetActorLocation();
	if (ToTarget.Size() <= ArriveDistance || Age >= MaxFlightSeconds)
	{
		Arrive();
		return;
	}

	Speed = FMath::Min(MaxSpeed, Speed + Acceleration * DeltaSeconds);
	const FVector Desired = ToTarget.GetSafeNormal() * Speed;
	Velocity += (Desired - Velocity) * FMath::Min(1.f, TurnRate * DeltaSeconds);
	Velocity = Velocity.GetSafeNormal() * Speed;
	SetActorLocation(GetActorLocation() + Velocity * DeltaSeconds);

	PathHistory.Insert(GetActorLocation(), 0);
	if (PathHistory.Num() > TailLength * 2)
	{
		PathHistory.SetNum(TailLength * 2);
	}
	for (int32 Index = 0; Index < Tail.Num(); ++Index)
	{
		Tail[Index]->SetWorldLocation(PathHistory[FMath::Min((Index + 1) * 2 - 1, PathHistory.Num() - 1)]);
	}
}

void APickupOrb::UpdateBlink()
{
	const float Remaining = LifetimeSeconds - Age;
	if (Ball)
	{
		Ball->SetVisibility(Remaining > BlinkSeconds || FMath::Fmod(Remaining, 0.3f) > 0.12f);
	}
}

void APickupOrb::Arrive()
{
	if (!HasAuthority())
	{
		// A client's copy just hides; the server's arrival restores and removes it.
		SetActorHiddenInGame(true);
		SetActorTickEnabled(false);
		return;
	}

	APawn* Player = HomingTarget.Get();
	UStatsComponent* Stats = Player ? Player->FindComponentByClass<UStatsComponent>() : nullptr;
	const FPickupOrbRow* Type = FindOrbType(OrbTag);
	if (Stats && Type)
	{
		const float Multiplier = Stats->ApplyModifiers(Test1Tags::Stat_DropAmount, 1.f, FGameplayTagContainer(OrbTag));
		const bool bHealth = Type->Restores == EOrbRestores::Health;
		const float Max = bHealth ? Stats->GetMaxHealth() : Stats->GetMaxMana();
		const float Amount = Max * Type->RestoreFraction * Multiplier;
		const float Restored = bHealth ? Stats->Heal(Amount) : Stats->RestoreMana(Amount);
		UE_LOG(LogTest1, Log, TEXT("Pickup orb %s: restored %.1f."), *OrbTag.ToString(), Restored);

		AMatchPlayerController* Controller = Cast<AMatchPlayerController>(Player->GetController());
		if (Controller && Restored >= 1.f)
		{
			Controller->ClientShowOrbPopup(Restored, Type->PopupSuffix, Type->PopupColor);
		}
		if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
		{
			Feedback->PlaySoundByName(Type->PickupSound, FVector::ZeroVector, false, 1.f, Player);
			Feedback->SpawnEffect(Type->SparkleEffect, Player->GetActorLocation());
		}
	}
	Destroy();
}
