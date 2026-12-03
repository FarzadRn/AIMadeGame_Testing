#include "Player/ReviveComponent.h"

#include "Test1.h"
#include "Common/PlayerQueries.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "Stats/StatsComponent.h"
#include "TimerManager.h"

namespace
{
	constexpr float ReviveUpdateSeconds = 0.1f;
	/** The server allows a little more reach: the reviver's client is slightly ahead of it. */
	constexpr float ReviveReachSlackCm = 100.f;
}

UReviveComponent::UReviveComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UReviveComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UReviveComponent, ReviveTarget, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UReviveComponent, ReviveProgress, COND_OwnerOnly);
}

void UReviveComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(ReviveTimerHandle);
	Super::EndPlay(EndPlayReason);
}

bool UReviveComponent::CanRevive(const APawn* Teammate, float RangeCm) const
{
	const AActor* Owner = GetOwner();
	const UStatsComponent* OwnStats = Owner ? Owner->FindComponentByClass<UStatsComponent>() : nullptr;
	const UStatsComponent* TeammateStats = Teammate ? Teammate->FindComponentByClass<UStatsComponent>() : nullptr;
	return Teammate != Owner && OwnStats && TeammateStats && !OwnStats->IsDead() && TeammateStats->IsDead()
		&& FVector::Dist(Teammate->GetActorLocation(), Owner->GetActorLocation()) <= RangeCm;
}

APawn* UReviveComponent::FindDownedTeammate() const
{
	APawn* Nearest = nullptr;
	float NearestDistance = TNumericLimits<float>::Max();
	for (APawn* Player : Test1Players::GetPlayerPawns(this))
	{
		const float Distance = FVector::Dist(Player->GetActorLocation(), GetOwner()->GetActorLocation());
		if (Distance < NearestDistance && CanRevive(Player, ReviveRangeCm))
		{
			Nearest = Player;
			NearestDistance = Distance;
		}
	}
	return Nearest;
}

void UReviveComponent::StartReviving(APawn* Teammate)
{
	if (GetOwnerRole() == ROLE_Authority)
	{
		BeginReviving(Teammate);
	}
	else
	{
		ServerStartReviving(Teammate);
	}
}

void UReviveComponent::StopReviving()
{
	if (GetOwnerRole() == ROLE_Authority)
	{
		EndReviving();
	}
	else if (IsReviving())
	{
		ServerStopReviving();
	}
}

void UReviveComponent::ServerStartReviving_Implementation(APawn* Teammate)
{
	BeginReviving(Teammate);
}

void UReviveComponent::ServerStopReviving_Implementation()
{
	EndReviving();
}

void UReviveComponent::BeginReviving(APawn* Teammate)
{
	if (IsReviving() || !CanRevive(Teammate, ReviveRangeCm + ReviveReachSlackCm))
	{
		return;
	}
	ReviveTarget = Teammate;
	ReviveProgress = 0.f;
	GetWorld()->GetTimerManager().SetTimer(ReviveTimerHandle, this, &UReviveComponent::UpdateRevive, ReviveUpdateSeconds, true);
	UE_LOG(LogTest1, Log, TEXT("%s starts reviving %s."), *GetNameSafe(GetOwner()), *GetNameSafe(Teammate));
}

void UReviveComponent::EndReviving()
{
	GetWorld()->GetTimerManager().ClearTimer(ReviveTimerHandle);
	ReviveTarget = nullptr;
	ReviveProgress = 0.f;
}

void UReviveComponent::UpdateRevive()
{
	APawn* Teammate = ReviveTarget;
	if (!CanRevive(Teammate, ReviveRangeCm + ReviveReachSlackCm))
	{
		EndReviving();
		return;
	}

	ReviveProgress = FMath::Min(1.f, ReviveProgress + ReviveUpdateSeconds / ReviveSeconds);
	if (ReviveProgress >= 1.f)
	{
		Teammate->FindComponentByClass<UStatsComponent>()->Revive(ReviveHealthFraction);
		EndReviving();
	}
}
