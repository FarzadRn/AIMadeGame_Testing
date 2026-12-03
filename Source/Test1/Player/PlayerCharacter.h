// PlayerCharacter.h
// APlayerCharacter: the first-person player (own C++ character, no template code).
//
// - First-person camera at eye height, driven by the controller rotation (mouse look).
// - Enhanced Input: move, look, jump, sprint (hold), melee attack (hold), ranged attack.
//   The input assets (IA_*, IMC_Default) are made in the editor and assigned in BP_PlayerCharacter.
// - Stats live on UStatsComponent (starting values from Docs/GDD.md as defaults).
//   Walk/sprint speed come from Stat.WalkSpeed / Stat.SprintSpeed and refresh when stats change.
// - Melee is UMeleeAttackComponent; guns are URangedAttackComponent (hold right mouse to fire,
//   R reloads outside build mode, 1 to 5 or the mouse wheel select a gun). Keys 1 to 5 are mapped
//   in code (no input assets). A melee attack cancels a reload.
// - Resources and pickaxe level live on UResourcesComponent. E uses the IInteractable under the crosshair.
// - Build mode is UBuildComponent. While it's on, left click places and right click leaves it.
// - UnlockedTags holds the class and everything granted by talents (e.g. Mechanic.Melee.SwingArea),
//   filled by UMetaProgressionSubsystem at match start, and is exposed through
//   IGameplayTagAssetInterface so components can check them.
// - PlayerGlow: a soft light of a few meters around the player.
// - GunViewMesh (on the camera) shows the selected gun's ViewMesh; hidden with no gun selected.
// - Mage: spells are USpellCasterComponent. Right mouse, 1 to 5 and the wheel go to it instead of
//   the guns. StaffViewMesh (on the camera) replaces the gun; its tip glows in the selected
//   spell's color and flares on each cast. Spells leave from the staff tip.
// - On death: input is disabled and AMatchGameMode is told. Solo: the match is lost. Co-op: the
//   player is downed (the body lies down for the others) until a teammate revives them
//   (UReviveComponent: hold E next to them); then movement and input come back.
// - Co-op: input is read on the owning client; attacks, reloads and gun/spell selection run on the
//   server (RunCombatAction -> ServerCombatAction), which replicates the results back. Each player's
//   own save counts: the owning client applies its talents locally and sends them to the server
//   (ServerApplyLoadout). The first-person models are seen only by their owner; the others see BodyMesh.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameplayTagAssetInterface.h"
#include "GameplayTagContainer.h"
#include "Meta/TalentTypes.h"
#include "PlayerCharacter.generated.h"

class UBuildComponent;
class UCameraComponent;
class UStaticMeshComponent;
class UPointLightComponent;
class UCraftingComponent;
class UReviveComponent;
class UInputAction;
class UInputMappingContext;
class UMeleeAttackComponent;
class URangedAttackComponent;
class UMaterialBillboardComponent;
class UMaterialInstanceDynamic;
class USpellCasterComponent;
struct FSpellRow;
class UResourcesComponent;
class UStatsComponent;
struct FInputActionValue;

/** Combat input that runs on the server in co-op (Value: slot number or wheel direction). */
UENUM()
enum class EPlayerCombatAction : uint8
{
	StartMelee,
	StopMelee,
	StartRanged,
	StopRanged,
	Reload,
	SelectSlot,
	Cycle,
	StartSprint,
	StopSprint,
};

UCLASS()
class TEST1_API APlayerCharacter : public ACharacter, public IGameplayTagAssetInterface
{
	GENERATED_BODY()

public:
	APlayerCharacter();

	// IGameplayTagAssetInterface
	virtual void GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const override;

	UFUNCTION(BlueprintPure, Category = "Player")
	UStatsComponent* GetStatsComponent() const { return StatsComponent; }

	UFUNCTION(BlueprintPure, Category = "Player")
	UMeleeAttackComponent* GetMeleeAttackComponent() const { return MeleeAttackComponent; }

