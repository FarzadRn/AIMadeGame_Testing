// GunTypes.h
// Data for guns (see Docs/GDD.md, Guns). A new gun is a new row, not new code.
//
// - FGunRow (DT_Guns): one gun: its unlock tag, ammo type, prices and stats. A gun can be crafted
//   once the player owns its tag (from a talent). URangedAttackComponent fires it using these stats.
// - Fire modes: Hitscan (pistol, Uzi), Cone (flamethrower: every visible enemy in the cone, sets
//   them burning via HitEffects), Rocket (RPG: a projectile that explodes, damage falls off to
//   ExplosionEdgeDamage at the blast edge). No gun ever damages resource nodes (only the pickaxe).
// - FGunUpgradeRow (DT_GunUpgrades): an upgrade in the Defense Workshop's Guns tab (Spells tab for
//   the Mage: rows whose WeaponTag is a Spell.* tag). Its stat modifiers (scope them to that tag)
//   last only for the match.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Resources/ResourceCost.h"
#include "Stats/StatTypes.h"
#include "Combat/ExplosiveProjectile.h"
class UStaticMesh;

#include "GunTypes.generated.h"

UENUM(BlueprintType)
enum class EGunFireMode : uint8
{
	Hitscan,
	Cone,
	Rocket,
};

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

	/** Price of one ammo purchase (AmmoPerCraft rounds). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting")
	TArray<FResourceCost> MagazineCraftCosts;

	/** Rounds one ammo purchase gives. 0 = one magazine (MagazineSize). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crafting", meta = (ClampMin = "0"))
	int32 AmmoPerCraft = 0;

	int32 GetAmmoPerCraft() const { return AmmoPerCraft > 0 ? AmmoPerCraft : MagazineSize; }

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

	/** Muzzle position on the ViewMesh (its own space): tracers, flashes and rockets start here. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FVector ViewMuzzleOffset = FVector(20.f, 0.f, 5.5f);

	/** Sound of one shot (by name, /Game/Art/Audio/S_<Name>). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FName FireSound = TEXT("GunShot");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fire mode")
	EGunFireMode FireMode = EGunFireMode::Hitscan;

	/** Cone: full angle of the cone (degrees). Range is RangeCm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fire mode", meta = (ClampMin = "1", ClampMax = "180", Units = "deg", EditCondition = "FireMode == EGunFireMode::Cone"))
	float ConeAngleDegrees = 35.f;

	/** Damage-over-time rows applied to every enemy hit (e.g. Fire for the flamethrower). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fire mode", meta = (RowType = "/Script/Test1.DamageOverTimeRow"))
	TArray<FDataTableRowHandle> HitEffects;

	/** Rocket: flight speed. It explodes on hitting anything, or after flying RangeCm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fire mode", meta = (ClampMin = "100", Units = "cm/s", EditCondition = "FireMode == EGunFireMode::Rocket"))
	float ProjectileSpeed = 3000.f;

	/** Rocket: blast radius (Stat.ExplosionRadius modifiers apply). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fire mode", meta = (ClampMin = "0", Units = "cm", EditCondition = "FireMode == EGunFireMode::Rocket"))
	float ExplosionRadiusCm = 350.f;

	/** Rocket: share of Damage dealt at the edge of the blast (full damage at the center). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fire mode", meta = (ClampMin = "0", ClampMax = "1", EditCondition = "FireMode == EGunFireMode::Rocket"))
	float ExplosionEdgeDamage = 0.4f;

	/** Rocket: how the projectile looks and sounds (defaults: the RPG rocket). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Fire mode", meta = (EditCondition = "FireMode == EGunFireMode::Rocket"))
	FExplosiveProjectileLook ProjectileLook;

	/** Ammo given by one "Ammo" enemy drop when this is the owned gun picked (min, max). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drops", meta = (ClampMin = "0"))
	int32 AmmoDropMin = 5;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drops", meta = (ClampMin = "0"))
	int32 AmmoDropMax = 10;
};

USTRUCT(BlueprintType)
struct TEST1_API FGunUpgradeRow : public FTableRowBase
{
	GENERATED_BODY()

	/** The gun or spell it upgrades. Shown once that gun has been crafted / that spell is known.
	 *  Its modifiers should be scoped to this tag. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Upgrade", meta = (Categories = "Weapon.Gun,Spell"))
	FGameplayTag WeaponTag;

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
