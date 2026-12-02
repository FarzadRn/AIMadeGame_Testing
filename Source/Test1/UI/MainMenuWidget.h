// MainMenuWidget.h
// UMainMenuWidget: the main menu, built in C++ (see Docs/GDD.md, UI screens). Three panels:
// - Home: title, unspent talent points, Play, Talents, Quit.
// - Class select (after Play, every time): Gunner, Mage (locked until its talent node is bought), Back. Picking a class
//   stores it in UMetaProgressionSubsystem and opens level select.
// - Level select: one card per visible DT_Levels row (image, name, best wave, Play or the
//   unlock rule). Rebuilt each time it opens. Back returns to class select.
// - Talents: UTalentTreeWidget.

#pragma once

#include "CoreMinimal.h"
#include "UI/CodeBuiltWidget.h"
#include "Meta/TalentTypes.h"
#include "MainMenuWidget.generated.h"

class UHorizontalBox;
class UTalentTreeWidget;
class UWidgetSwitcher;

UCLASS()
class TEST1_API UMainMenuWidget : public UCodeBuiltWidget
{
	GENERATED_BODY()

public:
	/** Shows the talent screen (Talents button; also the Test1.ShowTalents cheat for screenshots). */
	UFUNCTION() void HandleTalentsClicked();

protected:
	virtual void BuildLayout() override;
	virtual void NativeConstruct() override;

private:
	UWidget* BuildHomePanel();
	UWidget* BuildClassPanel();
	UWidget* BuildLevelPanel();
	void RebuildLevelCards();
	UWidget* MakeLevelCard(FName LevelId);
	void ShowPanel(UWidget* Panel);

	UFUNCTION()
	void RefreshPoints();

	UFUNCTION() void HandlePlayClicked();
	UFUNCTION() void HandleQuitClicked();
	UFUNCTION() void HandleGunnerClicked();
	UFUNCTION() void HandleMageClicked();
	void StartClassSelected(ETalentBranch ClassBranch);
	UFUNCTION() void HandleBackClicked();
	UFUNCTION() void HandleBackToClassClicked();
	/** Shared by all level Play buttons; finds the one under the mouse (or focused). */
	UFUNCTION() void HandleLevelPlayClicked();

	UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> PanelSwitcher;
	UPROPERTY(Transient) TObjectPtr<UWidget> HomePanel;
	UPROPERTY(Transient) TObjectPtr<UWidget> ClassPanel;
	UPROPERTY(Transient) TObjectPtr<UWidget> LevelPanel;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> LevelCardRow;
	UPROPERTY(Transient) TMap<TObjectPtr<UButton>, FName> LevelPlayButtons;
	UPROPERTY(Transient) TObjectPtr<UTalentTreeWidget> TalentPanel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PointsText;
	UPROPERTY(Transient) TObjectPtr<UButton> MageButton;
};
