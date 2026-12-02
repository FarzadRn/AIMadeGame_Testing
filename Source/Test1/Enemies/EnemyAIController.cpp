#include "Enemies/EnemyAIController.h"

#include "Building/BuildingBase.h"
#include "Enemies/EnemyBase.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Common/PlayerQueries.h"
#include "Match/Core.h"
#include "Match/MatchGameMode.h"
#include "NavigationSystem.h"
#include "Navigation/PathFollowingComponent.h"
#include "Stats/StatsComponent.h"
#include "TimerManager.h"

void AEnemyAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	ControlledEnemy = Cast<AEnemyBase>(InPawn);
	if (ControlledEnemy.IsValid())
	{
		// Random first delay spreads the updates of many enemies across frames.
		GetWorldTimerManager().SetTimer(UpdateTimerHandle, this, &AEnemyAIController::UpdateBehavior,
			UpdateIntervalSeconds, true, FMath::FRandRange(0.f, UpdateIntervalSeconds));
	}
}

void AEnemyAIController::OnUnPossess()
{
	StopUpdating();
	Super::OnUnPossess();
}

void AEnemyAIController::StopUpdating()
{
	GetWorldTimerManager().ClearTimer(UpdateTimerHandle);
	CurrentMoveTarget = nullptr;
}

void AEnemyAIController::UpdateBehavior()
{
	AEnemyBase* Enemy = ControlledEnemy.Get();
	if (!Enemy || Enemy->IsDead())
	{
		StopMovement();
		StopUpdating();
		return;
	}
	if (Enemy->IsStunned())
	{
		StopMovement();
		return;
	}

	// Test cheat: Test1.PauseTime.
	const AMatchGameMode* MatchGameMode = GetWorld()->GetAuthGameMode<AMatchGameMode>();
	if (MatchGameMode && MatchGameMode->AreEnemiesFrozen())
	{
		StopMovement();
		CurrentMoveTarget = nullptr;
		return;
	}

	// Finish the windup in place.
	if (Enemy->IsAttacking())
	{
		return;
	}

	AActor* Target = ChooseTarget(*Enemy);
	if (!Target)
	{
		if (CurrentMoveTarget.IsValid())
		{
			StopMovement();
			CurrentMoveTarget = nullptr;
		}
		return;
	}

	if (Enemy->IsInAttackRange(*Target))
	{
		if (GetMoveStatus() != EPathFollowingStatus::Idle)
		{
			StopMovement();
		}
		CurrentMoveTarget = nullptr;
		Enemy->TryAttack(Target);
		return;
	}

	// MoveToActor follows a moving goal by itself; only re-issue it when the target changes or the move ended.
	if (CurrentMoveTarget.Get() != Target || GetMoveStatus() == EPathFollowingStatus::Idle)
	{
		MoveTowards(*Target);
		CurrentMoveTarget = Target;
	}
	CheckPathBlocked(*Enemy, *Target);
}

void AEnemyAIController::CheckPathBlocked(const AEnemyBase& Enemy, const AActor& Target)
{
	if (BlockingBuilding.IsValid() || !Target.IsA<ACore>())
	{
		return;
	}
	const UPathFollowingComponent* PathFollowing = GetPathFollowingComponent();
	const FNavPathSharedPtr Path = PathFollowing ? PathFollowing->GetPath() : nullptr;
	if (Path.IsValid() && Path->IsPartial())
	{
		BlockingBuilding = FindNearbyPlayerTeamTarget(Enemy, BlockedSearchRadiusCm);
	}
}

void AEnemyAIController::MoveTowards(AActor& Target)
{
	if (Target.IsA<APawn>())
	{
		MoveToActor(&Target);
		return;
	}

	// Large targets (the Core, buildings) cut a hole in the navmesh, so their center is unreachable.
	// Walk to the reachable spot next to the side of the target that faces us instead.
	const FVector ClosestPointOnTarget = Target.GetComponentsBoundingBox().GetClosestPointTo(GetPawn()->GetActorLocation());
	const UNavigationSystemV1* NavigationSystem = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	FNavLocation GoalOnNavmesh;
	if (NavigationSystem && NavigationSystem->ProjectPointToNavigation(ClosestPointOnTarget, GoalOnNavmesh, LargeTargetNavSearchExtent))
	{
		MoveToLocation(GoalOnNavmesh.Location);
	}
	else
	{
		MoveToActor(&Target);
	}
}

AActor* AEnemyAIController::ChooseTarget(const AEnemyBase& Enemy)
{
	// 1. The nearest living player that is close and visible (wave enemies too).
	{
		APawn* NearestVisible = nullptr;
		float NearestDistanceSquared = FMath::Square(Enemy.GetAggroRange());
		for (APawn* Player : Test1Players::GetLivingPlayerPawns(this))
		{
			const float DistanceSquared = FVector::DistSquared(Player->GetActorLocation(), Enemy.GetActorLocation());
			if (DistanceSquared <= NearestDistanceSquared && LineOfSightTo(Player))
			{
				NearestVisible = Player;
				NearestDistanceSquared = DistanceSquared;
			}
		}
		if (NearestVisible)
		{
			return NearestVisible;
		}
	}

	// A building that walls off the Core comes before anything else but the player.
	if (AActor* Blocking = BlockingBuilding.Get())
	{
		return Blocking;
	}

	// 2. Something of the player's team right next to us.
	if (AActor* NearbyTarget = FindNearbyPlayerTeamTarget(Enemy, Enemy.GetAttackRange() + NearbyTargetExtraRangeCm))
	{
		return NearbyTarget;
	}

	// 3. The Core.
	if (const AMatchGameMode* MatchGameMode = GetWorld()->GetAuthGameMode<AMatchGameMode>())
	{
		ACore* Core = MatchGameMode->GetCore();
		if (Core && !Core->GetStatsComponent()->IsDead())
		{
			return Core;
		}
	}
	return nullptr;
}

AActor* AEnemyAIController::FindNearbyPlayerTeamTarget(const AEnemyBase& Enemy, float SearchRadius) const
{
	// Static and dynamic world objects only: the player (a pawn) is handled by rule 1.
	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Enemy.GetActorLocation(), FQuat::Identity, ObjectParams,
		FCollisionShape::MakeSphere(SearchRadius), FCollisionQueryParams(SCENE_QUERY_STAT(EnemyNearbyTarget), false, &Enemy));

	AActor* ClosestTarget = nullptr;
	float ClosestDistanceSquared = TNumericLimits<float>::Max();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Candidate = Overlap.GetActor();
		const UStatsComponent* CandidateStats = Candidate ? Candidate->FindComponentByClass<UStatsComponent>() : nullptr;
		if (!CandidateStats || !CandidateStats->CanBeDamagedBy(ECombatTeam::Enemy))
		{
			continue;
		}

		const ABuildingBase* Building = Cast<ABuildingBase>(Candidate);
		if (Building && !Building->IsEnemyTarget())
		{
			continue;
		}

		const float DistanceSquared = FVector::DistSquared(Candidate->GetActorLocation(), Enemy.GetActorLocation());
		if (DistanceSquared < ClosestDistanceSquared)
		{
			ClosestTarget = Candidate;
			ClosestDistanceSquared = DistanceSquared;
		}
	}
	return ClosestTarget;
}
