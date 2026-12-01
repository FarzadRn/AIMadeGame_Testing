// EnemyTypes.h
// Data for enemies (see Docs/GDD.md, Enemies).
//
// - FEnemyTypeRow: one row per enemy variant in DT_EnemyTypes. Every variant is data on the one
//   AEnemyBase class: Melee, Ranged, Magic (a Ranged row with its own projectile), and any number
//   of Boss rows (e.g. Boss_Wave1, Boss_Wave2, Boss_Fast). Size, stats, attack and drops all live here.
// - FEnemyDrop: one possible drop (a resource or ammo type), with a chance and an amount range.
//   Drops go straight to the player; the player's Stat.DropAmount modifiers (talents, in-match
//   upgrades) scale them, scoped by the drop tag or the enemy type tag.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "EnemyTypes.generated.h"

class AEnemyProjectile;

UENUM(BlueprintType)
enum class EEnemyAttackKind : uint8
{
	/** Hits the target directly after the windup, if it is still in range. */
	Melee,
	/** Fires ProjectileClass at the target after the windup. */
	Projectile
};

USTRUCT(BlueprintType)
struct TEST1_API FEnemyDrop
{
	GENERATED_BODY()

	/** What is dropped: a resource (Resource.Iron), an ammo type (Ammo.9mm), or just "Ammo":
	 *  ammo for a random gun the player has crafted this match (Min/MaxAmount = how many ammo packs,
	 *  each sized by that gun row's AmmoDropMin/Max). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drop", meta = (Categories = "Resource,Ammo"))
	FGameplayTag DropTag;

	/** 0..1. Rolled once per death. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drop", meta = (ClampMin = "0", ClampMax = "1"))
	float Chance = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drop", meta = (ClampMin = "0"))
	int32 MinAmount = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drop", meta = (ClampMin = "0"))
	int32 MaxAmount = 1;
};

/** What one death actually gave the player (for the "+3 Iron" popup and effects). */
USTRUCT(BlueprintType)
struct TEST1_API FEnemyDropResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Drop")
	FGameplayTag DropTag;

	UPROPERTY(BlueprintReadOnly, Category = "Drop")
	int32 Amount = 0;
};

USTRUCT(BlueprintType)
struct TEST1_API FEnemyTypeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (Categories = "Enemy.Type"))
	FGameplayTag TypeTag;

	/** Uniform actor scale (bigger bosses). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (ClampMin = "0.1"))
	float Scale = 1.f;

	/** Show a health bar above this enemy, facing the camera (bosses). Keep off for common enemies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	bool bShowHealthBar = false;

	// --- Stats (multiplied by Strength at spawn: health and damage only) ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1"))
	float MaxHealth = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0"))
	float Damage = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0.05"))
	float AttacksPerSecond = 1.f;

	/** Measured from the enemy to the closest point of the target's bounds. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0", Units = "cm"))
	float AttackRangeCm = 150.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0", Units = "cm"))
	float MoveSpeed = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0"))
	float Armor = 0.f;

	/** The player is chased when closer than this and visible (normal enemies only). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0", Units = "cm"))
	float AggroRangeCm = 1500.f;

	// --- Attack ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	EEnemyAttackKind AttackKind = EEnemyAttackKind::Melee;

	/** Delay between starting an attack and the hit / shot, so the player can react. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0", Units = "s"))
	float AttackWindupSeconds = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (EditCondition = "AttackKind == EEnemyAttackKind::Projectile"))
	TSubclassOf<AEnemyProjectile> ProjectileClass;

	/** Damage-over-time effects applied by each hit (e.g. Fire for a mage). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (RowType = "/Script/Test1.DamageOverTimeRow"))
	TArray<FDataTableRowHandle> OnHitEffects;

	// --- Drops ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drops")
	TArray<FEnemyDrop> Drops;

	/** Chance (0 to 1) to leave health orbs on the ground on death (AHealthOrb). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drops", meta = (ClampMin = "0", ClampMax = "1"))
	float HealthOrbChance = 0.f;

	/** How many orbs when the chance hits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drops", meta = (ClampMin = "1"))
	int32 HealthOrbCount = 1;

	/** How long the shrunken body stays after death before it vanishes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Death", meta = (ClampMin = "0", Units = "s"))
	float CorpseSeconds = 2.f;

	/** 0..1 chance to drop Mythical armor (bosses). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drops", meta = (ClampMin = "0", ClampMax = "1"))
	float MythicalArmorChance = 0.f;
};
