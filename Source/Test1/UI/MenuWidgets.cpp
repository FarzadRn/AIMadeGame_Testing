#include "UI/MenuWidgets.h"

#include "Components/Button.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/SizeBox.h"
#include "Player/MatchPlayerController.h"

// --- Pause menu ---

void UPauseMenuWidget::BuildLayout()
{
	UVerticalBox* Box = BuildCenteredMenuLayout();
	AddToVerticalBox(Box, MakeText(TEXT("PAUSED"), 40), HAlign_Center, FMargin(0.f, 0.f, 0.f, 24.f));

	UButton* ResumeButton = MakeButton(TEXT("Resume"));
	UButton* RestartButton = MakeButton(TEXT("Restart"));
	UButton* QuitButton = MakeButton(TEXT("Quit"));
	ResumeButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleResumeClicked);
	RestartButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleRestartClicked);
	QuitButton->OnClicked.AddDynamic(this, &UPauseMenuWidget::HandleQuitClicked);

	for (UButton* Button : {ResumeButton, RestartButton, QuitButton})
	{
		AddToVerticalBox(Box, MakeSized(Button, 260.f, 48.f), HAlign_Center, FMargin(0.f, 6.f));
	}
}

AMatchPlayerController* UPauseMenuWidget::GetMatchController() const
{
	return Cast<AMatchPlayerController>(GetOwningPlayer());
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
	if (AMatchPlayerController* Controller = GetMatchController())
	{
		Controller->RestartMatch();
	}
}

void UPauseMenuWidget::HandleQuitClicked()
{
	if (AMatchPlayerController* Controller = GetMatchController())
	{
		Controller->QuitGame();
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
		Controller->RestartMatch();
	}
}
