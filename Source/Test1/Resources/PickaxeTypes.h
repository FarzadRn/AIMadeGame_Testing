// PickaxeTypes.h
// FPickaxeLevelRow: one row per pickaxe level in DT_PickaxeLevels (see Docs/GDD.md, Pickaxe).
// The pickaxe is a hidden level, not an item. The current level's row sets the player's base
// Stat.HarvestDamage and Stat.HarvestYield, so talents can modify both like any other stat.
// CraftCosts is the crafting table's price to reach the level.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Resources/ResourceCost.h"
#include "PickaxeTypes.generated.h"

USTRUCT(BlueprintType)
struct TEST1_API FPickaxeLevelRow : public FTableRowBase
{
	GENERATED_BODY()

	/** 0 = no pickaxe (start), 1 Wooden, 2 Stone, 3 Iron. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickaxe", meta = (ClampMin = "0"))
	int32 Level = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickaxe")
	FText DisplayName;

	/** Damage per swing to breakable objects. The melee weapon is ignored when harvesting. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickaxe", meta = (ClampMin = "0"))
	float HarvestDamage = 0.f;

	/** Multiplier on a breakable object's resource amount. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickaxe", meta = (ClampMin = "0"))
	float HarvestYield = 0.f;

	/** Price at the crafting table to reach this level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
	TArray<FResourceCost> CraftCosts;
};
