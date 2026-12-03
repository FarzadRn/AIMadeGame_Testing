#include "UI/MatchHUDWidget.h"

#include "Building/BuildComponent.h"
#include "Items/CraftingComponent.h"
#include "Items/GunTypes.h"
#include "UI/BuildWindowWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Combat/MeleeAttackComponent.h"
#include "Combat/RangedAttackComponent.h"
#include "Combat/SpellCasterComponent.h"
#include "Combat/SpellTypes.h"
#include "Common/GameEventsSubsystem.h"
#include "Common/Test1GameplayTags.h"
#include "Common/Test1Settings.h"
#include "Engine/DataTable.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Items/MeleeFormTypes.h"
#include "Match/Core.h"
#include "Match/MatchGameState.h"
#include "Match/MatchSettings.h"
#include "Player/PlayerCharacter.h"
#include "Resources/ResourcesComponent.h"
#include "Stats/StatsComponent.h"

namespace
{
	constexpr float StatBarWidth = 320.f;
	constexpr float WaveBarWidth = 440.f;
	constexpr int32 FloatingTextPoolSize = 48;
	const FLinearColor GunMutedText(0.6f, 0.6f, 0.56f);
	const FLinearColor HitMarkerColor(1.f, 0.35f, 0.29f);
	constexpr float CrosshairMinGap = 4.f;
	constexpr float CrosshairArmLength = 8.f;
	constexpr float HitMarkerShowSeconds = 0.15f;
	const FLinearColor GunReloadColor(0.94f, 0.62f, 0.15f);
	/** Generator "+n" text starts this far above the building's top. */
	constexpr float WorldGainHeightCm = 40.f;
	constexpr float MessageDurationSeconds = 3.f;
	constexpr float MessageFadeSeconds = 0.6f;
	constexpr float CoreAlertCooldownSeconds = 5.f;
	constexpr float LowHealthFraction = 0.25f;
	constexpr float EdgeThickness = 40.f;

	FString FormatWholeNumber(float Value)
	{
		return FString::Printf(TEXT("%d"), FMath::FloorToInt(Value));
	}
}

// --- Layout ---

void UMatchHUDWidget::BuildLayout()
{
	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>();
	WidgetTree->RootWidget = Root;

	BuildLowHealthEdges(*Root);
	BuildPlayerStats(*Root);
	BuildMatchInfo(*Root);
	BuildResources(*Root);
	BuildCenter(*Root);
	BuildEquipment(*Root);
	BuildBuildMode(*Root);
	BuildFloatingTextPool(*Root);
}

void UMatchHUDWidget::BuildPlayerStats(UCanvasPanel& Root)
{
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	AddToCanvas(&Root, Box, FAnchors(0.f, 0.f), FVector2D::ZeroVector, FVector2D(24.f, 20.f));

	HealthBar = MakeBar(UIColors::Health);
	ManaBar = MakeBar(UIColors::Mana);
	ArmorText = MakeText(TEXT("Armor 0"), 11);
	AddToVerticalBox(Box, MakeSized(HealthBar, StatBarWidth, 24.f), HAlign_Left);
	AddToVerticalBox(Box, MakeSized(ManaBar, StatBarWidth, 15.f), HAlign_Left);
	AddToVerticalBox(Box, ArmorText, HAlign_Left);
}

void UMatchHUDWidget::BuildMatchInfo(UCanvasPanel& Root)
{
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	AddToCanvas(&Root, Box, FAnchors(0.5f, 0.f), FVector2D(0.5f, 0.f), FVector2D(0.f, 12.f));

	TimerText = MakeText(TEXT("00:00"), 20);
	AddToVerticalBox(Box, TimerText, HAlign_Center, FMargin(0.f, 0.f, 0.f, 6.f));

	// Progress bar with a marker per wave on top of it.
	UOverlay* WaveBarOverlay = WidgetTree->ConstructWidget<UOverlay>();
	WaveProgressBar = MakeBar(UIColors::WaveBar);
	WaveProgressBar->SetPercent(0.f);
	WaveMarkerCanvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	for (UWidget* Layer : {static_cast<UWidget*>(WaveProgressBar), static_cast<UWidget*>(WaveMarkerCanvas)})
	{
		UOverlaySlot* LayerSlot = WaveBarOverlay->AddChildToOverlay(Layer);
		LayerSlot->SetHorizontalAlignment(HAlign_Fill);
		LayerSlot->SetVerticalAlignment(VAlign_Fill);
	}
	AddToVerticalBox(Box, MakeSized(WaveBarOverlay, WaveBarWidth, 24.f), HAlign_Center);

	CoreHealthBar = MakeBar(UIColors::Core);
	AddToVerticalBox(Box, MakeSized(CoreHealthBar, WaveBarWidth, 14.f), HAlign_Center, FMargin(0.f, 8.f, 0.f, 0.f));
}

