#include "Common/NavigationHelpers.h"

#include "EngineUtils.h"
#include "Match/Core.h"
#include "NavigationSystem.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

namespace
{
	constexpr float ReachableSearchRadiusCm = 20000.f;
	const FVector CoreProjectExtentCm(1000.f, 1000.f, 100.f);

	UNavigationSystemV1* GetNavigation(UWorld& World)
	{
		return FNavigationSystem::GetCurrent<UNavigationSystemV1>(&World);
	}
}

bool Test1Nav::IsNavmeshBuilding(UWorld& World)
{
	UNavigationSystemV1* Navigation = GetNavigation(World);
	return Navigation && Navigation->IsNavigationBuildInProgress();
}

bool Test1Nav::FindCoreNavLocation(UWorld& World, FVector& OutLocation)
{
	UNavigationSystemV1* Navigation = GetNavigation(World);
	const TActorIterator<ACore> CoreIt(&World);
	if (!Navigation || !CoreIt)
	{
		return false;
	}

	// Project from the Core's base (not its center), so the result is the floor around it, not its top.
	FVector BoundsOrigin;
	FVector BoundsExtent;
	(*CoreIt)->GetActorBounds(true, BoundsOrigin, BoundsExtent);
	FNavLocation NavLocation;
	if (!Navigation->ProjectPointToNavigation(BoundsOrigin - FVector(0.f, 0.f, BoundsExtent.Z), NavLocation, CoreProjectExtentCm))
	{
		return false;
	}
	OutLocation = NavLocation.Location;
	return true;
}

bool Test1Nav::GetRandomPoint(UWorld& World, bool bHasCore, const FVector& CoreNavLocation, FNavLocation& OutLocation)
{
	UNavigationSystemV1* Navigation = GetNavigation(World);
	if (!Navigation)
	{
		return false;
	}
	return bHasCore
		? Navigation->GetRandomReachablePointInRadius(CoreNavLocation, ReachableSearchRadiusCm, OutLocation)
		: Navigation->GetRandomPoint(OutLocation);
}

void Test1Nav::LogWalkableTops(UWorld& World)
{
#if !UE_BUILD_SHIPPING
	UNavigationSystemV1* Navigation = GetNavigation(World);
	if (!Navigation)
	{
		return;
	}
	static const FName NoBuildTag(TEXT("NoBuild"));
	int32 Checked = 0;
	TArray<FString> Walkable;
	for (TActorIterator<AActor> It(&World); It; ++It)
	{
		AActor* Actor = *It;
		const bool bProp = Actor->ActorHasTag(NoBuildTag) || Actor->IsA<ACore>()
			|| Actor->GetName().Contains(TEXT("Shelf")) || Actor->GetName().Contains(TEXT("StoneNode"));
		// Ledges and ramps (plain cubes) are meant to be walkable.
		const UStaticMeshComponent* PieceMesh = Actor->FindComponentByClass<UStaticMeshComponent>();
		const bool bWalkablePiece = PieceMesh && PieceMesh->GetStaticMesh() && PieceMesh->GetStaticMesh()->GetName() == TEXT("Cube");
		if (!bProp || bWalkablePiece)
		{
			continue;
		}

		FVector Origin;
		FVector Extent;
		Actor->GetActorBounds(true, Origin, Extent);
		if (Extent.Z < 40.f)
		{
			continue;   // under 80 cm: the floor around it would count as its top
		}
		++Checked;
		const FVector Top = Origin + FVector(0.f, 0.f, Extent.Z);
		FNavLocation NavLocation;
		if (Navigation->ProjectPointToNavigation(Top, NavLocation, FVector(Extent.X * 0.4, Extent.Y * 0.4, 40.f))
			&& NavLocation.Location.Z > Top.Z - 30.f)
		{
			Walkable.Add(FString::Printf(TEXT("%s(%s)"), *Actor->GetName(), PieceMesh && PieceMesh->GetStaticMesh() ? *PieceMesh->GetStaticMesh()->GetName() : TEXT("-")));
		}
	}
	UE_LOG(LogTemp, Log, TEXT("Nav check: %d of %d ruins/props have navmesh on top%s%s"), Walkable.Num(), Checked,
		Walkable.IsEmpty() ? TEXT("") : TEXT(": "), *FString::Join(Walkable, TEXT(", ")));
#endif
}
