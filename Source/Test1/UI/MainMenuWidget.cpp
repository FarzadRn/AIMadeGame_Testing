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
#include "Online/CoopSessionSubsystem.h"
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
	const FLinearColor FriendColor(1.f, 0.78f, 0.1f);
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
	JoinPanel = BuildJoinPanel();
	TalentPanel = CreateWidget<UTalentTreeWidget>(this, UTalentTreeWidget::StaticClass());
	TalentPanel->OnBackRequested.AddUObject(this, &UMainMenuWidget::HandleBackClicked);

	PanelSwitcher->AddChild(HomePanel);
	PanelSwitcher->AddChild(ClassPanel);
	PanelSwitcher->AddChild(LevelPanel);
	PanelSwitcher->AddChild(TalentPanel);
	PanelSwitcher->AddChild(JoinPanel);

	MessageText = MakeText(TEXT(""), 18, PointsColor);
	AddToCanvas(Root, MessageText, FAnchors(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -40.f));
}

UWidget* UMainMenuWidget::BuildHomePanel()
{
	UCanvasPanel* Panel = WidgetTree->ConstructWidget<UCanvasPanel>();
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	AddToCanvas(Panel, Box, FAnchors(0.5f), FVector2D(0.5f), FVector2D::ZeroVector);

	AddToVerticalBox(Box, MakeText(TEXT("Dwarven Ruins Survival"), 48), HAlign_Center, FMargin(0.f, 0.f, 0.f, 8.f));
	PointsText = MakeText(TEXT(""), 20, PointsColor);
	AddToVerticalBox(Box, PointsText, HAlign_Center, FMargin(0.f, 0.f, 0.f, 32.f));

	UButton* PlayButton = MakeButton(TEXT("Play solo"));
	UButton* HostButton = MakeButton(TEXT("Host co-op"));
	UButton* JoinButton = MakeButton(TEXT("Join co-op"));
	UButton* TalentsButton = MakeButton(TEXT("Talents"));
	UButton* QuitButton = MakeButton(TEXT("Quit"));
	PlayButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandlePlayClicked);
	HostButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleHostClicked);
	JoinButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleJoinClicked);
	TalentsButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleTalentsClicked);
	QuitButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleQuitClicked);
	for (UButton* Button : {PlayButton, HostButton, JoinButton, TalentsButton, QuitButton})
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
	if (UCoopSessionSubsystem* Sessions = UCoopSessionSubsystem::Get(this))
	{
		Sessions->OnLobbiesFound.AddUObject(this, &UMainMenuWidget::HandleLobbiesFound);
		Sessions->OnMessage.AddUObject(this, &UMainMenuWidget::HandleSessionMessage);
	}
	ShowPanel(HomePanel);
}

void UMainMenuWidget::NativeDestruct()
{
	if (UCoopSessionSubsystem* Sessions = UCoopSessionSubsystem::Get(this))
	{
		Sessions->OnLobbiesFound.RemoveAll(this);
		Sessions->OnMessage.RemoveAll(this);
	}
	Super::NativeDestruct();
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
	MessageText->SetText(FText::GetEmpty());
	PanelSwitcher->SetActiveWidget(Panel);
}

void UMainMenuWidget::HandleSessionMessage(const FString& Message)
{
	MessageText->SetText(FText::FromString(Message));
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
	ShowLevelSelect(false);
}

void UMainMenuWidget::HandleHostClicked()
{
	ShowLevelSelect(true);
}

void UMainMenuWidget::ShowLevelSelect(bool bForHosting)
{
	bHostingCoop = bForHosting;
	LevelTitleText->SetText(FText::FromString(bForHosting ? TEXT("Host co-op: choose a level") : TEXT("Choose a level")));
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

	LevelTitleText = MakeText(TEXT("Choose a level"), 36);
	AddToVerticalBox(Box, LevelTitleText, HAlign_Center, FMargin(0.f, 0.f, 0.f, 28.f));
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

		UButton* PlayButton = MakeButton(bHostingCoop ? TEXT("Host") : TEXT("Play"));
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
			if (bHostingCoop)
			{
				if (UCoopSessionSubsystem* Sessions = UCoopSessionSubsystem::Get(this))
				{
					HandleSessionMessage(TEXT("Creating the game..."));
					Sessions->HostLobby(Entry.Value);
				}
				return;
			}
			const UMetaProgressionSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>();
			const FLevelRow* Row = Meta->GetLevelTable()->FindRow<FLevelRow>(Entry.Value, TEXT("HandleLevelPlayClicked"));
			MapTravel::OpenMatch(this, Row->Map);
			return;
		}
	}
}

void UMainMenuWidget::HandleBackToClassClicked()
{
	ShowPanel(bHostingCoop ? HomePanel : ClassPanel);
}

// --- Join co-op ---

