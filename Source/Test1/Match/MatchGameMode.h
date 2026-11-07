// MatchGameMode.h
// AMatchGameMode: runs a single match (see Docs/GDD.md, Match flow).
// Phase 2: sets the default pawn and ends the match (Defeat) when the player dies.
// Phase 5 adds the match timer, normal spawning, waves, the enemy cap and win/lose screens.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MatchGameMode.generated.h"

class APlayerCharacter;

UCLASS()
class TEST1_API AMatchGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMatchGameMode();

	/** Called by the player when its health reaches 0. The match is lost. */
	void HandlePlayerDeath(APlayerCharacter* DeadPlayer, AActor* Killer);
};
