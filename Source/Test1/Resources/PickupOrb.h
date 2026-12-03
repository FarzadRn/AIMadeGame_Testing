// PickupOrb.h
// APickupOrb: a health or mana drop (see Docs/GDD.md, Phase 0 and Phase 2). What it restores and
// how it looks come from its DT_OrbTypes row (FPickupOrbRow, found by OrbTag), so every orb type
// shares this one class.
//
// Enemies leave orbs on the ground where they die. An orb glows and bobs there; when the player
// comes within PickupRadius (and could use it: not at full health/mana) it turns into a tiny ball
// with a fading tail that flies to the player like a slow homing missile, then restores
// RestoreFraction of the max (Stat.DropAmount scoped to the orb tag raises it). Unclaimed orbs
// blink for the last few seconds and vanish.
// Co-op: the server spawns orbs and decides who gets one; the orb replicates with its type and
// target, and each client flies its own copy toward that player (no movement replication).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "PickupOrb.generated.h"

class UMaterialBillboardComponent;
class UMaterialInterface;
class UStatsComponent;
struct FPickupOrbRow;

UCLASS()
class TEST1_API APickupOrb : public AActor
{
	GENERATED_BODY()

public:
	APickupOrb();

	/** Drops Count orbs of this type around Location (resting on the ground below it). */
	static void SpawnOrbs(UWorld& World, const FVector& Location, const FGameplayTag& OrbTag, int32 Count);

	/** The DT_OrbTypes row with this orb tag, or null. */
	static const FPickupOrbRow* FindOrbType(const FGameplayTag& OrbTag);

	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditDefaultsOnly, Category = "Orb", meta = (ClampMin = "0", Units = "cm"))
	float PickupRadius = 250.f;

	UPROPERTY(EditDefaultsOnly, Category = "Orb", meta = (ClampMin = "1", Units = "s"))
	float LifetimeSeconds = 30.f;

	/** Flight speed: starts slow and speeds up gently, so the flight is easy to follow. */
	UPROPERTY(EditDefaultsOnly, Category = "Orb", meta = (ClampMin = "10", Units = "cm/s"))
	float StartSpeed = 250.f;

	UPROPERTY(EditDefaultsOnly, Category = "Orb", meta = (ClampMin = "10", Units = "cm/s"))
	float MaxSpeed = 900.f;

protected:
	virtual void BeginPlay() override;

private:
	void CheckPlayer();
	void StartFlight();
	void Arrive();
	void UpdateBlink();

	/** True when the player would gain something from this orb right now. */
	bool PlayerNeedsIt(const UStatsComponent& Stats) const;

	UMaterialBillboardComponent* MakeSprite(UMaterialInterface* Material, float Size);

	UFUNCTION()
	void OnRep_HomingTarget();

	UPROPERTY(Replicated)
	FGameplayTag OrbTag;

	/** The player this orb flies to once picked up (the nearest one in reach that needed it). */
	UPROPERTY(ReplicatedUsing = OnRep_HomingTarget)
	TWeakObjectPtr<APawn> HomingTarget;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInterface> OrbMaterial;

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
