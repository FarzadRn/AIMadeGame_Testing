#include "Lobby/LobbyGameMode.h"

#include "Test1.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Lobby/LobbyGameState.h"
#include "Lobby/LobbyPlayerController.h"
#include "Lobby/LobbyPlayerState.h"
#include "Meta/LevelTypes.h"
#include "Meta/MetaProgressionSubsystem.h"
#include "Online/CoopSessionSubsystem.h"

ALobbyGameMode::ALobbyGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = ALobbyPlayerController::StaticClass();
	PlayerStateClass = ALobbyPlayerState::StaticClass();
	GameStateClass = ALobbyGameState::StaticClass();
}

void ALobbyGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	LevelId = FName(UGameplayStatics::ParseOption(Options, TEXT("Level")));
}

void ALobbyGameMode::InitGameState()
{
	Super::InitGameState();
	if (ALobbyGameState* LobbyGameState = GetGameState<ALobbyGameState>())
	{
		LobbyGameState->SetLevelId(LevelId);
	}
}

void ALobbyGameMode::PreLogin(const FString& Options, const FString& Address, const FUniqueNetIdRepl& UniqueId, FString& ErrorMessage)
{
	Super::PreLogin(Options, Address, UniqueId, ErrorMessage);
	if (ErrorMessage.IsEmpty() && (GetNumPlayers() >= UCoopSessionSubsystem::MaxPlayers || bStarting))
	{
		ErrorMessage = bStarting ? TEXT("The match is starting.") : TEXT("The lobby is full.");
	}
}

void ALobbyGameMode::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	if (ALobbyPlayerState* LobbyPlayer = NewPlayer->GetPlayerState<ALobbyPlayerState>())
	{
		LobbyPlayer->SetHost(NewPlayer->IsLocalController());
	}
	UE_LOG(LogTest1, Log, TEXT("%s joined the lobby (%d/%d)."), *GetNameSafe(NewPlayer->PlayerState), GetNumPlayers(), UCoopSessionSubsystem::MaxPlayers);
}

bool ALobbyGameMode::TryStartMatch()
{
	const ALobbyGameState* LobbyGameState = GetGameState<ALobbyGameState>();
	const UMetaProgressionSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>();
	const FLevelRow* Row = Meta && Meta->GetLevelTable() ? Meta->GetLevelTable()->FindRow<FLevelRow>(LevelId, TEXT("TryStartMatch")) : nullptr;
	if (bStarting || !LobbyGameState || !LobbyGameState->IsEveryoneReady() || !Row || Row->Map.IsNull())
	{
		return false;
	}
	bStarting = true;
	if (UCoopSessionSubsystem* Sessions = UCoopSessionSubsystem::Get(this))
	{
		Sessions->MarkMatchStarted();
	}
	UE_LOG(LogTest1, Log, TEXT("Lobby: starting %s with %d player(s)."), *LevelId.ToString(), GetNumPlayers());
	// Absolute: the lobby's ?game= and ?Level= options must not carry over to the level.
	GetWorld()->ServerTravel(Row->Map.ToSoftObjectPath().GetLongPackageName() + TEXT("?listen"), true);
	return true;
}
