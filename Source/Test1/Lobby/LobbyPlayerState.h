// LobbyPlayerState.h
// ALobbyPlayerState: one player in the co-op lobby (see Docs/GDD.md, Multiplayer > Lobby): their
// class pick, Ready, and whether they host. Set on the server (ALobbyPlayerController's server
// calls), replicated to everyone for the lobby list.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "Meta/TalentTypes.h"
#include "LobbyPlayerState.generated.h"

UCLASS()
class TEST1_API ALobbyPlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	ETalentBranch GetPlayerClass() const { return PlayerClass; }
	bool IsReady() const { return bReady; }
	bool IsHost() const { return bHost; }

	// Server only:
	void SetPlayerClass(ETalentBranch NewClass) { PlayerClass = NewClass; }
	void SetReady(bool bNewReady) { bReady = bNewReady; }
	void SetHost(bool bNewHost) { bHost = bNewHost; }

private:
	UPROPERTY(Replicated)
	ETalentBranch PlayerClass = ETalentBranch::Gunner;

	UPROPERTY(Replicated)
	bool bReady = false;

	UPROPERTY(Replicated)
	bool bHost = false;
};
