// CraftingComponent.h
// UCraftingComponent: what the player can make at a crafting table (see Docs/GDD.md, Crafting).
// Goes on the player. The menu only displays the options this component lists.
//
// Craft tab: the next melee form, next armor form and next pickaxe level above the current ones,
// each unlocked gun not yet made, and one magazine of ammo per owned gun.
// Upgrades tab: gun upgrades for owned guns; their stat modifiers last only for the match.
// Defense workshop: DT_DefenseUpgrades rows whose talent is owned; their effects last for the match.
// Also grants Mythical armor (boss drop) and remembers which guns the player owns; a crafted gun is
// handed to URangedAttackComponent with a full magazine.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Resources/ResourceCost.h"
#include "CraftingComponent.generated.h"

class UDataTable;
class UMeleeAttackComponent;
class UResourcesComponent;
struct FGunRow;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnCraftingChangedSignature);

enum class ECraftOptionType : uint8
{
	MeleeForm,
	ArmorForm,
	PickaxeLevel,
	Gun,
	Ammo,
	GunUpgrade,
	DefenseUpgrade
};

/** Which building opened the crafting menu. */
enum class ECraftingMenuMode : uint8
{
	/** Craft and Upgrades (guns) tabs. */
	CraftingTable,
	/** Defense upgrades only. */
	DefenseWorkshop
};

/** One card in the crafting menu. */
struct FCraftOption
{
	ECraftOptionType Type = ECraftOptionType::MeleeForm;
	FName RowName;
	FText Category;
	FText Name;
	FText Detail;
	TArray<FResourceCost> Costs;
	/** Nothing more to make here; the card only shows its state. */
	bool bMaxed = false;
};

UCLASS(ClassGroup = (Test1), meta = (BlueprintSpawnableComponent))
class TEST1_API UCraftingComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UCraftingComponent();

	TArray<FCraftOption> GetCraftOptions() const;
	TArray<FCraftOption> GetUpgradeOptions() const;

	/** Defense workshop upgrades whose required talent the player owns. */
	TArray<FCraftOption> GetDefenseUpgradeOptions() const;

	/** Pays for and applies an option. Returns false if it can't be afforded or no longer applies. */
	bool Craft(const FCraftOption& Option);

	/** Puts on the Mythical armor row (the best non-craftable form). */
	void GrantMythicalArmor();

	/** True once this gun has been crafted this match. */
	bool OwnsGun(const FGameplayTag& GunTag) const;

	/** Fired after anything is crafted (menus and the HUD refresh). */
	UPROPERTY(BlueprintAssignable, Category = "Crafting")
	FOnCraftingChangedSignature OnCraftingChanged;

#if !UE_BUILD_SHIPPING
	/** Test cheat (Test1.GiveGuns): owns every gun in DT_Guns with full magazines and Ammo of each. */
	void GiveAllGunsForTesting(float AmmoEach);
#endif

private:
	void AddMeleeOption(TArray<FCraftOption>& Options) const;
	void AddArmorOption(TArray<FCraftOption>& Options) const;
	void AddPickaxeOption(TArray<FCraftOption>& Options) const;
	void AddGunOptions(TArray<FCraftOption>& Options) const;

	bool ApplyOption(const FCraftOption& Option);
	void ApplyGunUpgrade(FName RowName);
	void ApplyDefenseUpgrade(FName RowName);

	UMeleeAttackComponent* GetMelee() const;
	UResourcesComponent* GetResources() const;
	bool HasUnlocked(const FGameplayTag& Tag) const;

	/** Tags of the guns made this match. */
	FGameplayTagContainer OwnedGuns;

	/** Upgrade row name -> times bought this match. */
	TMap<FName, int32> UpgradePurchases;

	/** Defense upgrade row name -> times bought this match. */
	TMap<FName, int32> DefensePurchases;
};
