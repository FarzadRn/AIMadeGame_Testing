#include "UI/TalentTreeWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Meta/MetaProgressionSubsystem.h"
#include "Meta/TalentTypes.h"

namespace
{
	const FVector2D CardSize(200.f, 124.f);
	const FVector2D CellSpacing(250.f, 170.f);

	const FLinearColor CardBackground(0.13f, 0.13f, 0.15f);
	const FLinearColor LineColor(0.4f, 0.4f, 0.42f);
	const FLinearColor OwnedOutline(0.22f, 0.36f, 0.22f);
	const FLinearColor BuyableOutline(1.f, 0.78f, 0.1f);
	const FLinearColor PoorOutline(0.8f, 0.2f, 0.15f);
	const FLinearColor LockedOutline(0.35f, 0.35f, 0.37f);
	const FLinearColor LockedCross(0.95f, 0.8f, 0.1f);
	const FLinearColor MutedText(0.65f, 0.65f, 0.65f);
}

// --- Buy button ---

void UTalentBuyButton::Setup(FName InNodeId, UTalentTreeWidget* InTree)
{
	NodeId = InNodeId;
	Tree = InTree;
	OnClicked.AddDynamic(this, &UTalentBuyButton::HandleClicked);
}

void UTalentBuyButton::HandleClicked()
{
	if (UTalentTreeWidget* TreeWidget = Tree.Get())
	{
		TreeWidget->BuyNode(NodeId);
	}
}

// --- Tree ---

void UTalentTreeWidget::BuildLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	NodeCanvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	AddStretched(Root, NodeCanvas);

	AddToCanvas(Root, MakeText(TEXT("Talents"), 36), FAnchors(0.f, 0.f), FVector2D::ZeroVector, FVector2D(40.f, 30.f));
	PointsText = MakeText(TEXT(""), 24, BuyableOutline);
	AddToCanvas(Root, PointsText, FAnchors(1.f, 0.f), FVector2D(1.f, 0.f), FVector2D(-40.f, 36.f));

	AddToCanvas(Root, MakeText(TEXT("Drag to move the tree"), 14, MutedText), FAnchors(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -40.f));

	UButton* BackButton = MakeButton(TEXT("Back"));
	BackButton->OnClicked.AddDynamic(this, &UTalentTreeWidget::HandleBackClicked);
	AddToCanvas(Root, MakeSized(BackButton, 200.f, 48.f), FAnchors(0.f, 1.f), FVector2D(0.f, 1.f), FVector2D(40.f, -30.f));
}

void UTalentTreeWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::Visible);   // the background must take mouse clicks for dragging

	UMetaProgressionSubsystem* Meta = GetMeta();
	if (Meta && !bBoundToMeta)
	{
		bBoundToMeta = true;
		Meta->OnChanged.AddDynamic(this, &UTalentTreeWidget::RebuildTree);
	}
	RebuildTree();
}

UMetaProgressionSubsystem* UTalentTreeWidget::GetMeta() const
{
	const UGameInstance* GameInstance = GetGameInstance();
	return GameInstance ? GameInstance->GetSubsystem<UMetaProgressionSubsystem>() : nullptr;
}

void UTalentTreeWidget::BuyNode(FName NodeId)
{
	if (UMetaProgressionSubsystem* Meta = GetMeta())
	{
		Meta->TryBuyNode(NodeId);
	}
}

void UTalentTreeWidget::HandleBackClicked()
{
	OnBackRequested.Broadcast();
}

