// LobbyGameMode.h
// ALobbyGameMode: the co-op lobby (see Docs/GDD.md, Multiplayer > Lobby). The host's
// UCoopSessionSubsystem opens the main menu map as a listen server with this mode and the picked
// level ("?game=/Script/Test1.LobbyGameMode?Level=<DT_Levels row>"). No pawns: each player sees
// ULobbyWidget, picks a class and gets ready; the host starts the match once everyone is ready,
// which takes every player to the level.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "LobbyGameMode.generated.h"

UCLASS()
class TEST1_API ALobbyGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ALobbyGameMode();

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void InitGameState() override;
	virtual void PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage) override;
	virtual void PostLogin(APlayerController* NewPlayer) override;

	/** Takes everyone to the level, if everyone is ready. Returns false if not started. */
	bool TryStartMatch();

private:
	FName LevelId;
	bool bStarting = false;
};
