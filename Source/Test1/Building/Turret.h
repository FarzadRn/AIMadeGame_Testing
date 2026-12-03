// Turret.h
// ATurret: a building that attacks enemies by itself (see Docs/GDD.md, Building).
// The gun turret and the flame tower are Blueprints of this class with different AttackRow rows.
//
// - About 4 times a second it picks the nearest living enemy in range with a clear line of sight
//   (walls and other buildings block it, including the player's own).
// - Hitscan: instant damage to that enemy. Cone: damage to every visible enemy in the cone toward it.
// - Damage, attack speed and range use the placing player's talent modifiers, scoped to this
//   building's tag (for example Stat.Damage scoped to Building.GunTurret), and to Building.Powered
//   while powered. A hitscan turret with Stat.ChainJumps (powered gun turret talents) arcs
//   lightning from its target to the next enemies.
// - Parts: "Head" (static mesh on top of the base) turns to face the target. "AttackFlash" (on the
//   head, at the muzzle) is shown for AttackFlashSeconds on every attack: a muzzle flash for
//   hitscan, and for cone attacks it is stretched to the cone's range and angle (the flame).
//   Flash mesh convention: apex at its origin, 100 cm long along +X, 50 cm radius at the far end.
// - OnAttack fires on every attack for extra effects and sounds.
// - Co-op: targeting and damage run on the server. The head's yaw replicates and the flash is
//   multicast, so every player sees the turret turn and fire (OnAttack runs on the server only).

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingBase.h"
#include "Building/TurretTypes.h"
#include "Turret.generated.h"

class AEnemyBase;
class UStaticMeshComponent;

UCLASS(Abstract)
class TEST1_API ATurret : public ABuildingBase
{
	GENERATED_BODY()

public:
	ATurret();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UFUNCTION(BlueprintImplementableEvent, Category = "Turret")
	void OnAttack(AActor* Target);

	/** DT_TurretAttacks row: what kind of attack and its numbers. */
	UPROPERTY(EditDefaultsOnly, Category = "Turret", meta = (RowType = "/Script/Test1.TurretAttackRow"))
	FDataTableRowHandle AttackRow;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> AttackFlash;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Turret", meta = (ClampMin = "0.02", Units = "s"))
	float AttackFlashSeconds = 0.12f;

private:
	void UpdateTurret();
	AEnemyBase* FindNearestVisibleEnemy(float Range) const;
	bool HasLineOfSight(const AActor& Target) const;
	void Attack(const FTurretAttackRow& Attack, AEnemyBase& Target);
	void DamageEnemy(AEnemyBase& Enemy, float Damage, const FTurretAttackRow& Attack);
	/** Lightning from the first target to up to Stat.ChainJumps more enemies. */
	void ArcLightning(AEnemyBase& FirstTarget, float ShotDamage, const FTurretAttackRow& Attack);
	FVector GetMuzzleLocation() const;

	/** Shows the flash pointing along Direction on every machine. ConeLength > 0 stretches it over a cone. */
	UFUNCTION(NetMulticast, Unreliable)
	void MulticastAttackFlash(FVector_NetQuantizeNormal Direction, float ConeLength, float ConeHalfAngleDegrees);

	void SetHeadYaw(float Yaw);

	UFUNCTION()
	void OnRep_HeadYaw() { SetHeadYaw(HeadYaw); }

	UPROPERTY(ReplicatedUsing = OnRep_HeadYaw)
	float HeadYaw = 0.f;

	void HideAttackFlash();
	FTimerHandle AttackFlashTimerHandle;

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> Head;

	TWeakObjectPtr<AEnemyBase> CurrentTarget;
	double NextAttackTime = 0.0;
	double NextRetargetTime = 0.0;
	FTimerHandle UpdateTimerHandle;
};
