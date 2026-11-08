// EnemyProjectile.h
// AEnemyProjectile: a straight-flying projectile fired by Projectile-kind enemies (arrow, bolt,
// magic orb). Make one Blueprint per look (BP_Arrow, BP_MagicOrb) and set speed and mesh there.
//
// - Flies straight (no gravity, no target leading) and dies after LifeSeconds.
// - Passes through pawns it cannot damage (other enemies); damages the first one it can (player).
// - Stops on any world hit (walls, nodes); damages it first if the team allows (buildings, Core).
// - Carries the shooter's damage and on-hit damage-over-time effects (set by Launch).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/DataTable.h"
#include "Stats/StatTypes.h"
#include "EnemyProjectile.generated.h"

class UProjectileMovementComponent;
class USphereComponent;

UCLASS(Abstract)
class TEST1_API AEnemyProjectile : public AActor
{
	GENERATED_BODY()

public:
	AEnemyProjectile();

	/** Called by the shooter right after spawning. */
	void Launch(const FDamageInfo& InDamageInfo, ECombatTeam InShooterTeam, const TArray<FDataTableRowHandle>& InOnHitEffects);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USphereComponent> CollisionSphere;

	/** Set Initial Speed / Max Speed here per projectile Blueprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	UPROPERTY(EditDefaultsOnly, Category = "Projectile", meta = (ClampMin = "0.1", Units = "s"))
	float LifeSeconds = 5.f;

private:
	UFUNCTION()
	void HandleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit);

	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	/** Damages Target if it has stats and the shooter's team may damage it. */
	bool TryDamage(AActor* Target);

	FDamageInfo DamageInfo;
	ECombatTeam ShooterTeam = ECombatTeam::Enemy;
	TArray<FDataTableRowHandle> OnHitEffects;
};
