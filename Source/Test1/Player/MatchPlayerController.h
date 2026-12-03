// MatchPlayerController.h
// AMatchPlayerController: owns the match UI and the menu flow.
//
// - Creates the HUD (UMatchHUDWidget) and drives its per-frame update.
// - Esc toggles the pause menu (UPauseMenuWidget). The binding is created in code (no input asset).
//   In Play-In-Editor Esc stops the session; test the pause menu in Standalone Game, or change the
//   editor's "Stop" shortcut (Editor Preferences > Keyboard Shortcuts).
// - When the match ends: pauses the game and shows the end screen (UEndScreenWidget).
// - Pause menu and end screen stop time completely; the crafting menu slows it to 0.2x and closes
//   on E, Esc, taking damage or its table being destroyed.
// - Co-op: menus never pause or slow the game (other players keep playing). Match events come from
//   AMatchGameState, so every player gets the end screen. Only the host can restart (everyone
//   travels with them); a client's pause menu has no Restart.
// - Menus show the cursor and hide the crosshair.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Items/CraftingComponent.h"
#include "MatchPlayerController.generated.h"

class AGameStateBase;
class UCraftingMenuWidget;
class UEndScreenWidget;
class UInputAction;
class UInputMappingContext;
class UMatchHUDWidget;
class UNetRelayComponent;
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
	/** Slows time and shows the crafting menu for this table (or the Defense workshop's version). */
	void OpenCraftingMenu(AActor& CraftingTable, ECraftingMenuMode Mode = ECraftingMenuMode::CraftingTable);
	void CloseCraftingMenu();
	bool IsCraftingMenuOpen() const { return bCraftingMenuOpen; }

	/** Reloads the current match level (the class pick and talents carry over). */
	void RestartMatch();
	void ReturnToMainMenu();

	UMatchHUDWidget* GetHUDWidget() const { return HUDWidget; }

	// --- HUD messages from the server (run locally for the host and in solo) ---

	UFUNCTION(Client, Reliable)
	void ClientShowMessage(const FString& Message);

	/** "+n" above a resource generator. */
	UFUNCTION(Client, Unreliable)
	void ClientShowWorldGain(AActor* Source, FGameplayTag ResourceTag, float Amount);

	UFUNCTION(Client, Unreliable)
	void ClientShowOrbPopup(float Amount, const FString& Suffix, FLinearColor Color);

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;

private:
	/** Co-op: the server sends this player's sounds, effects and shot visuals through it. */
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UNetRelayComponent> NetRelay;

	void CreateMenuInput();
	void TogglePauseMenu();
	/** Pause menu and end screen: stops time and applies menu input. */
	void SetMenuMode(bool bMenuOpen);

	/** Cursor, crosshair and input mode for any menu, without touching time. */
	void ApplyMenuInput(bool bMenuOpen);

	UFUNCTION()
	void HandleHealthChangedWhileCrafting(float CurrentHealth, float MaxHealth);

	UFUNCTION()
	void HandleCraftingTableDestroyed(AActor* DestroyedActor);

	UFUNCTION()
	void HandleMatchEnded(bool bVictory);

	/** Listens to the match events once the game state exists (on a client it can come later). */
	void BindMatchEvents(AGameStateBase* GameState);

	/** True when this game is shared with others (listen server or client): menus don't stop time. */
	bool IsNetworkedGame() const;

	UPROPERTY(Transient)
	TObjectPtr<UMatchHUDWidget> HUDWidget;

	UPROPERTY(Transient)
	TObjectPtr<UPauseMenuWidget> PauseMenuWidget;

	UPROPERTY(Transient)
	TObjectPtr<UEndScreenWidget> EndScreenWidget;

	UPROPERTY(Transient)
	TObjectPtr<UCraftingMenuWidget> CraftingMenuWidget;

	bool bCraftingMenuOpen = false;
	float HealthWhileCrafting = 0.f;
	TWeakObjectPtr<AActor> OpenCraftingTable;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PauseAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MenuMappingContext;
};
