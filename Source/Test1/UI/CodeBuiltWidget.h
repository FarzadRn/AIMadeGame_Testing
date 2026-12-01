// CodeBuiltWidget.h
// UCodeBuiltWidget: base for widgets whose layout is built in C++ (no WBP asset needed).
// Subclasses override BuildLayout() and use the Make* / Add* helpers; the widget is then created
// with CreateWidget<T>(Owner, T::StaticClass()). A Blueprint child that has its own designer
// layout skips BuildLayout (so it could be restyled later).
// Also holds the shared UI colors so every screen looks consistent.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"
#include "Layout/Margin.h"
#include "Widgets/Layout/Anchors.h"
#include "CodeBuiltWidget.generated.h"

class UButton;
class UCanvasPanel;
class UCanvasPanelSlot;
class UImage;
class UProgressBar;
class USizeBox;
class UTextBlock;
class UVerticalBox;

namespace UIColors
{
	const FLinearColor Text(0.95f, 0.95f, 0.95f);
	const FLinearColor Health(0.2f, 0.8f, 0.25f);
	const FLinearColor Mana(0.45f, 0.78f, 1.f);
	const FLinearColor WaveBar(0.55f, 0.35f, 0.15f);
	const FLinearColor Core(0.95f, 0.75f, 0.3f);
	const FLinearColor Wood(0.62f, 0.4f, 0.2f);
	const FLinearColor Stone(0.62f, 0.64f, 0.66f);
	const FLinearColor Iron(0.85f, 0.88f, 0.95f);
	const FLinearColor Ammo(1.f, 0.85f, 0.15f);
	const FLinearColor Mythical(0.7f, 0.35f, 1.f);
	const FLinearColor Damage(1.f, 0.2f, 0.15f);
	const FLinearColor Danger(0.9f, 0.05f, 0.05f);
	const FLinearColor Victory(0.35f, 0.9f, 0.35f);
	const FLinearColor ScreenDim(0.f, 0.f, 0.f, 0.6f);
}

UCLASS(Abstract)
class TEST1_API UCodeBuiltWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	virtual bool Initialize() override;

	/** The UI color of a resource or ammo type. */
	static FLinearColor GetResourceColor(const FGameplayTag& ResourceTag);

protected:
	/** Build the widget tree here (WidgetTree->RootWidget must be set). */
	virtual void BuildLayout() {}

	// --- Helpers ---

	UTextBlock* MakeText(const FString& InitialText, int32 FontSize, const FLinearColor& Color = UIColors::Text);
	UProgressBar* MakeBar(const FLinearColor& FillColor);

	/** Sets a bar's fill, clamped to 0..1. */
	static void SetBarFraction(UProgressBar* Bar, float Fraction);
	UImage* MakeImage(const FLinearColor& Color);
	USizeBox* MakeSized(UWidget* Content, float Width, float Height);

	/** A button with a text label; bind its OnClicked to a UFUNCTION. Wrap in MakeSized to size it. */
	UButton* MakeButton(const FString& Label);

	/** Adds Widget so it fills the whole canvas. */
	UCanvasPanelSlot* AddStretched(UCanvasPanel* Canvas, UWidget* Widget);

	/** Adds Widget at a point anchor; a zero Size means auto-size to content. */
	UCanvasPanelSlot* AddToCanvas(UCanvasPanel* Canvas, UWidget* Widget, const FAnchors& Anchors,
		const FVector2D& Alignment, const FVector2D& Position, const FVector2D& Size = FVector2D::ZeroVector);

	void AddToVerticalBox(UVerticalBox* Box, UWidget* Widget, EHorizontalAlignment Alignment, const FMargin& SlotPadding = FMargin(0.f, 2.f));

	/** Full-screen dim background with a centered vertical box (menus). Returns the box. */
	UVerticalBox* BuildCenteredMenuLayout();

	/** "Volume" label and slider for the master volume (saved when the slider is released). */
	UWidget* MakeVolumeRow();

private:
	UFUNCTION() void HandleVolumeSliderChanged(float Value);
	UFUNCTION() void HandleVolumeSliderReleased();
};
