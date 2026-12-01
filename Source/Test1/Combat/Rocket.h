// Rocket.h
// ARocket: the RPG's projectile (see Docs/GDD.md, Build phases, Phase 1). Flies straight from the
// gun toward the crosshair, with a flame at its back and a smoky tail. It explodes when it hits
// anything (enemy, wall, floor, building) or after flying its range.
//
// Explosion: every damageable target in the radius that the player may damage (enemies, neutral
// test targets) and that isn't behind a wall takes Damage at the center, falling off to
// EdgeDamageFraction at the edge; crits roll per target. Never resource nodes (only the pickaxe
// harvests), never the player, buildings or the Core (no friendly fire). Flash, sparks, smoke, boom.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Engine/DataTable.h"
#include "Rocket.generated.h"

class UMaterialBillboardComponent;
class UPointLightComponent;
class UProjectileMovementComponent;
class USphereComponent;
class UStaticMeshComponent;

/** What the gun hands the rocket when it is fired. */
struct FRocketSettings
{
	float Damage = 0.f;
	float CritChance = 0.f;
	float CritMultiplier = 1.f;
	float Radius = 350.f;
	float EdgeDamageFraction = 0.4f;
	float Speed = 3000.f;
	float Range = 4000.f;
	FGameplayTag SourceTag;
	TArray<FDataTableRowHandle> HitEffects;
};

UCLASS()
class TEST1_API ARocket : public AActor
{
	GENERATED_BODY()

public:
	ARocket();

	static ARocket* Fire(UWorld& World, AActor& Shooter, const FVector& Start, const FVector& Direction, const FRocketSettings& Settings);

	virtual void Tick(float DeltaSeconds) override;

private:
	UFUNCTION()
	void HandleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit);

	void Explode();
	int32 DamageInRadius(const FVector& Center);

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UProjectileMovementComponent> Movement;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPointLightComponent> Light;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialBillboardComponent>> Smoke;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialBillboardComponent> ExhaustFlame;

	TWeakObjectPtr<AActor> Shooter;
	FRocketSettings Settings;
	TArray<FVector> PathHistory;
	bool bExploded = false;
	float ExplodedAge = 0.f;
	FTimerHandle RangeTimerHandle;
};
