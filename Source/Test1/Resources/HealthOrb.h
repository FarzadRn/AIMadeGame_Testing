// HealthOrb.h
// AHealthOrb: a health drop (see Docs/GDD.md, Build phases, Phase 0). Enemies may leave one on the
// ground where they die. It glows and bobs there; when the player comes within PickupRadius (and
// isn't at full health) it turns into a tiny green ball with a fading tail that flies to the
// player like a slow homing missile, then heals HealFraction of max health (Stat.DropAmount scoped
// to Pickup.Health raises it). Unclaimed orbs blink for the last few seconds and vanish.
// Look: /Game/Art/Materials/MI_FX_HealthOrb (glow sprite).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HealthOrb.generated.h"

class UMaterialBillboardComponent;
class UMaterialInterface;

UCLASS()
class TEST1_API AHealthOrb : public AActor
{
	GENERATED_BODY()

public:
	AHealthOrb();

	/** Drops Count orbs around Location (resting on the ground below it). */
	static void SpawnOrbs(UWorld& World, const FVector& Location, int32 Count);

	virtual void Tick(float DeltaSeconds) override;

	/** Share of the player's max health healed by one orb. */
	UPROPERTY(EditDefaultsOnly, Category = "Health Orb", meta = (ClampMin = "0"))
	float HealFraction = 0.1f;

	UPROPERTY(EditDefaultsOnly, Category = "Health Orb", meta = (ClampMin = "0", Units = "cm"))
	float PickupRadius = 250.f;

	UPROPERTY(EditDefaultsOnly, Category = "Health Orb", meta = (ClampMin = "1", Units = "s"))
	float LifetimeSeconds = 30.f;

	/** Flight speed: starts slow and speeds up gently, so the flight is easy to follow. */
	UPROPERTY(EditDefaultsOnly, Category = "Health Orb", meta = (ClampMin = "10", Units = "cm/s"))
	float StartSpeed = 250.f;

	UPROPERTY(EditDefaultsOnly, Category = "Health Orb", meta = (ClampMin = "10", Units = "cm/s"))
	float MaxSpeed = 900.f;

protected:
	virtual void BeginPlay() override;

private:
	void CheckPlayer();
	void StartFlight();
	void Arrive();
	void UpdateBlink();

	UMaterialBillboardComponent* MakeSprite(UMaterialInterface* Material, float Size);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialBillboardComponent> Ball;

	/** Fading tail: sprites placed along the recent flight path, smaller toward the end. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialBillboardComponent>> Tail;

	TArray<FVector> PathHistory;
	FVector RestLocation = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	float Speed = 0.f;
	float Age = 0.f;
	bool bFlying = false;
	FTimerHandle CheckTimerHandle;
};
