// TurretTypes.h
// FTurretAttackRow: how a turret attacks, one row per turret kind in DT_TurretAttacks
// (see Docs/GDD.md, Building). The gun turret and the flame tower are the same ATurret class
// with different rows.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "TurretTypes.generated.h"

UENUM(BlueprintType)
enum class ETurretAttackKind : uint8
{
	/** Instant hit on the current target (gun turret). */
	Hitscan,
	/** Hits every enemy inside a cone toward the current target (flame tower). */
	Cone
};

USTRUCT(BlueprintType)
struct TEST1_API FTurretAttackRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	ETurretAttackKind AttackKind = ETurretAttackKind::Hitscan;

	/** Damage per attack, before talent modifiers (Stat.Damage scoped to the building tag). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0"))
	float Damage = 8.f;

	/** Stat.AttackSpeed scoped to the building tag applies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0.1"))
	float AttacksPerSecond = 2.f;

	/** Stat.AttackRange scoped to the building tag applies. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0", Units = "cm"))
	float RangeCm = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "1", ClampMax = "180", Units = "deg", EditCondition = "AttackKind == ETurretAttackKind::Cone"))
	float ConeAngleDegrees = 45.f;

	/** Hitscan only: with Stat.ChainJumps talents (powered gun turret) each shot arcs lightning this far to the next enemy. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0", Units = "cm"))
	float ArcRangeCm = 300.f;

	/** Share of the shot's damage each arc deals. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (ClampMin = "0", ClampMax = "1"))
	float ArcDamageFraction = 0.5f;

	/** Damage-over-time rows applied by each hit (Fire for the flame tower). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (RowType = "/Script/Test1.DamageOverTimeRow"))
	TArray<FDataTableRowHandle> OnHitEffects;
};
