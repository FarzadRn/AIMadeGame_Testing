// LavaPool.h
// ALavaPool: the damage zone of a ring-shaped lava pool (Level 2's chasm; see Docs/GDD.md, Level 2).
// The look (lava mesh, glow) is level geometry; this actor only hurts the player whose feet are in
// the lava: between InnerRadius and OuterRadius around the actor, below its surface height.
// The pool is shallow, so the player can walk to the climb-out stairs. Enemies never get in: the
// lava floor is not connected to the navmesh and low walls keep them from being pushed in.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LavaPool.generated.h"

class ACharacter;

UCLASS()
class TEST1_API ALavaPool : public AActor
{
	GENERATED_BODY()

public:
	ALavaPool();

	/** Lava ring between these distances from the actor (cm). Set OuterRadius only for a round pool. */
	UPROPERTY(EditAnywhere, Category = "Lava", meta = (ClampMin = "0", Units = "cm"))
	float InnerRadius = 0.f;

	UPROPERTY(EditAnywhere, Category = "Lava", meta = (ClampMin = "0", Units = "cm"))
	float OuterRadius = 1000.f;

	/** Lava surface height above the actor (cm). Feet below this are burning. */
	UPROPERTY(EditAnywhere, Category = "Lava", meta = (Units = "cm"))
	float SurfaceHeight = 40.f;

	UPROPERTY(EditAnywhere, Category = "Lava", meta = (ClampMin = "0"))
	float DamagePerSecond = 20.f;

protected:
	virtual void BeginPlay() override;

private:
	void CheckPlayer();
	void BurnIfInside(const ACharacter& Player);

	FTimerHandle CheckTimerHandle;
};
