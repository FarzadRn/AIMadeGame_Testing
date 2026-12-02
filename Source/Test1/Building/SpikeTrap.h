// SpikeTrap.h
// ASpikeTrap: damages every enemy standing on it (see Docs/GDD.md, Building).
// Enemies walk over it and don't target it: it doesn't block the navmesh, pawns or projectiles.
// Its damage counts the player's Stat.Damage modifiers scoped to its building tag, so Builder
// talents work on it, and it can also apply damage-over-time effect rows. With Stat.StunSeconds
// (powered spike trap talent) it stuns an enemy that steps on, at most once per StunCooldownSeconds.

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingBase.h"
#include "SpikeTrap.generated.h"

UCLASS(Abstract)
class TEST1_API ASpikeTrap : public ABuildingBase
{
	GENERATED_BODY()

public:
	ASpikeTrap();

	virtual bool IsEnemyTarget() const override { return false; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBoxComponent> TriggerBox;

	UPROPERTY(EditDefaultsOnly, Category = "Spike Trap", meta = (ClampMin = "0"))
	float DamagePerSecond = 10.f;

	UPROPERTY(EditDefaultsOnly, Category = "Spike Trap", meta = (ClampMin = "0.1", Units = "s"))
	float DamageIntervalSeconds = 0.5f;

	/** Damage-over-time rows applied to each enemy it hurts. */
	UPROPERTY(EditDefaultsOnly, Category = "Spike Trap", meta = (RowType = "/Script/Test1.DamageOverTimeRow"))
	TArray<FDataTableRowHandle> OnHitEffects;

	/** The same enemy is stunned again only after this long. */
	UPROPERTY(EditDefaultsOnly, Category = "Spike Trap", meta = (ClampMin = "0", Units = "s"))
	float StunCooldownSeconds = 3.f;

private:
	void DamageEnemiesOnTop();

	/** When each enemy was last stunned by this trap. */
	TMap<TWeakObjectPtr<AActor>, double> LastStunTimes;

	FTimerHandle DamageTimerHandle;
};
