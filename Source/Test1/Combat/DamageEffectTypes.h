// DamageEffectTypes.h
// Data for the generic damage-over-time system (bleed, poison, fire...).
// Each effect is one row in a Data Table using FDamageOverTimeRow. An effect can also be a pure debuff
// (0 damage per second) that makes the target take more damage (DamageTakenBonus, e.g. Electrocuted). Melee on-hit effects,
// the spike trap and the flame tower all apply these rows to a target's UStatsComponent,
// which runs the effect. A new effect = a new row, no code.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "DamageEffectTypes.generated.h"

/** What happens when an effect with the same tag is applied to a target that already has it. */
UENUM(BlueprintType)
enum class EDamageEffectStacking : uint8
{
	/** Keep one instance; restart its duration. */
	RefreshDuration,
	/** Keep one instance; add a stack (up to MaxStacks) and restart its duration. Damage scales with stacks. */
	StackIntensity,
	/** Every application runs as its own separate instance. */
	Independent
};

USTRUCT(BlueprintType)
struct FDamageOverTimeRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Identifies the effect for stacking and feedback (Effect.Bleed, Effect.Fire...). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (Categories = "Effect"))
	FGameplayTag EffectTag;

	/** Damage per second for one stack, before the target's armor. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0"))
	float DamagePerSecond = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0.1", Units = "s"))
	float DurationSeconds = 1.f;

	/** Time between damage ticks. Each tick deals DamagePerSecond * TickIntervalSeconds * Stacks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0.1", Units = "s"))
	float TickIntervalSeconds = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect")
	EDamageEffectStacking Stacking = EDamageEffectStacking::RefreshDuration;

	/** Only used with StackIntensity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "1", EditCondition = "Stacking == EDamageEffectStacking::StackIntensity"))
	int32 MaxStacks = 1;

	/** While active, the target takes this much more damage from all sources (0.25 = +25%; debuffs
	 *  like Electrocuted). Several different effects add up; one effect never counts twice. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Effect", meta = (ClampMin = "0"))
	float DamageTakenBonus = 0.f;
};
