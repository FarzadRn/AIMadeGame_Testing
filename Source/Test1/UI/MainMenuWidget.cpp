#include "UI/MainMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Common/MapTravel.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/GameInstance.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Meta/MetaProgressionSubsystem.h"
#include "UI/TalentTreeWidget.h"

namespace
{
	const FLinearColor MenuBackground(0.06f, 0.06f, 0.07f);
	const FLinearColor PointsColor(1.f, 0.78f, 0.1f);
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
	TalentPanel = CreateWidget<UTalentTreeWidget>(this, UTalentTreeWidget::StaticClass());
	TalentPanel->OnBackRequested.AddUObject(this, &UMainMenuWidget::HandleBackClicked);

	PanelSwitcher->AddChild(HomePanel);
	PanelSwitcher->AddChild(ClassPanel);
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

	UButton* MageButton = MakeButton(TEXT("Mage (coming soon)"));
	MageButton->SetIsEnabled(false);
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
	if (UMetaProgressionSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>())
	{
		Meta->SetSelectedClass(ETalentBranch::Gunner);
	}
	MapTravel::OpenMatch(this);
}

void UMainMenuWidget::HandleQuitClicked()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}