void UMatchHUDWidget::BuildWaveMarkers(const UMatchSettings& Settings)
{
	const float FinalWaveTime = FMath::Max(Settings.GetFinalWaveTime(), 1.f);
	for (int32 Wave = 1; Wave <= Settings.WaveCount; ++Wave)
	{
		UImage* Marker = MakeImage(UIColors::Text);
		const float Fraction = Settings.GetWaveStartTime(Wave) / FinalWaveTime;
		AddToCanvas(WaveMarkerCanvas, Marker, FAnchors(Fraction, 0.5f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector, FVector2D(4.f, 32.f));
		WaveMarkers.Add(Marker);
	}
}

void UMatchHUDWidget::BuildResources(UCanvasPanel& Root)
{
	UVerticalBox* Box = WidgetTree->ConstructWidget<UVerticalBox>();
	AddToCanvas(&Root, Box, FAnchors(1.f, 0.f), FVector2D(1.f, 0.f), FVector2D(-24.f, 16.f));

	WoodText = MakeText(TEXT("Wood: 0"), 20, UIColors::Wood);
	StoneText = MakeText(TEXT("Stone: 0"), 20, UIColors::Stone);
	IronText = MakeText(TEXT("Iron: 0"), 20, UIColors::Iron);
	for (UTextBlock* Text : {WoodText.Get(), StoneText.Get(), IronText.Get()})
	{
		Text->SetJustification(ETextJustify::Right);
		AddToVerticalBox(Box, Text, HAlign_Right);
	}
}

void UMatchHUDWidget::BuildCenter(UCanvasPanel& Root)
{
	// Four short arms around an empty center; UpdateCrosshair moves them out with the gun spread.
	CrosshairCanvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	AddStretched(&Root, CrosshairCanvas);
	constexpr float Gap = 4.f;
	constexpr float Length = 8.f;
	constexpr float Thickness = 2.f;
	constexpr float ArmOffset = Gap + Length * 0.5f;
	const FVector2D Vertical(Thickness, Length);
	const FVector2D Horizontal(Length, Thickness);
	CrosshairArms.Add(AddToCanvas(CrosshairCanvas, MakeImage(UIColors::Text), FAnchors(0.5f), FVector2D(0.5f), FVector2D(0.f, -ArmOffset), Vertical));
	CrosshairArms.Add(AddToCanvas(CrosshairCanvas, MakeImage(UIColors::Text), FAnchors(0.5f), FVector2D(0.5f), FVector2D(0.f, ArmOffset), Vertical));
	CrosshairArms.Add(AddToCanvas(CrosshairCanvas, MakeImage(UIColors::Text), FAnchors(0.5f), FVector2D(0.5f), FVector2D(-ArmOffset, 0.f), Horizontal));
	CrosshairArms.Add(AddToCanvas(CrosshairCanvas, MakeImage(UIColors::Text), FAnchors(0.5f), FVector2D(0.5f), FVector2D(ArmOffset, 0.f), Horizontal));

	// Hit marker: four short red diagonals, shown briefly when a shot hits an enemy.
	HitMarker = WidgetTree->ConstructWidget<UCanvasPanel>();
	AddStretched(CrosshairCanvas, HitMarker);
	HitMarker->SetVisibility(ESlateVisibility::Hidden);
	for (const FVector2D Corner : {FVector2D(-1.f, -1.f), FVector2D(1.f, -1.f), FVector2D(-1.f, 1.f), FVector2D(1.f, 1.f)})
	{
		UImage* Line = MakeImage(HitMarkerColor);
		Line->SetRenderTransformAngle(Corner.X * Corner.Y > 0.f ? 45.f : -45.f);
		AddToCanvas(HitMarker, Line, FAnchors(0.5f), FVector2D(0.5f), Corner * 8.f, FVector2D(7.f, 2.f));
	}

	InteractPromptText = MakeText(TEXT(""), 18);
	InteractPromptText->SetVisibility(ESlateVisibility::Collapsed);
	AddToCanvas(&Root, InteractPromptText, FAnchors(0.5f), FVector2D(0.5f, 0.f), FVector2D(0.f, 36.f));

	MessageText = MakeText(TEXT(""), 30);
	MessageText->SetVisibility(ESlateVisibility::Collapsed);
	AddToCanvas(&Root, MessageText, FAnchors(0.5f, 0.28f), FVector2D(0.5f), FVector2D::ZeroVector);
}

void UMatchHUDWidget::BuildEquipment(UCanvasPanel& Root)
{
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	AddToCanvas(&Root, Row, FAnchors(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -24.f));

	MeleeText = MakeText(TEXT("Fist"), 22);
	MeleeText->SetJustification(ETextJustify::Right);

	UHorizontalBoxSlot* MeleeSlot = Row->AddChildToHorizontalBox(MakeSized(MeleeText, 280.f, 32.f));
	MeleeSlot->SetPadding(FMargin(0.f, 0.f, 24.f, 0.f));
	MeleeSlot->SetVerticalAlignment(VAlign_Bottom);

	// Gun slot: status line, "Pistol 12 / 16   9mm 48", reload bar. Hidden until a gun is owned.
	RangedSlot = WidgetTree->ConstructWidget<UVerticalBox>();
	RangedSlot->SetVisibility(ESlateVisibility::Collapsed);
	RangedStatusText = MakeText(TEXT("Ready"), 12, GunMutedText);
	AddToVerticalBox(RangedSlot, RangedStatusText, HAlign_Left, FMargin(0.f));

	UHorizontalBox* GunLine = WidgetTree->ConstructWidget<UHorizontalBox>();
	RangedText = MakeText(TEXT(""), 20);
	RangedRoundsText = MakeText(TEXT(""), 22);
	RangedAmmoText = MakeText(TEXT(""), 14, GunMutedText);
	GunLine->AddChildToHorizontalBox(RangedText)->SetVerticalAlignment(VAlign_Bottom);
	UHorizontalBoxSlot* RoundsSlot = GunLine->AddChildToHorizontalBox(RangedRoundsText);
	RoundsSlot->SetPadding(FMargin(10.f, 0.f, 14.f, 0.f));
	RoundsSlot->SetVerticalAlignment(VAlign_Bottom);
	UHorizontalBoxSlot* AmmoSlot = GunLine->AddChildToHorizontalBox(RangedAmmoText);
	AmmoSlot->SetVerticalAlignment(VAlign_Bottom);
	AmmoSlot->SetPadding(FMargin(0.f, 0.f, 0.f, 3.f));
	AddToVerticalBox(RangedSlot, GunLine, HAlign_Left, FMargin(0.f));

	ReloadBar = MakeBar(GunReloadColor);
	ReloadBar->SetVisibility(ESlateVisibility::Hidden);
	AddToVerticalBox(RangedSlot, MakeSized(ReloadBar, 200.f, 4.f), HAlign_Left, FMargin(0.f, 3.f, 0.f, 0.f));

	OtherGunsText = MakeText(TEXT(""), 13, GunMutedText);
	OtherGunsText->SetVisibility(ESlateVisibility::Collapsed);
	AddToVerticalBox(RangedSlot, OtherGunsText, HAlign_Left, FMargin(0.f, 6.f, 0.f, 0.f));

	USizeBox* GunSlotBox = WidgetTree->ConstructWidget<USizeBox>();
	GunSlotBox->SetWidthOverride(280.f);   // height grows with the other-guns list
	GunSlotBox->SetContent(RangedSlot);
	UHorizontalBoxSlot* GunSlot = Row->AddChildToHorizontalBox(GunSlotBox);
	GunSlot->SetVerticalAlignment(VAlign_Bottom);
}

void UMatchHUDWidget::BuildBuildMode(UCanvasPanel& Root)
{
	// Hugs the right edge, so it never hides what the player is aiming at.
	BuildWindow = CreateWidget<UBuildWindowWidget>(this, UBuildWindowWidget::StaticClass());
	BuildWindow->SetVisibility(ESlateVisibility::Collapsed);
	AddToCanvas(&Root, BuildWindow, FAnchors(1.f, 0.5f), FVector2D(1.f, 0.5f), FVector2D(-8.f, 0.f));

	BuildHintText = MakeText(TEXT("Left click: place    R: rotate    Wheel: change    Right click: leave"), 13);
	BuildHintText->SetVisibility(ESlateVisibility::Collapsed);
	AddToCanvas(&Root, BuildHintText, FAnchors(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -62.f));
}

void UMatchHUDWidget::BuildLowHealthEdges(UCanvasPanel& Root)
{
	LowHealthCanvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	AddStretched(&Root, LowHealthCanvas);
	LowHealthCanvas->SetVisibility(ESlateVisibility::Collapsed);

	const FLinearColor EdgeColor(UIColors::Danger.R, UIColors::Danger.G, UIColors::Danger.B, 0.35f);
	struct FEdge { FAnchors Anchors; FVector2D Alignment; FMargin Offsets; };
	const FEdge Edges[] = {
		{FAnchors(0.f, 0.f, 1.f, 0.f), FVector2D(0.f, 0.f), FMargin(0.f, 0.f, 0.f, EdgeThickness)},
		{FAnchors(0.f, 1.f, 1.f, 1.f), FVector2D(0.f, 1.f), FMargin(0.f, 0.f, 0.f, EdgeThickness)},
		{FAnchors(0.f, 0.f, 0.f, 1.f), FVector2D(0.f, 0.f), FMargin(0.f, 0.f, EdgeThickness, 0.f)},
		{FAnchors(1.f, 0.f, 1.f, 1.f), FVector2D(1.f, 0.f), FMargin(0.f, 0.f, EdgeThickness, 0.f)},
	};
	for (const FEdge& Edge : Edges)
	{
		UCanvasPanelSlot* EdgeSlot = LowHealthCanvas->AddChildToCanvas(MakeImage(EdgeColor));
		EdgeSlot->SetAnchors(Edge.Anchors);
		EdgeSlot->SetAlignment(Edge.Alignment);
		EdgeSlot->SetOffsets(Edge.Offsets);
	}
}

void UMatchHUDWidget::BuildFloatingTextPool(UCanvasPanel& Root)
{
	FloatingTextCanvas = WidgetTree->ConstructWidget<UCanvasPanel>();
	AddStretched(&Root, FloatingTextCanvas);

	FloatingTexts.SetNum(FloatingTextPoolSize);
	for (FFloatingText& Entry : FloatingTexts)
	{
		Entry.Text = MakeText(TEXT(""), 22);
		Entry.Text->SetVisibility(ESlateVisibility::Collapsed);
		Entry.CanvasSlot = AddToCanvas(FloatingTextCanvas, Entry.Text, FAnchors(0.5f), FVector2D(0.5f), FVector2D::ZeroVector);
	}
}

// --- Lifetime and binding ---

void UMatchHUDWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// The HUD never takes mouse input.
	SetVisibility(ESlateVisibility::HitTestInvisible);

	if (UGameEventsSubsystem* GameEvents = GetWorld()->GetSubsystem<UGameEventsSubsystem>())
	{
		DamageDealtHandle = GameEvents->OnDamageDealt.AddUObject(this, &UMatchHUDWidget::HandleDamageDealt);
		MythicalArmorHandle = GameEvents->OnMythicalArmorDropped.AddUObject(this, &UMatchHUDWidget::HandleMythicalArmorDropped);
	}
	TryBindPlayer();
	TryBindMatch();
}

