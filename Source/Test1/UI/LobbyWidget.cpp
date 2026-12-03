#include "UI/LobbyWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Lobby/LobbyGameState.h"
#include "Lobby/LobbyPlayerController.h"
#include "Lobby/LobbyPlayerState.h"
#include "Meta/LevelTypes.h"
#include "Meta/MetaProgressionSubsystem.h"
#include "Online/CoopSessionSubsystem.h"
#include "TimerManager.h"

namespace
{
	const FLinearColor LobbyRowColor(0.13f, 0.13f, 0.15f, 0.95f);
	const FLinearColor LobbyEmptyRowColor(0.09f, 0.09f, 0.1f, 0.8f);
	const FLinearColor LobbyMutedText(0.6f, 0.6f, 0.62f);
	const FLinearColor LobbySelectedButton(1.f, 0.78f, 0.1f);
	constexpr float RefreshSeconds = 0.2f;

	FString ClassName(ETalentBranch Class)
	{
		return Class == ETalentBranch::Mage ? TEXT("Mage") : TEXT("Gunner");
	}

	void SetLabel(UButton* Button, const FString& Label)
	{
		if (UTextBlock* Text = Cast<UTextBlock>(Button->GetChildAt(0)))
		{
			Text->SetText(FText::FromString(Label));
		}
	}
}

void ULobbyWidget::BuildLayout()
{
	UVerticalBox* Box = BuildCenteredMenuLayout();
	TitleText = MakeText(TEXT("Lobby"), 36);
	AddToVerticalBox(Box, TitleText, HAlign_Center);
	StatusText = MakeText(TEXT(""), 18, LobbyMutedText);
	AddToVerticalBox(Box, StatusText, HAlign_Center, FMargin(0.f, 4.f, 0.f, 20.f));

	for (int32 Index = 0; Index < UCoopSessionSubsystem::MaxPlayers; ++Index)
	{
		Rows.Add(MakeRow());
		AddToVerticalBox(Box, Rows.Last().Root, HAlign_Center, FMargin(0.f, 3.f));
	}

	UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>();
	InviteButton = MakeButton(TEXT("Invite friends"));
	StartButton = MakeButton(TEXT("Start match"));
	UButton* LeaveButton = MakeButton(TEXT("Leave"));
	InviteButton->OnClicked.AddDynamic(this, &ULobbyWidget::HandleInviteClicked);
	StartButton->OnClicked.AddDynamic(this, &ULobbyWidget::HandleStartClicked);
	LeaveButton->OnClicked.AddDynamic(this, &ULobbyWidget::HandleLeaveClicked);
	for (UButton* Button : {InviteButton.Get(), StartButton.Get(), LeaveButton})
	{
		Buttons->AddChildToHorizontalBox(MakeSized(Button, 200.f, 48.f))->SetPadding(FMargin(6.f, 0.f));
	}
	AddToVerticalBox(Box, Buttons, HAlign_Center, FMargin(0.f, 24.f, 0.f, 0.f));
}

