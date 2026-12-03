// LobbyPlayerController.h
// ALobbyPlayerController: a player in the co-op lobby (see Docs/GDD.md, Multiplayer > Lobby).
// Shows ULobbyWidget (UI-only input) and sends the player's choices to the server.
// The picked class is also stored in this machine's UMetaProgressionSubsystem, so the match
// loadout (talents of that class) is the one picked here.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Meta/TalentTypes.h"
#include "LobbyPlayerController.generated.h"

class ULobbyWidget;

UCLASS()
class TEST1_API ALobbyPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	/** Only classes this machine's save has unlocked are taken. Not while ready. */
	void RequestSetClass(ETalentBranch NewClass);
	void RequestSetReady(bool bReady);
	/** Host only. */
	void RequestStartMatch();

protected:
	virtual void BeginPlay() override;

private:
	UFUNCTION(Server, Reliable) void ServerSetClass(ETalentBranch NewClass);
	UFUNCTION(Server, Reliable) void ServerSetReady(bool bReady);
	UFUNCTION(Server, Reliable) void ServerStartMatch();

	UPROPERTY(Transient)
	TObjectPtr<ULobbyWidget> LobbyWidget;
};
