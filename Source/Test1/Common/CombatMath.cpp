#include "Common/CombatMath.h"

namespace CombatMath
{
	float RollOutgoingDamage(float ModifiedDamage, float CritChance, float CritMultiplier, bool& bOutIsCrit)
	{
		bOutIsCrit = FMath::FRand() < CritChance;
		return bOutIsCrit ? ModifiedDamage * CritMultiplier : ModifiedDamage;
	}

	float ComputeDamageTaken(float IncomingDamage, float Armor)
	{
		const float EffectiveArmor = FMath::Max(0.f, Armor);
		return IncomingDamage * 100.f / (100.f + EffectiveArmor);
	}
}
