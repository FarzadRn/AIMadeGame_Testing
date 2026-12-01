#include "Resources/LoosePickupSpawning.h"

#include "Test1.h"
#include "Engine/World.h"
#include "NavigationSystem.h"
#include "EngineUtils.h"
#include "Match/Core.h"
#include "Resources/LoosePickup.h"

namespace
{
	constexpr int32 AttemptsPerPickup = 20;
	constexpr float GroundTraceUpCm = 100.f;
	constexpr float GroundTraceDownCm = 300.f;
	/** Pickups are sampled within this distance of the Core, on navmesh connected to it. */
	constexpr float ReachableSearchRadiusCm = 20000.f;
	const FVector CoreProjectExtentCm(1000.f, 1000.f, 100.f);

	bool IsFarEnough(const FVector& Candidate, const TArray<FVector>& Placed, float MinSpacingCm)
	{
		const float MinSpacingSquared = FMath::Square(MinSpacingCm);
		for (const FVector& Other : Placed)
		{
			if (FVector::DistSquared(Candidate, Other) < MinSpacingSquared)
			{
				return false;
			}
		}
		return true;
	}

	/** Navmesh points float slightly above the floor; find the real ground below. */
	FVector FindGroundPoint(const UWorld& World, const FVector& NavPoint)
	{
		FHitResult Hit;
		const FVector Start = NavPoint + FVector(0.f, 0.f, GroundTraceUpCm);
		const FVector End = NavPoint - FVector(0.f, 0.f, GroundTraceDownCm);
		if (World.LineTraceSingleByObjectType(Hit, Start, End, FCollisionObjectQueryParams(ECC_WorldStatic)))
		{
			return Hit.ImpactPoint;
		}
		return NavPoint;
	}

	void SpawnPickupOnGround(UWorld& World, TSubclassOf<ALoosePickup> PickupClass, const FVector& GroundPoint)
	{
		const FRotator RandomYaw(0.f, FMath::FRandRange(0.f, 360.f), 0.f);
		FActorSpawnParameters SpawnParams;
		SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

		ALoosePickup* Pickup = World.SpawnActor<ALoosePickup>(PickupClass, GroundPoint, RandomYaw, SpawnParams);
		if (!Pickup)
		{
			return;
		}

		// Lift the mesh so its bottom rests on the ground, whatever its pivot.
		const float BottomZ = Pickup->GetComponentsBoundingBox().Min.Z;
		Pickup->AddActorWorldOffset(FVector(0.f, 0.f, GroundPoint.Z - BottomZ));
	}
}

void LoosePickupSpawning::SpawnAll(UWorld& World, const TArray<FLoosePickupSpawnEntry>& Entries)
{
	UNavigationSystemV1* NavigationSystem = FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
	if (!NavigationSystem)
	{
		UE_LOG(LogTest1, Warning, TEXT("Loose pickups: no navigation system; nothing spawned."));
		return;
	}

	// Sample only navmesh connected to the Core, so nothing lands on unreachable tops of ruins.
	// The Core blocks the navmesh under it, so start from the nearest navmesh point next to it.
	FNavLocation CoreNavLocation;
	const TActorIterator<ACore> CoreIt(&World);
	// Project from the Core's base (not its center), so the result is the floor around it, not its top.
	FVector CoreBase = FVector::ZeroVector;
	if (CoreIt)
	{
		FVector BoundsOrigin;
		FVector BoundsExtent;
		(*CoreIt)->GetActorBounds(true, BoundsOrigin, BoundsExtent);
		CoreBase = BoundsOrigin - FVector(0.f, 0.f, BoundsExtent.Z);
	}
	const bool bHasCore = CoreIt && NavigationSystem->ProjectPointToNavigation(CoreBase, CoreNavLocation, CoreProjectExtentCm);
	const FVector CoreLocation = CoreNavLocation.Location;
	UE_LOG(LogTest1, Log, TEXT("Loose pickups: %s"), bHasCore
		? *FString::Printf(TEXT("sampling navmesh reachable from %s"), *CoreLocation.ToCompactString())
		: TEXT("no Core on the navmesh; sampling the whole navmesh"));

	TArray<FVector> PlacedPoints;

	for (const FLoosePickupSpawnEntry& Entry : Entries)
	{
		if (!Entry.PickupClass || Entry.Count <= 0)
		{
			continue;
		}

		int32 SpawnedCount = 0;
		const int32 MaxAttempts = Entry.Count * AttemptsPerPickup;
		for (int32 Attempt = 0; Attempt < MaxAttempts && SpawnedCount < Entry.Count; ++Attempt)
		{
			FNavLocation NavLocation;
			const bool bFound = bHasCore
				? NavigationSystem->GetRandomReachablePointInRadius(CoreLocation, ReachableSearchRadiusCm, NavLocation)
				: NavigationSystem->GetRandomPoint(NavLocation);
			if (!bFound || !IsFarEnough(NavLocation.Location, PlacedPoints, Entry.MinSpacingCm))
			{
				continue;
			}

			PlacedPoints.Add(NavLocation.Location);
			SpawnPickupOnGround(World, Entry.PickupClass, FindGroundPoint(World, NavLocation.Location));
			++SpawnedCount;
		}

		if (SpawnedCount < Entry.Count)
		{
			UE_LOG(LogTest1, Warning, TEXT("Loose pickups: placed %d of %d %s (no navmesh, or not enough room for the spacing)."),
				SpawnedCount, Entry.Count, *GetNameSafe(Entry.PickupClass.Get()));
		}
	}
}
