// BuildWindowWidget.h
// UBuildWindowWidget: the build mode window at the right edge of the screen (see Docs/GDD.md,
// Build window). Three squares with building icons: previous on top, selected in the middle,
// next below, the outer two at 0.8x scale. The selected building shows its name and Wood, Stone
// and Iron costs on the right and its description on the left; the others show only their name.
// A cost the player can't afford turns red.

#pragma once

#include "CoreMinimal.h"
#include "UI/CodeBuiltWidget.h"
#include "BuildWindowWidget.generated.h"

class UBuildComponent;
class UHorizontalBox;
class UResourcesComponent;
class UTexture;
struct FBuildingRow;
struct FGameplayTag;

UCLASS()
class TEST1_API UBuildWindowWidget : public UCodeBuiltWidget
{
	GENERATED_BODY()

public:
	void Refresh(const UBuildComponent& BuildComponent, const UResourcesComponent& Resources);

protected:
	virtual void BuildLayout() override;

private:
	/** A square icon with an outline. Returns the whole square; OutIcon is the image inside. */
	UWidget* MakeSquare(float Size, const FLinearColor& OutlineColor, UImage*& OutIcon);
	UWidget* MakeTextColumn(UWidget* Content);
	UHorizontalBox* MakeSideRow(UImage*& OutIcon, UTextBlock*& OutName);
	UHorizontalBox* MakeSelectedRow();

	void SetIcon(UImage* Image, UTexture* Icon);
	void SetCostText(UTextBlock* Text, const TCHAR* Label, const FBuildingRow& Row, const FGameplayTag& ResourceTag,
		const FLinearColor& NormalColor, const UResourcesComponent& Resources);

	UPROPERTY(Transient) TObjectPtr<UImage> PreviousIcon;
	UPROPERTY(Transient) TObjectPtr<UImage> SelectedIcon;
	UPROPERTY(Transient) TObjectPtr<UImage> NextIcon;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> PreviousName;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SelectedName;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> NextName;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> WoodCostText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StoneCostText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> IronCostText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DescriptionText;
};