void UMatchHUDWidget::NativeDestruct()
{
	if (UGameEventsSubsystem* GameEvents = GetWorld() ? GetWorld()->GetSubsystem<UGameEventsSubsystem>() : nullptr)
	{
		GameEvents->OnDamageDealt.Remove(DamageDealtHandle);
		GameEvents->OnMythicalArmorDropped.Remove(MythicalArmorHandle);
	}
	Super::NativeDestruct();
}

void UMatchHUDWidget::TryBindPlayer()
{
	APlayerCharacter* Player = Cast<APlayerCharacter>(GetOwningPlayerPawn());
	if (!Player || BoundPlayer.Get() == Player)
	{
		return;
	}
	BoundPlayer = Player;

	UStatsComponent* Stats = Player->GetStatsComponent();
	Stats->OnHealthChanged.AddDynamic(this, &UMatchHUDWidget::HandleHealthChanged);
	Stats->OnManaChanged.AddDynamic(this, &UMatchHUDWidget::HandleManaChanged);
	Stats->OnStatsChanged.AddDynamic(this, &UMatchHUDWidget::HandleStatsChanged);
	Player->GetResourcesComponent()->OnResourceChanged.AddDynamic(this, &UMatchHUDWidget::HandleResourceChanged);
	Player->GetMeleeAttackComponent()->OnMeleeFormChanged.AddDynamic(this, &UMatchHUDWidget::HandleMeleeFormChanged);
	Player->GetBuildComponent()->OnBuildModeChanged.AddDynamic(this, &UMatchHUDWidget::HandleBuildModeChanged);
	Player->GetBuildComponent()->OnBuildSelectionChanged.AddDynamic(this, &UMatchHUDWidget::RefreshBuildWindow);
	Player->GetCraftingComponent()->OnCraftingChanged.AddDynamic(this, &UMatchHUDWidget::RefreshRangedSlot);
	Player->GetRangedAttackComponent()->OnRangedStateChanged.AddDynamic(this, &UMatchHUDWidget::RefreshRangedSlot);
	Player->GetRangedAttackComponent()->OnShotFired.AddUObject(this, &UMatchHUDWidget::HandleShotFired);
	Player->GetSpellCasterComponent()->OnSpellStateChanged.AddDynamic(this, &UMatchHUDWidget::RefreshRangedSlot);

	HandleHealthChanged(Stats->GetCurrentHealth(), Stats->GetMaxHealth());
	HandleManaChanged(Stats->GetCurrentMana(), Stats->GetMaxMana());
	HandleStatsChanged();
	HandleMeleeFormChanged();
	RefreshResources();
	RefreshRangedSlot();
}

