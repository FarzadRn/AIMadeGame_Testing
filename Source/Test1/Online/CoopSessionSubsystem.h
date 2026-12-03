// CoopSessionSubsystem.h
// UCoopSessionSubsystem: the online session of a co-op game (see Docs/GDD.md, Multiplayer > Lobby).
// One per game instance, so it lives across map changes.
//
// Uses the platform online subsystem (Steam; Null with -nosteam, which searches the LAN):
// - HostLobby: creates a session for up to MaxPlayers and opens the lobby (main menu map as a listen
//   server with ALobbyGameMode). Without a session interface it opens the lobby anyway.
// - FindLobbies / JoinLobby: lists joinable games of this game (OnLobbiesFound) and joins one.
// - Steam invites: accepting one (Steam overlay) joins that lobby. ShowInviteUI opens the overlay.
// - MarkMatchStarted: the host's lobby stops being listed once the match starts.
// - Leave: ends the session and opens the main menu. The session is also ended whenever this
//   machine is back in a standalone world (kicked, host left, match left).

#pragma once

#include "CoreMinimal.h"
#include "Interfaces/OnlineSessionInterface.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "CoopSessionSubsystem.generated.h"

class FOnlineSessionSearch;

/** One joinable game, as the Join screen shows it. */
struct FCoopLobbyInfo
{
	FString HostName;
	FString LevelName;
	int32 PlayerCount = 0;
	int32 MaxPlayers = 0;
	bool bFriend = false;

	bool IsFull() const { return PlayerCount >= MaxPlayers; }
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnLobbiesFoundSignature, const TArray<FCoopLobbyInfo>& /*Lobbies*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnSessionMessageSignature, const FString& /*Message*/);

UCLASS()
class TEST1_API UCoopSessionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 MaxPlayers = 4;

	static UCoopSessionSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Creates the session and opens the lobby for the DT_Levels row LevelId. */
	void HostLobby(FName LevelId);

	/** Searches; results arrive in OnLobbiesFound (empty on failure). */
	void FindLobbies();

	/** Index into the last OnLobbiesFound list. */
	void JoinLobby(int32 Index);

	bool IsSearching() const { return bSearching; }

	/** True when the platform has an invite overlay (Steam). */
	bool CanInviteFriends() const;
	void ShowInviteUI() const;

	/** Host: the match is starting; the session is no longer listed or joinable. */
	void MarkMatchStarted();

	/** Ends the session and opens the main menu. */
	void Leave();

	FOnLobbiesFoundSignature OnLobbiesFound;

	/** Errors and status for the menus ("Could not join: ..."). */
	FOnSessionMessageSignature OnMessage;

private:
	void HandleCreateSessionComplete(FName SessionName, bool bWasSuccessful);
	void HandleFindSessionsComplete(bool bWasSuccessful);
	void HandleJoinSessionComplete(FName SessionName, EOnJoinSessionCompleteResult::Type Result);
	void HandleInviteAccepted(bool bWasSuccessful, int32 ControllerId, TSharedPtr<const class FUniqueNetId> UserId, const FOnlineSessionSearchResult& InviteResult);
	void HandleMapLoaded(UWorld* World);

	void JoinResult(const FOnlineSessionSearchResult& Result);
	/** Opens the lobby map as a listen server. */
	void OpenLobbyMap() const;
	void DestroySession();
	bool IsLanOnly() const;

	TSharedPtr<FOnlineSessionSearch> LastSearch;
	FName PendingLevelId;
	bool bSearching = false;
	FDelegateHandle InviteAcceptedHandle;
	FDelegateHandle MapLoadedHandle;
};
