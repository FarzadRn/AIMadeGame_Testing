// MatchPlayerController.h
// AMatchPlayerController: owns the match UI and the menu flow.
//
// - Creates the HUD (UMatchHUDWidget) and drives its per-frame update.
// - Esc toggles the pause menu (UPauseMenuWidget). The binding is created in code (no input asset).
//   In the editor Esc also stops Play-In-Editor, so "]" is a temporary debug key (removed in Phase 10).
// - When the match ends: pauses the game and shows the end screen (UEndScreenWidget).
// - Menus pause the game, show the cursor and hide the crosshair.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "MatchPlayerController.generated.h"

class UEndScreenWidget;
class UInputAction;
class UInputMappingContext;
class UMatchHUDWidget;
class UPauseMenuWidget;

UCLASS()
class TEST1_API AMatchPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AMatchPlayerController();

	virtual void Tick(float DeltaSeconds) override;

	void OpenPauseMenu();
	void ClosePauseMenu();
	/** Reloads the current match level (the class pick and talents carry over). */
	void RestartMatch();
	void ReturnToMainMenu();

	UMatchHUDWidget* GetHUDWidget() const { return HUDWidget; }

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

private:
	void CreateMenuInput();
	void TogglePauseMenu();
	void SetMenuMode(bool bMenuOpen);

	UFUNCTION()
	void HandleMatchEnded(bool bVictory);

	UPROPERTY(Transient)
	TObjectPtr<UMatchHUDWidget> HUDWidget;

	UPROPERTY(Transient)
	TObjectPtr<UPauseMenuWidget> PauseMenuWidget;

	UPROPERTY(Transient)
	TObjectPtr<UEndScreenWidget> EndScreenWidget;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PauseAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MenuMappingContext;
};
