#include "UI/CodeBuiltWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Common/Test1GameplayTags.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

bool UCodeBuiltWidget::Initialize()
{
	const bool bFirstInitialize = Super::Initialize();
	if (bFirstInitialize && WidgetTree && !WidgetTree->RootWidget)
	{
		BuildLayout();
	}
	return bFirstInitialize;
}

FLinearColor UCodeBuiltWidget::GetResourceColor(const FGameplayTag& ResourceTag)
{
	if (ResourceTag.MatchesTag(Test1Tags::Resource_Wood))
	{
		return UIColors::Wood;
	}
	if (ResourceTag.MatchesTag(Test1Tags::Resource_Stone))
	{
		return UIColors::Stone;
	}
	if (ResourceTag.MatchesTag(Test1Tags::Resource_Iron))
	{
		return UIColors::Iron;
	}
	if (ResourceTag.MatchesTag(Test1Tags::Ammo))
	{
		return UIColors::Ammo;
	}
	return UIColors::Text;
}

UTextBlock* UCodeBuiltWidget::MakeText(const FString& InitialText, int32 FontSize, const FLinearColor& Color)
{
	UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>();
	Text->SetText(FText::FromString(InitialText));
	Text->SetColorAndOpacity(FSlateColor(Color));
	Text->SetShadowOffset(FVector2D(1.5f, 1.5f));
	Text->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));

	FSlateFontInfo Font = Text->GetFont();
	Font.Size = FontSize;
	Text->SetFont(Font);
	return Text;
}

UProgressBar* UCodeBuiltWidget::MakeBar(const FLinearColor& FillColor)
{
	UProgressBar* Bar = WidgetTree->ConstructWidget<UProgressBar>();
	Bar->SetFillColorAndOpacity(FillColor);

	// Dark, see-through background so an empty part of a bar reads as empty, not as a grey fill.
	FProgressBarStyle Style = Bar->GetWidgetStyle();
	Style.BackgroundImage.TintColor = FSlateColor(FLinearColor(0.05f, 0.05f, 0.05f, 0.6f));
	Bar->SetWidgetStyle(Style);
	Bar->SetPercent(1.f);
	return Bar;
}

void UCodeBuiltWidget::SetBarFraction(UProgressBar* Bar, float Fraction)
{
	if (!Bar)
	{
		return;
	}
	Bar->SetPercent(FMath::Clamp(Fraction, 0.f, 1.f));
}

UImage* UCodeBuiltWidget::MakeImage(const FLinearColor& Color)
{
	UImage* Image = WidgetTree->ConstructWidget<UImage>();
	Image->SetColorAndOpacity(Color);
	return Image;
}

USizeBox* UCodeBuiltWidget::MakeSized(UWidget* Content, float Width, float Height)
{
	USizeBox* SizeBox = WidgetTree->ConstructWidget<USizeBox>();
	SizeBox->SetWidthOverride(Width);
	SizeBox->SetHeightOverride(Height);
	SizeBox->AddChild(Content);
	return SizeBox;
}

UButton* UCodeBuiltWidget::MakeButton(const FString& Label)
{
	UButton* Button = WidgetTree->ConstructWidget<UButton>();
	UTextBlock* LabelText = MakeText(Label, 20, FLinearColor(0.05f, 0.05f, 0.05f));
	LabelText->SetShadowOffset(FVector2D::ZeroVector);
	Button->AddChild(LabelText);
	return Button;
}

UCanvasPanelSlot* UCodeBuiltWidget::AddToCanvas(UCanvasPanel* Canvas, UWidget* Widget, const FAnchors& Anchors,
	const FVector2D& Alignment, const FVector2D& Position, const FVector2D& Size)
{
	UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(Widget);
	CanvasSlot->SetAnchors(Anchors);
	CanvasSlot->SetAlignment(Alignment);
	CanvasSlot->SetPosition(Position);
	const bool bAutoSize = Size.IsZero();
	CanvasSlot->SetAutoSize(bAutoSize);
	if (!bAutoSize)
	{
		CanvasSlot->SetSize(Size);
	}
	return CanvasSlot;
}

UCanvasPanelSlot* UCodeBuiltWidget::AddStretched(UCanvasPanel* Canvas, UWidget* Widget)
{
	UCanvasPanelSlot* CanvasSlot = Canvas->AddChildToCanvas(Widget);
	CanvasSlot->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	CanvasSlot->SetOffsets(FMargin(0.f));
	return CanvasSlot;
}

void UCodeBuiltWidget::AddToVerticalBox(UVerticalBox* Box, UWidget* Widget, EHorizontalAlignment Alignment, const FMargin& SlotPadding)
{
	UVerticalBoxSlot* BoxSlot = Box->AddChildToVerticalBox(Widget);
	BoxSlot->SetHorizontalAlignment(Alignment);
	BoxSlot->SetPadding(SlotPadding);
}

UVerticalBox* UCodeBuiltWidget::BuildCenteredMenuLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	AddStretched(Root, MakeImage(UIColors::ScreenDim));

	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	AddToCanvas(Root, Box, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);
	return Box;
}
