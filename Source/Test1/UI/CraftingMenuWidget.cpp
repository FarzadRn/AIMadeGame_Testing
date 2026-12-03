#include "UI/CraftingMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Common/Test1GameplayTags.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/TextBlock.h"
#include "Components/UniformGridPanel.h"
#include "Components/VerticalBox.h"
#include "Components/WidgetSwitcher.h"
#include "Player/MatchPlayerController.h"
#include "Player/PlayerCharacter.h"
#include "Resources/ResourcesComponent.h"

namespace
{
	constexpr int32 CardsPerRow = 3;
	const FVector2D CraftCardSize(250.f, 190.f);

	const FLinearColor CraftCardBackground(0.13f, 0.13f, 0.15f);
	const FLinearColor AffordableOutline(1.f, 0.78f, 0.1f);
	const FLinearColor TooExpensiveOutline(0.8f, 0.2f, 0.15f);
	const FLinearColor MaxedOutline(0.22f, 0.36f, 0.22f);
	const FLinearColor CraftMutedText(0.65f, 0.65f, 0.65f);

}

// --- Craft button ---

void UCraftOptionButton::Setup(const FCraftOption& InOption, UCraftingMenuWidget* InMenu)
{
	Option = InOption;
	Menu = InMenu;
	OnClicked.AddDynamic(this, &UCraftOptionButton::HandleClicked);
}

void UCraftOptionButton::HandleClicked()
{
	if (UCraftingMenuWidget* MenuWidget = Menu.Get())
	{
		// The menu rebuilds while crafting, which removes this button; use a copy.
		const FCraftOption OptionCopy = Option;
		MenuWidget->CraftOption(OptionCopy);
	}
}

// --- Menu ---

void UCraftingMenuWidget::BuildLayout()
{
	UVerticalBox* Box = BuildCenteredMenuLayout();

	TitleText = MakeText(TEXT("Crafting table"), 32);
	AddToVerticalBox(Box, TitleText, HAlign_Center, FMargin(0.f, 0.f, 0.f, 4.f));
	ResourcesText = MakeText(TEXT(""), 16);
	AddToVerticalBox(Box, ResourcesText, HAlign_Center, FMargin(0.f, 0.f, 0.f, 12.f));

	Tabs = WidgetTree->ConstructWidget<UHorizontalBox>();
	// Tabs are only shown in the Defense Workshop: Guns (gun upgrades; Spells for a Mage) and Buildables.
	UButton* CraftTabButton = MakeButton(TEXT("Guns"));
	FirstTabLabel = Cast<UTextBlock>(CraftTabButton->GetChildAt(0));
	UButton* UpgradesTabButton = MakeButton(TEXT("Buildables"));
	CraftTabButton->OnClicked.AddDynamic(this, &UCraftingMenuWidget::HandleCraftTabClicked);
	UpgradesTabButton->OnClicked.AddDynamic(this, &UCraftingMenuWidget::HandleUpgradesTabClicked);
	for (UButton* TabButton : {CraftTabButton, UpgradesTabButton})
	{
		Tabs->AddChildToHorizontalBox(MakeSized(TabButton, 160.f, 40.f))->SetPadding(FMargin(6.f, 0.f));
	}
	AddToVerticalBox(Box, Tabs, HAlign_Center, FMargin(0.f, 0.f, 0.f, 12.f));

	TabSwitcher = WidgetTree->ConstructWidget<UWidgetSwitcher>();
	CraftGrid = WidgetTree->ConstructWidget<UUniformGridPanel>();
	UpgradeGrid = WidgetTree->ConstructWidget<UUniformGridPanel>();
	for (UUniformGridPanel* Grid : {CraftGrid.Get(), UpgradeGrid.Get()})
	{
		Grid->SetSlotPadding(FMargin(6.f));
		TabSwitcher->AddChild(Grid);
	}
	AddToVerticalBox(Box, TabSwitcher, HAlign_Center, FMargin(0.f));

	UButton* CloseButton = MakeButton(TEXT("Close (E / Esc)"));
	CloseButton->OnClicked.AddDynamic(this, &UCraftingMenuWidget::HandleCloseClicked);
	AddToVerticalBox(Box, MakeSized(CloseButton, 220.f, 40.f), HAlign_Center, FMargin(0.f, 14.f, 0.f, 0.f));
}

void UCraftingMenuWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UCraftingComponent* Crafting = GetCrafting())
	{
		Crafting->OnCraftingChanged.AddUniqueDynamic(this, &UCraftingMenuWidget::Rebuild);
	}
	if (UResourcesComponent* Resources = GetResources())
	{
		Resources->OnResourceChanged.AddUniqueDynamic(this, &UCraftingMenuWidget::HandleResourceChanged);
	}

	const bool bWorkshop = Mode == ECraftingMenuMode::DefenseWorkshop;
	TitleText->SetText(FText::FromString(bWorkshop ? TEXT("Defense workshop") : TEXT("Crafting table")));
	Tabs->SetVisibility(bWorkshop ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	const APlayerCharacter* Player = Cast<APlayerCharacter>(GetOwningPlayerPawn());
	const bool bMage = Player && Player->IsMage();
	if (FirstTabLabel)
	{
		FirstTabLabel->SetText(FText::FromString(bMage ? TEXT("Spells") : TEXT("Guns")));
	}
	TabSwitcher->SetActiveWidgetIndex(0);
	LastCardsSignature.Reset();
	Rebuild();
}

void UCraftingMenuWidget::SetMode(ECraftingMenuMode NewMode)
{
	Mode = NewMode;
}

UCraftingComponent* UCraftingMenuWidget::GetCrafting() const
{
	const APawn* Pawn = GetOwningPlayerPawn();
	return Pawn ? Pawn->FindComponentByClass<UCraftingComponent>() : nullptr;
}

UResourcesComponent* UCraftingMenuWidget::GetResources() const
{
	const APawn* Pawn = GetOwningPlayerPawn();
	return Pawn ? Pawn->FindComponentByClass<UResourcesComponent>() : nullptr;
}

void UCraftingMenuWidget::CraftOption(const FCraftOption& Option)
{
	if (UCraftingComponent* Crafting = GetCrafting())
	{
		Crafting->RequestCraft(Option);
	}
}

void UCraftingMenuWidget::HandleResourceChanged(FGameplayTag ResourceTag, float NewAmount, float Delta, bool bShowGainPopup)
{
	// Only while open; it stays bound after the menu closes.
	if (IsInViewport())
	{
		Rebuild();
	}
}

void UCraftingMenuWidget::Rebuild()
{
	const UCraftingComponent* Crafting = GetCrafting();
	const UResourcesComponent* Resources = GetResources();
	if (!Crafting || !Resources)
	{
		return;
	}

	ResourcesText->SetText(FText::FromString(FString::Printf(TEXT("Wood: %d    Stone: %d    Iron: %d"),
		FMath::FloorToInt(Resources->GetResourceAmount(Test1Tags::Resource_Wood)),
		FMath::FloorToInt(Resources->GetResourceAmount(Test1Tags::Resource_Stone)),
		FMath::FloorToInt(Resources->GetResourceAmount(Test1Tags::Resource_Iron)))));

	const bool bWorkshop = Mode == ECraftingMenuMode::DefenseWorkshop;
	// Crafting table: one grid of craftable things. Workshop: Guns tab, Buildables tab.
	const TArray<FCraftOption> FirstOptions = bWorkshop ? Crafting->GetUpgradeOptions() : Crafting->GetCraftOptions();
	const TArray<FCraftOption> SecondOptions = bWorkshop ? Crafting->GetDefenseUpgradeOptions() : TArray<FCraftOption>();

	// Rebuilding the cards would cancel a click in progress, and generators add resources every
	// second, so the cards are only rebuilt when something on them changes.
	FString Signature;
	for (const TArray<FCraftOption>* Options : {&FirstOptions, &SecondOptions})
	{
		for (const FCraftOption& Option : *Options)
		{
			Signature += FString::Printf(TEXT("%s|%s|%d%d;"), *Option.Category.ToString(), *Option.Name.ToString(),
				Option.bMaxed ? 1 : 0, Resources->CanAfford(Option.Costs) ? 1 : 0);
			for (const FResourceCost& Cost : Option.Costs)
			{
				Signature += Resources->HasEnoughResource(Cost.ResourceTag, Cost.Amount) ? TEXT("1") : TEXT("0");
			}
		}
		Signature += TEXT("#");
	}
	if (Signature == LastCardsSignature)
	{
		return;
	}
	LastCardsSignature = Signature;

	FillGrid(CraftGrid, FirstOptions, bWorkshop ? TEXT("Craft a gun to see its upgrades.") : TEXT(""));
	FillGrid(UpgradeGrid, SecondOptions, TEXT("No building upgrades yet. Builder talents unlock them."));
}

void UCraftingMenuWidget::FillGrid(UUniformGridPanel* Grid, const TArray<FCraftOption>& Options, const FString& EmptyMessage)
{
	Grid->ClearChildren();
	if (Options.IsEmpty())
	{
		Grid->AddChildToUniformGrid(MakeText(EmptyMessage, 18, CraftMutedText), 0, 0);
		return;
	}

	const UResourcesComponent* Resources = GetResources();
	for (int32 Index = 0; Index < Options.Num(); ++Index)
	{
		Grid->AddChildToUniformGrid(MakeCard(Options[Index], *Resources), Index / CardsPerRow, Index % CardsPerRow);
	}
}

