#include "Online/CoopSessionSubsystem.h"

#include "Test1.h"
#include "Common/MapTravel.h"
#include "Common/Test1Settings.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Interfaces/OnlineExternalUIInterface.h"
#include "Interfaces/OnlineFriendsInterface.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Meta/LevelTypes.h"
#include "Meta/MetaProgressionSubsystem.h"
#include "Online/OnlineSessionNames.h"
#include "OnlineSessionSettings.h"
#include "OnlineSubsystem.h"
#include "UObject/UObjectGlobals.h"

namespace
{
	/** Marks our sessions, so a search on the shared Steam test app id only lists this game. */
	const FName GameKey(TEXT("DWARVENRUINS"));
	const FString GameKeyValue(TEXT("1"));
	const FName LevelNameKey(TEXT("LEVELNAME"));
	const TCHAR* LobbyGameModePath = TEXT("/Script/Test1.LobbyGameMode");

	IOnlineSessionPtr GetSessions()
	{
		const IOnlineSubsystem* Online = IOnlineSubsystem::Get();
		return Online ? Online->GetSessionInterface() : nullptr;
	}
}

UCoopSessionSubsystem* UCoopSessionSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UCoopSessionSubsystem>() : nullptr;
}

void UCoopSessionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (const IOnlineSessionPtr Sessions = GetSessions())
	{
		Sessions->AddOnCreateSessionCompleteDelegate_Handle(FOnCreateSessionCompleteDelegate::CreateUObject(this, &UCoopSessionSubsystem::HandleCreateSessionComplete));
		Sessions->AddOnFindSessionsCompleteDelegate_Handle(FOnFindSessionsCompleteDelegate::CreateUObject(this, &UCoopSessionSubsystem::HandleFindSessionsComplete));
		Sessions->AddOnJoinSessionCompleteDelegate_Handle(FOnJoinSessionCompleteDelegate::CreateUObject(this, &UCoopSessionSubsystem::HandleJoinSessionComplete));
		InviteAcceptedHandle = Sessions->AddOnSessionUserInviteAcceptedDelegate_Handle(FOnSessionUserInviteAcceptedDelegate::CreateUObject(this, &UCoopSessionSubsystem::HandleInviteAccepted));
		if (const IOnlineFriendsPtr Friends = IOnlineSubsystem::Get()->GetFriendsInterface())
		{
			Friends->ReadFriendsList(0, EFriendsLists::ToString(EFriendsLists::Default));   // for the Friend tag
		}
	}
	MapLoadedHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UCoopSessionSubsystem::HandleMapLoaded);
}

void UCoopSessionSubsystem::Deinitialize()
{
	FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(MapLoadedHandle);
	if (const IOnlineSessionPtr Sessions = GetSessions())
	{
		Sessions->ClearOnCreateSessionCompleteDelegates(this);
		Sessions->ClearOnFindSessionsCompleteDelegates(this);
		Sessions->ClearOnJoinSessionCompleteDelegates(this);
		Sessions->ClearOnSessionUserInviteAcceptedDelegate_Handle(InviteAcceptedHandle);
	}
	Super::Deinitialize();
}

bool UCoopSessionSubsystem::IsLanOnly() const
{
	const IOnlineSubsystem* Online = IOnlineSubsystem::Get();
	return !Online || Online->GetSubsystemName() == NULL_SUBSYSTEM;
}

// --- Hosting ---

void UCoopSessionSubsystem::HostLobby(FName LevelId)
{
	PendingLevelId = LevelId;
	const IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions)
	{
		UE_LOG(LogTest1, Warning, TEXT("No online sessions; opening the lobby for direct IP joins only."));
		OpenLobbyMap();
		return;
	}
	if (Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);   // left over from an earlier game
	}

	const UMetaProgressionSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>();
	const FLevelRow* Row = Meta && Meta->GetLevelTable() ? Meta->GetLevelTable()->FindRow<FLevelRow>(LevelId, TEXT("HostLobby")) : nullptr;

	FOnlineSessionSettings Settings;
	Settings.NumPublicConnections = MaxPlayers;
	Settings.bIsLANMatch = IsLanOnly();
	Settings.bShouldAdvertise = true;
	Settings.bAllowJoinInProgress = true;   // the lobby; MarkMatchStarted closes it
	Settings.bUsesPresence = !Settings.bIsLANMatch;
	Settings.bUseLobbiesIfAvailable = !Settings.bIsLANMatch;
	Settings.bAllowInvites = true;
	Settings.bAllowJoinViaPresence = true;
	Settings.Set(GameKey, GameKeyValue, EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);
	Settings.Set(LevelNameKey, Row ? Row->DisplayName.ToString() : LevelId.ToString(), EOnlineDataAdvertisementType::ViaOnlineServiceAndPing);

	if (!Sessions->CreateSession(0, NAME_GameSession, Settings))
	{
		OnMessage.Broadcast(TEXT("Could not create the game."));
	}
}

