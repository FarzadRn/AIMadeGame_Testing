// SpellTypes.h
// Data for the Mage's spells (see Docs/GDD.md, Phase 2: Mage). A new spell of an existing kind is a
// new DT_Spells row, not new code.
//
// - FSpellRow: one spell. Known once the player has its Spell.* tag (a Mage talent unlock).
//   USpellCasterComponent casts it with right mouse; each cast costs mana.
// - Kinds: ExplosiveProjectile (Fireball: an AExplosiveProjectile with its own look) and
//   ChainLightning (instant bolt that jumps between nearby enemies, weaker per jump).
// - Stats scoped to the spell tag (and to "Spell" for all spells): Damage, AttackSpeed (casts per
//   second), AttackRange, CritChance/CritMultiplier, ExplosionRadius, ChainJumps.
// - HitEffects: debuffs on each target hit (Fire for Fireball, Electrocuted for Chain Lightning).

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Combat/ExplosiveProjectile.h"
#include "SpellTypes.generated.h"

UENUM(BlueprintType)
enum class ESpellKind : uint8
{
	/** Flies and explodes (Fireball). */
	ExplosiveProjectile,
	/** Instant bolt that jumps from enemy to enemy. */
	ChainLightning
};

USTRUCT(BlueprintType)
struct TEST1_API FSpellRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (Categories = "Spell"))
	FGameplayTag SpellTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FText DisplayName;

	/** Number key 1 to 5 that selects it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity", meta = (ClampMin = "1", ClampMax = "5"))
	int32 Slot = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	ESpellKind Kind = ESpellKind::ExplosiveProjectile;

	// --- Stats ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0"))
	float Damage = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0"))
	float ManaCost = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0.1"))
	float CastsPerSecond = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "100", Units = "cm"))
	float RangeCm = 2500.f;

	/** Debuffs applied to every target hit (DT_DamageEffects rows). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (RowType = "/Script/Test1.DamageOverTimeRow"))
	TArray<FDataTableRowHandle> HitEffects;

	// --- Explosive projectile ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Projectile", meta = (ClampMin = "100", Units = "cm/s", EditCondition = "Kind == ESpellKind::ExplosiveProjectile"))
	float ProjectileSpeed = 2000.f;

	/** Blast radius (Stat.ExplosionRadius modifiers apply). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Projectile", meta = (ClampMin = "0", Units = "cm", EditCondition = "Kind == ESpellKind::ExplosiveProjectile"))
	float ExplosionRadiusCm = 200.f;

	/** Share of Damage dealt at the edge of the blast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Projectile", meta = (ClampMin = "0", ClampMax = "1", EditCondition = "Kind == ESpellKind::ExplosiveProjectile"))
	float ExplosionEdgeDamage = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Projectile", meta = (EditCondition = "Kind == ESpellKind::ExplosiveProjectile"))
	FExplosiveProjectileLook ProjectileLook;

	// --- Chain lightning ---

	/** Extra enemies the bolt jumps to after the first (Stat.ChainJumps modifiers apply). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chain", meta = (ClampMin = "0", EditCondition = "Kind == ESpellKind::ChainLightning"))
	int32 ChainJumps = 3;

	/** A jump reaches the closest unhit enemy within this distance (and in sight). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chain", meta = (ClampMin = "0", Units = "cm", EditCondition = "Kind == ESpellKind::ChainLightning"))
	float ChainJumpRangeCm = 600.f;

	/** Damage lost per jump: 0.2 = each jump deals 20% less than the one before. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Chain", meta = (ClampMin = "0", ClampMax = "1", EditCondition = "Kind == ESpellKind::ChainLightning"))
	float ChainDamageFalloff = 0.2f;

	// --- Look ---

	/** /Game/Art/Audio/S_<Name>, played on cast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FName CastSound;

	/** Staff tip glow and cast flash (and the lightning bolt's light). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FLinearColor GlowColor = FLinearColor(1.f, 0.5f, 0.15f);

	/** Chain lightning: the bolt's material (a bright additive material). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (EditCondition = "Kind == ESpellKind::ChainLightning"))
	TSoftObjectPtr<UMaterialInterface> BoltMaterial;
};
