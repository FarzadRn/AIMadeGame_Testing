#include "Lobby/LobbyGameState.h"

#include "Engine/World.h"
#include "Lobby/LobbyPlayerState.h"
#include "Net/UnrealNetwork.h"

ALobbyGameState* ALobbyGameState::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetGameState<ALobbyGameState>() : nullptr;
}

void ALobbyGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ALobbyGameState, LevelId);
}

TArray<ALobbyPlayerState*> ALobbyGameState::GetLobbyPlayers() const
{
	TArray<ALobbyPlayerState*> Players;
	for (APlayerState* PlayerState : PlayerArray)
	{
		if (ALobbyPlayerState* LobbyPlayer = Cast<ALobbyPlayerState>(PlayerState))
		{
			Players.Add(LobbyPlayer);
		}
	}
	Players.StableSort([](const ALobbyPlayerState& A, const ALobbyPlayerState& B) { return A.IsHost() && !B.IsHost(); });
	return Players;
}

bool ALobbyGameState::IsEveryoneReady() const
{
	const TArray<ALobbyPlayerState*> Players = GetLobbyPlayers();
	return !Players.IsEmpty() && Players.FindByPredicate([](const ALobbyPlayerState* Player) { return !Player->IsReady(); }) == nullptr;
}