void UTalentTreeWidget::RebuildTree()
{
	NodeCanvas->ClearChildren();

	const UMetaProgressionSubsystem* Meta = GetMeta();
	const UDataTable* Table = Meta ? Meta->GetTalentTable() : nullptr;
	if (!Table)
	{
		PointsText->SetText(FText::FromString(TEXT("No talent table set (Project Settings > Test1)")));
		return;
	}
	PointsText->SetText(FText::FromString(FString::Printf(TEXT("Points: %d"), Meta->GetUnspentPoints())));

	auto CellCenter = [](const FTalentNodeRow& Node)
	{
		return FVector2D(Node.UIPosition.X * CellSpacing.X, Node.UIPosition.Y * CellSpacing.Y);
	};

	// Lines first, so the cards draw on top of them.
	Table->ForeachRow<FTalentNodeRow>(TEXT("TalentLines"), [&](const FName&, const FTalentNodeRow& Node)
	{
		for (const FName& ParentId : Node.Parents)
		{
			if (const FTalentNodeRow* Parent = Table->FindRow<FTalentNodeRow>(ParentId, TEXT("TalentLines"), false))
			{
				AddLine(CellCenter(*Parent), CellCenter(Node), LineColor, 3.f);
			}
		}
	});

	PanMin = PanMax = FVector2D::ZeroVector;
	Table->ForeachRow<FTalentNodeRow>(TEXT("TalentCards"), [&](const FName& NodeId, const FTalentNodeRow& Node)
	{
		const FVector2D Center = CellCenter(Node);
		AddNodeCard(NodeId, Node, Meta->GetNodeState(NodeId), Center);
		// Any node may be dragged to the middle of the screen, no further.
		PanMin = FVector2D(FMath::Min(PanMin.X, -Center.X), FMath::Min(PanMin.Y, -Center.Y));
		PanMax = FVector2D(FMath::Max(PanMax.X, -Center.X), FMath::Max(PanMax.Y, -Center.Y));
	});
	ApplyPan();
}

void UTalentTreeWidget::ApplyPan()
{
	PanOffset = FVector2D(FMath::Clamp(PanOffset.X, PanMin.X, PanMax.X), FMath::Clamp(PanOffset.Y, PanMin.Y, PanMax.Y));
	NodeCanvas->SetRenderTranslation(PanOffset);
}

FReply UTalentTreeWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// Buttons on the cards handle their own clicks; anything reaching here is the background.
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton || InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton)
	{
		bDragging = true;
		return FReply::Handled().CaptureMouse(TakeWidget());
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UTalentTreeWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (bDragging)
	{
		// Cursor delta is in screen pixels; the tree lives in widget (DPI-scaled) units.
		const float Scale = FMath::Max(InGeometry.Scale, 0.01f);
		PanOffset += InMouseEvent.GetCursorDelta() / Scale;
		ApplyPan();
		return FReply::Handled();
	}
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

FReply UTalentTreeWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (bDragging)
	{
		bDragging = false;
		return FReply::Handled().ReleaseMouseCapture();
	}
	return Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
}

void UTalentTreeWidget::AddLine(const FVector2D& From, const FVector2D& To, const FLinearColor& Color, float Thickness)
{
	// A thin image, rotated, centered between the two points (positions are relative to screen center).
	const FVector2D Delta = To - From;
	UImage* Line = MakeImage(Color);
	AddToCanvas(NodeCanvas, Line, FAnchors(0.5f), FVector2D(0.5f), (From + To) * 0.5f, FVector2D(Delta.Size(), Thickness));
	Line->SetRenderTransformAngle(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X)));
}

