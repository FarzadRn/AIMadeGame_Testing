// DefenseUpgradeTypes.h
// FDefenseUpgradeRow: one upgrade sold at the Defense workshop (see Docs/GDD.md, Building), one
// row per upgrade in DT_DefenseUpgrades. Upgrades last for the match. They sell mechanics for
// defensive structures (taller towers, ricochet...), each shown only once its talent is owned.
// Effects reuse the talent effect format: an Unlock tag, or a stat modifier.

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

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade", meta = (ClampMin = "1"))
	int32 MaxPurchases = 1;

	/** Applied to the player for the match, once per purchase. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	TArray<FTalentEffect> Effects;
};
