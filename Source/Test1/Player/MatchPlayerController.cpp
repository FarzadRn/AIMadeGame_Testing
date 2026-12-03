#include "Player/MatchPlayerController.h"

#include "Building/BuildComponent.h"
#include "Common/NetRelayComponent.h"
#include "EnhancedInputComponent.h"
#include "Player/PlayerCharacter.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "Common/MapTravel.h"
#include "Match/MatchGameMode.h"
#include "Match/MatchGameState.h"
#include "Stats/StatsComponent.h"
#include "UI/CraftingMenuWidget.h"
#include "UI/MatchHUDWidget.h"
#include "UI/MenuWidgets.h"

namespace
{
	constexpr int32 MenuMappingPriority = 10;
	constexpr int32 MenuZOrder = 10;
	constexpr float CraftingTimeDilation = 0.2f;
}

AMatchPlayerController::AMatchPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	NetRelay = CreateDefaultSubobject<UNetRelayComponent>(TEXT("NetRelay"));
}

void AMatchPlayerController::ClientShowMessage_Implementation(const FString& Message)
{
	if (HUDWidget)
	{
		HUDWidget->ShowMessage(Message);
	}
}

void AMatchPlayerController::ClientShowWorldGain_Implementation(AActor* Source, FGameplayTag ResourceTag, float Amount)
{
	if (HUDWidget && Source)
	{
		HUDWidget->ShowWorldGain(*Source, ResourceTag, Amount);
	}
}

void AMatchPlayerController::ClientShowOrbPopup_Implementation(float Amount, const FString& Suffix, FLinearColor Color)
{
	if (HUDWidget)
	{
		HUDWidget->ShowOrbPopup(Amount, Suffix, Color);
	}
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

	if (GetWorld()->GetGameState())
	{
		BindMatchEvents(GetWorld()->GetGameState());
	}
	else
	{
		GetWorld()->GameStateSetEvent.AddUObject(this, &AMatchPlayerController::BindMatchEvents);
	}

	SetMenuMode(false);
}

void AMatchPlayerController::BindMatchEvents(AGameStateBase* GameState)
{
	if (AMatchGameState* MatchGameState = Cast<AMatchGameState>(GameState))
	{
		MatchGameState->OnMatchEnded.AddUniqueDynamic(this, &AMatchPlayerController::HandleMatchEnded);
	}
}

bool AMatchPlayerController::IsNetworkedGame() const
{
	return GetNetMode() != NM_Standalone;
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
	// With the crafting menu open, Esc only closes it.
	if (bCraftingMenuOpen)
	{
		CloseCraftingMenu();
		return;
	}

	const AMatchGameState* MatchGameState = AMatchGameState::Get(this);
	if (MatchGameState && MatchGameState->IsMatchOver())
	{
		return;
	}

	// In build mode, Esc only leaves build mode.
	const APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(GetPawn());
	if (PlayerCharacter && PlayerCharacter->GetBuildComponent()->IsInBuildMode())
	{
		PlayerCharacter->GetBuildComponent()->ExitBuildMode();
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
	CloseCraftingMenu();

	if (PauseMenuWidget)
	{
		PauseMenuWidget->RemoveFromParent();
	}

	const AMatchGameState* MatchGameState = AMatchGameState::Get(this);
	EndScreenWidget = CreateWidget<UEndScreenWidget>(this, UEndScreenWidget::StaticClass());
	EndScreenWidget->ShowResult(bVictory,
		MatchGameState ? MatchGameState->GetMatchSeconds() : 0.f,
		MatchGameState ? MatchGameState->GetWavesCleared() : 0,
		MatchGameState ? MatchGameState->GetPointsEarned() : 0);
	EndScreenWidget->AddToViewport(MenuZOrder);
	SetMenuMode(true);
}

void AMatchPlayerController::OpenCraftingMenu(AActor& CraftingTable, ECraftingMenuMode Mode)
{
	APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(GetPawn());
	if (bCraftingMenuOpen || !PlayerCharacter)
	{
		return;
	}
	bCraftingMenuOpen = true;

	if (!CraftingMenuWidget)
	{
		CraftingMenuWidget = CreateWidget<UCraftingMenuWidget>(this, UCraftingMenuWidget::StaticClass());
	}
	CraftingMenuWidget->SetMode(Mode);
	CraftingMenuWidget->AddToViewport(MenuZOrder);

	PlayerCharacter->SetInputBlockedByMenu(true);
	SetIgnoreMoveInput(true);
	SetIgnoreLookInput(true);
	ApplyMenuInput(true);
	if (!IsNetworkedGame())
	{
		UGameplayStatics::SetGlobalTimeDilation(this, CraftingTimeDilation);
	}

	HealthWhileCrafting = PlayerCharacter->GetStatsComponent()->GetCurrentHealth();
	PlayerCharacter->GetStatsComponent()->OnHealthChanged.AddUniqueDynamic(this, &AMatchPlayerController::HandleHealthChangedWhileCrafting);
	OpenCraftingTable = &CraftingTable;
	CraftingTable.OnDestroyed.AddUniqueDynamic(this, &AMatchPlayerController::HandleCraftingTableDestroyed);
}

void AMatchPlayerController::CloseCraftingMenu()
{
	if (!bCraftingMenuOpen)
	{
		return;
	}
	bCraftingMenuOpen = false;

	if (CraftingMenuWidget)
	{
		CraftingMenuWidget->RemoveFromParent();
	}

	SetIgnoreMoveInput(false);
	SetIgnoreLookInput(false);
	ApplyMenuInput(false);
	if (!IsNetworkedGame())
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	}

	if (APlayerCharacter* PlayerCharacter = Cast<APlayerCharacter>(GetPawn()))
	{
		PlayerCharacter->SetInputBlockedByMenu(false);
		PlayerCharacter->GetStatsComponent()->OnHealthChanged.RemoveDynamic(this, &AMatchPlayerController::HandleHealthChangedWhileCrafting);
	}
	if (AActor* CraftingTable = OpenCraftingTable.Get())
	{
		CraftingTable->OnDestroyed.RemoveDynamic(this, &AMatchPlayerController::HandleCraftingTableDestroyed);
	}
	OpenCraftingTable = nullptr;
}

void AMatchPlayerController::HandleHealthChangedWhileCrafting(float CurrentHealth, float MaxHealth)
{
	const bool bTookDamage = CurrentHealth < HealthWhileCrafting;
	HealthWhileCrafting = CurrentHealth;
	if (bTookDamage)
	{
		CloseCraftingMenu();
	}
}

void AMatchPlayerController::HandleCraftingTableDestroyed(AActor* DestroyedActor)
{
	CloseCraftingMenu();
}

void AMatchPlayerController::SetMenuMode(bool bMenuOpen)
{
	if (!IsNetworkedGame())
	{
		SetPause(bMenuOpen);
	}
	ApplyMenuInput(bMenuOpen);
}

void AMatchPlayerController::ApplyMenuInput(bool bMenuOpen)
{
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
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	if (GetNetMode() == NM_ListenServer)
	{
		GetWorld()->ServerTravel(LevelName + TEXT("?listen"));   // everyone comes along
	}
	else if (GetNetMode() != NM_Client)
	{
		UGameplayStatics::OpenLevel(this, FName(*LevelName));
	}
}

void AMatchPlayerController::ReturnToMainMenu()
{
	MapTravel::OpenMainMenu(this);
}
