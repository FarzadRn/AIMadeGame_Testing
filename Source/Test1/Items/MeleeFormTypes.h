// MeleeFormTypes.h
// FMeleeFormRow: one form of the player's single melee weapon
// (Fist -> Plank -> Wooden sword -> Stone sword -> Iron sword), as a Data Table row.
// There is no inventory: the melee weapon is always exactly one of these forms, held by
// UMeleeAttackComponent, and upgrading replaces it. Talent and stat modifiers
// (scope Weapon.Melee) are applied on top of these base values.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Resources/ResourceCost.h"
#include "MeleeFormTypes.generated.h"

USTRUCT(BlueprintType)
struct FMeleeFormRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Order in the upgrade path: Fist 0, Plank 1, Wooden sword 2, Stone sword 3, Iron sword 4. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (ClampMin = "0"))
	int32 Tier = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee")
	FText DisplayName;

	/** Base damage per hit, before Stat.Damage modifiers and crits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (ClampMin = "0"))
	float BaseDamage = 1.f;

	/** Base swings per second while the attack button is held. Stat.AttackSpeed modifiers apply. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (ClampMin = "0.1"))
	float SwingsPerSecond = 1.f;

	/** Reach from the eyes in cm. Stat.AttackRange modifiers apply. Placeholder: 150 (1 cm would be unusable). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (ClampMin = "10", Units = "cm"))
	float RangeCm = 150.f;

	/**
	 * Width of the swing cone in degrees, centered on the crosshair. Targets outside it are not hit.
	 * Single-target swings pick the target closest to the crosshair inside it;
	 * after the Swing area talent every enemy inside it is hit. Stat.MeleeArcAngle modifiers apply.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (ClampMin = "1", ClampMax = "360", Units = "deg"))
	float ArcAngleDegrees = 90.f;

	/** Can be made at the crafting table (the swords). Fist and Plank can't. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
	bool bCraftable = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting", meta = (EditCondition = "bCraftable"))
	TArray<FResourceCost> CraftCosts;
};
