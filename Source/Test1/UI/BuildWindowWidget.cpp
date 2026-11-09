#include "UI/BuildWindowWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Building/BuildComponent.h"
#include "Building/BuildingTypes.h"
#include "Common/Test1GameplayTags.h"
#include "Components/Border.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Resources/ResourcesComponent.h"

namespace
{
	constexpr float SelectedSquareSize = 76.f;
	constexpr float SideSquareSize = SelectedSquareSize * 0.8f;
	constexpr int32 SelectedNameFontSize = 16;
	constexpr int32 SideNameFontSize = 13;
	constexpr int32 CostFontSize = 14;
	constexpr float TextColumnWidth = 120.f;
	constexpr float DescriptionWidth = 130.f;

	const FLinearColor SideOutline(0.4f, 0.4f, 0.42f);
	const FLinearColor SelectedOutline(1.f, 0.78f, 0.1f);
	const FLinearColor EmptyIconColor(0.16f, 0.16f, 0.18f);
}

void UBuildWindowWidget::BuildLayout()
{
	UVerticalBox* Root = WidgetTree->ConstructWidget<UVerticalBox>();
	WidgetTree->RootWidget = Root;

	UImage* Icon = nullptr;
	UTextBlock* Name = nullptr;

	UHorizontalBox* PreviousRow = MakeSideRow(Icon, Name);
	PreviousIcon = Icon;
	PreviousName = Name;

	UHorizontalBox* NextRow = MakeSideRow(Icon, Name);
	NextIcon = Icon;
	NextName = Name;

	AddToVerticalBox(Root, PreviousRow, HAlign_Right, FMargin(0.f, 6.f));
	AddToVerticalBox(Root, MakeSelectedRow(), HAlign_Right, FMargin(0.f, 6.f));
	AddToVerticalBox(Root, NextRow, HAlign_Right, FMargin(0.f, 6.f));
}

UWidget* UBuildWindowWidget::MakeSquare(float Size, const FLinearColor& OutlineColor, UImage*& OutIcon)
{
	OutIcon = MakeImage(EmptyIconColor);

	// A dark backing, so the icon's transparent background doesn't show the outline color.
	UBorder* Backing = WidgetTree->ConstructWidget<UBorder>();
	Backing->SetBrushColor(EmptyIconColor);
	Backing->SetPadding(FMargin(4.f));
	Backing->AddChild(OutIcon);

	UBorder* Outline = WidgetTree->ConstructWidget<UBorder>();
	Outline->SetBrushColor(OutlineColor);
	Outline->SetPadding(FMargin(2.f));
	Outline->AddChild(Backing);
	return MakeSized(Outline, Size, Size);
}

UWidget* UBuildWindowWidget::MakeTextColumn(UWidget* Content)
{
	USizeBox* Column = WidgetTree->ConstructWidget<USizeBox>();
	Column->SetWidthOverride(TextColumnWidth);
	Column->AddChild(Content);
	return Column;
}

UHorizontalBox* UBuildWindowWidget::MakeSideRow(UImage*& OutIcon, UTextBlock*& OutName)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();

	// Lines the smaller square up with the middle of the selected one.
	const float Inset = (SelectedSquareSize - SideSquareSize) * 0.5f;
	UHorizontalBoxSlot* SquareSlot = Row->AddChildToHorizontalBox(MakeSquare(SideSquareSize, SideOutline, OutIcon));
	SquareSlot->SetPadding(FMargin(Inset, 0.f));
	SquareSlot->SetVerticalAlignment(VAlign_Center);

	OutName = MakeText(TEXT(""), SideNameFontSize);
	OutName->SetAutoWrapText(true);
	UHorizontalBoxSlot* TextSlot = Row->AddChildToHorizontalBox(MakeTextColumn(OutName));
	TextSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	TextSlot->SetVerticalAlignment(VAlign_Center);
	return Row;
}

