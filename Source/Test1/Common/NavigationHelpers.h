// NavigationHelpers.h
// Shared navmesh sampling for match setup (loose pickups, enemy spawn spots). Points are taken
// only from navmesh connected to the Core, so nothing lands on unreachable islands (for example
// the top of a ruin or prop that still has navmesh).

#pragma once

#include "CoreMinimal.h"

class UNavigationSystemV1;
class UWorld;
struct FNavLocation;

namespace Test1Nav
{
	/** True while a runtime navmesh build is still running (sample after it finishes). */
	bool IsNavmeshBuilding(UWorld& World);

	/** Navmesh point on the floor next to the Core (the Core blocks the navmesh under it). */
	bool FindCoreNavLocation(UWorld& World, FVector& OutLocation);

	/** Random navmesh point reachable from CoreNavLocation, or anywhere when bHasCore is false. */
	bool GetRandomPoint(UWorld& World, bool bHasCore, const FVector& CoreNavLocation, FNavLocation& OutLocation);

	/** Development builds: logs how many level pieces, props and buildings still have navmesh on
	 *  top (should be 0; enemies could spawn or get stuck there). */
	void LogWalkableTops(UWorld& World);
}
