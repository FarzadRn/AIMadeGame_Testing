// EnemyAIController.h
// AEnemyAIController: simple C++ enemy AI with the navigation system (no Behavior Tree).
// Runs on a timer a few times per second (staggered per enemy), never every frame.
//
// Target choice each update (see Docs/GDD.md, Enemies, Targeting):
//   1. The player, if within aggro range and visible (normal and wave enemies alike).
//   2. A Player-team target with health within short range (buildings later, the Core).
//   3. The Core.
// In attack range: stop and attack. Otherwise: move toward the target.
// Phase 7 adds "a building blocks the path".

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

private:
	void UpdateBehavior();
	AActor* ChooseTarget(const AEnemyBase& Enemy);
	AActor* FindNearbyPlayerTeamTarget(const AEnemyBase& Enemy) const;

	/** Pawns: follow them. Static targets: walk to the navmesh beside them. */
	void MoveTowards(AActor& Target);

	/** How far from a large target's surface to look for walkable ground. */
	const FVector LargeTargetNavSearchExtent = FVector(300.f, 300.f, 500.f);
	void StopUpdating();

	TWeakObjectPtr<AEnemyBase> ControlledEnemy;
	TWeakObjectPtr<AActor> CurrentMoveTarget;
	FTimerHandle UpdateTimerHandle;
};