UHorizontalBox* UBuildWindowWidget::MakeSelectedRow()
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();

	DescriptionText = MakeText(TEXT(""), 13);
	DescriptionText->SetJustification(ETextJustify::Right);
	DescriptionText->SetAutoWrapText(true);
	USizeBox* DescriptionColumn = WidgetTree->ConstructWidget<USizeBox>();
	DescriptionColumn->SetWidthOverride(DescriptionWidth);
	DescriptionColumn->AddChild(DescriptionText);
	UHorizontalBoxSlot* DescriptionSlot = Row->AddChildToHorizontalBox(DescriptionColumn);
	DescriptionSlot->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
	DescriptionSlot->SetVerticalAlignment(VAlign_Center);

	UImage* Icon = nullptr;
	UHorizontalBoxSlot* SquareSlot = Row->AddChildToHorizontalBox(MakeSquare(SelectedSquareSize, SelectedOutline, Icon));
	SquareSlot->SetVerticalAlignment(VAlign_Center);
	SelectedIcon = Icon;

	SelectedName = MakeText(TEXT(""), SelectedNameFontSize);
	SelectedName->SetAutoWrapText(true);
	WoodCostText = MakeText(TEXT(""), CostFontSize, UIColors::Wood);
	StoneCostText = MakeText(TEXT(""), CostFontSize, UIColors::Stone);
	IronCostText = MakeText(TEXT(""), CostFontSize, UIColors::Iron);

	UVerticalBox* TextBox = WidgetTree->ConstructWidget<UVerticalBox>();
	for (UTextBlock* Line : {SelectedName.Get(), WoodCostText.Get(), StoneCostText.Get(), IronCostText.Get()})
	{
		AddToVerticalBox(TextBox, Line, HAlign_Left, FMargin(0.f));
	}
	UHorizontalBoxSlot* TextSlot = Row->AddChildToHorizontalBox(MakeTextColumn(TextBox));
	TextSlot->SetPadding(FMargin(8.f, 0.f, 0.f, 0.f));
	TextSlot->SetVerticalAlignment(VAlign_Center);
	return Row;
}

void UBuildWindowWidget::SetIcon(UImage* Image, UTexture* Icon)
{
	if (Icon)
	{
		Image->SetBrushResourceObject(Icon);
		Image->SetColorAndOpacity(FLinearColor::White);
	}
	else
	{
		Image->SetBrushResourceObject(nullptr);
		Image->SetColorAndOpacity(EmptyIconColor);
	}
}

void UBuildWindowWidget::SetCostText(UTextBlock* Text, const TCHAR* Label, const FBuildingRow& Row, const FGameplayTag& ResourceTag,
	const FLinearColor& NormalColor, const UResourcesComponent& Resources)
{
	int32 Amount = 0;
	for (const FResourceCost& Cost : Row.Costs)
	{
		if (Cost.ResourceTag == ResourceTag)
		{
			Amount += Cost.Amount;
		}
	}
	Text->SetText(FText::FromString(FString::Printf(TEXT("%s: %d"), Label, Amount)));
	Text->SetColorAndOpacity(FSlateColor(Resources.HasEnoughResource(ResourceTag, Amount) ? NormalColor : UIColors::Danger));
}

void UBuildWindowWidget::Refresh(const UBuildComponent& BuildComponent, const UResourcesComponent& Resources)
{
	const FBuildingRow* Previous = BuildComponent.GetBuildingAt(-1);
	const FBuildingRow* Selected = BuildComponent.GetBuildingAt(0);
	const FBuildingRow* Next = BuildComponent.GetBuildingAt(1);
	if (!Previous || !Selected || !Next)
	{
		return;
	}

	PreviousName->SetText(Previous->DisplayName);
	NextName->SetText(Next->DisplayName);
	SelectedName->SetText(Selected->DisplayName);
	DescriptionText->SetText(Selected->Description);

	SetIcon(PreviousIcon, BuildComponent.GetIconAt(-1));
	SetIcon(SelectedIcon, BuildComponent.GetIconAt(0));
	SetIcon(NextIcon, BuildComponent.GetIconAt(1));

	SetCostText(WoodCostText, TEXT("Wood"), *Selected, Test1Tags::Resource_Wood, UIColors::Wood, Resources);
	SetCostText(StoneCostText, TEXT("Stone"), *Selected, Test1Tags::Resource_Stone, UIColors::Stone, Resources);
	SetCostText(IronCostText, TEXT("Iron"), *Selected, Test1Tags::Resource_Iron, UIColors::Iron, Resources);
}
