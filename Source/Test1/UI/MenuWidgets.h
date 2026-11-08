// MenuWidgets.h
// In-match menus built in C++ (no WBP assets). Both talk to AMatchPlayerController.
//
// - UPauseMenuWidget (Esc): Resume, Restart, Main menu. Restart and Main menu first ask
//   "Leave match?": the match's progress is lost, earned talent points are kept.
// - UEndScreenWidget (match over): Victory/Defeat, time survived, waves cleared, points earned,
//   Continue (back to the main menu).

#pragma once

#include "CoreMinimal.h"
#include "UI/CodeBuiltWidget.h"
#include "MenuWidgets.generated.h"

class AMatchPlayerController;
class UWidgetSwitcher;

UCLASS()
class TEST1_API UPauseMenuWidget : public UCodeBuiltWidget
{
	GENERATED_BODY()

protected:
	virtual void BuildLayout() override;
	virtual void NativeConstruct() override;

private:
	enum class ELeaveAction : uint8 { Restart, MainMenu };

	AMatchPlayerController* GetMatchController() const;
	void AskToLeave(ELeaveAction Action);

	UFUNCTION() void HandleResumeClicked();
	UFUNCTION() void HandleRestartClicked();
	UFUNCTION() void HandleMainMenuClicked();
	UFUNCTION() void HandleConfirmLeaveClicked();
	UFUNCTION() void HandleCancelLeaveClicked();

	UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> PanelSwitcher;

	ELeaveAction PendingLeaveAction = ELeaveAction::MainMenu;
};

UCLASS()
class TEST1_API UEndScreenWidget : public UCodeBuiltWidget
{
	GENERATED_BODY()

public:
	void ShowResult(bool bVictory, float SecondsSurvived, int32 WavesCleared, int32 PointsEarned);

protected:
	virtual void BuildLayout() override;

private:
	UFUNCTION()
	void HandleContinueClicked();

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> TitleText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> DetailsText;
};