	UFUNCTION(BlueprintPure, Category = "Player")
	URangedAttackComponent* GetRangedAttackComponent() const { return RangedAttackComponent; }

	UFUNCTION(BlueprintPure, Category = "Player")
	USpellCasterComponent* GetSpellCasterComponent() const { return SpellCasterComponent; }

	/** True when playing the Mage class (spells instead of guns). */
	UFUNCTION(BlueprintPure, Category = "Player")
	bool IsMage() const;

	/** Tip of the first-person gun model (or the staff tip for a Mage), or just below the eye
	 *  without one. Tracers and spells start here. */
	FVector GetGunMuzzleLocation() const;

	UFUNCTION(BlueprintPure, Category = "Player")
	UResourcesComponent* GetResourcesComponent() const { return ResourcesComponent; }

	UFUNCTION(BlueprintPure, Category = "Player")
	UBuildComponent* GetBuildComponent() const { return BuildComponent; }

	UFUNCTION(BlueprintPure, Category = "Player")
	bool IsSprinting() const { return bIsSprinting; }

	UFUNCTION(BlueprintPure, Category = "Player")
	UCraftingComponent* GetCraftingComponent() const { return CraftingComponent; }

	/** While a menu is open in slowed time: no attacks, jumps or build actions; E closes the menu. */
	void SetInputBlockedByMenu(bool bBlocked);

	/** Grants a tag for this match (talent unlocks, class). */
	void AddUnlockedTag(const FGameplayTag& Tag) { if (Tag.IsValid()) { UnlockedTags.AddTag(Tag); } }

	/** Test cheat (Test1.HoldFire): presses or releases the ranged attack like the mouse button (works in co-op). */
	void SetRangedAttackHeldForTesting(bool bHeld) { RunCombatAction(bHeld ? EPlayerCombatAction::StartRanged : EPlayerCombatAction::StopRanged); }

	/** Test cheat (Test1.GiveGuns n): picks gun slot n like the number keys (works in co-op). */
	void SelectSlotForTesting(int32 Slot) { RunCombatAction(EPlayerCombatAction::SelectSlot, Slot); }

	/** True (and the prompt) while the crosshair is on something E can use. Updated 10x per second. */
	bool GetInteractPrompt(FText& OutPrompt) const;

protected:
	virtual void BeginPlay() override;
	virtual bool CanJumpInternal_Implementation() const override;
	virtual void NotifyControllerChanged() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	// --- Components ---

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCameraComponent> FirstPersonCamera;

