#include "UI/MainMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Common/MapTravel.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Border.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/GameInstance.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Meta/MetaProgressionSubsystem.h"
#include "Engine/DataTable.h"
#include "Engine/Texture2D.h"
#include "UI/TalentTreeWidget.h"

namespace
{
	const FLinearColor MenuBackground(0.06f, 0.06f, 0.07f);
	const FLinearColor PointsColor(1.f, 0.78f, 0.1f);
	const FLinearColor CardColor(0.13f, 0.13f, 0.15f);
	const FLinearColor LockedCardColor(0.09f, 0.09f, 0.1f);
	const FLinearColor LevelCardMutedText(0.6f, 0.6f, 0.62f);
	const FLinearColor PreviewPlaceholder(0.25f, 0.2f, 0.12f);
	const FVector2D LevelCardSize(300.f, 330.f);
}

void UMainMenuWidget::BuildLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;
	AddStretched(Root, MakeImage(MenuBackground));

	PanelSwitcher = WidgetTree->ConstructWidget<UWidgetSwitcher>();
	AddStretched(Root, PanelSwitcher);

	HomePanel = BuildHomePanel();
	ClassPanel = BuildClassPanel();
	LevelPanel = BuildLevelPanel();
	TalentPanel = CreateWidget<UTalentTreeWidget>(this, UTalentTreeWidget::StaticClass());
	TalentPanel->OnBackRequested.AddUObject(this, &UMainMenuWidget::HandleBackClicked);

	PanelSwitcher->AddChild(HomePanel);
	PanelSwitcher->AddChild(ClassPanel);
	PanelSwitcher->AddChild(LevelPanel);
	PanelSwitcher->AddChild(TalentPanel);
}

UWidget* UMainMenuWidget::BuildHomePanel()
{
	UCanvasPanel* Panel = WidgetTree->ConstructWidget<UCanvasPanel>();
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	AddToCanvas(Panel, Box, FAnchors(0.5f), FVector2D(0.5f), FVector2D::ZeroVector);

	AddToVerticalBox(Box, MakeText(TEXT("Dwarven Ruins Survival"), 48), HAlign_Center, FMargin(0.f, 0.f, 0.f, 8.f));
	PointsText = MakeText(TEXT(""), 20, PointsColor);
	AddToVerticalBox(Box, PointsText, HAlign_Center, FMargin(0.f, 0.f, 0.f, 32.f));

	UButton* PlayButton = MakeButton(TEXT("Play"));
	UButton* TalentsButton = MakeButton(TEXT("Talents"));
	UButton* QuitButton = MakeButton(TEXT("Quit"));
	PlayButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandlePlayClicked);
	TalentsButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleTalentsClicked);
	QuitButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleQuitClicked);
	for (UButton* Button : {PlayButton, TalentsButton, QuitButton})
	{
		AddToVerticalBox(Box, MakeSized(Button, 280.f, 52.f), HAlign_Center, FMargin(0.f, 6.f));
	}
	AddToVerticalBox(Box, MakeVolumeRow(), HAlign_Center, FMargin(0.f, 20.f, 0.f, 0.f));
	return Panel;
}

UWidget* UMainMenuWidget::BuildClassPanel()
{
	UCanvasPanel* Panel = WidgetTree->ConstructWidget<UCanvasPanel>();
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	AddToCanvas(Panel, Box, FAnchors(0.5f), FVector2D(0.5f), FVector2D::ZeroVector);

	AddToVerticalBox(Box, MakeText(TEXT("Choose your class"), 36), HAlign_Center, FMargin(0.f, 0.f, 0.f, 28.f));

	UButton* GunnerButton = MakeButton(TEXT("Gunner"));
	GunnerButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleGunnerClicked);
	AddToVerticalBox(Box, MakeSized(GunnerButton, 280.f, 52.f), HAlign_Center, FMargin(0.f, 6.f));

	MageButton = MakeButton(TEXT("Mage"));
	MageButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleMageClicked);
	AddToVerticalBox(Box, MakeSized(MageButton, 280.f, 52.f), HAlign_Center, FMargin(0.f, 6.f));

	UButton* BackButton = MakeButton(TEXT("Back"));
	BackButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleBackClicked);
	AddToVerticalBox(Box, MakeSized(BackButton, 200.f, 44.f), HAlign_Center, FMargin(0.f, 28.f, 0.f, 0.f));
	return Panel;
}

void UMainMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UMetaProgressionSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>())
	{
		Meta->OnChanged.AddUniqueDynamic(this, &UMainMenuWidget::RefreshPoints);
	}
	RefreshPoints();
	ShowPanel(HomePanel);
}

void UMainMenuWidget::RefreshPoints()
{
	const UMetaProgressionSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>();
	PointsText->SetText(FText::FromString(FString::Printf(TEXT("Talent points: %d"), Meta ? Meta->GetUnspentPoints() : 0)));

	const bool bMageUnlocked = Meta && Meta->IsClassUnlocked(ETalentBranch::Mage);
	MageButton->SetIsEnabled(bMageUnlocked);
	if (UTextBlock* Label = Cast<UTextBlock>(MageButton->GetChildAt(0)))
	{
		Label->SetText(FText::FromString(bMageUnlocked ? TEXT("Mage") : TEXT("Mage (unlock in Talents)")));
	}
}

void UMainMenuWidget::ShowPanel(UWidget* Panel)
{
	PanelSwitcher->SetActiveWidget(Panel);
}

void UMainMenuWidget::HandlePlayClicked()
{
	ShowPanel(ClassPanel);
}

void UMainMenuWidget::HandleTalentsClicked()
{
	ShowPanel(TalentPanel);
}

void UMainMenuWidget::HandleBackClicked()
{
	ShowPanel(HomePanel);
}

void UMainMenuWidget::HandleGunnerClicked()
{
	StartClassSelected(ETalentBranch::Gunner);
}

void UMainMenuWidget::HandleMageClicked()
{
	StartClassSelected(ETalentBranch::Mage);
}

void UMainMenuWidget::StartClassSelected(ETalentBranch ClassBranch)
{
	if (UMetaProgressionSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>())
	{
		Meta->SetSelectedClass(ClassBranch);
	}
	RebuildLevelCards();
	ShowPanel(LevelPanel);
}

void UMainMenuWidget::HandleQuitClicked()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

// --- Level select ---

UWidget* UMainMenuWidget::BuildLevelPanel()
{
	UCanvasPanel* Panel = WidgetTree->ConstructWidget<UCanvasPanel>();
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	AddToCanvas(Panel, Box, FAnchors(0.5f), FVector2D(0.5f), FVector2D::ZeroVector);

	AddToVerticalBox(Box, MakeText(TEXT("Choose a level"), 36), HAlign_Center, FMargin(0.f, 0.f, 0.f, 28.f));
	LevelCardRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	AddToVerticalBox(Box, LevelCardRow, HAlign_Center);

	UButton* BackButton = MakeButton(TEXT("Back"));
	BackButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleBackToClassClicked);
	AddToVerticalBox(Box, MakeSized(BackButton, 200.f, 44.f), HAlign_Center, FMargin(0.f, 28.f, 0.f, 0.f));
	return Panel;
}

void UMainMenuWidget::RebuildLevelCards()
{
	LevelCardRow->ClearChildren();
	LevelPlayButtons.Reset();

	const UMetaProgressionSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>();
	const TArray<FName> Levels = Meta ? Meta->GetVisibleLevels() : TArray<FName>();
	if (Levels.IsEmpty())
	{
		LevelCardRow->AddChildToHorizontalBox(MakeText(TEXT("No levels: set Project Settings > Test1 > Level Table (DT_Levels)."), 18, UIColors::Danger));
		return;
	}
	for (const FName& LevelId : Levels)
	{
		UHorizontalBoxSlot* CardSlot = LevelCardRow->AddChildToHorizontalBox(MakeLevelCard(LevelId));
		CardSlot->SetPadding(FMargin(8.f, 0.f));
	}
}

