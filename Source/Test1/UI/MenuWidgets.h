// MenuWidgets.h
// Full-screen menus built in C++ (no WBP assets). Both talk to AMatchPlayerController.
//
// - UPauseMenuWidget (Esc): Resume, Restart, Quit.
// - UEndScreenWidget (match over): Victory/Defeat, time survived, waves cleared, points earned,
//   Continue. Continue restarts the level until the main menu exists (Phase 6).

#pragma once

#include "CoreMinimal.h"
#include "UI/CodeBuiltWidget.h"
#include "MenuWidgets.generated.h"

class AMatchPlayerController;

UCLASS()
class TEST1_API UPauseMenuWidget : public UCodeBuiltWidget
{
	GENERATED_BODY()

protected:
	virtual void BuildLayout() override;

private:
	AMatchPlayerController* GetMatchController() const;

	UFUNCTION()
	void HandleResumeClicked();

	UFUNCTION()
	void HandleRestartClicked();

	UFUNCTION()
	void HandleQuitClicked();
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
