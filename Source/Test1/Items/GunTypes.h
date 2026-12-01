// GunTypes.h
// Data for guns (see Docs/GDD.md, Guns). A new gun is a new row, not new code.
//
// - FGunRow (DT_Guns): one gun: its unlock tag, ammo type, prices and stats. A gun can be crafted
//   once the player owns its tag (from a talent). URangedAttackComponent fires it using these stats.
// - FGunUpgradeRow (DT_GunUpgrades): an upgrade in the crafting table's Upgrades tab. Its stat
//   modifiers (scope them to the gun's tag) last only for the match.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Resources/ResourceCost.h"
#include "Stats/StatTypes.h"
class UStaticMesh;

#include "GunTypes.generated.h"

USTRUCT(BlueprintType)
struct TEST1_API FGunRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gun", meta = (Categories = "Weapon.Gun"))
	FGameplayTag GunTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gun")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gun", meta = (Categories = "Ammo"))
	FGameplayTag AmmoTag;

	/** Price of the gun at the crafting table. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
	TArray<FResourceCost> CraftCosts;

	/** Price of one magazine of ammo (MagazineSize rounds). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
	TArray<FResourceCost> MagazineCraftCosts;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0"))
	float Damage = 15.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0.1"))
	float ShotsPerSecond = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1"))
	int32 MagazineSize = 16;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0", Units = "s"))
	float ReloadSeconds = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0", Units = "cm"))
	float RangeCm = 5000.f;

	/** Each shot flies in a random direction within this cone (full angle). Stat.Spread modifiers apply. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0", ClampMax = "45", Units = "deg"))
	float SpreadDegrees = 1.5f;

	/** Number key that selects this gun (1 to 5). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Gun", meta = (ClampMin = "1", ClampMax = "5"))
	int32 Slot = 1;

	/** First-person model shown while this gun is selected (pivot at the grip, barrel along +X). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TSoftObjectPtr<UStaticMesh> ViewMesh;
};

USTRUCT(BlueprintType)
struct TEST1_API FGunUpgradeRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Shown once this gun has been crafted. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade", meta = (Categories = "Weapon.Gun"))
	FGameplayTag GunTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	TArray<FResourceCost> Costs;

	/** How many times it can be bought in one match. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade", meta = (ClampMin = "1"))
	int32 MaxPurchases = 1;

	/** Added to the player for the match, once per purchase. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade")
	TArray<FStatModifier> Modifiers;
};
