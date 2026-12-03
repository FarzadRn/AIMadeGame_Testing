// MainMenuWidget.h
// UMainMenuWidget: the main menu, built in C++ (see Docs/GDD.md, UI screens). Panels:
// - Home: title, unspent talent points, Play solo, Host co-op, Join co-op, Talents, Quit.
// - Class select (after Play solo, every time): Gunner, Mage (locked until its talent node is bought), Back. Picking a class
//   stores it in UMetaProgressionSubsystem and opens level select.
// - Level select: one card per visible DT_Levels row (image, name, best wave, Play or the
//   unlock rule). Rebuilt each time it opens. Back returns to class select.
//   Host co-op opens it too: its Host buttons create the co-op game and open the lobby (the class
//   is picked there). Back then returns home.
// - Join co-op: the games UCoopSessionSubsystem finds (host, level, players, Friend, Join or Full),
//   Refresh, Back. Steam invites join without this screen.
// Session errors ("That game is full.") show at the bottom of every panel.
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
	virtual void NativeDestruct() override;

private:
	UWidget* BuildHomePanel();
	UWidget* BuildClassPanel();
	UWidget* BuildLevelPanel();
	UWidget* BuildJoinPanel();
	void ShowLevelSelect(bool bForHosting);
	void RebuildLevelCards();
	UWidget* MakeLevelCard(FName LevelId);
	void ShowPanel(UWidget* Panel);

	UFUNCTION()
	void RefreshPoints();

	UFUNCTION() void HandlePlayClicked();
	UFUNCTION() void HandleHostClicked();
	UFUNCTION() void HandleJoinClicked();
	UFUNCTION() void HandleRefreshClicked();
	/** Shared by all Join buttons of the game list; finds the one under the mouse (or focused). */
	UFUNCTION() void HandleJoinRowClicked();
	void HandleLobbiesFound(const TArray<struct FCoopLobbyInfo>& Lobbies);
	void HandleSessionMessage(const FString& Message);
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
	UPROPERTY(Transient) TObjectPtr<UTextBlock> LevelTitleText;
	UPROPERTY(Transient) TObjectPtr<UWidget> JoinPanel;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> JoinList;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> JoinStatusText;
	UPROPERTY(Transient) TMap<TObjectPtr<UButton>, int32> JoinButtons;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MessageText;

	/** Level select was opened by Host co-op. */
	bool bHostingCoop = false;
};
