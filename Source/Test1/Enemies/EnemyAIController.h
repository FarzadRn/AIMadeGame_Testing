// EnemyAIController.h
// AEnemyAIController: simple C++ enemy AI with the navigation system (no Behavior Tree).
// Runs on a timer a few times per second (staggered per enemy), never every frame.
//
// Target choice each update (see Docs/GDD.md, Enemies, Targeting):
//   1. The player, if within aggro range and visible (normal and wave enemies alike).
//   2. A Player-team target with health within short range (buildings later, the Core).
//   3. The Core.
// If the path to the Core is blocked, the nearest building becomes the target until it's destroyed.
// Spike traps are never targets. In attack range: stop and attack. Otherwise: move toward the target.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "EnemyAIController.generated.h"

class AEnemyBase;

UCLASS()
class TEST1_API AEnemyAIController : public AAIController
{
	GENERATED_BODY()

protected:
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy AI", meta = (ClampMin = "0.05", Units = "s"))
	float UpdateIntervalSeconds = 0.25f;

	/** Rule 2 range: attack range plus this. */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy AI", meta = (ClampMin = "0", Units = "cm"))
	float NearbyTargetExtraRangeCm = 200.f;

	/** How far to look for a building to attack when the path to the Core is blocked. */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy AI", meta = (ClampMin = "0", Units = "cm"))
	float BlockedSearchRadiusCm = 1500.f;

private:
	void UpdateBehavior();
	AActor* ChooseTarget(const AEnemyBase& Enemy);
	AActor* FindNearbyPlayerTeamTarget(const AEnemyBase& Enemy, float SearchRadius) const;

	/** The way to the Core is walled off: remember the nearest building to break through. */
	void CheckPathBlocked(const AEnemyBase& Enemy, const AActor& Target);

	/** Pawns: follow them. Static targets: walk to the navmesh beside them. */
	void MoveTowards(AActor& Target);

	/** How far from a large target's surface to look for walkable ground. */
	const FVector LargeTargetNavSearchExtent = FVector(300.f, 300.f, 500.f);
	void StopUpdating();

	TWeakObjectPtr<AEnemyBase> ControlledEnemy;
	TWeakObjectPtr<AActor> CurrentMoveTarget;
	TWeakObjectPtr<AActor> BlockingBuilding;
	FTimerHandle UpdateTimerHandle;
};
