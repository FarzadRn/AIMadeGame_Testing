// StatTypes.h
// Value types for the stat system (see UStatsComponent):
//  - FStatModifier: one flat or percent change to a stat, optionally scoped to a GameplayTag.
//    Talents, armor forms and buffs all create these.
//  - FStatModifierHandle: returned when a modifier is added, used to remove it later.
//  - ECombatTeam: who may damage whom (no friendly fire).
//  - FDamageInfo: everything a damage event carries, so damage feedback and kill credit work
//    the same for melee, guns, turrets and damage over time.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "StatTypes.generated.h"

UENUM(BlueprintType)
enum class EStatModifierType : uint8
{
	/** Added to the base value: +10 health. */
	Flat,
	/** Summed with other percents, then multiplies: 0.05 = +5%. */
	Percent,
	/** Multiplies the final value, compounding with others: 0.1 = x1.1, so two of them give x1.21. */
	Multiply
};

USTRUCT(BlueprintType)
struct FStatModifier
{
	GENERATED_BODY()

	/** The stat this modifier changes (Stat.*). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stat", meta = (Categories = "Stat"))
	FGameplayTag StatTag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stat")
	EStatModifierType ModifierType = EStatModifierType::Flat;

	/** Flat amount, or percent as a fraction (0.1 = +10%). Negative values reduce the stat. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stat")
	float Value = 0.f;

	/**
	 * Optional. When set, the modifier only counts for queries made in that context:
	 * scope Weapon.Gun applies to Weapon.Gun.Pistol, but not to Weapon.Melee. Empty = always applies.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stat")
	FGameplayTag ScopeTag;

	/** Optional second scope: when set, the query context must also contain this tag (e.g. scope
	 *  Pickup.Mana + extra scope Enemy.Type.Boss = only mana orbs from bosses). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stat")
	FGameplayTag ExtraScopeTag;
};

USTRUCT(BlueprintType)
struct FStatModifierHandle
{
	GENERATED_BODY()

	UPROPERTY()
	int32 Id = INDEX_NONE;

	bool IsValid() const { return Id != INDEX_NONE; }
};

UENUM(BlueprintType)
enum class ECombatTeam : uint8
{
	/** Breakable objects and test targets. Damaged by the player only. */
	Neutral,
	/** The player, their buildings and the Core. */
	Player,
	Enemy
};

namespace CombatTeams
{
	/** True when an attacker on AttackerTeam is allowed to damage a target on TargetTeam. */
	inline bool CanDamage(ECombatTeam AttackerTeam, ECombatTeam TargetTeam)
	{
		switch (AttackerTeam)
		{
		case ECombatTeam::Player: return TargetTeam == ECombatTeam::Enemy || TargetTeam == ECombatTeam::Neutral;
		case ECombatTeam::Enemy:  return TargetTeam == ECombatTeam::Player;
		default:                  return false;
		}
	}
}

USTRUCT(BlueprintType)
struct FDamageInfo
{
	GENERATED_BODY()

	/** Damage before the target's armor is applied. */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	float Amount = 0.f;

	/** Who dealt the damage (gets kill credit). May be null. */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	TObjectPtr<AActor> DamageInstigator = nullptr;

	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	bool bIsCrit = false;

	/** What caused it: Weapon.Melee, Effect.Bleed... Used for feedback and later for talents. */
	UPROPERTY(BlueprintReadWrite, Category = "Damage")
	FGameplayTag SourceTag;
};
