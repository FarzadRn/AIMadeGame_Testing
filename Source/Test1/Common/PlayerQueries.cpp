#include "Common/PlayerQueries.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Stats/StatsComponent.h"

namespace
{
	constexpr int32 MaxOwnerChainDepth = 4;   // building -> placer, projectile -> turret -> placer
}

TArray<APawn*> Test1Players::GetPlayerPawns(const UObject* WorldContext)
{
	TArray<APawn*> Pawns;
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	if (!World)
	{
		return Pawns;
	}
	// Player states exist on every machine (clients only have their own controller).
	if (const AGameStateBase* GameState = World->GetGameState())
	{
		for (const APlayerState* PlayerState : GameState->PlayerArray)
		{
			if (APawn* Pawn = PlayerState ? PlayerState->GetPawn() : nullptr)
			{
				Pawns.Add(Pawn);
			}
		}
		return Pawns;
	}
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		if (APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr)
		{
			Pawns.Add(Pawn);
		}
	}
	return Pawns;
}

TArray<APawn*> Test1Players::GetLivingPlayerPawns(const UObject* WorldContext)
{
	TArray<APawn*> Pawns = GetPlayerPawns(WorldContext);
	Pawns.RemoveAll([](const APawn* Pawn)
	{
		const UStatsComponent* Stats = Pawn->FindComponentByClass<UStatsComponent>();
		return !Stats || Stats->IsDead();
	});
	return Pawns;
}

APawn* Test1Players::FindNearestLivingPlayer(const UObject* WorldContext, const FVector& Location, float MaxDistance)
{
	APawn* Nearest = nullptr;
	float NearestDistanceSquared = MaxDistance > 0.f ? FMath::Square(MaxDistance) : TNumericLimits<float>::Max();
	for (APawn* Pawn : GetLivingPlayerPawns(WorldContext))
	{
		const float DistanceSquared = FVector::DistSquared(Pawn->GetActorLocation(), Location);
		if (DistanceSquared <= NearestDistanceSquared)
		{
			Nearest = Pawn;
			NearestDistanceSquared = DistanceSquared;
		}
	}
	return Nearest;
}

bool Test1Players::IsRemotelyControlled(const AActor* Actor)
{
	const APawn* Pawn = Cast<APawn>(Actor);
	return Pawn && Pawn->HasAuthority() && Pawn->IsPlayerControlled() && !Pawn->IsLocallyControlled();
}

APawn* Test1Players::GetResponsiblePlayer(const AActor* Actor)
{
	for (int32 Depth = 0; Actor && Depth < MaxOwnerChainDepth; ++Depth)
	{
		if (const APawn* Pawn = Cast<APawn>(Actor); Pawn && Pawn->IsPlayerControlled())
		{
			return const_cast<APawn*>(Pawn);
		}
		const AActor* Next = Actor->GetInstigator();
		Actor = (Next && Next != Actor) ? Next : Actor->GetOwner();
	}
	return nullptr;
}
