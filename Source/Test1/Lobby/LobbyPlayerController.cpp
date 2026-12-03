#include "Lobby/LobbyPlayerController.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Lobby/LobbyGameMode.h"
#include "Lobby/LobbyPlayerState.h"
#include "Meta/MetaProgressionSubsystem.h"
#include "UI/LobbyWidget.h"

void ALobbyPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}

	// Start with the class picked last time, if this save still has it.
	const UMetaProgressionSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>();
	RequestSetClass(Meta && Meta->IsClassUnlocked(Meta->GetSelectedClass()) ? Meta->GetSelectedClass() : ETalentBranch::Gunner);

	LobbyWidget = CreateWidget<ULobbyWidget>(this, ULobbyWidget::StaticClass());
	LobbyWidget->AddToViewport();
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(LobbyWidget->TakeWidget());
	SetInputMode(InputMode);
	SetShowMouseCursor(true);
}

void ALobbyPlayerController::RequestSetClass(ETalentBranch NewClass)
{
	UMetaProgressionSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>();
	const ALobbyPlayerState* LobbyPlayer = GetPlayerState<ALobbyPlayerState>();
	if (!Meta || !Meta->IsClassUnlocked(NewClass) || (LobbyPlayer && LobbyPlayer->IsReady()))
	{
		return;
	}
	Meta->SetSelectedClass(NewClass);   // the match loadout uses it
	ServerSetClass(NewClass);
}

void ALobbyPlayerController::RequestSetReady(bool bReady)
{
	ServerSetReady(bReady);
}

void ALobbyPlayerController::RequestStartMatch()
{
	ServerStartMatch();
}

void ALobbyPlayerController::ServerSetClass_Implementation(ETalentBranch NewClass)
{
	ALobbyPlayerState* LobbyPlayer = GetPlayerState<ALobbyPlayerState>();
	if (LobbyPlayer && !LobbyPlayer->IsReady() && (NewClass == ETalentBranch::Gunner || NewClass == ETalentBranch::Mage))
	{
		LobbyPlayer->SetPlayerClass(NewClass);
	}
}

void ALobbyPlayerController::ServerSetReady_Implementation(bool bReady)
{
	if (ALobbyPlayerState* LobbyPlayer = GetPlayerState<ALobbyPlayerState>())
	{
		LobbyPlayer->SetReady(bReady);
	}
}

void ALobbyPlayerController::ServerStartMatch_Implementation()
{
	ALobbyGameMode* LobbyGameMode = GetWorld()->GetAuthGameMode<ALobbyGameMode>();
	if (LobbyGameMode && IsLocalController())   // only the host's own controller is local on the server
	{
		LobbyGameMode->TryStartMatch();
	}
}