UWidget* UMainMenuWidget::MakeLevelCard(FName LevelId)
{
	const UMetaProgressionSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>();
	const FLevelRow* Row = Meta->GetLevelTable()->FindRow<FLevelRow>(LevelId, TEXT("MakeLevelCard"));
	const bool bUnlocked = Meta->IsLevelUnlocked(LevelId);

	UBorder* Card = WidgetTree->ConstructWidget<UBorder>();
	Card->SetBrushColor(bUnlocked ? CardColor : LockedCardColor);
	Card->SetPadding(FMargin(14.f));
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	Card->SetContent(Box);

	// Preview image, or a plain placeholder (dimmed when locked).
	UImage* Preview = MakeImage(PreviewPlaceholder);
	if (UTexture2D* Texture = Row->PreviewImage.LoadSynchronous())
	{
		Preview->SetBrushFromTexture(Texture);
		Preview->SetColorAndOpacity(FLinearColor::White);
	}
	if (!bUnlocked)
	{
		Preview->SetColorAndOpacity(Preview->GetColorAndOpacity() * FLinearColor(0.35f, 0.35f, 0.35f, 1.f));
	}
	AddToVerticalBox(Box, MakeSized(Preview, LevelCardSize.X - 28.f, 150.f), HAlign_Center, FMargin(0.f, 0.f, 0.f, 10.f));

	const int32 LevelNumber = Meta->GetVisibleLevels().IndexOfByKey(LevelId) + 1;
	const FString Title = FString::Printf(TEXT("%d. %s"), LevelNumber, *Row->DisplayName.ToString());
	AddToVerticalBox(Box, MakeText(Title, 22, bUnlocked ? UIColors::Text : LevelCardMutedText), HAlign_Left);

	if (bUnlocked)
	{
		const int32 BestWave = Meta->GetBestWaveReached(LevelId);
		const FString Best = BestWave > 0 ? FString::Printf(TEXT("Best: reached wave %d"), BestWave) : FString(TEXT("Not played yet"));
		AddToVerticalBox(Box, MakeText(Best, 14, LevelCardMutedText), HAlign_Left, FMargin(0.f, 2.f, 0.f, 14.f));

		UButton* PlayButton = MakeButton(TEXT("Play"));
		PlayButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleLevelPlayClicked);
		LevelPlayButtons.Add(PlayButton, LevelId);
		AddToVerticalBox(Box, MakeSized(PlayButton, LevelCardSize.X - 28.f, 44.f), HAlign_Center);
	}
	else
	{
		// Locked: show the rule set on the previous level.
		const FName PreviousId = Meta->GetPreviousLevel(LevelId);
		const FLevelRow* PreviousRow = Meta->GetLevelTable()->FindRow<FLevelRow>(PreviousId, TEXT("MakeLevelCard"), false);
		const FString Rule = PreviousRow
			? FString::Printf(TEXT("Locked: reach wave %d in %s\n(best so far: wave %d)"), PreviousRow->WaveToUnlockNext,
				*PreviousRow->DisplayName.ToString(), Meta->GetBestWaveReached(PreviousId))
			: FString(TEXT("Locked"));
		UTextBlock* RuleText = MakeText(Rule, 14, LevelCardMutedText);
		RuleText->SetAutoWrapText(true);
		AddToVerticalBox(Box, RuleText, HAlign_Left, FMargin(0.f, 2.f, 0.f, 0.f));
	}
	return MakeSized(Card, LevelCardSize.X, LevelCardSize.Y);
}

void UMainMenuWidget::HandleLevelPlayClicked()
{
	for (const TPair<TObjectPtr<UButton>, FName>& Entry : LevelPlayButtons)
	{
		if (Entry.Key->IsHovered() || Entry.Key->HasKeyboardFocus())
		{
			const UMetaProgressionSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>();
			const FLevelRow* Row = Meta->GetLevelTable()->FindRow<FLevelRow>(Entry.Value, TEXT("HandleLevelPlayClicked"));
			MapTravel::OpenMatch(this, Row->Map);
			return;
		}
	}
}

void UMainMenuWidget::HandleBackToClassClicked()
{
	ShowPanel(ClassPanel);
}
