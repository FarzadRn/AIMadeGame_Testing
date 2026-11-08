// MainMenuWidget.h
// UMainMenuWidget: the main menu, built in C++ (see Docs/GDD.md, UI screens). Three panels:
// - Home: title, unspent talent points, Play, Talents, Quit.
// - Class select (after Play, every time): Gunner, Mage (coming soon), Back. Picking a class
//   stores it in UMetaProgressionSubsystem and opens the match map.
// - Talents: UTalentTreeWidget.

#pragma once

#include "CoreMinimal.h"
#include "UI/CodeBuiltWidget.h"
#include "MainMenuWidget.generated.h"

class UTalentTreeWidget;
class UWidgetSwitcher;

UCLASS()
class TEST1_API UMainMenuWidget : public UCodeBuiltWidget
{
	GENERATED_BODY()

protected:
	virtual void BuildLayout() override;
	virtual void NativeConstruct() override;

private:
	UWidget* BuildHomePanel();
	UWidget* BuildClassPanel();
	void ShowPanel(UWidget* Panel);

	UFUNCTION()
	void RefreshPoints();

	UFUNCTION() void HandlePlayClicked();
	UFUNCTION() void HandleTalentsClicked();
	UFUNCTION() void HandleQuitClicked();
	UFUNCTION() void HandleGunnerClicked();
	UFUNCTION() void HandleBackClicked();

	UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> PanelSwitcher;
	UPROPERTY(Transient) TObjectPtr<UWidget> HomePanel;
	UPROPERTY(Transient) TObjectPtr<UWidget> ClassPanel;
	UPROPERTY(Transient) TObjectPtr<UTalentTreeWidget> TalentPanel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PointsText;
};
