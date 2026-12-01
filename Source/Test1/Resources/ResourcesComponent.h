// ResourcesComponent.h
// UResourcesComponent: the player's resources (see Docs/GDD.md, Resources and gathering).
//
// - Resource numbers keyed by tag: Resource.* (Stone, Wood, Iron) and Ammo.* (one number per ammo
//   type; each gun uses one type). No items or slots. Ammo stops at 999,999; the rest is lost.
// - The current armor form, applied as one Stat.Armor modifier on UStatsComponent.
//   The UI reads them through GetResourceAmount / OnResourceChanged.
// - Pickaxe level: a hidden level (0 at start). The matching DT_PickaxeLevels row sets the owner's
//   base Stat.HarvestDamage and Stat.HarvestYield on UStatsComponent.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Resources/ResourceCost.h"
#include "Stats/StatTypes.h"
#include "ResourcesComponent.generated.h"

class UDataTable;
struct FArmorFormRow;
struct FPickaxeLevelRow;

/** bShowGainPopup is false when the source shows its own "+n" (generators show it above themselves). */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FOnResourceChangedSignature, FGameplayTag, ResourceTag, float, NewAmount, float, Delta, bool, bShowGainPopup);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnPickaxeLevelChangedSignature, int32, NewLevel);

UCLASS(ClassGroup = (Test1), meta = (BlueprintSpawnableComponent))
class TEST1_API UResourcesComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UResourcesComponent();

	// --- Resources ---

	UFUNCTION(BlueprintPure, Category = "Resources")
	float GetResourceAmount(FGameplayTag ResourceTag) const;

	UFUNCTION(BlueprintCallable, Category = "Resources")
	void AddResource(FGameplayTag ResourceTag, float Amount, bool bShowGainPopup = true);

	UFUNCTION(BlueprintPure, Category = "Resources")
	bool HasEnoughResource(FGameplayTag ResourceTag, float Amount) const;

	/** Removes Amount if there is enough. Returns false (and changes nothing) otherwise. */
	UFUNCTION(BlueprintCallable, Category = "Resources")
	bool SpendResource(FGameplayTag ResourceTag, float Amount);

	bool CanAfford(const TArray<FResourceCost>& Costs) const;

	/** Pays the whole list if affordable. Returns false (and changes nothing) otherwise. */
	bool SpendAll(const TArray<FResourceCost>& Costs);

	UPROPERTY(BlueprintAssignable, Category = "Resources")
	FOnResourceChangedSignature OnResourceChanged;

	// --- Armor ---

	/** Replaces the current armor form: swaps its Stat.Armor modifier on the owner. */
	void SetArmorForm(const FArmorFormRow& Form);

	/** 0 means no armor. */
	int32 GetArmorTier() const { return ArmorTier; }
	FText GetArmorName() const { return ArmorName; }
	float GetArmorPoints() const { return ArmorPoints; }

	// --- Pickaxe ---

	UFUNCTION(BlueprintPure, Category = "Resources|Pickaxe")
	int32 GetPickaxeLevel() const { return PickaxeLevel; }

	UFUNCTION(BlueprintCallable, Category = "Resources|Pickaxe")
	void SetPickaxeLevel(int32 NewLevel);

	const UDataTable* GetPickaxeLevelsTable() const { return PickaxeLevelsTable; }

	/** The row for a pickaxe level, or null if there is none. */
	const FPickaxeLevelRow* FindPickaxeLevel(int32 Level) const;

	UPROPERTY(BlueprintAssignable, Category = "Resources|Pickaxe")
	FOnPickaxeLevelChangedSignature OnPickaxeLevelChanged;

protected:
	virtual void BeginPlay() override;

	/** DT_PickaxeLevels (row struct PickaxeLevelRow). */
	UPROPERTY(EditDefaultsOnly, Category = "Resources|Pickaxe", meta = (RequiredAssetDataTags = "RowStructure=/Script/Test1.PickaxeLevelRow"))
	TObjectPtr<UDataTable> PickaxeLevelsTable;

	/** Starting pickaxe level (0 per the GDD; raise it to test harvesting before crafting exists). */
	UPROPERTY(EditAnywhere, Category = "Resources|Pickaxe", meta = (ClampMin = "0"))
	int32 PickaxeLevel = 0;

private:
	/** Copies the current level's harvest values into the owner's base stats. */
	void ApplyPickaxeStats();

	UPROPERTY(VisibleInstanceOnly, Category = "Resources")
	TMap<FGameplayTag, float> ResourceAmounts;

	int32 ArmorTier = 0;
	float ArmorPoints = 0.f;
	FText ArmorName;
	FStatModifierHandle ArmorModifierHandle;
};
