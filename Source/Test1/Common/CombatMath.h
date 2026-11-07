// CombatMath.h
// The shared damage formulas from Docs/GDD.md, in one place. Used by the player, enemies,
// buildings and the Core so every attack follows the same rules:
//
//   Damage      = BaseDamage * (1 + DamageBonus) * (IsCrit ? CritMultiplier : 1)
//   DamageTaken = IncomingDamage * 100 / (100 + Armor)
//
// "BaseDamage * (1 + DamageBonus)" is what UStatsComponent::ApplyModifiers already returns
// for Stat.Damage, so callers pass that modified value in here and only the crit is rolled.

#pragma once

#include "CoreMinimal.h"

namespace CombatMath
{
	/** Rolls a crit and returns the final outgoing damage. CritChance is a fraction (0.01 = 1%). */
	float RollOutgoingDamage(float ModifiedDamage, float CritChance, float CritMultiplier, bool& bOutIsCrit);

	/** Applies armor to incoming damage. Negative armor is treated as 0. */
	float ComputeDamageTaken(float IncomingDamage, float Armor);
}
