// ResourcesComponent.h
// UResourcesComponent: the player's resources (see Docs/GDD.md, Resources and gathering).
//
// - Resource numbers keyed by tag: Resource.* (Stone, Wood, Iron) and Ammo.* (one number per ammo
//   type; each gun uses one type). No items or slots. Ammo stops at 999,999; the rest is lost.
// - The current armor form, applied as one Stat.Armor modifier on UStatsComponent.
//   The UI reads them through GetResourceAmount / OnResourceChanged.
// - Pickaxe level: a hidden level (0 at start). The matching DT_PickaxeLevels row sets the owner's
//   base Stat.HarvestDamage and Stat.HarvestYield on UStatsComponent.
// - Co-op: Resource.* (Wood, Stone, Iron) is the team pool, kept in AMatchGameState; every player's
//   component reads and spends the same numbers. Ammo.* is this player's own. Only the server
//   changes anything; ammo, armor and pickaxe level replicate to the owning client, and OnReps fire
//   the same events, so the HUD works unchanged. "+n" popups reach the gainer by ClientResourceGained.
//   Without an AMatchGameState (outside a match) every resource is kept here.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Resources/ResourceCost.h"
#include "Stats/StatTypes.h"
#include "ResourcesComponent.generated.h"

class AGameStateBase;
class AMatchGameState;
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

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// --- Resources ---

	UFUNCTION(BlueprintPure, Category = "Resources")
	float GetResourceAmount(FGameplayTag ResourceTag) const;

	/** Server only (does nothing elsewhere). */
	UFUNCTION(BlueprintCallable, Category = "Resources")
	void AddResource(FGameplayTag ResourceTag, float Amount, bool bShowGainPopup = true);

	UFUNCTION(BlueprintPure, Category = "Resources")
	bool HasEnoughResource(FGameplayTag ResourceTag, float Amount) const;

	/** Server only. Removes Amount if there is enough. Returns false (and changes nothing) otherwise. */
	UFUNCTION(BlueprintCallable, Category = "Resources")
	bool SpendResource(FGameplayTag ResourceTag, float Amount);

	bool CanAfford(const TArray<FResourceCost>& Costs) const;

	/** Server only. Pays the whole list if affordable. Returns false (and changes nothing) otherwise. */
	bool SpendAll(const TArray<FResourceCost>& Costs);

	UPROPERTY(BlueprintAssignable, Category = "Resources")
	FOnResourceChangedSignature OnResourceChanged;

	// --- Armor ---

	/** Server only. Replaces the current armor form: swaps its Stat.Armor modifier on the owner. */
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

	/** Fires when the armor form changes (on the owning client too). */
	FSimpleMulticastDelegate OnArmorChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** DT_PickaxeLevels (row struct PickaxeLevelRow). */
	UPROPERTY(EditDefaultsOnly, Category = "Resources|Pickaxe", meta = (RequiredAssetDataTags = "RowStructure=/Script/Test1.PickaxeLevelRow"))
	TObjectPtr<UDataTable> PickaxeLevelsTable;

	/** Starting pickaxe level (0 per the GDD; raise it to test harvesting before crafting exists). */
	UPROPERTY(EditAnywhere, ReplicatedUsing = OnRep_PickaxeLevel, Category = "Resources|Pickaxe", meta = (ClampMin = "0"))
	int32 PickaxeLevel = 0;

private:
	/** Copies the current level's harvest values into the owner's base stats. */
	void ApplyPickaxeStats();

	/** Listens to the team pool once the game state exists (on clients it can arrive after this component). */
	void BindToTeamPool(AGameStateBase* GameState);
	void HandleTeamResourceChanged(const FGameplayTag& ResourceTag, float NewAmount, float Delta);

	/** The gainer's "+n" popup (runs on the owning client; locally in solo and for the host). */
	UFUNCTION(Client, Unreliable)
	void ClientResourceGained(FGameplayTag ResourceTag, float Delta);

	UFUNCTION()
	void OnRep_OwnAmounts(const TArray<FResourceAmount>& OldOwnAmounts);

	UFUNCTION()
	void OnRep_PickaxeLevel();

	UFUNCTION()
	void OnRep_Armor();

	/** This player's own amounts: ammo (and everything, outside a match). */
	UPROPERTY(VisibleInstanceOnly, ReplicatedUsing = OnRep_OwnAmounts, Category = "Resources")
	TArray<FResourceAmount> OwnAmounts;

	UPROPERTY(ReplicatedUsing = OnRep_Armor)
	int32 ArmorTier = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Armor)
	float ArmorPoints = 0.f;

	UPROPERTY(ReplicatedUsing = OnRep_Armor)
	FText ArmorName;

	TWeakObjectPtr<AMatchGameState> TeamPool;
	FDelegateHandle TeamPoolHandle;
	FDelegateHandle GameStateSetHandle;
	FStatModifierHandle ArmorModifierHandle;
};
