// MatchGameMode.h
// AMatchGameMode: runs a single match (see Docs/GDD.md, Match flow).
// Phase 2: sets the default pawn and ends the match (Defeat) when the player dies.
// Phase 3: spawns loose pickups over the navmesh at match start (LoosePickupSpawns).
// Phase 4: knows the level's Core (enemies ask it for their target).
// Phase 5 adds the match timer, normal spawning, waves, the enemy cap and win/lose screens.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Resources/LoosePickupSpawning.h"
#include "MatchGameMode.generated.h"

class ACore;
class APlayerCharacter;

UCLASS()
class TEST1_API AMatchGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMatchGameMode();

	virtual void StartPlay() override;

	/** Called by the player when its health reaches 0. The match is lost. */
	void HandlePlayerDeath(APlayerCharacter* DeadPlayer, AActor* Killer);

	/** The Core calls this at BeginPlay. One Core per level. */
	void RegisterCore(ACore* InCore);

	/** The level's Core, or null if none was placed. */
	ACore* GetCore() const { return Core.Get(); }

protected:
	/** Loose planks and pebbles spread over the navmesh at match start. */
	UPROPERTY(EditDefaultsOnly, Category = "Resources")
	TArray<FLoosePickupSpawnEntry> LoosePickupSpawns;

private:
	TWeakObjectPtr<ACore> Core;
};