UWidget* UCraftingMenuWidget::MakeCard(const FCraftOption& Option, const UResourcesComponent& Resources)
{
	const bool bAffordable = Resources.CanAfford(Option.Costs);
	const bool bCanCraft = !Option.bMaxed && bAffordable;

	// Top: the text, which takes the leftover height and is clipped if it's too long.
	// Bottom: costs and the Craft button, always fully visible.
	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
	UVerticalBox* Info = WidgetTree->ConstructWidget<UVerticalBox>();
	Info->SetClipping(EWidgetClipping::ClipToBounds);
	UVerticalBoxSlot* InfoSlot = Content->AddChildToVerticalBox(Info);
	InfoSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));

	AddToVerticalBox(Info, MakeText(Option.Category.ToString(), 12, CraftMutedText), HAlign_Left, FMargin(0.f));
	AddToVerticalBox(Info, MakeText(Option.Name.ToString(), 18), HAlign_Left, FMargin(0.f, 2.f));

	if (!Option.Detail.IsEmpty())
	{
		UTextBlock* Detail = MakeText(Option.Detail.ToString(), 12, CraftMutedText);
		Detail->SetAutoWrapText(true);
		AddToVerticalBox(Info, Detail, HAlign_Left, FMargin(0.f, 0.f, 0.f, 2.f));
	}

	// Costs share one row, so a card looks the same however many resources it costs.
	if (!Option.bMaxed && !Option.Costs.IsEmpty())
	{
		UHorizontalBox* CostRow = WidgetTree->ConstructWidget<UHorizontalBox>();
		for (const FResourceCost& Cost : Option.Costs)
		{
			const FLinearColor CostColor = Resources.HasEnoughResource(Cost.ResourceTag, Cost.Amount) ? GetResourceColor(Cost.ResourceTag) : UIColors::Danger;
			const FString CostLabel = FString::Printf(TEXT("%s %d"), *Test1Tags::GetShortName(Cost.ResourceTag), Cost.Amount);
			UHorizontalBoxSlot* CostSlot = CostRow->AddChildToHorizontalBox(MakeText(CostLabel, 13, CostColor));
			CostSlot->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
		}
		AddToVerticalBox(Content, CostRow, HAlign_Left, FMargin(0.f));
	}

	if (bCanCraft)
	{
		UCraftOptionButton* CraftButton = WidgetTree->ConstructWidget<UCraftOptionButton>();
		UTextBlock* Label = MakeText(TEXT("Craft"), 13, FLinearColor(0.05f, 0.05f, 0.05f));
		Label->SetShadowOffset(FVector2D::ZeroVector);
		CraftButton->AddChild(Label);
		CraftButton->SetBackgroundColor(AffordableOutline);
		CraftButton->Setup(Option, this);
		AddToVerticalBox(Content, MakeSized(CraftButton, 90.f, 28.f), HAlign_Right, FMargin(0.f, 4.f, 0.f, 0.f));
	}

	UBorder* Inner = WidgetTree->ConstructWidget<UBorder>();
	Inner->SetBrushColor(CraftCardBackground);
	Inner->SetPadding(FMargin(10.f, 8.f));
	Inner->SetClipping(EWidgetClipping::ClipToBounds);
	Inner->AddChild(Content);

	UBorder* Outline = WidgetTree->ConstructWidget<UBorder>();
	Outline->SetBrushColor(Option.bMaxed ? MaxedOutline : (bAffordable ? AffordableOutline : TooExpensiveOutline));
	Outline->SetPadding(FMargin(Option.bMaxed ? 2.f : 3.f));
	Outline->AddChild(Inner);

	USizeBox* SizedCard = MakeSized(Outline, CraftCardSize.X, CraftCardSize.Y);
	if (Option.bMaxed)
	{
		SizedCard->SetRenderOpacity(0.7f);
	}
	return SizedCard;
}

void UCraftingMenuWidget::HandleCraftTabClicked()
{
	TabSwitcher->SetActiveWidgetIndex(0);
}

void UCraftingMenuWidget::HandleUpgradesTabClicked()
{
	TabSwitcher->SetActiveWidgetIndex(1);
}

void UCraftingMenuWidget::HandleCloseClicked()
{
	if (AMatchPlayerController* Controller = Cast<AMatchPlayerController>(GetOwningPlayer()))
	{
		Controller->CloseCraftingMenu();
	}
}
