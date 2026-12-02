#include "Combat/ChainTargeting.h"

#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

AActor* Test1Chain::FindNextTarget(UWorld& World, const FVector& From, float RangeCm, const TArray<AActor*>& AlreadyHit,
	const AActor* IgnoredActor, TFunctionRef<bool(AActor*)> CanHit)
{
	TArray<FOverlapResult> Overlaps;
	World.OverlapMultiByObjectType(Overlaps, From, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeSphere(RangeCm), FCollisionQueryParams(SCENE_QUERY_STAT(ChainJump), false, IgnoredActor));

	AActor* Best = nullptr;
	float BestDistanceSquared = TNumericLimits<float>::Max();
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Candidate = Overlap.GetActor();
		if (!Candidate || AlreadyHit.Contains(Candidate) || !CanHit(Candidate))
		{
			continue;
		}
		const float DistanceSquared = FVector::DistSquared(From, Candidate->GetActorLocation());
		if (DistanceSquared >= BestDistanceSquared)
		{
			continue;
		}
		// Walls stop the jump.
		FCollisionQueryParams SightParams(SCENE_QUERY_STAT(ChainJumpSight), false, IgnoredActor);
		SightParams.AddIgnoredActors(AlreadyHit);
		SightParams.AddIgnoredActor(Candidate);
		FHitResult Block;
		if (World.LineTraceSingleByObjectType(Block, From, Candidate->GetActorLocation(), FCollisionObjectQueryParams(ECC_WorldStatic), SightParams))
		{
			continue;
		}
		Best = Candidate;
		BestDistanceSquared = DistanceSquared;
	}
	return Best;
}
