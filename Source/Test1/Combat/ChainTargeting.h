// ChainTargeting.h
// Picks the next target of a chain attack (Chain Lightning, a powered gun turret's arc):
// the closest damageable actor within range that has not been hit yet, with no wall in between.

#pragma once

#include "CoreMinimal.h"

class AActor;
class UWorld;

namespace Test1Chain
{
	/** CanHit filters candidates (team, alive). IgnoredActor is the attacker. Returns null if none. */
	AActor* FindNextTarget(UWorld& World, const FVector& From, float RangeCm, const TArray<AActor*>& AlreadyHit,
		const AActor* IgnoredActor, TFunctionRef<bool(AActor*)> CanHit);
}