	/** First-person gun model, a child of the camera. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> GunViewMesh;

	/** Short muzzle flash at the tip of the gun model on each shot. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> GunMuzzleFlash;

	/** Flame stream at the muzzle while a cone gun (flamethrower) fires. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> GunFlame;

	/** Mage: first-person staff, a child of the camera. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> StaffViewMesh;

	/** Glow at the staff tip, in the selected spell's color. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UMaterialBillboardComponent> StaffTipGlow;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPointLightComponent> StaffTipLight;

	/** What the other players see of this player (a simple body); hidden from its owner. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	/** Soft light of a few meters around the player (Docs/GDD.md, Lighting). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPointLightComponent> PlayerGlow;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStatsComponent> StatsComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UMeleeAttackComponent> MeleeAttackComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<URangedAttackComponent> RangedAttackComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<USpellCasterComponent> SpellCasterComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UResourcesComponent> ResourcesComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UBuildComponent> BuildComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UCraftingComponent> CraftingComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UReviveComponent> ReviveComponent;

	// --- Input (assets assigned in BP_PlayerCharacter) ---

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> JumpAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> SprintAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> MeleeAttackAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> RangedAttackAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> InteractAction;

	/** B: enter or leave build mode. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> BuildAction;

	/** R: rotate the building preview in build mode, otherwise reload the selected gun. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> RotateAction;

	/** X: remove the building under the crosshair. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> RemoveAction;

	/** Mouse wheel (Axis1D): pick the building in build mode, otherwise cycle owned guns. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<UInputAction> CycleAction;

	/** How far from the camera E reaches (loose pickups, later the crafting table). */
	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (ClampMin = "0", Units = "cm"))
	float InteractRangeCm = 250.f;

	// --- Progression ---

	/** Class, mechanics, buildings and weapons unlocked for this match (from talents at match start). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Progression")
	FGameplayTagContainer UnlockedTags;

private:
	/** Solo and the host: runs the action here. A client sends it to the server (sprint also runs locally, for movement prediction). */
	void RunCombatAction(EPlayerCombatAction Action, int32 Value = 0);

	/** Does the action (on the server or in solo play). */
	void ExecuteCombatAction(EPlayerCombatAction Action, int32 Value);

	UFUNCTION(Server, Reliable)
	void ServerCombatAction(EPlayerCombatAction Action, int32 Value);

	/** A client's talents and class, from its own save; applied once. */
	UFUNCTION(Server, Reliable)
	void ServerApplyLoadout(const FPlayerLoadout& Loadout);

	bool bLoadoutApplied = false;

	void HandleMoveInput(const FInputActionValue& Value);
	void HandleLookInput(const FInputActionValue& Value);
	void HandleSprintStarted();
	void HandleSprintStopped();
	void HandleMeleeAttackStarted();
	void HandleMeleeAttackStopped();
	void HandleRangedAttackStarted();
	void HandleRangedAttackStopped();
	void HandleGunSlotPressed(int32 SlotNumber);

	UFUNCTION()
	void RefreshGunViewMesh();

	void HandleShotFired(bool bHitEnemy);

	/** Mage: shows the staff and colors its tip for the selected spell. */
	UFUNCTION()
	void RefreshStaff();
	void HandleSpellCast(const FSpellRow& Spell);
	void SetStaffFlare(float Strength);

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> StaffGlowMaterial;
	FLinearColor StaffGlowColor = FLinearColor::White;
	FTimerHandle StaffFlareTimerHandle;

	/** Stops guns and spells (menus, build mode, death). */
	void StopRangedAttacks();
	FTimerHandle MuzzleFlashTimerHandle;
	FVector CurrentMuzzleOffset = FVector(20.f, 0.f, 5.5f);

	/** Creates the code-built 1 to 5 gun slot actions and their mapping context (once). */
	void CreateGunSlotInput();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> GunSlotActions;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> GunSlotMappingContext;

	void HandleBuildPressed();
	void HandleRotatePressed();
	void HandleRemovePressed();
	void HandleCycleInput(const FInputActionValue& Value);

	/** Uses the IInteractable under the crosshair, if any (on the server unless it only opens a menu);
	 *  otherwise starts reviving a downed teammate in reach. */
	void HandleInteract();

	/** E released: stops reviving. */
	void HandleInteractReleased();

	/** Co-op: a downed player got back up (on the server and every client). */
	void HandleRevived();

	/** A client's E on Target; the server checks it is in reach and usable. */
	UFUNCTION(Server, Reliable)
	void ServerInteract(AActor* Target);

	/** Traces from the camera; returns the actor under the crosshair if it is a usable IInteractable. */
	AActor* FindInteractable() const;

	/** Timer: remembers what the crosshair is on, for the HUD prompt. */
	void UpdateInteractFocus();

	TWeakObjectPtr<AActor> FocusedInteractable;

	/** A downed teammate in reach when nothing else is under the crosshair (for the prompt). */
	TWeakObjectPtr<APawn> FocusedDownedTeammate;
	FTimerHandle InteractFocusTimerHandle;

	/** Applies Stat.WalkSpeed or Stat.SprintSpeed to the movement component. */
	UFUNCTION()
	void RefreshMovementSpeed();

	UFUNCTION()
	void HandleDeath(AActor* Killer);

	bool bIsSprinting = false;
	bool bInputBlockedByMenu = false;
};
