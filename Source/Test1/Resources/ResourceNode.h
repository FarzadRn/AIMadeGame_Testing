// ResourceNode.h
// AResourceNode: a breakable map object (stone node, shelf, chest) harvested by melee swings
// (see Docs/GDD.md, Breakable objects). Finite per match; never respawns.
//
// - Has a UStatsComponent for health (Team Neutral, so the player's swings target it).
// - Only melee hits count, and they deal the harvester's Stat.HarvestDamage (from the pickaxe
//   level) instead of the weapon's damage. Below MinPickaxeLevel a hit does nothing.
//   Damage over time, turrets and enemies do nothing to it.
// - On break: adds Amount x the harvester's Stat.HarvestYield of ResourceTag straight to their
//   numbers, fires OnHarvested (for break effects in Blueprint), then destroys itself.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "ResourceNode.generated.h"

class UStaticMeshComponent;
class UStatsComponent;
struct FDamageInfo;

UCLASS(Abstract)
class TEST1_API AResourceNode : public AActor
{
	GENERATED_BODY()

public:
	AResourceNode();

protected:
	virtual void BeginPlay() override;

	/** A swing that counts hit this node. Use it for the harvest tool visual and hit effects. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Resources")
	void OnHarvestHit(AActor* Harvester);

	/** Called right before the node is destroyed. Use it for break effects and sounds. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Resources")
	void OnHarvested(AActor* Harvester, float AmountGranted);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Health lives here (Stat.MaxHealth). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStatsComponent> Stats;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resources", meta = (Categories = "Resource"))
	FGameplayTag ResourceTag;

	/** Granted on break before the pickaxe yield multiplier. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resources", meta = (ClampMin = "0"))
	float Amount = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Resources", meta = (ClampMin = "0"))
	int32 MinPickaxeLevel = 1;

private:
	float FilterIncomingDamage(const FDamageInfo& DamageInfo);

	UFUNCTION()
	void HandleBroken(AActor* Harvester);
};
