// TalentTreeWidget.h
// UTalentTreeWidget: the talent screen, built in C++ (see Docs/GDD.md, UI screens).
//
// Workshop sits in the middle; every node is placed by its UIPosition grid cell (Builder up,
// Melee down, Mage left, Gunner right) with lines to its parents. Card looks per state:
// - Owned: dull green outline, dimmed.
// - Buyable: bright gold outline and a "Buy" button.
// - Not enough points: red outline.
// - Locked (a parent not owned) and Coming soon: grey with a yellow X across the card.
// Rebuilds itself whenever points or owned nodes change.
// Drag the background with the mouse to move the tree (the pan stops once the outermost node
// reaches the middle of the screen), so nodes outside the window can be reached.

#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "UI/CodeBuiltWidget.h"
#include "TalentTreeWidget.generated.h"

struct FTalentNodeRow;
enum class ETalentNodeState : uint8;
class UMetaProgressionSubsystem;
class UTalentTreeWidget;

/** A Buy button that knows which node it buys. */
UCLASS()
class TEST1_API UTalentBuyButton : public UButton
{
	GENERATED_BODY()

public:
	void Setup(FName InNodeId, UTalentTreeWidget* InTree);

private:
	UFUNCTION()
	void HandleClicked();

	FName NodeId;
	TWeakObjectPtr<UTalentTreeWidget> Tree;
};

UCLASS()
class TEST1_API UTalentTreeWidget : public UCodeBuiltWidget
{
	GENERATED_BODY()

public:
	void BuyNode(FName NodeId);

	/** The Back button was pressed (the main menu switches panels). */
	FSimpleMulticastDelegate OnBackRequested;

protected:
	virtual void BuildLayout() override;
	virtual void NativeConstruct() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;

private:
	/** Moves the tree by PanOffset, kept inside PanMin..PanMax. */
	void ApplyPan();
	UFUNCTION()
	void RebuildTree();

	UFUNCTION()
	void HandleBackClicked();

	UMetaProgressionSubsystem* GetMeta() const;
	void AddLine(const FVector2D& From, const FVector2D& To, const FLinearColor& Color, float Thickness);
	void AddNodeCard(FName NodeId, const FTalentNodeRow& Node, ETalentNodeState State, const FVector2D& Center);

	UPROPERTY(Transient)
	TObjectPtr<UCanvasPanel> NodeCanvas;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> PointsText;

	bool bBoundToMeta = false;

	// --- Panning (drag the background) ---
	FVector2D PanOffset = FVector2D::ZeroVector;
	FVector2D PanMin = FVector2D::ZeroVector;
	FVector2D PanMax = FVector2D::ZeroVector;
	bool bDragging = false;
};
