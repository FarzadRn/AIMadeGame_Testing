#include "Common/NetRelayComponent.h"

#include "Test1.h"

#include "Combat/LightningBolt.h"
#include "Combat/Tracer.h"
#include "Common/GameEventsSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Stats/StatsComponent.h"
#include "Stats/StatTypes.h"

UNetRelayComponent::UNetRelayComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UNetRelayComponent::ForEachRemoteClient(const UWorld& World, TFunctionRef<void(UNetRelayComponent&)> Function)
{
	const ENetMode NetMode = World.GetNetMode();
	if (NetMode != NM_ListenServer && NetMode != NM_DedicatedServer)
	{
		return;
	}
	for (FConstPlayerControllerIterator It = World.GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* PlayerController = It->Get();
		if (PlayerController && !PlayerController->IsLocalController())
		{
			if (UNetRelayComponent* Relay = PlayerController->FindComponentByClass<UNetRelayComponent>())
			{
				Function(*Relay);
			}
		}
	}
}

void UNetRelayComponent::BeginPlay()
{
	Super::BeginPlay();
	const APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
	if (PlayerController && PlayerController->HasAuthority() && !PlayerController->IsLocalController())
	{
		if (UGameEventsSubsystem* GameEvents = GetWorld()->GetSubsystem<UGameEventsSubsystem>())
		{
			DamageHandle = GameEvents->OnDamageDealt.AddUObject(this, &UNetRelayComponent::HandleDamageDealt);
		}
	}
}

void UNetRelayComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UGameEventsSubsystem* GameEvents = GetWorld() ? GetWorld()->GetSubsystem<UGameEventsSubsystem>() : nullptr)
	{
		GameEvents->OnDamageDealt.Remove(DamageHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void UNetRelayComponent::HandleDamageDealt(const UStatsComponent* Target, const FDamageInfo& DamageInfo, float DamageTaken)
{
	const APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
	if (Target && DamageTaken > 0.f && PlayerController && PlayerController->GetPawn()
		&& DamageInfo.DamageInstigator == PlayerController->GetPawn())
	{
		ClientShowDamageDealt(const_cast<UStatsComponent*>(Target), DamageTaken, DamageInfo.bIsCrit, DamageInfo.SourceTag);
	}
}

void UNetRelayComponent::ClientPlayFeedback_Implementation(const FFeedbackEvent& Event)
{
	if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
	{
		Feedback->PlayEventLocally(Event);
	}
}

void UNetRelayComponent::ClientShowTracer_Implementation(FVector_NetQuantize Start, FVector_NetQuantize End)
{
	ATracer::Fire(*GetWorld(), Start, End);
}

void UNetRelayComponent::ClientShowLightning_Implementation(const TArray<FVector_NetQuantize>& Points, UMaterialInterface* Material, FLinearColor LightColor)
{
	ALightningBolt::Spawn(*GetWorld(), TArray<FVector>(Points), Material, LightColor);
}

void UNetRelayComponent::ClientShowProjectile_Implementation(AActor* Shooter, FVector_NetQuantize Start, FVector_NetQuantizeNormal Direction, float Speed,
	float Range, const FExplosiveProjectileLook& Look)
{
	AExplosiveProjectile::ShowLook(*GetWorld(), Shooter, Start, Direction, Speed, Range, Look);
}

void UNetRelayComponent::ClientShowDamageDealt_Implementation(UStatsComponent* Target, float DamageTaken, bool bCrit, FGameplayTag SourceTag)
{
	const APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
	UGameEventsSubsystem* GameEvents = GetWorld()->GetSubsystem<UGameEventsSubsystem>();
	if (!Target || !PlayerController || !GameEvents)
	{
		return;
	}
	FDamageInfo DamageInfo;
	DamageInfo.Amount = DamageTaken;
	DamageInfo.DamageInstigator = PlayerController->GetPawn();
	DamageInfo.bIsCrit = bCrit;
	DamageInfo.SourceTag = SourceTag;
	UE_LOG(LogTest1, Verbose, TEXT("Own hit on %s: %.1f damage (from the server)."), *GetNameSafe(Target->GetOwner()), DamageTaken);
	GameEvents->OnDamageDealt.Broadcast(Target, DamageInfo, DamageTaken);
}
