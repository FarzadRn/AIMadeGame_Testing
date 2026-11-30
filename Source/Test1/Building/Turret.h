// Turret.h
// ATurret: a building that attacks enemies by itself (see Docs/GDD.md, Building).
// The gun turret and the flame tower are Blueprints of this class with different AttackRow rows.
//
// - About 4 times a second it picks the nearest living enemy in range with a clear line of sight
//   (walls and other buildings block it, including the player's own).
// - Hitscan: instant damage to that enemy. Cone: damage to every visible enemy in the cone toward it.
// - Damage, attack speed and range use the placing player's talent modifiers, scoped to this
//   building's tag (for example Stat.Damage scoped to Building.GunTurret).
// - A Blueprint component named "Head" (optional) turns to face the target; OnAttack fires on
//   every attack for effects and sounds.

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingBase.h"
#include "Building/TurretTypes.h"
#include "Turret.generated.h"

class AEnemyBase;

UCLASS(Abstract)
class TEST1_API ATurret : public ABuildingBase
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Turret")
	void OnAttack(AActor* Target);

	/** DT_TurretAttacks row: what kind of attack and its numbers. */
	UPROPERTY(EditDefaultsOnly, Category = "Turret", meta = (RowType = "/Script/Test1.TurretAttackRow"))
	FDataTableRowHandle AttackRow;

private:
	void UpdateTurret();
	AEnemyBase* FindNearestVisibleEnemy(float Range) const;
	bool HasLineOfSight(const AActor& Target) const;
	void Attack(const FTurretAttackRow& Attack, AEnemyBase& Target);
	void DamageEnemy(AEnemyBase& Enemy, float Damage, const FTurretAttackRow& Attack);

	/** Base value with the placing player's modifiers for this building type. */
	float GetModifiedStat(const FGameplayTag& StatTag, float BaseValue) const;
	FVector GetMuzzleLocation() const;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> Head;

	TWeakObjectPtr<AEnemyBase> CurrentTarget;
	double NextAttackTime = 0.0;
	double NextRetargetTime = 0.0;
	FTimerHandle UpdateTimerHandle;
};
