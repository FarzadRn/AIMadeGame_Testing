// LoosePickupSpawning.h
// Spawns loose planks and pebbles at match start at random points on the navmesh connected to the Core, so only on
// walkable ground (see Docs/GDD.md, Loose objects). Count and minimum spacing come from data
// (FLoosePickupSpawnEntry list on BP_MatchGameMode). Needs a built navmesh in the level.

#pragma once

#include "CoreMinimal.h"
#include "LoosePickupSpawning.generated.h"

class ALoosePickup;
class UWorld;

USTRUCT(BlueprintType)
struct TEST1_API FLoosePickupSpawnEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickups")
	TSubclassOf<ALoosePickup> PickupClass;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickups", meta = (ClampMin = "0"))
	int32 Count = 10;

	/** Minimum distance from any pickup spawned before this one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickups", meta = (ClampMin = "0", Units = "cm"))
	float MinSpacingCm = 300.f;
};

namespace LoosePickupSpawning
{
	/** Spawns every entry in order. Logs a warning when an entry cannot place all its pickups. */
	void SpawnAll(UWorld& World, const TArray<FLoosePickupSpawnEntry>& Entries);
}
