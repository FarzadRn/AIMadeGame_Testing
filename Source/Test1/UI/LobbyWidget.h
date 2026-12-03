// LobbyWidget.h
// ULobbyWidget: the co-op lobby screen, built in C++ (see Docs/GDD.md, Multiplayer > Lobby).
// - Title "Lobby · <level>" and a status line (who we are waiting for).
// - One row per slot (UCoopSessionSubsystem::MaxPlayers): name (you, host), class, Ready.
//   On your own row the class is two buttons (Gunner, Mage; Mage only if your save has it) and
//   Ready is a toggle; the class is locked while ready. Empty slots say "Waiting for a player...".
// - Invite friends (Steam overlay; disabled on LAN), Start match (host only; needs everyone ready),
//   Leave (back to the main menu; when the host leaves, everyone does).
// Reads ALobbyGameState / ALobbyPlayerState a few times a second; actions go through
// ALobbyPlayerController.

#pragma once

#include "CoreMinimal.h"
#include "UI/CodeBuiltWidget.h"
#include "LobbyWidget.generated.h"

class ALobbyPlayerController;
class UBorder;

/** The widgets of one player slot. */
USTRUCT()
struct FLobbyRowWidgets
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<UWidget> Root;
	UPROPERTY() TObjectPtr<UBorder> Card;
	UPROPERTY() TObjectPtr<UTextBlock> NameText;
	UPROPERTY() TObjectPtr<UTextBlock> ClassText;
	UPROPERTY() TObjectPtr<UWidget> ClassButtons;
	UPROPERTY() TObjectPtr<UButton> GunnerButton;
	UPROPERTY() TObjectPtr<UButton> MageButton;
	UPROPERTY() TObjectPtr<UTextBlock> ReadyText;
	UPROPERTY() TObjectPtr<UButton> ReadyButton;
};

UCLASS()
class TEST1_API ULobbyWidget : public UCodeBuiltWidget
{
	GENERATED_BODY()

protected:
	virtual void BuildLayout() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	FLobbyRowWidgets MakeRow();
	void Refresh();
	ALobbyPlayerController* GetLobbyController() const;

	UFUNCTION() void HandleGunnerClicked();
	UFUNCTION() void HandleMageClicked();
	UFUNCTION() void HandleReadyClicked();
	UFUNCTION() void HandleInviteClicked();
	UFUNCTION() void HandleStartClicked();
	UFUNCTION() void HandleLeaveClicked();

	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StatusText;
	UPROPERTY(Transient) TArray<FLobbyRowWidgets> Rows;
	UPROPERTY(Transient) TObjectPtr<UButton> InviteButton;
	UPROPERTY(Transient) TObjectPtr<UButton> StartButton;

	FTimerHandle RefreshTimerHandle;
};