UWidget* UMainMenuWidget::BuildJoinPanel()
{
	UCanvasPanel* Panel = WidgetTree->ConstructWidget<UCanvasPanel>();
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	AddToCanvas(Panel, Box, FAnchors(0.5f), FVector2D(0.5f), FVector2D::ZeroVector);

	AddToVerticalBox(Box, MakeText(TEXT("Join co-op"), 36), HAlign_Center, FMargin(0.f, 0.f, 0.f, 8.f));
	JoinStatusText = MakeText(TEXT(""), 18, LevelCardMutedText);
	AddToVerticalBox(Box, JoinStatusText, HAlign_Center, FMargin(0.f, 0.f, 0.f, 16.f));
	JoinList = WidgetTree->ConstructWidget<UVerticalBox>();
	AddToVerticalBox(Box, JoinList, HAlign_Center);

	UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>();
	UButton* RefreshButton = MakeButton(TEXT("Refresh"));
	UButton* BackButton = MakeButton(TEXT("Back"));
	RefreshButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleRefreshClicked);
	BackButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleBackClicked);
	Buttons->AddChildToHorizontalBox(MakeSized(RefreshButton, 200.f, 44.f))->SetPadding(FMargin(6.f, 0.f));
	Buttons->AddChildToHorizontalBox(MakeSized(BackButton, 200.f, 44.f))->SetPadding(FMargin(6.f, 0.f));
	AddToVerticalBox(Box, Buttons, HAlign_Center, FMargin(0.f, 24.f, 0.f, 0.f));
	return Panel;
}

void UMainMenuWidget::HandleJoinClicked()
{
	ShowPanel(JoinPanel);
	HandleRefreshClicked();
}

void UMainMenuWidget::HandleRefreshClicked()
{
	UCoopSessionSubsystem* Sessions = UCoopSessionSubsystem::Get(this);
	if (Sessions && !Sessions->IsSearching())
	{
		JoinList->ClearChildren();
		JoinButtons.Reset();
		JoinStatusText->SetText(FText::FromString(TEXT("Searching...")));
		Sessions->FindLobbies();
	}
}

void UMainMenuWidget::HandleLobbiesFound(const TArray<FCoopLobbyInfo>& Lobbies)
{
	JoinList->ClearChildren();
	JoinButtons.Reset();
	JoinStatusText->SetText(FText::FromString(Lobbies.IsEmpty() ? TEXT("No games found. Ask a friend to host, or invite you through Steam.")
		: TEXT("Pick a game to join")));

	for (int32 Index = 0; Index < Lobbies.Num(); ++Index)
	{
		const FCoopLobbyInfo& Lobby = Lobbies[Index];
		UBorder* Card = WidgetTree->ConstructWidget<UBorder>();
		Card->SetBrushColor(CardColor);
		Card->SetPadding(FMargin(14.f, 6.f));
		UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
		Card->SetContent(Line);

		const FString HostName = Lobby.HostName.IsEmpty() ? FString(TEXT("Host")) : Lobby.HostName;
		Line->AddChildToHorizontalBox(MakeSized(MakeText(FString::Printf(TEXT("%s's game"), *HostName), 20), 280.f, 40.f))->SetVerticalAlignment(VAlign_Center);
		Line->AddChildToHorizontalBox(MakeSized(MakeText(Lobby.LevelName, 18, LevelCardMutedText), 180.f, 40.f))->SetVerticalAlignment(VAlign_Center);
		Line->AddChildToHorizontalBox(MakeSized(MakeText(FString::Printf(TEXT("%d/%d"), Lobby.PlayerCount, Lobby.MaxPlayers), 18), 70.f, 40.f))->SetVerticalAlignment(VAlign_Center);
		Line->AddChildToHorizontalBox(MakeSized(MakeText(Lobby.bFriend ? TEXT("Friend") : TEXT(""), 16, FriendColor), 80.f, 40.f))->SetVerticalAlignment(VAlign_Center);
		if (Lobby.IsFull())
		{
			Line->AddChildToHorizontalBox(MakeSized(MakeText(TEXT("Full"), 18, LevelCardMutedText), 120.f, 40.f));
		}
		else
		{
			UButton* JoinButton = MakeButton(TEXT("Join"));
			JoinButton->OnClicked.AddDynamic(this, &UMainMenuWidget::HandleJoinRowClicked);
			JoinButtons.Add(JoinButton, Index);
			Line->AddChildToHorizontalBox(MakeSized(JoinButton, 120.f, 40.f));
		}
		AddToVerticalBox(JoinList, Card, HAlign_Center, FMargin(0.f, 3.f));
	}
}

void UMainMenuWidget::HandleJoinRowClicked()
{
	for (const TPair<TObjectPtr<UButton>, int32>& Entry : JoinButtons)
	{
		if (Entry.Key->IsHovered() || Entry.Key->HasKeyboardFocus())
		{
			if (UCoopSessionSubsystem* Sessions = UCoopSessionSubsystem::Get(this))
			{
				HandleSessionMessage(TEXT("Joining..."));
				Sessions->JoinLobby(Entry.Value);
			}
			return;
		}
	}
}
