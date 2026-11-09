// ArmorFormTypes.h
// FArmorFormRow: one form of the player's single armor (see Docs/GDD.md, Armor), one row per form
// in DT_ArmorForms. No armor is tier 0 and has no row. Upgrading replaces the current form.
// Mythical is a row with bCraftable off: it only comes from boss drops.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "Resources/ResourceCost.h"
#include "ArmorFormTypes.generated.h"

USTRUCT(BlueprintType)
struct TEST1_API FArmorFormRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Order in the upgrade path: Wood 1, Stone 2, Iron 3, Mythical 4. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Armor", meta = (ClampMin = "1"))
	int32 Tier = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Armor")
	FText DisplayName;

	/** Added to the player's Stat.Armor while worn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Armor", meta = (ClampMin = "0"))
	float ArmorPoints = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
	bool bCraftable = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting", meta = (EditCondition = "bCraftable"))
	TArray<FResourceCost> CraftCosts;
};