FLobbyRowWidgets ULobbyWidget::MakeRow()
{
	FLobbyRowWidgets Row;
	UBorder* Card = WidgetTree->ConstructWidget<UBorder>();
	Card->SetPadding(FMargin(14.f, 8.f));
	UHorizontalBox* Line = WidgetTree->ConstructWidget<UHorizontalBox>();
	Card->SetContent(Line);

	Row.NameText = MakeText(TEXT(""), 20);
	Line->AddChildToHorizontalBox(MakeSized(Row.NameText, 280.f, 40.f))->SetVerticalAlignment(VAlign_Center);

	// Class: text for others, buttons on your own row.
	Row.ClassText = MakeText(TEXT(""), 18);
	Line->AddChildToHorizontalBox(MakeSized(Row.ClassText, 120.f, 40.f))->SetVerticalAlignment(VAlign_Center);
	UHorizontalBox* ClassButtons = WidgetTree->ConstructWidget<UHorizontalBox>();
	Row.GunnerButton = MakeButton(TEXT("Gunner"));
	Row.MageButton = MakeButton(TEXT("Mage"));
	Row.GunnerButton->OnClicked.AddDynamic(this, &ULobbyWidget::HandleGunnerClicked);
	Row.MageButton->OnClicked.AddDynamic(this, &ULobbyWidget::HandleMageClicked);
	ClassButtons->AddChildToHorizontalBox(MakeSized(Row.GunnerButton, 110.f, 40.f))->SetPadding(FMargin(0.f, 0.f, 6.f, 0.f));
	ClassButtons->AddChildToHorizontalBox(MakeSized(Row.MageButton, 110.f, 40.f));
	Row.ClassButtons = ClassButtons;
	Line->AddChildToHorizontalBox(ClassButtons)->SetVerticalAlignment(VAlign_Center);

	// Ready: text for others, a toggle on your own row.
	Row.ReadyText = MakeText(TEXT(""), 18);
	Line->AddChildToHorizontalBox(MakeSized(Row.ReadyText, 140.f, 40.f))->SetPadding(FMargin(20.f, 0.f, 0.f, 0.f));
	Row.ReadyButton = MakeButton(TEXT("Ready"));
	Row.ReadyButton->OnClicked.AddDynamic(this, &ULobbyWidget::HandleReadyClicked);
	Line->AddChildToHorizontalBox(MakeSized(Row.ReadyButton, 140.f, 40.f))->SetPadding(FMargin(20.f, 0.f, 0.f, 0.f));

	Row.Card = Card;
	Row.Root = MakeSized(Card, 820.f, 60.f);
	return Row;
}

void ULobbyWidget::NativeConstruct()
{
	Super::NativeConstruct();
	Refresh();
	GetWorld()->GetTimerManager().SetTimer(RefreshTimerHandle, this, &ULobbyWidget::Refresh, RefreshSeconds, true);
}

void ULobbyWidget::NativeDestruct()
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(RefreshTimerHandle);
	}
	Super::NativeDestruct();
}

ALobbyPlayerController* ULobbyWidget::GetLobbyController() const
{
	return Cast<ALobbyPlayerController>(GetOwningPlayer());
}

