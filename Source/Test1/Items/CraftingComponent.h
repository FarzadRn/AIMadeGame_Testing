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
//
// Co-op: crafting runs on the server. The menu calls RequestCraft; a client sends the option's type
// and row, and the server rebuilds its own option list, so prices and limits are the server's.
// Owned guns and gun upgrade counts replicate to the owning client. Defense Workshop purchases are
// the team's (AMatchGameState, paid from the team pool): each one applies its effects to every
// player, on the server and (for unlocked buildings in the build window) on each player's client.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "Items/PurchaseCount.h"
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

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	TArray<FCraftOption> GetCraftOptions() const;
	TArray<FCraftOption> GetUpgradeOptions() const;

	/** Defense workshop upgrades whose required talent the player owns. */
	TArray<FCraftOption> GetDefenseUpgradeOptions() const;

	/** What the menu calls: crafts here on the server (and solo), else asks the server to. */
	void RequestCraft(const FCraftOption& Option);

	/** Server only. Puts on the Mythical armor row (the best non-craftable form). */
	void GrantMythicalArmor();

	/** True once this gun has been crafted this match. */
	bool OwnsGun(const FGameplayTag& GunTag) const;

	/** Fired after anything is crafted (menus and the HUD refresh). */
	UPROPERTY(BlueprintAssignable, Category = "Crafting")
	FOnCraftingChangedSignature OnCraftingChanged;

	/** Test cheat (Test1.GiveGuns): owns every gun in DT_Guns with full magazines and Ammo of each.
	 *  Works from a client too. Does nothing in shipping builds. */
	UFUNCTION(Server, Reliable)
	void ServerGiveAllGunsForTesting(float AmmoEach);

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Server only. Pays for and applies an option. Returns false if it can't be afforded or no longer applies. */
	bool Craft(const FCraftOption& Option);

	/** Type is an ECraftOptionType. */
	UFUNCTION(Server, Reliable)
	void ServerCraft(uint8 Type, FName RowName);

	/** Applies a team Defense Workshop purchase to this player (server, and the owning client). */
	void HandleDefenseUpgradeBought(FName RowName);
	void ApplyDefenseUpgradeEffects(FName RowName);

	UFUNCTION()
	void OnRep_CraftingState() { OnCraftingChanged.Broadcast(); }

	void AddMeleeOption(TArray<FCraftOption>& Options) const;
	void AddArmorOption(TArray<FCraftOption>& Options) const;
	void AddPickaxeOption(TArray<FCraftOption>& Options) const;
	void AddGunOptions(TArray<FCraftOption>& Options) const;

	bool ApplyOption(const FCraftOption& Option);
	void ApplyGunUpgrade(FName RowName);

	UMeleeAttackComponent* GetMelee() const;
	UResourcesComponent* GetResources() const;
	bool HasUnlocked(const FGameplayTag& Tag) const;

	/** Tags of the guns made this match. */
	UPROPERTY(ReplicatedUsing = OnRep_CraftingState)
	FGameplayTagContainer OwnedGuns;

	/** Gun upgrades bought this match (per player; Defense Workshop counts are the team's). */
	UPROPERTY(ReplicatedUsing = OnRep_CraftingState)
	TArray<FPurchaseCount> UpgradePurchases;

	FDelegateHandle DefenseBoughtHandle;
	FDelegateHandle GameStateSetHandle;
};