void UCoopSessionSubsystem::HandleCreateSessionComplete(FName SessionName, bool bWasSuccessful)
{
	if (!bWasSuccessful)
	{
		UE_LOG(LogTest1, Warning, TEXT("Creating the session failed."));
		OnMessage.Broadcast(TEXT("Could not create the game."));
		return;
	}
	UE_LOG(LogTest1, Log, TEXT("Session created (%s)."), IsLanOnly() ? TEXT("LAN") : TEXT("online"));
	OpenLobbyMap();
}

void UCoopSessionSubsystem::OpenLobbyMap() const
{
	const TSoftObjectPtr<UWorld>& MenuMap = UTest1Settings::Get().MainMenuMap;
	if (UWorld* World = GetGameInstance()->GetWorld(); World && !MenuMap.IsNull())
	{
		const FString Url = FString::Printf(TEXT("%s?listen?game=%s?Level=%s"),
			*MenuMap.ToSoftObjectPath().GetLongPackageName(), LobbyGameModePath, *PendingLevelId.ToString());
		World->ServerTravel(Url, true);
	}
}

void UCoopSessionSubsystem::MarkMatchStarted()
{
	if (const IOnlineSessionPtr Sessions = GetSessions(); Sessions && Sessions->GetNamedSession(NAME_GameSession))
	{
		if (FOnlineSessionSettings* Settings = Sessions->GetSessionSettings(NAME_GameSession))
		{
			Settings->bAllowJoinInProgress = false;
			Settings->bShouldAdvertise = false;
			Sessions->UpdateSession(NAME_GameSession, *Settings);
		}
		Sessions->StartSession(NAME_GameSession);
	}
}

// --- Finding and joining ---

void UCoopSessionSubsystem::FindLobbies()
{
	const IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions || bSearching)
	{
		if (!Sessions)
		{
			OnLobbiesFound.Broadcast({});
		}
		return;
	}
	LastSearch = MakeShared<FOnlineSessionSearch>();
	LastSearch->bIsLanQuery = IsLanOnly();
	LastSearch->MaxSearchResults = 100;   // the Steam test app id is shared with many other games
	LastSearch->QuerySettings.Set(SEARCH_LOBBIES, true, EOnlineComparisonOp::Equals);
	LastSearch->QuerySettings.Set(GameKey, GameKeyValue, EOnlineComparisonOp::Equals);
	bSearching = Sessions->FindSessions(0, LastSearch.ToSharedRef());
	if (!bSearching)
	{
		OnLobbiesFound.Broadcast({});
	}
}

void UCoopSessionSubsystem::HandleFindSessionsComplete(bool bWasSuccessful)
{
	bSearching = false;
	const IOnlineSubsystem* Online = IOnlineSubsystem::Get();
	const IOnlineFriendsPtr Friends = Online ? Online->GetFriendsInterface() : nullptr;

	// Keep only this game's open lobbies (some platforms ignore the query filter).
	TArray<FCoopLobbyInfo> Lobbies;
	if (LastSearch.IsValid())
	{
		LastSearch->SearchResults.RemoveAll([](const FOnlineSessionSearchResult& Result)
		{
			FString Value;
			return !Result.IsValid() || !Result.Session.SessionSettings.Get(GameKey, Value) || Value != GameKeyValue
				|| !Result.Session.SessionSettings.bAllowJoinInProgress;
		});
		for (const FOnlineSessionSearchResult& Result : LastSearch->SearchResults)
		{
			FCoopLobbyInfo& Info = Lobbies.AddDefaulted_GetRef();
			Info.HostName = Result.Session.OwningUserName;
			Result.Session.SessionSettings.Get(LevelNameKey, Info.LevelName);
			Info.MaxPlayers = Result.Session.SessionSettings.NumPublicConnections;
			Info.PlayerCount = Info.MaxPlayers - Result.Session.NumOpenPublicConnections;
			Info.bFriend = Friends && Result.Session.OwningUserId.IsValid()
				&& Friends->IsFriend(0, *Result.Session.OwningUserId, EFriendsLists::ToString(EFriendsLists::Default));
		}
	}
	UE_LOG(LogTest1, Log, TEXT("Lobby search %s: %d found."), bWasSuccessful ? TEXT("done") : TEXT("failed"), Lobbies.Num());
	OnLobbiesFound.Broadcast(Lobbies);
}

