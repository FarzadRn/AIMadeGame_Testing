// PlayerQueries.h
// Finding players without assuming there is only one (co-op, up to 4; see Docs/GDD.md, Multiplayer).
// Gameplay code runs on the server, which knows every player; on a client these only see what the
// client knows. Debug cheats may still use "the local player" directly.

#pragma once

#include "CoreMinimal.h"

class AActor;
class APawn;
class UObject;

namespace Test1Players
{
	/** Every pawn controlled by a player (dead or alive). */
	TArray<APawn*> GetPlayerPawns(const UObject* WorldContext);

	/** Players whose stats say they are alive. */
	TArray<APawn*> GetLivingPlayerPawns(const UObject* WorldContext);

	/** Closest living player to Location, or null. MaxDistance <= 0 means no limit. */
	APawn* FindNearestLivingPlayer(const UObject* WorldContext, const FVector& Location, float MaxDistance = 0.f);

	/**
	 * The player behind Actor: the player pawn itself, or the player that owns or instigated it
	 * (a building they placed, a projectile they fired, a turret's shot). Null if no player.
	 */
	APawn* GetResponsiblePlayer(const AActor* Actor);

	/** True on the server for a player pawn that a client controls (its events must be sent to that client). */
	bool IsRemotelyControlled(const AActor* Actor);
}
