// CraftingMenuWidget.h
// UCraftingMenuWidget: the crafting table's menu, built in C++ (see Docs/GDD.md, UI screens).
// Crafting table: one grid of craftable things (UCraftingComponent::GetCraftOptions). The Defense
// workshop uses it too (SetMode) with two tabs: Guns (gun upgrades) and Buildables (building upgrades). A card's outline is gold if
// affordable (with a Craft button), red if not, dull green if maxed. Rebuilds whenever resources
// or crafted things change. Opened and closed by AMatchPlayerController.

#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "Items/CraftingComponent.h"
#include "UI/CodeBuiltWidget.h"
#include "CraftingMenuWidget.generated.h"

class UCraftingMenuWidget;
class UHorizontalBox;
class UResourcesComponent;
class UUniformGridPanel;
class UWidgetSwitcher;

/** A Craft button that knows which option it crafts. */
UCLASS()
class TEST1_API UCraftOptionButton : public UButton
{
	GENERATED_BODY()

public:
	void Setup(const FCraftOption& InOption, UCraftingMenuWidget* InMenu);

private:
	UFUNCTION()
	void HandleClicked();

	FCraftOption Option;
	TWeakObjectPtr<UCraftingMenuWidget> Menu;
};

UCLASS()
class TEST1_API UCraftingMenuWidget : public UCodeBuiltWidget
{
	GENERATED_BODY()

public:
	void CraftOption(const FCraftOption& Option);

	/** Call before adding to the viewport: crafting table (tabs) or defense workshop (upgrades only). */
	void SetMode(ECraftingMenuMode NewMode);

protected:
	virtual void BuildLayout() override;
	virtual void NativeConstruct() override;

private:
	UFUNCTION()
	void Rebuild();

	UFUNCTION()
	void HandleResourceChanged(FGameplayTag ResourceTag, float NewAmount, float Delta, bool bShowGainPopup);

	UFUNCTION() void HandleCraftTabClicked();
	UFUNCTION() void HandleUpgradesTabClicked();
	UFUNCTION() void HandleCloseClicked();

	UCraftingComponent* GetCrafting() const;
	UResourcesComponent* GetResources() const;
	void FillGrid(UUniformGridPanel* Grid, const TArray<FCraftOption>& Options, const FString& EmptyMessage);
	UWidget* MakeCard(const FCraftOption& Option, const UResourcesComponent& Resources);

	UPROPERTY(Transient) TObjectPtr<UTextBlock> TitleText;
	UPROPERTY(Transient) TObjectPtr<UHorizontalBox> Tabs;

	/** "Guns", or "Spells" for a Mage. */
	UPROPERTY(Transient) TObjectPtr<UTextBlock> FirstTabLabel;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ResourcesText;
	UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> TabSwitcher;
	UPROPERTY(Transient) TObjectPtr<UUniformGridPanel> CraftGrid;
	UPROPERTY(Transient) TObjectPtr<UUniformGridPanel> UpgradeGrid;

	ECraftingMenuMode Mode = ECraftingMenuMode::CraftingTable;
	FString LastCardsSignature;
};