void UCoopSessionSubsystem::JoinLobby(int32 Index)
{
	if (LastSearch.IsValid() && LastSearch->SearchResults.IsValidIndex(Index))
	{
		JoinResult(LastSearch->SearchResults[Index]);
	}
}

void UCoopSessionSubsystem::JoinResult(const FOnlineSessionSearchResult& Result)
{
	const IOnlineSessionPtr Sessions = GetSessions();
	if (!Sessions)
	{
		return;
	}
	if (Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);
	}
	if (!Sessions->JoinSession(0, NAME_GameSession, Result))
	{
		OnMessage.Broadcast(TEXT("Could not join that game."));
	}
}

void UCoopSessionSubsystem::HandleJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type JoinResultType)
{
	FString ConnectString;
	const IOnlineSessionPtr Sessions = GetSessions();
	if (JoinResultType != EOnJoinSessionCompleteResult::Success || !Sessions || !Sessions->GetResolvedConnectString(SessionName, ConnectString))
	{
		UE_LOG(LogTest1, Warning, TEXT("Joining the session failed (result %d)."), static_cast<int32>(JoinResultType));
		OnMessage.Broadcast(JoinResultType == EOnJoinSessionCompleteResult::SessionIsFull
			? TEXT("That game is full.") : TEXT("Could not join that game."));
		return;
	}
	UE_LOG(LogTest1, Log, TEXT("Joined the session; travelling to %s."), *ConnectString);
	if (APlayerController* PlayerController = GetGameInstance()->GetFirstLocalPlayerController())
	{
		PlayerController->ClientTravel(ConnectString, TRAVEL_Absolute);
	}
}

void UCoopSessionSubsystem::HandleInviteAccepted(bool bWasSuccessful, int32 ControllerId, TSharedPtr<const FUniqueNetId> UserId, const FOnlineSessionSearchResult& InviteResult)
{
	if (bWasSuccessful && InviteResult.IsValid())
	{
		UE_LOG(LogTest1, Log, TEXT("Invite accepted; joining."));
		JoinResult(InviteResult);
	}
}

// --- Invites and leaving ---

bool UCoopSessionSubsystem::CanInviteFriends() const
{
	const IOnlineSubsystem* Online = IOnlineSubsystem::Get();
	return !IsLanOnly() && Online && Online->GetExternalUIInterface().IsValid();
}

void UCoopSessionSubsystem::ShowInviteUI() const
{
	if (const IOnlineExternalUIPtr ExternalUI = CanInviteFriends() ? IOnlineSubsystem::Get()->GetExternalUIInterface() : nullptr)
	{
		ExternalUI->ShowInviteUI(0, NAME_GameSession);
	}
}

void UCoopSessionSubsystem::Leave()
{
	DestroySession();
	MapTravel::OpenMainMenu(GetGameInstance());
}

void UCoopSessionSubsystem::DestroySession()
{
	if (const IOnlineSessionPtr Sessions = GetSessions(); Sessions && Sessions->GetNamedSession(NAME_GameSession))
	{
		Sessions->DestroySession(NAME_GameSession);
		UE_LOG(LogTest1, Log, TEXT("Session ended."));
	}
}

void UCoopSessionSubsystem::HandleMapLoaded(UWorld* World)
{
	// Back on our own (left, kicked, host gone): the co-op session is over.
	if (World && World->GetGameInstance() == GetGameInstance() && World->GetNetMode() == NM_Standalone)
	{
		DestroySession();
	}
}
