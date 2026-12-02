// MatchHUDWidget.h
// UMatchHUDWidget: the in-match HUD, built in C++ (see Docs/GDD.md, UI screens).
//
// Layout:
// - Top left: health bar (green), mana bar (light blue), armor (small text).
// - Top center: match timer, wave progress bar (brown) with a marker per wave, Core health bar
//   (no text).
// - Top right: Wood, Stone, Iron.
// - Center: crosshair whose gap shows the current gun spread (bloom included), hit marker on enemy hits,
//   "[E] ..." interact prompt, pop-up messages
//   ("Wave n incoming", "Wave n cleared: +1 talent point", "Core under attack").
// - Bottom center: melee form on the left; on the right the selected gun: status (Ready,
//   Reloading, "No ammo left" in red), "Pistol 12 / 16", the ammo held ("9mm 48") and a reload bar.
//   A Mage sees the selected spell there instead: status (Ready, "Not enough mana" in red), name,
//   mana cost, and the other known spells.
// - Build mode only: UBuildWindowWidget at the right edge and a one-line control hint.
// - Floating text: resource gains ("+5", colored per resource) and damage numbers (red) that rise
//   and fade. Generator gains float above the generator instead, hidden while off screen or
//   behind something. Red screen edges pulse below 25% health.
//
// Values update from events (stats, resources, melee form, waves, Core health). Per-frame work
// (timer, prompt, floating text) runs in UpdateHUD, called by AMatchPlayerController::Tick.

#pragma once

#include "CoreMinimal.h"
#include "UI/CodeBuiltWidget.h"
#include "GameplayTagContainer.h"
#include "MatchHUDWidget.generated.h"

class ACore;
class APlayerCharacter;
class UBuildWindowWidget;
class UCanvasPanel;
class UCanvasPanelSlot;
class UMatchSettings;
class UStatsComponent;
struct FDamageInfo;

UCLASS()
class TEST1_API UMatchHUDWidget : public UCodeBuiltWidget
{
	GENERATED_BODY()

public:
	/** Per-frame update, driven by the player controller (also runs while paused). */
	void UpdateHUD(float DeltaSeconds);

	void ShowMessage(const FString& Message, const FLinearColor& Color = UIColors::Text);
	void SetCrosshairVisible(bool bVisible);

	/** "+n" above a building (generators). Shown only while that spot is on screen and not behind anything. */
	void ShowWorldGain(const AActor& Source, const FGameplayTag& ResourceTag, float Amount);

	/** "+n HP" style popup left of the crosshair (pickup orbs). */
	void ShowOrbPopup(float Amount, const FString& Suffix, const FLinearColor& Color);

protected:
	virtual void BuildLayout() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

private:
	struct FFloatingText
	{
		UTextBlock* Text = nullptr;
		UCanvasPanelSlot* CanvasSlot = nullptr;
		FVector2D StartPosition = FVector2D::ZeroVector;
		float RisePixels = 0.f;
		float Age = 0.f;
		float Lifetime = 0.f;
		bool bActive = false;

		/** World-anchored entries follow WorldLocation on screen and hide when it is blocked from view. */
		bool bWorldAnchored = false;
		FVector WorldLocation = FVector::ZeroVector;
		TWeakObjectPtr<const AActor> WorldSource;
	};

	// --- Layout ---
	void BuildPlayerStats(UCanvasPanel& Root);
	void BuildMatchInfo(UCanvasPanel& Root);
	void BuildResources(UCanvasPanel& Root);
	void BuildCenter(UCanvasPanel& Root);
	void BuildEquipment(UCanvasPanel& Root);
	void BuildBuildMode(UCanvasPanel& Root);
	void BuildLowHealthEdges(UCanvasPanel& Root);
	void BuildFloatingTextPool(UCanvasPanel& Root);
	void BuildWaveMarkers(const UMatchSettings& Settings);

	// --- Binding (the pawn and the Core may appear after the HUD) ---
	void TryBindPlayer();
	void TryBindMatch();

	UFUNCTION()
	void HandleHealthChanged(float CurrentHealth, float MaxHealth);

	UFUNCTION()
	void HandleManaChanged(float CurrentMana, float MaxMana);