void UTalentTreeWidget::AddNodeCard(FName NodeId, const FTalentNodeRow& Node, ETalentNodeState State, const FVector2D& Center)
{
	FLinearColor OutlineColor = LockedOutline;
	float OutlineThickness = 2.f;
	FString Footer;
	switch (State)
	{
	case ETalentNodeState::Owned:
		OutlineColor = OwnedOutline;
		Footer = Node.MaxRanks > 1 ? FString::Printf(TEXT("Rank %d/%d"), Node.MaxRanks, Node.MaxRanks) : TEXT("Owned");
		break;
	case ETalentNodeState::Buyable:
		OutlineColor = BuyableOutline;
		OutlineThickness = 3.f;
		break;
	case ETalentNodeState::NotEnoughPoints:
		OutlineColor = PoorOutline;
		OutlineThickness = 3.f;
		Footer = FString::Printf(TEXT("Cost %d"), Node.Cost);
		break;
	case ETalentNodeState::ComingSoon:
		Footer = TEXT("Coming soon");
		break;
	default:
		Footer = FString::Printf(TEXT("Cost %d"), Node.Cost);
		break;
	}
	// Multi-rank nodes show progress in front of the footer / Buy button: "Rank 2/5".
	const UMetaProgressionSubsystem* Meta = GetMeta();
	const int32 Rank = Meta ? Meta->GetNodeRank(NodeId) : 0;
	if (Node.MaxRanks > 1 && State != ETalentNodeState::Owned)
	{
		Footer = FString::Printf(TEXT("Rank %d/%d   %s"), Rank, Node.MaxRanks, *Footer);
	}
	const bool bCrossedOut = State == ETalentNodeState::Locked || State == ETalentNodeState::ComingSoon;
	const FLinearColor TitleColor = bCrossedOut ? MutedText : UIColors::Text;

	// Content: name, description, footer (or Buy button).
	UVerticalBox* Content = WidgetTree->ConstructWidget<UVerticalBox>();
	AddToVerticalBox(Content, MakeText(Node.DisplayName.ToString(), 14, TitleColor), HAlign_Left, FMargin(0.f));
	UTextBlock* Description = MakeText(Node.Description.ToString(), 11, MutedText);
	Description->SetAutoWrapText(true);
	AddToVerticalBox(Content, Description, HAlign_Left, FMargin(0.f, 2.f, 0.f, 4.f));

	if (State == ETalentNodeState::Buyable)
	{
		UTalentBuyButton* BuyButton = WidgetTree->ConstructWidget<UTalentBuyButton>();
		BuyButton->AddChild(MakeText(FString::Printf(TEXT("Buy (%d)"), Node.Cost), 13, FLinearColor(0.05f, 0.05f, 0.05f)));
		BuyButton->SetBackgroundColor(BuyableOutline);
		BuyButton->Setup(NodeId, this);
		// One row: "Rank 2/5" (multi-rank nodes) on the left, the Buy button on the right.
		UHorizontalBox* BuyRow = WidgetTree->ConstructWidget<UHorizontalBox>();
		UHorizontalBoxSlot* RankSlot = BuyRow->AddChildToHorizontalBox(
			MakeText(Node.MaxRanks > 1 ? FString::Printf(TEXT("Rank %d/%d"), Rank, Node.MaxRanks) : FString(), 12, MutedText));
		RankSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		RankSlot->SetVerticalAlignment(VAlign_Center);
		BuyRow->AddChildToHorizontalBox(MakeSized(BuyButton, 90.f, 26.f));
		AddToVerticalBox(Content, BuyRow, HAlign_Fill, FMargin(0.f));
	}
	else
	{
		AddToVerticalBox(Content, MakeText(Footer, 12, State == ETalentNodeState::NotEnoughPoints ? PoorOutline : MutedText), HAlign_Right, FMargin(0.f));
	}

	UBorder* Inner = WidgetTree->ConstructWidget<UBorder>();
	Inner->SetBrushColor(CardBackground);
	Inner->SetPadding(FMargin(10.f, 8.f));
	Inner->AddChild(Content);

	UBorder* Outline = WidgetTree->ConstructWidget<UBorder>();
	Outline->SetBrushColor(OutlineColor);
	Outline->SetPadding(FMargin(OutlineThickness));
	Outline->AddChild(Inner);

	UOverlay* Card = WidgetTree->ConstructWidget<UOverlay>();
	UOverlaySlot* OutlineSlot = Card->AddChildToOverlay(Outline);
	OutlineSlot->SetHorizontalAlignment(HAlign_Fill);
	OutlineSlot->SetVerticalAlignment(VAlign_Fill);

	if (bCrossedOut)
	{
		// Yellow X from corner to corner.
		UCanvasPanel* Cross = WidgetTree->ConstructWidget<UCanvasPanel>();
		const float Diagonal = CardSize.Size();
		const float Angle = FMath::RadiansToDegrees(FMath::Atan2(CardSize.Y, CardSize.X));
		for (const float Sign : {1.f, -1.f})
		{
			UImage* Stroke = MakeImage(LockedCross);
			AddToCanvas(Cross, Stroke, FAnchors(0.5f), FVector2D(0.5f), FVector2D::ZeroVector, FVector2D(Diagonal, 4.f));
			Stroke->SetRenderTransformAngle(Angle * Sign);
		}
		UOverlaySlot* CrossSlot = Card->AddChildToOverlay(Cross);
		CrossSlot->SetHorizontalAlignment(HAlign_Fill);
		CrossSlot->SetVerticalAlignment(VAlign_Fill);
	}

	USizeBox* SizedCard = MakeSized(Card, CardSize.X, CardSize.Y);
	if (State == ETalentNodeState::Owned)
	{
		SizedCard->SetRenderOpacity(0.7f);
	}
	AddToCanvas(NodeCanvas, SizedCard, FAnchors(0.5f), FVector2D(0.5f), Center);
}
