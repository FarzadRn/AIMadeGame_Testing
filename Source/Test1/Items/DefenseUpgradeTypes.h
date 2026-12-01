// DefenseUpgradeTypes.h
// FDefenseUpgradeRow: one upgrade sold at the Defense workshop (see Docs/GDD.md, Building), one
// row per upgrade in DT_DefenseUpgrades. Upgrades last for the match. They sell mechanics for
// defensive structures (taller towers, ricochet...), each shown only once its talent is owned.
// Effects reuse the talent effect format: an Unlock tag, or a stat modifier.
// Repeatable upgrades (MaxPurchases 0) get pricier each time via CostGrowthPerPurchase; with a
// Multiply modifier each purchase compounds (+10% of the current value).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Meta/TalentTypes.h"
#include "Resources/ResourceCost.h"
#include "DefenseUpgradeTypes.generated.h"

USTRUCT(BlueprintType)
struct TEST1_API FDefenseUpgradeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade", meta = (MultiLine = true))
	FText Description;

	/** The upgrade is listed only if the player owns this tag (from a talent). Empty: always listed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	FGameplayTag RequiredTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	TArray<FResourceCost> Costs;

	/** How many times it can be bought in a match. 0 = unlimited. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade", meta = (ClampMin = "0"))
	int32 MaxPurchases = 1;

	/** Each purchase raises the price by this fraction of the current price (0.25 = +25%, compounding). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade", meta = (ClampMin = "0"))
	float CostGrowthPerPurchase = 0.f;

	/** Applied to the player for the match, once per purchase. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	TArray<FTalentEffect> Effects;
};