void UMatchHUDWidget::TryBindMatch()
{
	AMatchGameState* MatchGameState = AMatchGameState::Get(this);
	if (!MatchGameState)
	{
		return;
	}

	if (!bMatchEventsBound)
	{
		bMatchEventsBound = true;
		MatchGameState->OnWaveStarted.AddDynamic(this, &UMatchHUDWidget::HandleWaveStarted);
		MatchGameState->OnWaveCleared.AddDynamic(this, &UMatchHUDWidget::HandleWaveCleared);
	}
	// On a co-op client the settings replicate a moment after the game state appears.
	const UMatchSettings* Settings = MatchGameState->GetMatchSettings();
	if (Settings && WaveMarkers.IsEmpty())
	{
		BuildWaveMarkers(*Settings);
	}

	ACore* Core = MatchGameState->GetCore();
	if (Core && !BoundCore.IsValid())
	{
		BoundCore = Core;
		UStatsComponent* CoreStats = Core->GetStatsComponent();
		CoreStats->OnHealthChanged.AddDynamic(this, &UMatchHUDWidget::HandleCoreHealthChanged);
		HandleCoreHealthChanged(CoreStats->GetCurrentHealth(), CoreStats->GetMaxHealth());
	}
}

// --- Event handlers ---

void UMatchHUDWidget::HandleHealthChanged(float CurrentHealth, float MaxHealth)
{
	HealthFraction = MaxHealth > 0.f ? CurrentHealth / MaxHealth : 0.f;
	SetBarFraction(HealthBar, HealthFraction);
}

void UMatchHUDWidget::HandleManaChanged(float CurrentMana, float MaxMana)
{
	SetBarFraction(ManaBar, MaxMana > 0.f ? CurrentMana / MaxMana : 0.f);
	if (BoundPlayer.IsValid() && BoundPlayer->IsMage())
	{
		RefreshSpellSlot(*BoundPlayer);   // "Not enough mana" comes and goes with the mana
	}
}

void UMatchHUDWidget::HandleStatsChanged()
{
	if (const APlayerCharacter* Player = BoundPlayer.Get())
	{
		const float Armor = Player->GetStatsComponent()->GetStatValue(Test1Tags::Stat_Armor, FGameplayTagContainer::EmptyContainer);
		ArmorText->SetText(FText::FromString(TEXT("Armor ") + FormatWholeNumber(Armor)));
	}
}

void UMatchHUDWidget::HandleResourceChanged(FGameplayTag ResourceTag, float NewAmount, float Delta, bool bShowGainPopup)
{
	RefreshResources();
	RefreshBuildWindow();
	RefreshRangedSlot();

	if (bShowGainPopup && Delta >= 1.f)
	{
		// Scattered to the right of the crosshair, rising and fading.
		const FVector2D Position(FMath::FRandRange(40.f, 120.f), FMath::FRandRange(-20.f, 30.f));
		SpawnFloatingText(TEXT("+") + FormatWholeNumber(Delta), GetResourceColor(ResourceTag), FAnchors(0.5f), Position, 24, 1.4f, 90.f);
	}
}

