// ExplosiveProjectile.h
// AExplosiveProjectile: a projectile that explodes (see Docs/GDD.md, Phase 1 RPG and Phase 2
// Fireball). Flies straight toward the crosshair and explodes when it hits anything (enemy, wall,
// floor, building) or after flying its range. How it looks comes from FExplosiveProjectileLook
// (a data row field: the RPG gun row, the Fireball spell row), so one class serves both.
//
// Explosion: every damageable target in the radius that the player may damage (enemies, neutral
// test targets) and that isn't behind a wall takes Damage at the center, falling off to
// EdgeDamageFraction at the edge; crits roll per target; HitEffects (burning) apply. Never resource
// nodes (only the pickaxe harvests), never the player, buildings or the Core (no friendly fire).
//
// Co-op: the server fires the real projectile; every client gets a look-only copy (ShowLook) that
// flies the same path and flashes but deals no damage (sounds come from the server).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Engine/DataTable.h"
#include "Common/FeedbackSubsystem.h"
#include "ExplosiveProjectile.generated.h"

class UMaterialBillboardComponent;
class UMaterialInterface;
class UPointLightComponent;
class UProjectileMovementComponent;
class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** How an explosive projectile looks and sounds. Defaults are the RPG rocket. */
USTRUCT(BlueprintType)
struct TEST1_API FExplosiveProjectileLook
{
	GENERATED_BODY()

	/** Solid body (the rocket). None for a ball of magic. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TSoftObjectPtr<UStaticMesh> Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Art/Meshes/SM_Rocket.SM_Rocket")));

	/** Glowing sprite at the center (a fireball). None for the rocket. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TSoftObjectPtr<UMaterialInterface> CoreGlow;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0", Units = "cm"))
	float CoreGlowSize = 40.f;

	/** Flame at the back (the rocket's exhaust). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TSoftObjectPtr<UMaterialInterface> Exhaust = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Art/Materials/MI_FX_Burn.MI_FX_Burn")));

	/** Sprites left along the flight path, widening as they trail off (smoke, fire). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TSoftObjectPtr<UMaterialInterface> Trail = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Art/Materials/MI_FX_Smoke.MI_FX_Smoke")));

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0", Units = "cm"))
	float TrailSize = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FLinearColor LightColor = FLinearColor(1.f, 0.55f, 0.2f);

	/** Scales the light in flight and the explosion flash (1 = rocket, 0.25 = a quarter as bright). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0"))
	float LightBrightness = 1.f;

	/** /Game/Art/Audio/S_<Name>, played where it explodes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FName ImpactSound = TEXT("Explosion");

	/** Volume of the impact sound (1 = as generated, above 1 louder). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look", meta = (ClampMin = "0"))
	float ImpactVolume = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	ETest1Effect ImpactEffect = ETest1Effect::Explosion;

	/** Extra dust puff on impact (rockets). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	bool bImpactDust = true;
};

/** What the gun or spell hands the projectile when it is fired. */
struct FExplosiveProjectileSettings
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
	FExplosiveProjectileLook Look;
};

UCLASS()
class TEST1_API AExplosiveProjectile : public AActor
{
	GENERATED_BODY()

public:
	AExplosiveProjectile();

	/** The real projectile (server or solo). In co-op every client also gets its look (ShowLook). */
	static AExplosiveProjectile* Fire(UWorld& World, AActor& Shooter, const FVector& Start, const FVector& Direction, const FExplosiveProjectileSettings& Settings);

	/** A projectile that only looks the part: it flies and flashes but deals no damage and plays no sound. */
	static void ShowLook(UWorld& World, AActor* Shooter, const FVector& Start, const FVector& Direction, float Speed, float Range, const FExplosiveProjectileLook& Look);

	virtual void Tick(float DeltaSeconds) override;

private:
	UFUNCTION()
	void HandleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, FVector NormalImpulse, const FHitResult& Hit);

	static AExplosiveProjectile* Spawn(UWorld& World, AActor* Shooter, const FVector& Start, const FVector& Direction, const FExplosiveProjectileSettings& Settings);
	void Explode();
	void HideAfterExplosion();
	int32 DamageInRadius(const FVector& Center);
	UMaterialBillboardComponent* AddSprite(UMaterialInterface* Material, float Size, const FVector& RelativeLocation);

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UProjectileMovementComponent> Movement;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UPointLightComponent> Light;

	/** Core glow and exhaust: hidden when it explodes. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialBillboardComponent>> BodySprites;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialBillboardComponent>> TrailSprites;

	TWeakObjectPtr<AActor> Shooter;
	FExplosiveProjectileSettings Settings;
	TArray<FVector> PathHistory;
	bool bExploded = false;
	bool bLookOnly = false;
	float ExplodedAge = 0.f;
	FTimerHandle RangeTimerHandle;
};
