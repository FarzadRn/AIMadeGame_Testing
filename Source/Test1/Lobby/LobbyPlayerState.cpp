#include "Lobby/LobbyPlayerState.h"

#include "Net/UnrealNetwork.h"

void ALobbyPlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALobbyPlayerState, PlayerClass);
	DOREPLIFETIME(ALobbyPlayerState, bReady);
	DOREPLIFETIME(ALobbyPlayerState, bHost);
}
