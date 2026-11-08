#include "Player/MatchPlayerController.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Match/MatchGameMode.h"
#include "UI/MatchHUDWidget.h"
#include "UI/MenuWidgets.h"

namespace
{
	constexpr int32 MenuMappingPriority = 10;
	constexpr int32 MenuZOrder = 10;
}

AMatchPlayerController::AMatchPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
}

void AMatchPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	HUDWidget = CreateWidget<UMatchHUDWidget>(this, UMatchHUDWidget::StaticClass());
	HUDWidget->AddToViewport();

	if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		CreateMenuInput();
		InputSubsystem->AddMappingContext(MenuMappingContext, MenuMappingPriority);
	}

	if (AMatchGameMode* MatchGameMode = GetWorld()->GetAuthGameMode<AMatchGameMode>())
	{
		MatchGameMode->OnMatchEnded.AddDynamic(this, &AMatchPlayerController::HandleMatchEnded);
	}

	SetMenuMode(false);
}

void AMatchPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (HUDWidget)
	{
		HUDWidget->UpdateHUD(DeltaSeconds);
	}
}

// --- Input ---

void AMatchPlayerController::CreateMenuInput()
{
	if (PauseAction)
	{
		return;
	}
	// Built in code so no input asset is needed; it must also fire while the game is paused.
	PauseAction = NewObject<UInputAction>(this, TEXT("IA_Pause_Runtime"));
	PauseAction->ValueType = EInputActionValueType::Boolean;
	PauseAction->bTriggerWhenPaused = true;

	MenuMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Menu_Runtime"));
	MenuMappingContext->MapKey(PauseAction, EKeys::Escape);
}

void AMatchPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	CreateMenuInput();
	if (UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(InputComponent))
	{
		EnhancedInput->BindAction(PauseAction, ETriggerEvent::Started, this, &AMatchPlayerController::TogglePauseMenu);
	}
}

// --- Menus ---

void AMatchPlayerController::TogglePauseMenu()
{
	const AMatchGameMode* MatchGameMode = GetWorld()->GetAuthGameMode<AMatchGameMode>();
	if (MatchGameMode && MatchGameMode->IsMatchOver())
	{
		return;
	}

	if (PauseMenuWidget && PauseMenuWidget->IsInViewport())
	{
		ClosePauseMenu();
	}
	else
	{
		OpenPauseMenu();
	}
}

void AMatchPlayerController::OpenPauseMenu()
{
	if (!PauseMenuWidget)
	{
		PauseMenuWidget = CreateWidget<UPauseMenuWidget>(this, UPauseMenuWidget::StaticClass());
	}
	PauseMenuWidget->AddToViewport(MenuZOrder);
	SetMenuMode(true);
}

void AMatchPlayerController::ClosePauseMenu()
{
	if (PauseMenuWidget)
	{
		PauseMenuWidget->RemoveFromParent();
	}
	SetMenuMode(false);
}

void AMatchPlayerController::HandleMatchEnded(bool bVictory)
{
	if (PauseMenuWidget)
	{
		PauseMenuWidget->RemoveFromParent();
	}

	const AMatchGameMode* MatchGameMode = GetWorld()->GetAuthGameMode<AMatchGameMode>();
	EndScreenWidget = CreateWidget<UEndScreenWidget>(this, UEndScreenWidget::StaticClass());
	EndScreenWidget->ShowResult(bVictory,
		MatchGameMode ? MatchGameMode->GetMatchSeconds() : 0.f,
		MatchGameMode ? MatchGameMode->GetWavesCleared() : 0,
		MatchGameMode ? MatchGameMode->GetPointsEarned() : 0);
	EndScreenWidget->AddToViewport(MenuZOrder);
	SetMenuMode(true);
}

void AMatchPlayerController::SetMenuMode(bool bMenuOpen)
{
	SetPause(bMenuOpen);
	SetShowMouseCursor(bMenuOpen);
	if (HUDWidget)
	{
		HUDWidget->SetCrosshairVisible(!bMenuOpen);
	}

	if (bMenuOpen)
	{
		// Game and UI, so the Esc action still reaches us while a menu is open.
		FInputModeGameAndUI InputMode;
		InputMode.SetHideCursorDuringCapture(false);
		SetInputMode(InputMode);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
	}
}

void AMatchPlayerController::RestartMatch()
{
	// Until the main menu exists (Phase 6), "Continue" and "Restart" reload the current level.
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)));
}

void AMatchPlayerController::QuitGame()
{
	UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
}