void UMatchHUDWidget::HandleMeleeFormChanged()
{
	const APlayerCharacter* Player = BoundPlayer.Get();
	const FMeleeFormRow* Form = Player ? Player->GetMeleeAttackComponent()->GetCurrentForm() : nullptr;
	MeleeText->SetText(Form && !Form->DisplayName.IsEmpty() ? Form->DisplayName : FText::FromString(TEXT("Fist")));
}

void UMatchHUDWidget::RefreshRangedSlot()
{
	const APlayerCharacter* Player = BoundPlayer.Get();
	if (Player && Player->IsMage())
	{
		RefreshSpellSlot(*Player);
		return;
	}
	const URangedAttackComponent* Ranged = Player ? Player->GetRangedAttackComponent() : nullptr;
	const FGunRow* Gun = Ranged ? Ranged->GetSelectedGun() : nullptr;
	RangedSlot->SetVisibility(Gun ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!Gun)
	{
		return;
	}

	const int32 Loaded = Ranged->GetLoadedRounds();
	const float AmmoHeld = Player->GetResourcesComponent()->GetResourceAmount(Gun->AmmoTag);
	const bool bOutOfAmmo = Loaded <= 0 && AmmoHeld < 1.f;

	RangedText->SetText(Gun->DisplayName);
	RangedRoundsText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), Loaded, Ranged->GetMagazineSize(*Gun))));
	RangedRoundsText->SetColorAndOpacity(FSlateColor(Loaded > 0 ? UIColors::Text : UIColors::Damage));
	RangedAmmoText->SetText(FText::FromString(Test1Tags::GetShortName(Gun->AmmoTag) + TEXT(" ") + FormatWholeNumber(AmmoHeld)));
	RangedAmmoText->SetColorAndOpacity(FSlateColor(bOutOfAmmo ? UIColors::Damage : GunMutedText));

	if (Ranged->IsReloading())
	{
		RangedStatusText->SetText(FText::FromString(TEXT("Reloading")));
		RangedStatusText->SetColorAndOpacity(FSlateColor(GunMutedText));
	}
	else if (bOutOfAmmo)
	{
		RangedStatusText->SetText(FText::FromString(TEXT("No ammo left")));
		RangedStatusText->SetColorAndOpacity(FSlateColor(UIColors::Damage));
	}
	else
	{
		RangedStatusText->SetText(FText::FromString(Loaded > 0 ? TEXT("Ready") : TEXT("Empty: press R")));
		RangedStatusText->SetColorAndOpacity(FSlateColor(GunMutedText));
	}
	ReloadBar->SetVisibility(Ranged->IsReloading() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);

	// Spare ammo of every other owned gun.
	FString OtherGuns;
	const UDataTable* GunTable = UTest1Settings::Get().GunTable.LoadSynchronous();
	for (const FName& RowName : Ranged->GetOwnedGunRows())
	{
		const FGunRow* Other = GunTable ? GunTable->FindRow<FGunRow>(RowName, TEXT("HUD other guns"), false) : nullptr;
		if (Other && Other != Gun)
		{
			OtherGuns += FString::Printf(TEXT("\n%d  %s  %s: %s"), Other->Slot, *Other->DisplayName.ToString(),
				*Test1Tags::GetShortName(Other->AmmoTag), *FormatWholeNumber(Player->GetResourcesComponent()->GetResourceAmount(Other->AmmoTag)));
		}
	}
	OtherGunsText->SetText(FText::FromString(TEXT("Other guns") + OtherGuns));
	OtherGunsText->SetVisibility(OtherGuns.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UMatchHUDWidget::RefreshSpellSlot(const APlayerCharacter& Player)
{
	const USpellCasterComponent* Caster = Player.GetSpellCasterComponent();
	const FSpellRow* Spell = Caster->GetSelectedSpell();
	RangedSlot->SetVisibility(Spell ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!Spell)
	{
		return;
	}

	const bool bAffordable = Caster->CanAfford(*Spell);
	RangedStatusText->SetText(FText::FromString(bAffordable ? TEXT("Ready") : TEXT("Not enough mana")));
	RangedStatusText->SetColorAndOpacity(FSlateColor(bAffordable ? GunMutedText : UIColors::Damage));
	RangedText->SetText(Spell->DisplayName);
	RangedRoundsText->SetText(FText::FromString(FString::Printf(TEXT("%s mana"), *FormatWholeNumber(Caster->GetManaCost(*Spell)))));
	RangedRoundsText->SetColorAndOpacity(FSlateColor(bAffordable ? UIColors::Text : UIColors::Damage));
	RangedAmmoText->SetText(FText::GetEmpty());
	ReloadBar->SetVisibility(ESlateVisibility::Hidden);

	// The other known spells and their keys.
	FString OtherSpells;
	const UDataTable* SpellTable = UTest1Settings::Get().SpellTable.LoadSynchronous();
	for (const FName& RowName : Caster->GetKnownSpellRows())
	{
		const FSpellRow* Other = SpellTable ? SpellTable->FindRow<FSpellRow>(RowName, TEXT("HUD other spells"), false) : nullptr;
		if (Other && Other != Spell)
		{
			OtherSpells += FString::Printf(TEXT("\n%d  %s"), Other->Slot, *Other->DisplayName.ToString());
		}
	}
	OtherGunsText->SetText(FText::FromString(TEXT("Other spells") + OtherSpells));
	OtherGunsText->SetVisibility(OtherSpells.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UMatchHUDWidget::UpdateReloadBar()
{
	const APlayerCharacter* Player = BoundPlayer.Get();
	const URangedAttackComponent* Ranged = Player ? Player->GetRangedAttackComponent() : nullptr;
	if (Ranged && Ranged->IsReloading())
	{
		SetBarFraction(ReloadBar, Ranged->GetReloadProgress());
	}
}

void UMatchHUDWidget::HandleBuildModeChanged(bool bInBuildMode)
{
	const ESlateVisibility BuildUIVisibility = bInBuildMode ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	BuildWindow->SetVisibility(BuildUIVisibility);
	BuildHintText->SetVisibility(BuildUIVisibility);
	RefreshBuildWindow();
}

void UMatchHUDWidget::RefreshBuildWindow()
{
	const APlayerCharacter* Player = BoundPlayer.Get();
	if (Player && Player->GetBuildComponent()->IsInBuildMode())
	{
		BuildWindow->Refresh(*Player->GetBuildComponent(), *Player->GetResourcesComponent());
	}
}

void UMatchHUDWidget::HandleWaveStarted(int32 WaveNumber)
{
	const AMatchGameState* MatchGameState = AMatchGameState::Get(this);
	const bool bFinalWave = MatchGameState && MatchGameState->GetMatchSettings() && WaveNumber >= MatchGameState->GetMatchSettings()->WaveCount;
	ShowMessage(bFinalWave ? TEXT("Final wave incoming") : FString::Printf(TEXT("Wave %d incoming"), WaveNumber), UIColors::Danger);
}

void UMatchHUDWidget::HandleWaveCleared(int32 WaveNumber)
{
	const AMatchGameState* MatchGameState = AMatchGameState::Get(this);
	const int32 Points = MatchGameState ? MatchGameState->GetPointsPerWaveCleared() : 1;
	ShowMessage(FString::Printf(TEXT("Wave %d cleared: +%d talent point%s"), WaveNumber, Points, Points == 1 ? TEXT("") : TEXT("s")), UIColors::Victory);
}

void UMatchHUDWidget::HandleCoreHealthChanged(float CurrentHealth, float MaxHealth)
{
	SetBarFraction(CoreHealthBar, MaxHealth > 0.f ? CurrentHealth / MaxHealth : 0.f);

	const double Now = GetWorld()->GetTimeSeconds();
	if (LastCoreHealth >= 0.f && CurrentHealth < LastCoreHealth && Now - LastCoreAlertTime >= CoreAlertCooldownSeconds)
	{
		LastCoreAlertTime = Now;
		ShowMessage(TEXT("Core under attack"), UIColors::Danger);
	}
	LastCoreHealth = CurrentHealth;
}

void UMatchHUDWidget::HandleDamageDealt(const UStatsComponent* Target, const FDamageInfo& DamageInfo, float DamageTaken)
{
	APlayerController* PlayerController = GetOwningPlayer();
	if (!Target || !PlayerController || DamageInfo.DamageInstigator != BoundPlayer.Get() || DamageTaken <= 0.f)
	{
		return;
	}

	const FVector WorldLocation = Target->GetOwner()->GetActorLocation() + FVector(0.f, 0.f, 60.f);
	FVector2D ScreenPosition;
	if (!UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PlayerController, WorldLocation, ScreenPosition, true))
	{
		return;
	}

	ScreenPosition += FVector2D(FMath::FRandRange(-20.f, 20.f), FMath::FRandRange(-10.f, 10.f));
	const int32 ShownDamage = FMath::Max(1, FMath::RoundToInt(DamageTaken));
	SpawnFloatingText(FString::Printf(TEXT("%d"), ShownDamage), UIColors::Damage, FAnchors(0.f), ScreenPosition, 20, 0.9f, 60.f);
}

void UMatchHUDWidget::HandleMythicalArmorDropped(APawn* Receiver)
{
	if (Receiver == BoundPlayer.Get())
	{
		SpawnFloatingText(TEXT("+Mythical armor"), UIColors::Mythical, FAnchors(0.5f), FVector2D(80.f, -40.f), 26, 2.f, 90.f);
	}
}

// --- Per-frame ---

void UMatchHUDWidget::UpdateHUD(float DeltaSeconds)
{
	if (!BoundPlayer.IsValid())
	{
		TryBindPlayer();
	}
	if (!BoundCore.IsValid() || !bMatchEventsBound || WaveMarkers.IsEmpty())
	{
		TryBindMatch();
	}

	UpdateMatchInfo();
	UpdateInteractPrompt();
	UpdateMessage(DeltaSeconds);
	UpdateLowHealth(DeltaSeconds);
	UpdateFloatingTexts(DeltaSeconds);
	UpdateReloadBar();
	UpdateCrosshair(DeltaSeconds);
}

void UMatchHUDWidget::RefreshResources()
{
	const APlayerCharacter* Player = BoundPlayer.Get();
	if (!Player)
	{
		return;
	}
	const UResourcesComponent* Resources = Player->GetResourcesComponent();
	WoodText->SetText(FText::FromString(TEXT("Wood: ") + FormatWholeNumber(Resources->GetResourceAmount(Test1Tags::Resource_Wood))));
	StoneText->SetText(FText::FromString(TEXT("Stone: ") + FormatWholeNumber(Resources->GetResourceAmount(Test1Tags::Resource_Stone))));
	IronText->SetText(FText::FromString(TEXT("Iron: ") + FormatWholeNumber(Resources->GetResourceAmount(Test1Tags::Resource_Iron))));
}

void UMatchHUDWidget::UpdateMatchInfo()
{
	const AMatchGameState* MatchGameState = AMatchGameState::Get(this);
	const UMatchSettings* Settings = MatchGameState ? MatchGameState->GetMatchSettings() : nullptr;
	if (!Settings)
	{
		return;
	}

	const float MatchSeconds = MatchGameState->GetMatchSeconds();
	if (MatchGameState->GetMatchState() == EMatchState::ClearRemaining)
	{
		TimerText->SetText(FText::FromString(FString::Printf(TEXT("Clear all enemies: %d left"), MatchGameState->GetEnemiesRemaining())));
	}
	else
	{
		const int32 TotalSeconds = FMath::FloorToInt(MatchSeconds);
		TimerText->SetText(FText::FromString(FString::Printf(TEXT("%02d:%02d"), TotalSeconds / 60, TotalSeconds % 60)));
	}

	SetBarFraction(WaveProgressBar, MatchSeconds / FMath::Max(Settings->GetFinalWaveTime(), 1.f));
	for (int32 Index = 0; Index < WaveMarkers.Num(); ++Index)
	{
		const bool bStarted = Index < MatchGameState->GetWavesStarted();
		WaveMarkers[Index]->SetColorAndOpacity(bStarted ? FLinearColor(0.15f, 0.15f, 0.15f) : UIColors::Text);
	}
}

void UMatchHUDWidget::UpdateInteractPrompt()
{
	FText Prompt;
	const APlayerCharacter* Player = BoundPlayer.Get();
	if (Player && Player->GetInteractPrompt(Prompt))
	{
		InteractPromptText->SetText(FText::FromString(TEXT("[E] ") + Prompt.ToString()));
		InteractPromptText->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		InteractPromptText->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UMatchHUDWidget::ShowMessage(const FString& Message, const FLinearColor& Color)
{
	MessageText->SetText(FText::FromString(Message));
	MessageText->SetColorAndOpacity(FSlateColor(Color));
	MessageText->SetRenderOpacity(1.f);
	MessageText->SetVisibility(ESlateVisibility::HitTestInvisible);
	MessageSecondsLeft = MessageDurationSeconds;
}

void UMatchHUDWidget::UpdateMessage(float DeltaSeconds)
{
	if (MessageSecondsLeft <= 0.f)
	{
		return;
	}
	MessageSecondsLeft -= DeltaSeconds;
	if (MessageSecondsLeft <= 0.f)
	{
		MessageText->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	MessageText->SetRenderOpacity(FMath::Min(1.f, MessageSecondsLeft / MessageFadeSeconds));
}

void UMatchHUDWidget::UpdateLowHealth(float DeltaSeconds)
{
	const bool bLowHealth = HealthFraction > 0.f && HealthFraction < LowHealthFraction;
	LowHealthCanvas->SetVisibility(bLowHealth ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (bLowHealth)
	{
		LowHealthPulseTime += DeltaSeconds;
		LowHealthCanvas->SetRenderOpacity(0.55f + 0.45f * FMath::Sin(LowHealthPulseTime * 5.f));
	}
}

void UMatchHUDWidget::SetCrosshairVisible(bool bVisible)
{
	CrosshairCanvas->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

// --- Floating text ---

void UMatchHUDWidget::ShowWorldGain(const AActor& Source, const FGameplayTag& ResourceTag, float Amount)
{
	if (Amount < 1.f)
	{
		return;
	}

	// Just above the top of the building.
	FVector Origin;
	FVector Extent;
	Source.GetActorBounds(true, Origin, Extent);

	FFloatingText& Entry = SpawnFloatingText(TEXT("+") + FormatWholeNumber(Amount), GetResourceColor(ResourceTag),
		FAnchors(0.f), FVector2D::ZeroVector, 24, 1.4f, 60.f);
	Entry.bWorldAnchored = true;
	Entry.WorldLocation = Origin + FVector(0.f, 0.f, Extent.Z + WorldGainHeightCm);
	Entry.WorldSource = &Source;

	FVector2D ScreenPosition;
	const bool bVisible = GetVisibleWorldPosition(Entry, ScreenPosition);
	Entry.StartPosition = ScreenPosition;
	Entry.CanvasSlot->SetPosition(ScreenPosition);
	Entry.Text->SetRenderOpacity(bVisible ? 1.f : 0.f);
}

bool UMatchHUDWidget::GetVisibleWorldPosition(const FFloatingText& Entry, FVector2D& OutPosition) const
{
	APlayerController* PlayerController = GetOwningPlayer();
	if (!PlayerController || !PlayerController->PlayerCameraManager
		|| !UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(PlayerController, Entry.WorldLocation, OutPosition, true))
	{
		return false;
	}

	// Hidden behind walls and other buildings (the generator itself and the player don't count).
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(WorldGainVisibility), false, PlayerController->GetPawn());
	QueryParams.AddIgnoredActor(Entry.WorldSource.Get());
	return !GetWorld()->LineTraceTestByChannel(PlayerController->PlayerCameraManager->GetCameraLocation(),
		Entry.WorldLocation, ECC_Visibility, QueryParams);
}

UMatchHUDWidget::FFloatingText& UMatchHUDWidget::SpawnFloatingText(const FString& Text, const FLinearColor& Color, const FAnchors& Anchors,
	const FVector2D& Position, int32 FontSize, float Lifetime, float RisePixels)
{
	// Use a free entry, or recycle the oldest one.
	FFloatingText* Entry = FloatingTexts.FindByPredicate([](const FFloatingText& Candidate) { return !Candidate.bActive; });
	if (!Entry)
	{
		Entry = &FloatingTexts[0];
		for (FFloatingText& Candidate : FloatingTexts)
		{
			if (Candidate.Age / Candidate.Lifetime > Entry->Age / Entry->Lifetime)
			{
				Entry = &Candidate;
			}
		}
	}

	Entry->bActive = true;
	Entry->Age = 0.f;
	Entry->Lifetime = Lifetime;
	Entry->RisePixels = RisePixels;
	Entry->StartPosition = Position;

	Entry->Text->SetText(FText::FromString(Text));
	Entry->Text->SetColorAndOpacity(FSlateColor(Color));
	FSlateFontInfo Font = Entry->Text->GetFont();
	Font.Size = FontSize;
	Entry->Text->SetFont(Font);
	Entry->Text->SetRenderOpacity(1.f);
	Entry->Text->SetVisibility(ESlateVisibility::HitTestInvisible);

	Entry->CanvasSlot->SetAnchors(Anchors);
	Entry->CanvasSlot->SetPosition(Position);

	Entry->bWorldAnchored = false;
	Entry->WorldSource = nullptr;
	return *Entry;
}

void UMatchHUDWidget::UpdateFloatingTexts(float DeltaSeconds)
{
	for (FFloatingText& Entry : FloatingTexts)
	{
		if (!Entry.bActive)
		{
			continue;
		}

		Entry.Age += DeltaSeconds;
		const float Progress = Entry.Age / Entry.Lifetime;
		if (Progress >= 1.f)
		{
			Entry.bActive = false;
			Entry.Text->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}

		// Fast at first, then slowing down; fades out as it rises.
		const float Eased = 1.f - FMath::Square(1.f - Progress);
		float Opacity = 1.f - Progress;
		if (Entry.bWorldAnchored)
		{
			// Follows its spot in the world as the camera moves.
			FVector2D ScreenPosition;
			if (GetVisibleWorldPosition(Entry, ScreenPosition))
			{
				Entry.StartPosition = ScreenPosition;
			}
			else
			{
				Opacity = 0.f;
			}
		}
		Entry.CanvasSlot->SetPosition(Entry.StartPosition - FVector2D(0.f, Entry.RisePixels * Eased));
		Entry.Text->SetRenderOpacity(Opacity);
	}
}


// --- Crosshair ---

void UMatchHUDWidget::UpdateCrosshair(float DeltaSeconds)
{
	if (HitMarkerSecondsLeft > 0.f)
	{
		HitMarkerSecondsLeft -= DeltaSeconds;
		if (HitMarkerSecondsLeft <= 0.f)
		{
			HitMarker->SetVisibility(ESlateVisibility::Hidden);
		}
	}

	// Gap = where the edge of the spread cone lands on screen (in widget units), at least the base gap.
	const APlayerCharacter* Player = BoundPlayer.Get();
	const URangedAttackComponent* Ranged = Player ? Player->GetRangedAttackComponent() : nullptr;
	const float SpreadDegrees = Ranged ? Ranged->GetCurrentSpreadDegrees() : 0.f;
	float Gap = CrosshairMinGap;
	const APlayerController* PlayerController = GetOwningPlayer();
	if (SpreadDegrees > 0.f && PlayerController && PlayerController->PlayerCameraManager)
	{
		const float HalfFov = FMath::DegreesToRadians(PlayerController->PlayerCameraManager->GetFOVAngle() * 0.5f);
		const float HalfViewportWidth = UWidgetLayoutLibrary::GetViewportSize(this).X * 0.5f / FMath::Max(UWidgetLayoutLibrary::GetViewportScale(this), 0.01f);
		const float SpreadEdge = FMath::Tan(FMath::DegreesToRadians(SpreadDegrees * 0.5f)) / FMath::Tan(HalfFov) * HalfViewportWidth;
		Gap = FMath::Max(CrosshairMinGap, SpreadEdge);
	}

	const float Offset = Gap + CrosshairArmLength * 0.5f;
	const FVector2D Positions[] = {FVector2D(0.f, -Offset), FVector2D(0.f, Offset), FVector2D(-Offset, 0.f), FVector2D(Offset, 0.f)};
	for (int32 Index = 0; Index < CrosshairArms.Num() && Index < 4; ++Index)
	{
		CrosshairArms[Index]->SetPosition(Positions[Index]);
	}
}

void UMatchHUDWidget::HandleShotFired(bool bHitEnemy)
{
	if (bHitEnemy)
	{
		HitMarker->SetVisibility(ESlateVisibility::HitTestInvisible);
		HitMarkerSecondsLeft = HitMarkerShowSeconds;
	}
}

void UMatchHUDWidget::ShowOrbPopup(float Amount, const FString& Suffix, const FLinearColor& Color)
{
	// Left of the crosshair (resource gains go to the right), rising and fading.
	const FVector2D Position(FMath::FRandRange(-130.f, -60.f), FMath::FRandRange(-20.f, 20.f));
	SpawnFloatingText(TEXT("+") + FormatWholeNumber(Amount) + TEXT(" ") + Suffix, Color, FAnchors(0.5f), Position, 24, 1.4f, 90.f);
}
