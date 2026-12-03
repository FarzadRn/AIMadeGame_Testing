// LobbyGameState.h
// ALobbyGameState: what every machine in the co-op lobby knows about it (see Docs/GDD.md,
// Multiplayer > Lobby): the level the host picked. The players and their class and Ready state
// are in PlayerArray (ALobbyPlayerState).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "LobbyGameState.generated.h"

class ALobbyPlayerState;

UCLASS()
class TEST1_API ALobbyGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	/** Null outside the lobby. */
	static ALobbyGameState* Get(const UObject* WorldContextObject);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** The DT_Levels row the match will be played on. */
	FName GetLevelId() const { return LevelId; }

	/** Server only. */
	void SetLevelId(FName InLevelId) { LevelId = InLevelId; }

	/** The lobby players, in join order. */
	TArray<ALobbyPlayerState*> GetLobbyPlayers() const;

	/** True when every player is ready (and there is at least one). */
	bool IsEveryoneReady() const;

private:
	UPROPERTY(Replicated)
	FName LevelId;
};
