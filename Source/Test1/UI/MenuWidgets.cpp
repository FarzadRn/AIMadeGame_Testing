#include "UI/MenuWidgets.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/WidgetSwitcher.h"
#include "Player/MatchPlayerController.h"

// --- Pause menu ---

void UPauseMenuWidget::BuildLayout()
{
	UVerticalBox* Box = BuildCenteredMenuLayout();
	PanelSwitcher = WidgetTree->ConstructWidget<UWidgetSwitcher>();
	AddToVerticalBox(Box, PanelSwitcher, HAlign_Center, FMargin(0.f));

	// Main panel.
	UVerticalBox* MainPanel = WidgetTree->ConstructWidget<UVerticalBox>();
	AddToVerticalBox(MainPanel, MakeText(GetWorld()->GetNetMode() == NM_Standalone ? TEXT("PAUSED") : TEXT("MENU"), 40), HAlign_Center, FMargin(0.f, 0.f, 0.f, 24.f));
	UButton* ResumeButton = MakeButton(TEXT("Resume"));
	UButton* RestartButton = MakeButton(TEXT("Restart"));
	UButton* MainMenuButton = MakeButton(TEXT("Main menu"));
	ResumeButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleResumeClicked);
	RestartButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleRestartClicked);
	MainMenuButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleMainMenuClicked);
	for (UButton* Button : {ResumeButton, RestartButton, MainMenuButton})
	{
		// Co-op: only the host restarts the match (for everyone).
		if (Button != RestartButton || GetWorld()->GetNetMode() != NM_Client)
		{
			AddToVerticalBox(MainPanel, MakeSized(Button, 260.f, 48.f), HAlign_Center, FMargin(0.f, 6.f));
		}
	}
	AddToVerticalBox(MainPanel, MakeVolumeRow(), HAlign_Center, FMargin(0.f, 18.f, 0.f, 0.f));

	// Leave confirmation panel.
	UVerticalBox* ConfirmPanel = WidgetTree->ConstructWidget<UVerticalBox>();
	AddToVerticalBox(ConfirmPanel, MakeText(TEXT("Leave match?"), 36), HAlign_Center, FMargin(0.f, 0.f, 0.f, 12.f));
	UTextBlock* Warning = MakeText(TEXT("Your progress in this match will be lost.\nTalent points you've earned are kept."), 18);
	Warning->SetJustification(ETextJustify::Center);
	AddToVerticalBox(ConfirmPanel, Warning, HAlign_Center, FMargin(0.f, 0.f, 0.f, 24.f));
	UButton* LeaveButton = MakeButton(TEXT("Leave"));
	UButton* CancelButton = MakeButton(TEXT("Cancel"));
	LeaveButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleConfirmLeaveClicked);
	CancelButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleCancelLeaveClicked);
	AddToVerticalBox(ConfirmPanel, MakeSized(LeaveButton, 260.f, 48.f), HAlign_Center, FMargin(0.f, 6.f));
	AddToVerticalBox(ConfirmPanel, MakeSized(CancelButton, 260.f, 48.f), HAlign_Center, FMargin(0.f, 6.f));

	PanelSwitcher->AddChild(MainPanel);
	PanelSwitcher->AddChild(ConfirmPanel);
}

void UPauseMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();
	PanelSwitcher->SetActiveWidgetIndex(0);
}

AMatchPlayerController* UPauseMenuWidget::GetMatchController() const
{
	return Cast<AMatchPlayerController>(GetOwningPlayer());
}

void UPauseMenuWidget::AskToLeave(ELeaveAction Action)
{
	PendingLeaveAction = Action;
	PanelSwitcher->SetActiveWidgetIndex(1);
}

void UPauseMenuWidget::HandleResumeClicked()
{
	if (AMatchPlayerController* Controller = GetMatchController())
	{
		Controller->ClosePauseMenu();
	}
}

void UPauseMenuWidget::HandleRestartClicked()
{
	AskToLeave(ELeaveAction::Restart);
}

void UPauseMenuWidget::HandleMainMenuClicked()
{
	AskToLeave(ELeaveAction::MainMenu);
}

void UPauseMenuWidget::HandleCancelLeaveClicked()
{
	PanelSwitcher->SetActiveWidgetIndex(0);
}

void UPauseMenuWidget::HandleConfirmLeaveClicked()
{
	AMatchPlayerController* Controller = GetMatchController();
	if (!Controller)
	{
		return;
	}
	if (PendingLeaveAction == ELeaveAction::Restart)
	{
		Controller->RestartMatch();
	}
	else
	{
		Controller->ReturnToMainMenu();
	}
}

// --- End screen ---

void UEndScreenWidget::BuildLayout()
{
	UVerticalBox* Box = BuildCenteredMenuLayout();

	TitleText = MakeText(TEXT(""), 56);
	DetailsText = MakeText(TEXT(""), 22);
	DetailsText->SetJustification(ETextJustify::Center);
	AddToVerticalBox(Box, TitleText, HAlign_Center, FMargin(0.f, 0.f, 0.f, 16.f));
	AddToVerticalBox(Box, DetailsText, HAlign_Center, FMargin(0.f, 0.f, 0.f, 28.f));

	UButton* ContinueButton = MakeButton(TEXT("Continue"));
	ContinueButton->OnClicked.AddDynamic(this, &UEndScreenWidget::HandleContinueClicked);
	AddToVerticalBox(Box, MakeSized(ContinueButton, 260.f, 48.f), HAlign_Center);
}

void UEndScreenWidget::ShowResult(bool bVictory, float SecondsSurvived, int32 WavesCleared, int32 PointsEarned)
{
	const int32 TotalSeconds = FMath::FloorToInt(SecondsSurvived);
	TitleText->SetText(FText::FromString(bVictory ? TEXT("VICTORY") : TEXT("DEFEAT")));
	TitleText->SetColorAndOpacity(FSlateColor(bVictory ? UIColors::Victory : UIColors::Danger));
	DetailsText->SetText(FText::FromString(FString::Printf(
		TEXT("Time survived: %02d:%02d\nWaves cleared: %d\nTalent points earned: %d"),
		TotalSeconds / 60, TotalSeconds % 60, WavesCleared, PointsEarned)));
}

void UEndScreenWidget::HandleContinueClicked()
{
	if (AMatchPlayerController* Controller = Cast<AMatchPlayerController>(GetOwningPlayer()))
	{
		Controller->ReturnToMainMenu();
	}
}