	UFUNCTION()
	void HandleStatsChanged();

	UFUNCTION()
	void HandleResourceChanged(FGameplayTag ResourceTag, float NewAmount, float Delta, bool bShowGainPopup);

	UFUNCTION()
	void HandleMeleeFormChanged();

	/** Bottom center, right side: the owned gun and the ammo held for it (a Mage: the spell). */
	UFUNCTION()
	void RefreshRangedSlot();
	void RefreshSpellSlot(const APlayerCharacter& Player);

	UFUNCTION()
	void HandleBuildModeChanged(bool bInBuildMode);

	UFUNCTION()
	void RefreshBuildWindow();

	UFUNCTION()
	void HandleWaveStarted(int32 WaveNumber);

	UFUNCTION()
	void HandleWaveCleared(int32 WaveNumber);

	UFUNCTION()
	void HandleCoreHealthChanged(float CurrentHealth, float MaxHealth);

	void HandleDamageDealt(const UStatsComponent* Target, const FDamageInfo& DamageInfo, float DamageTaken);
	void HandleMythicalArmorDropped(APawn* Receiver);

	// --- Updates ---
	void RefreshResources();
	void UpdateMatchInfo();
	void UpdateInteractPrompt();
	void UpdateMessage(float DeltaSeconds);
	void UpdateLowHealth(float DeltaSeconds);
	void UpdateFloatingTexts(float DeltaSeconds);
	void UpdateReloadBar();
	/** Crosshair gap follows the selected gun's spread (bloom included); hit marker fades. */
	void UpdateCrosshair(float DeltaSeconds);
	void HandleShotFired(bool bHitEnemy);
	FFloatingText& SpawnFloatingText(const FString& Text, const FLinearColor& Color, const FAnchors& Anchors,
		const FVector2D& Position, int32 FontSize, float Lifetime, float RisePixels);

	/** Screen position of a world-anchored entry; false if it is off screen or something blocks the view. */
	bool GetVisibleWorldPosition(const FFloatingText& Entry, FVector2D& OutPosition) const;

	// --- Widgets (owned by the widget tree) ---
	UPROPERTY(Transient) TObjectPtr<UProgressBar> HealthBar;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> ManaBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> ArmorText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TimerText;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> WaveProgressBar;
	UPROPERTY(Transient) TObjectPtr<UCanvasPanel> WaveMarkerCanvas;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> CoreHealthBar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> WoodText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> StoneText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> IronText;
	UPROPERTY(Transient) TObjectPtr<UCanvasPanel> CrosshairCanvas;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> InteractPromptText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MessageText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> MeleeText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> RangedText;
	UPROPERTY(Transient) TObjectPtr<UVerticalBox> RangedSlot;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> RangedStatusText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> RangedRoundsText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> RangedAmmoText;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OtherGunsText;
	UPROPERTY(Transient) TArray<TObjectPtr<UCanvasPanelSlot>> CrosshairArms;
	UPROPERTY(Transient) TObjectPtr<UCanvasPanel> HitMarker;
	float HitMarkerSecondsLeft = 0.f;
	UPROPERTY(Transient) TObjectPtr<UProgressBar> ReloadBar;
	UPROPERTY(Transient) TObjectPtr<UBuildWindowWidget> BuildWindow;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> BuildHintText;
	UPROPERTY(Transient) TObjectPtr<UCanvasPanel> LowHealthCanvas;
	UPROPERTY(Transient) TObjectPtr<UCanvasPanel> FloatingTextCanvas;
	UPROPERTY(Transient) TArray<TObjectPtr<UImage>> WaveMarkers;

	TArray<FFloatingText> FloatingTexts;

	// --- State ---
	TWeakObjectPtr<APlayerCharacter> BoundPlayer;
	TWeakObjectPtr<ACore> BoundCore;
	bool bMatchEventsBound = false;
	FDelegateHandle DamageDealtHandle;
	FDelegateHandle MythicalArmorHandle;

	float HealthFraction = 1.f;
	float LastCoreHealth = -1.f;
	double LastCoreAlertTime = -100.0;
	float MessageSecondsLeft = 0.f;
	float LowHealthPulseTime = 0.f;
};