void ULobbyWidget::Refresh()
{
	const ALobbyGameState* LobbyGameState = ALobbyGameState::Get(this);
	if (!LobbyGameState)
	{
		return;
	}
	const UMetaProgressionSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>();
	const ALobbyPlayerState* Me = GetOwningPlayerState<ALobbyPlayerState>();

	// Title: the level's display name.
	const FLevelRow* LevelRow = Meta && Meta->GetLevelTable() && !LobbyGameState->GetLevelId().IsNone()
		? Meta->GetLevelTable()->FindRow<FLevelRow>(LobbyGameState->GetLevelId(), TEXT("LobbyWidget"), false) : nullptr;
	TitleText->SetText(FText::FromString(FString::Printf(TEXT("Lobby · %s"),
		LevelRow ? *LevelRow->DisplayName.ToString() : *LobbyGameState->GetLevelId().ToString())));

	const TArray<ALobbyPlayerState*> Players = LobbyGameState->GetLobbyPlayers();
	for (int32 Index = 0; Index < Rows.Num(); ++Index)
	{
		const FLobbyRowWidgets& Row = Rows[Index];
		const ALobbyPlayerState* Player = Players.IsValidIndex(Index) ? Players[Index] : nullptr;
		const bool bMine = Player && Player == Me;
		Row.Card->SetBrushColor(Player ? LobbyRowColor : LobbyEmptyRowColor);

		if (!Player)
		{
			Row.NameText->SetText(FText::FromString(TEXT("Waiting for a player...")));
			Row.NameText->SetColorAndOpacity(FSlateColor(LobbyMutedText));
		}
		else
		{
			FString Name = Player->GetPlayerName();
			if (bMine || Player->IsHost())
			{
				Name += bMine && Player->IsHost() ? TEXT(" (you, host)") : bMine ? TEXT(" (you)") : TEXT(" (host)");
			}
			Row.NameText->SetText(FText::FromString(Name));
			Row.NameText->SetColorAndOpacity(FSlateColor(UIColors::Text));
		}

		Row.ClassText->SetText(FText::FromString(Player ? ClassName(Player->GetPlayerClass()) : FString()));
		Row.ClassText->SetVisibility(bMine ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		Row.ClassButtons->SetVisibility(bMine ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (bMine)
		{
			const bool bMageOwned = Meta && Meta->IsClassUnlocked(ETalentBranch::Mage);
			Row.GunnerButton->SetIsEnabled(!Player->IsReady());
			Row.MageButton->SetIsEnabled(!Player->IsReady() && bMageOwned);
			Row.GunnerButton->SetBackgroundColor(Player->GetPlayerClass() == ETalentBranch::Gunner ? LobbySelectedButton : FLinearColor::White);
			Row.MageButton->SetBackgroundColor(Player->GetPlayerClass() == ETalentBranch::Mage ? LobbySelectedButton : FLinearColor::White);
			Row.MageButton->SetToolTipText(bMageOwned ? FText::GetEmpty() : FText::FromString(TEXT("Unlock the Mage in Talents")));
		}

		Row.ReadyText->SetText(FText::FromString(!Player ? FString() : Player->IsReady() ? TEXT("Ready") : TEXT("Not ready")));
		Row.ReadyText->SetColorAndOpacity(FSlateColor(Player && Player->IsReady() ? UIColors::Victory : LobbyMutedText));
		Row.ReadyText->SetVisibility(bMine ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		Row.ReadyButton->SetVisibility(bMine ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (bMine)
		{
			SetLabel(Row.ReadyButton, Player->IsReady() ? TEXT("Ready ✓") : TEXT("Not ready"));
			Row.ReadyButton->SetBackgroundColor(Player->IsReady() ? UIColors::Victory : FLinearColor::White);
		}
	}

	const bool bHost = Me && Me->IsHost();
	const bool bEveryoneReady = LobbyGameState->IsEveryoneReady();
	StatusText->SetText(FText::FromString(!bEveryoneReady ? TEXT("Waiting for everyone to be ready")
		: bHost ? TEXT("Everyone is ready") : TEXT("Everyone is ready; waiting for the host to start")));
	StartButton->SetVisibility(bHost ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	StartButton->SetIsEnabled(bEveryoneReady);
	const UCoopSessionSubsystem* Sessions = UCoopSessionSubsystem::Get(this);
	InviteButton->SetIsEnabled(Sessions && Sessions->CanInviteFriends() && Players.Num() < UCoopSessionSubsystem::MaxPlayers);
}

void ULobbyWidget::HandleGunnerClicked()
{
	if (ALobbyPlayerController* Controller = GetLobbyController())
	{
		Controller->RequestSetClass(ETalentBranch::Gunner);
	}
}

void ULobbyWidget::HandleMageClicked()
{
	if (ALobbyPlayerController* Controller = GetLobbyController())
	{
		Controller->RequestSetClass(ETalentBranch::Mage);
	}
}

void ULobbyWidget::HandleReadyClicked()
{
	const ALobbyPlayerState* Me = GetOwningPlayerState<ALobbyPlayerState>();
	if (ALobbyPlayerController* Controller = Me ? GetLobbyController() : nullptr)
	{
		Controller->RequestSetReady(!Me->IsReady());
	}
}

void ULobbyWidget::HandleInviteClicked()
{
	if (const UCoopSessionSubsystem* Sessions = UCoopSessionSubsystem::Get(this))
	{
		Sessions->ShowInviteUI();
	}
}

void ULobbyWidget::HandleStartClicked()
{
	if (ALobbyPlayerController* Controller = GetLobbyController())
	{
		Controller->RequestStartMatch();
	}
}

void ULobbyWidget::HandleLeaveClicked()
{
	if (UCoopSessionSubsystem* Sessions = UCoopSessionSubsystem::Get(this))
	{
		Sessions->Leave();
	}
}
