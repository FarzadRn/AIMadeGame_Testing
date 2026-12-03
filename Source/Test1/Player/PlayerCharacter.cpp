#include "Player/PlayerCharacter.h"

#include "Test1.h"
#include "Building/BuildComponent.h"
#include "Items/CraftingComponent.h"
#include "Camera/CameraComponent.h"
#include "Player/MatchPlayerController.h"
#include "Player/ReviveComponent.h"
#include "Match/MatchGameState.h"
#include "UI/MatchHUDWidget.h"
#include "Combat/MeleeAttackComponent.h"
#include "Combat/RangedAttackComponent.h"
#include "Combat/SpellCasterComponent.h"
#include "Combat/SpellTypes.h"
#include "Components/MaterialBillboardComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Common/Interactable.h"
#include "Common/Test1GameplayTags.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "Engine/GameInstance.h"
#include "Match/MatchGameMode.h"
#include "Meta/MetaProgressionSubsystem.h"
#include "Resources/ResourcesComponent.h"
#include "Stats/StatsComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Components/PointLightComponent.h"
#include "TimerManager.h"
#include "Items/GunTypes.h"

namespace
{
	/** Where the first-person gun sits relative to the camera (forward, right, up). */
	const FVector GunViewOffset(38.f, 16.f, -16.f);
	/** First-person guns are drawn smaller than world size, so they don't fill the screen. */
	constexpr float GunViewScale = 0.7f;
	/** Muzzle position in the gun model's own space (gun models point along +X). */
	const FVector GunViewMuzzle(20.f, 0.f, 5.5f);
	constexpr float MuzzleFlashSeconds = 0.05f;
	/** The flame stream stays visible this long after each flamethrower tick (ticks come every 0.1 s). */
	constexpr float FlameStreamSeconds = 0.15f;
	/** First-person flame stream: shorter than the real 7 m cone, so it doesn't fill the screen. */
	const FVector GunFlameScale(2.6f, 0.9f, 0.9f);
	// Staff (Mage). The staff model points along +X with its tip at StaffTip.
	const FVector StaffViewOffset(40.f, 27.f, -38.f);
	const FRotator StaffViewRotation(38.f, -6.f, 0.f);    // tilted up and slightly inward
	constexpr float StaffViewScale = 0.55f;
	const FVector StaffTip(70.f, 0.f, 0.f);
	constexpr float StaffGlowSize = 11.f;                  // cm (before the staff scale), the glowing orb at the tip
	constexpr float StaffLightCandelas = 0.3f;
	constexpr float StaffGlowBrightness = 0.2f;            // scales the tip sprite's color (dark ruins)
	constexpr float StaffFlareSeconds = 0.15f;
	const TCHAR* StaffMeshPath = TEXT("/Game/Art/Meshes/SM_Staff.SM_Staff");
	const TCHAR* StaffGlowMaterialPath = TEXT("/Game/Art/Materials/MI_FX_StaffGlow.MI_FX_StaffGlow");
	constexpr float PlayerGlowCandelas = 0.27f;   // barely there: the ruins are meant to be dark
	constexpr float PlayerGlowRadiusCm = 600.f;
	// What teammates see of a player in co-op (grey-box): an iron cylinder the size of the capsule.
	const FVector PlayerBodyScale(0.8f, 0.8f, 1.9f);
	const TCHAR* PlayerBodyMeshPath = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* PlayerBodyMaterialPath = TEXT("/Game/Art/Materials/MI_Iron.MI_Iron");
}

APlayerCharacter::APlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);
	BaseEyeHeight = 64.f;

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
	FirstPersonCamera->SetRelativeLocation(FVector(0.f, 0.f, BaseEyeHeight));
	FirstPersonCamera->bUsePawnControlRotation = true;

	GunViewMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GunViewMesh"));
	GunViewMesh->SetupAttachment(FirstPersonCamera);
	GunViewMesh->SetRelativeLocation(GunViewOffset);
	GunViewMesh->SetRelativeScale3D(FVector(GunViewScale));
	GunViewMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GunViewMesh->SetCastShadow(false);
	GunViewMesh->SetVisibility(false);
	GunViewMesh->SetOnlyOwnerSee(true);

	GunMuzzleFlash = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GunMuzzleFlash"));
	GunMuzzleFlash->SetupAttachment(GunViewMesh);
	GunMuzzleFlash->SetRelativeLocation(GunViewMuzzle);
	GunMuzzleFlash->SetRelativeScale3D(FVector(0.14f, 0.07f, 0.07f));
	GunMuzzleFlash->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GunMuzzleFlash->SetCastShadow(false);
	GunMuzzleFlash->SetVisibility(false);
	GunMuzzleFlash->SetOnlyOwnerSee(true);

	GunFlame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GunFlame"));
	GunFlame->SetupAttachment(GunViewMesh);
	GunFlame->SetRelativeLocation(GunViewMuzzle);
	GunFlame->SetRelativeScale3D(GunFlameScale);
	GunFlame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GunFlame->SetCastShadow(false);
	GunFlame->SetVisibility(false);
	GunFlame->SetOnlyOwnerSee(true);

	StaffViewMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StaffViewMesh"));
	StaffViewMesh->SetupAttachment(FirstPersonCamera);
	StaffViewMesh->SetRelativeLocation(StaffViewOffset);
	StaffViewMesh->SetRelativeRotation(StaffViewRotation);
	StaffViewMesh->SetRelativeScale3D(FVector(StaffViewScale));
	StaffViewMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StaffViewMesh->SetOnlyOwnerSee(true);

	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(GetCapsuleComponent());
	BodyMesh->SetRelativeScale3D(PlayerBodyScale);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BodyMesh->SetCanEverAffectNavigation(false);
	BodyMesh->SetOwnerNoSee(true);
	StaffViewMesh->SetCastShadow(false);
	StaffViewMesh->SetVisibility(false);

	StaffTipGlow = CreateDefaultSubobject<UMaterialBillboardComponent>(TEXT("StaffTipGlow"));
	StaffTipGlow->SetupAttachment(StaffViewMesh);
	StaffTipGlow->SetRelativeLocation(StaffTip);
	StaffTipGlow->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StaffTipGlow->SetCastShadow(false);
	StaffTipGlow->SetOnlyOwnerSee(true);
	StaffTipGlow->SetVisibility(false);

	StaffTipLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("StaffTipLight"));
	StaffTipLight->SetupAttachment(StaffViewMesh);
	StaffTipLight->SetRelativeLocation(StaffTip);
	StaffTipLight->SetIntensityUnits(ELightUnits::Candelas);
	StaffTipLight->SetIntensity(StaffLightCandelas);
	StaffTipLight->SetAttenuationRadius(300.f);
	StaffTipLight->SetCastShadows(false);
	StaffTipLight->SetVisibility(false);

	PlayerGlow = CreateDefaultSubobject<UPointLightComponent>(TEXT("PlayerGlow"));
	PlayerGlow->SetupAttachment(GetCapsuleComponent());
	PlayerGlow->SetRelativeLocation(FVector(0.f, 0.f, 40.f));
	PlayerGlow->SetIntensityUnits(ELightUnits::Candelas);
	PlayerGlow->SetIntensity(PlayerGlowCandelas);
	PlayerGlow->SetAttenuationRadius(PlayerGlowRadiusCm);
	PlayerGlow->SetLightColor(FLinearColor(1.f, 0.86f, 0.7f));
	PlayerGlow->SetCastShadows(false);

	StatsComponent = CreateDefaultSubobject<UStatsComponent>(TEXT("Stats"));
	MeleeAttackComponent = CreateDefaultSubobject<UMeleeAttackComponent>(TEXT("MeleeAttack"));
	RangedAttackComponent = CreateDefaultSubobject<URangedAttackComponent>(TEXT("RangedAttack"));
	SpellCasterComponent = CreateDefaultSubobject<USpellCasterComponent>(TEXT("SpellCaster"));
	ResourcesComponent = CreateDefaultSubobject<UResourcesComponent>(TEXT("Resources"));
	BuildComponent = CreateDefaultSubobject<UBuildComponent>(TEXT("Build"));
	CraftingComponent = CreateDefaultSubobject<UCraftingComponent>(TEXT("Crafting"));
	ReviveComponent = CreateDefaultSubobject<UReviveComponent>(TEXT("Revive"));

	// Starting stats from Docs/GDD.md. Override per stat in BP_PlayerCharacter.
	StatsComponent->SetBaseStatValue(Test1Tags::Stat_MaxHealth, 100.f);
	StatsComponent->SetBaseStatValue(Test1Tags::Stat_MaxMana, 20.f);   // Gunner 20; the Mage talent adds 10
	StatsComponent->SetBaseStatValue(Test1Tags::Stat_ManaRegen, 0.5f);
	StatsComponent->SetBaseStatValue(Test1Tags::Stat_HealthRegen, 0.5f);
	StatsComponent->SetBaseStatValue(Test1Tags::Stat_Armor, 0.f);
	StatsComponent->SetBaseStatValue(Test1Tags::Stat_CritChance, 0.01f);
	StatsComponent->SetBaseStatValue(Test1Tags::Stat_CritMultiplier, 2.f);
	StatsComponent->SetBaseStatValue(Test1Tags::Stat_WalkSpeed, 600.f);
	StatsComponent->SetBaseStatValue(Test1Tags::Stat_SprintSpeed, 900.f);
}

void APlayerCharacter::BeginPlay()
{
	// Talents first: stat modifiers must be in place before the Stats component fills health to max.
	// Only the game of the player this character belongs to knows their save (the owner is set at
	// spawn, see AMatchGameMode). A co-op client also sends it to the server.
	const APlayerController* OwningController = Cast<APlayerController>(GetOwner());
	const UMetaProgressionSubsystem* Meta = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>() : nullptr;
	if (Meta && OwningController && OwningController->IsLocalController())
	{
		Meta->ApplyTalents(*this);
		bLoadoutApplied = true;
		if (!HasAuthority())
		{
			ServerApplyLoadout(Meta->MakeLoadout());
		}
	}

	Super::BeginPlay();

	BodyMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, PlayerBodyMeshPath));
	BodyMesh->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, PlayerBodyMaterialPath));

	StatsComponent->OnStatsChanged.AddDynamic(this, &APlayerCharacter::RefreshMovementSpeed);
	RangedAttackComponent->OnRangedStateChanged.AddDynamic(this, &APlayerCharacter::RefreshGunViewMesh);
	RangedAttackComponent->OnShotFired.AddUObject(this, &APlayerCharacter::HandleShotFired);
	GunMuzzleFlash->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_FlameCone.SM_FlameCone")));
	GunMuzzleFlash->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/Materials/MI_MuzzleFlash.MI_MuzzleFlash")));
	GunFlame->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_FlameCone.SM_FlameCone")));
	GunFlame->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/Materials/MI_Fire.MI_Fire")));
	RefreshGunViewMesh();
	SpellCasterComponent->OnSpellStateChanged.AddDynamic(this, &APlayerCharacter::RefreshStaff);
	SpellCasterComponent->OnSpellCast.AddUObject(this, &APlayerCharacter::HandleSpellCast);
	StaffViewMesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, StaffMeshPath));
	if (UMaterialInterface* GlowMaterial = LoadObject<UMaterialInterface>(nullptr, StaffGlowMaterialPath))
	{
		StaffGlowMaterial = UMaterialInstanceDynamic::Create(GlowMaterial, this);
		StaffTipGlow->AddElement(StaffGlowMaterial, nullptr, false, StaffGlowSize * 0.5f, StaffGlowSize * 0.5f, nullptr);   // half sizes
	}
	RefreshStaff();
	StatsComponent->OnDeath.AddDynamic(this, &APlayerCharacter::HandleDeath);
	StatsComponent->OnRevived.AddUObject(this, &APlayerCharacter::HandleRevived);
	RefreshMovementSpeed();

	GetWorldTimerManager().SetTimer(InteractFocusTimerHandle, this, &APlayerCharacter::UpdateInteractFocus, 0.1f, true);
}

void APlayerCharacter::GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const
{
	TagContainer = UnlockedTags;
}

// --- Input ---

void APlayerCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	const APlayerController* PlayerController = Cast<APlayerController>(Controller);
	if (!PlayerController || !DefaultMappingContext)
	{
		return;
	}
	if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
	{
		InputSubsystem->AddMappingContext(DefaultMappingContext, 0);
		CreateGunSlotInput();
		InputSubsystem->AddMappingContext(GunSlotMappingContext, 0);
	}
}

void APlayerCharacter::CreateGunSlotInput()
{
	if (GunSlotMappingContext)
	{
		return;
	}
	// Built in code so the designer doesn't need five input assets for number keys.
	GunSlotMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_GunSlots_Runtime"));
	const FKey SlotKeys[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five};
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(SlotKeys); ++Index)
	{
		UInputAction* SlotAction = NewObject<UInputAction>(this, *FString::Printf(TEXT("IA_GunSlot%d_Runtime"), Index + 1));
		SlotAction->ValueType = EInputActionValueType::Boolean;
		GunSlotMappingContext->MapKey(SlotAction, SlotKeys[Index]);
		GunSlotActions.Add(SlotAction);
	}
}

void APlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInput)
	{
		UE_LOG(LogTest1, Error, TEXT("APlayerCharacter needs an EnhancedInputComponent (check Project Settings > Input)."));
		return;
	}

	if (MoveAction)
	{
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &APlayerCharacter::HandleMoveInput);
	}
	if (LookAction)
	{
		EnhancedInput->BindAction(LookAction, ETriggerEvent::Triggered, this, &APlayerCharacter::HandleLookInput);
	}
	if (JumpAction)
	{
		EnhancedInput->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInput->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	}
	if (SprintAction)
	{
		EnhancedInput->BindAction(SprintAction, ETriggerEvent::Started, this, &APlayerCharacter::HandleSprintStarted);
		EnhancedInput->BindAction(SprintAction, ETriggerEvent::Completed, this, &APlayerCharacter::HandleSprintStopped);
	}
	if (MeleeAttackAction)
	{
		EnhancedInput->BindAction(MeleeAttackAction, ETriggerEvent::Started, this, &APlayerCharacter::HandleMeleeAttackStarted);
		EnhancedInput->BindAction(MeleeAttackAction, ETriggerEvent::Completed, this, &APlayerCharacter::HandleMeleeAttackStopped);
	}
	if (RangedAttackAction)
	{
		EnhancedInput->BindAction(RangedAttackAction, ETriggerEvent::Started, this, &APlayerCharacter::HandleRangedAttackStarted);
		EnhancedInput->BindAction(RangedAttackAction, ETriggerEvent::Completed, this, &APlayerCharacter::HandleRangedAttackStopped);
	}
	CreateGunSlotInput();
	for (int32 Index = 0; Index < GunSlotActions.Num(); ++Index)
	{
		EnhancedInput->BindAction(GunSlotActions[Index], ETriggerEvent::Started, this, &APlayerCharacter::HandleGunSlotPressed, Index + 1);
	}
	if (InteractAction)
	{
		EnhancedInput->BindAction(InteractAction, ETriggerEvent::Started, this, &APlayerCharacter::HandleInteract);
		EnhancedInput->BindAction(InteractAction, ETriggerEvent::Completed, this, &APlayerCharacter::HandleInteractReleased);
	}
	if (BuildAction)
	{
		EnhancedInput->BindAction(BuildAction, ETriggerEvent::Started, this, &APlayerCharacter::HandleBuildPressed);
	}
	if (RotateAction)
	{
		EnhancedInput->BindAction(RotateAction, ETriggerEvent::Started, this, &APlayerCharacter::HandleRotatePressed);
	}
	if (RemoveAction)
	{
		EnhancedInput->BindAction(RemoveAction, ETriggerEvent::Started, this, &APlayerCharacter::HandleRemovePressed);
	}
	if (CycleAction)
	{
		EnhancedInput->BindAction(CycleAction, ETriggerEvent::Triggered, this, &APlayerCharacter::HandleCycleInput);
	}
}

void APlayerCharacter::HandleMoveInput(const FInputActionValue& Value)
{
	// X = right/left (D/A), Y = forward/back (W/S).
	const FVector2D MoveAxis = Value.Get<FVector2D>();
	AddMovementInput(GetActorForwardVector(), MoveAxis.Y);
	AddMovementInput(GetActorRightVector(), MoveAxis.X);
}

void APlayerCharacter::HandleLookInput(const FInputActionValue& Value)
{
	const FVector2D LookAxis = Value.Get<FVector2D>();
	AddControllerYawInput(LookAxis.X);
	AddControllerPitchInput(LookAxis.Y);
}

void APlayerCharacter::HandleSprintStarted()
{
	RunCombatAction(EPlayerCombatAction::StartSprint);
}

void APlayerCharacter::HandleSprintStopped()
{
	RunCombatAction(EPlayerCombatAction::StopSprint);
}

// --- Co-op: combat runs on the server ---

void APlayerCharacter::RunCombatAction(EPlayerCombatAction Action, int32 Value)
{
	if (HasAuthority())
	{
		ExecuteCombatAction(Action, Value);
		return;
	}
	ServerCombatAction(Action, Value);
	if (Action == EPlayerCombatAction::StartSprint || Action == EPlayerCombatAction::StopSprint)
	{
		ExecuteCombatAction(Action, Value);   // same speed on both sides, or movement corrections jitter
	}
}

void APlayerCharacter::ServerCombatAction_Implementation(EPlayerCombatAction Action, int32 Value)
{
	if (!StatsComponent->IsDead())
	{
		ExecuteCombatAction(Action, Value);
	}
}

void APlayerCharacter::ExecuteCombatAction(EPlayerCombatAction Action, int32 Value)
{
	switch (Action)
	{
	case EPlayerCombatAction::StartMelee:
		RangedAttackComponent->CancelReload();
		MeleeAttackComponent->StartAttacking();
		break;
	case EPlayerCombatAction::StopMelee:
		MeleeAttackComponent->StopAttacking();
		break;
	case EPlayerCombatAction::StartRanged:
		if (IsMage())
		{
			SpellCasterComponent->StartCasting();
		}
		else
		{
			RangedAttackComponent->StartFiring();
		}
		break;
	case EPlayerCombatAction::StopRanged:
		RangedAttackComponent->StopFiring();
		SpellCasterComponent->StopCasting();
		break;
	case EPlayerCombatAction::Reload:
		RangedAttackComponent->Reload();
		break;
	case EPlayerCombatAction::SelectSlot:
		if (IsMage())
		{
			SpellCasterComponent->SelectSlot(Value);
		}
		else
		{
			RangedAttackComponent->SelectSlot(Value);
		}
		break;
	case EPlayerCombatAction::Cycle:
		if (IsMage())
		{
			SpellCasterComponent->CycleSpell(Value > 0 ? 1 : -1);
		}
		else
		{
			RangedAttackComponent->CycleGun(Value > 0 ? 1 : -1);
		}
		break;
	case EPlayerCombatAction::StartSprint:
	case EPlayerCombatAction::StopSprint:
		bIsSprinting = Action == EPlayerCombatAction::StartSprint;
		RefreshMovementSpeed();
		break;
	}
}

void APlayerCharacter::ServerApplyLoadout_Implementation(const FPlayerLoadout& Loadout)
{
	const UMetaProgressionSubsystem* Meta = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>() : nullptr;
	if (bLoadoutApplied || !Meta)
	{
		return;
	}
	bLoadoutApplied = true;
	Meta->ApplyLoadout(*this, Loadout);
	StatsComponent->RefillHealthAndMana();   // max health and mana may have grown
	RefreshMovementSpeed();
}

void APlayerCharacter::SetInputBlockedByMenu(bool bBlocked)
{
	bInputBlockedByMenu = bBlocked;
	if (bBlocked)
	{
		RunCombatAction(EPlayerCombatAction::StopMelee);
		StopRangedAttacks();
		BuildComponent->ExitBuildMode();
	}
}

void APlayerCharacter::StopRangedAttacks()
{
	RunCombatAction(EPlayerCombatAction::StopRanged);
}

bool APlayerCharacter::IsMage() const
{
	return UnlockedTags.HasTagExact(Test1Tags::Class_Mage);
}

bool APlayerCharacter::CanJumpInternal_Implementation() const
{
	return !bInputBlockedByMenu && Super::CanJumpInternal_Implementation();
}

void APlayerCharacter::HandleMeleeAttackStarted()
{
	if (bInputBlockedByMenu)
	{
		return;
	}
	if (BuildComponent->IsInBuildMode())
	{
		BuildComponent->TryPlaceSelected();
		return;
	}
	RunCombatAction(EPlayerCombatAction::StartMelee);
}

void APlayerCharacter::HandleMeleeAttackStopped()
{
	RunCombatAction(EPlayerCombatAction::StopMelee);
}

void APlayerCharacter::HandleRangedAttackStarted()
{
	if (bInputBlockedByMenu)
	{
		return;
	}
	if (BuildComponent->IsInBuildMode())
	{
		BuildComponent->ExitBuildMode();
		return;
	}
	RunCombatAction(EPlayerCombatAction::StartRanged);
}

void APlayerCharacter::HandleRangedAttackStopped()
{
	StopRangedAttacks();
}

void APlayerCharacter::HandleGunSlotPressed(int32 SlotNumber)
{
	if (!bInputBlockedByMenu)
	{
		RunCombatAction(EPlayerCombatAction::SelectSlot, SlotNumber);
	}
}

void APlayerCharacter::HandleBuildPressed()
{
	if (bInputBlockedByMenu)
	{
		return;
	}
	if (BuildComponent->IsInBuildMode())
	{
		BuildComponent->ExitBuildMode();
		return;
	}

	RunCombatAction(EPlayerCombatAction::StopMelee);
	StopRangedAttacks();
	if (!BuildComponent->EnterBuildMode())
	{
		const AMatchPlayerController* MatchController = Cast<AMatchPlayerController>(Controller);
		if (MatchController && MatchController->GetHUDWidget())
		{
			MatchController->GetHUDWidget()->ShowMessage(TEXT("No buildings unlocked"));
		}
	}
}

void APlayerCharacter::HandleRotatePressed()
{
	if (bInputBlockedByMenu)
	{
		return;
	}
	if (BuildComponent->IsInBuildMode())
	{
		BuildComponent->RotatePreview();
	}
	else
	{
		RunCombatAction(EPlayerCombatAction::Reload);
	}
}

void APlayerCharacter::HandleRemovePressed()
{
	if (!bInputBlockedByMenu)
	{
		BuildComponent->RemoveAimedBuilding();
	}
}

void APlayerCharacter::HandleCycleInput(const FInputActionValue& Value)
{
	const float WheelDelta = Value.Get<float>();
	if (FMath::IsNearlyZero(WheelDelta) || bInputBlockedByMenu)
	{
		return;
	}
	// Wheel up goes to the previous building or gun, wheel down to the next.
	const int32 Direction = WheelDelta > 0.f ? -1 : 1;
	if (BuildComponent->IsInBuildMode())
	{
		BuildComponent->CycleSelection(Direction);
	}
	else
	{
		RunCombatAction(EPlayerCombatAction::Cycle, Direction);
	}
}

void APlayerCharacter::HandleInteract()
{
	if (bInputBlockedByMenu)
	{
		if (AMatchPlayerController* MatchController = Cast<AMatchPlayerController>(Controller))
		{
			MatchController->CloseCraftingMenu();
		}
		return;
	}

	AActor* Target = FindInteractable();
	IInteractable* Interactable = Cast<IInteractable>(Target);
	if (!Interactable)
	{
		if (APawn* Teammate = ReviveComponent->FindDownedTeammate())
		{
			ReviveComponent->StartReviving(Teammate);
		}
		return;
	}
	if (HasAuthority() || Interactable->IsUsedLocally())
	{
		Interactable->Interact(this);
	}
	else
	{
		ServerInteract(Target);
	}
}

void APlayerCharacter::HandleInteractReleased()
{
	ReviveComponent->StopReviving();
}

void APlayerCharacter::ServerInteract_Implementation(AActor* Target)
{
	// Generous reach: the client aimed from where it saw itself, a little ahead of the server.
	constexpr float ReachSlackCm = 200.f;
	IInteractable* Interactable = Cast<IInteractable>(Target);
	if (!Interactable || Interactable->IsUsedLocally() || !Interactable->CanInteract(this)
		|| FVector::Dist(Target->GetActorLocation(), GetActorLocation()) > InteractRangeCm + ReachSlackCm)
	{
		return;
	}
	Interactable->Interact(this);
}

AActor* APlayerCharacter::FindInteractable() const
{
	FVector EyeLocation;
	FRotator EyeRotation;
	GetActorEyesViewPoint(EyeLocation, EyeRotation);

	FHitResult Hit;
	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(Interact), false, this);
	const FVector TraceEnd = EyeLocation + EyeRotation.Vector() * InteractRangeCm;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, EyeLocation, TraceEnd, ECC_Visibility, QueryParams))
	{
		return nullptr;
	}

	const IInteractable* Interactable = Cast<IInteractable>(Hit.GetActor());
	return (Interactable && Interactable->CanInteract(this)) ? Hit.GetActor() : nullptr;
}

void APlayerCharacter::UpdateInteractFocus()
{
	FocusedInteractable = FindInteractable();
	FocusedDownedTeammate = FocusedInteractable.IsValid() ? nullptr : ReviveComponent->FindDownedTeammate();
}

bool APlayerCharacter::GetInteractPrompt(FText& OutPrompt) const
{
	if (ReviveComponent->IsReviving())
	{
		OutPrompt = FText::FromString(FString::Printf(TEXT("Reviving... %d%%"), FMath::RoundToInt(ReviveComponent->GetReviveProgress() * 100.f)));
		return true;
	}
	if (const IInteractable* Interactable = Cast<IInteractable>(FocusedInteractable.Get()))
	{
		OutPrompt = Interactable->GetInteractPrompt(this);
		return true;
	}
	if (FocusedDownedTeammate.IsValid())
	{
		OutPrompt = NSLOCTEXT("Test1", "RevivePrompt", "Hold to revive");
		return true;
	}
	return false;
}

// --- Stats and death ---

void APlayerCharacter::RefreshMovementSpeed()
{
	const FGameplayTag SpeedStat = bIsSprinting ? Test1Tags::Stat_SprintSpeed : Test1Tags::Stat_WalkSpeed;
	GetCharacterMovement()->MaxWalkSpeed = StatsComponent->GetStatValue(SpeedStat, FGameplayTagContainer::EmptyContainer);
}

void APlayerCharacter::HandleDeath(AActor* Killer)
{
	// Runs on the server and, through replication, on the owning client.
	if (HasAuthority())
	{
		ExecuteCombatAction(EPlayerCombatAction::StopMelee, 0);
		ExecuteCombatAction(EPlayerCombatAction::StopRanged, 0);
	}
	BuildComponent->ExitBuildMode();
	ReviveComponent->StopReviving();
	GetCharacterMovement()->DisableMovement();

	// Co-op: downed, not dead. The others see the body lying down.
	const AMatchGameState* MatchGameState = AMatchGameState::Get(this);
	if (MatchGameState && MatchGameState->IsCoop())
	{
		BodyMesh->SetRelativeRotation(FRotator(90.f, 0.f, 0.f));
		AMatchPlayerController* MatchController = IsLocallyControlled() ? Cast<AMatchPlayerController>(Controller) : nullptr;
		if (MatchController && MatchController->GetHUDWidget())
		{
			MatchController->GetHUDWidget()->ShowMessage(TEXT("You are down: a teammate can revive you"));
		}
	}

	if (APlayerController* PlayerController = Cast<APlayerController>(Controller))
	{
		DisableInput(PlayerController);
	}

	if (AMatchGameMode* MatchGameMode = GetWorld()->GetAuthGameMode<AMatchGameMode>())
	{
		MatchGameMode->HandlePlayerDeath(this, Killer);
	}
}

void APlayerCharacter::HandleRevived()
{
	BodyMesh->SetRelativeRotation(FRotator::ZeroRotator);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	if (APlayerController* PlayerController = Cast<APlayerController>(Controller))
	{
		EnableInput(PlayerController);
		AMatchPlayerController* MatchController = Cast<AMatchPlayerController>(PlayerController);
		if (IsLocallyControlled() && MatchController && MatchController->GetHUDWidget())
		{
			MatchController->GetHUDWidget()->ShowMessage(TEXT("Back on your feet"));
		}
	}
}

void APlayerCharacter::RefreshGunViewMesh()
{
	const FGunRow* Gun = RangedAttackComponent->GetSelectedGun();
	UStaticMesh* ViewMesh = Gun ? Gun->ViewMesh.LoadSynchronous() : nullptr;
	if (GunViewMesh->GetStaticMesh() != ViewMesh)
	{
		// Only on a gun change: this also runs after every shot (magazine changed).
		GunViewMesh->SetStaticMesh(ViewMesh);
		GunFlame->SetVisibility(false);
	}
	GunViewMesh->SetVisibility(ViewMesh != nullptr);
	CurrentMuzzleOffset = Gun ? Gun->ViewMuzzleOffset : GunViewMuzzle;
	GunMuzzleFlash->SetRelativeLocation(CurrentMuzzleOffset);
	GunFlame->SetRelativeLocation(CurrentMuzzleOffset);
}

FVector APlayerCharacter::GetGunMuzzleLocation() const
{
	if (StaffViewMesh->IsVisible())
	{
		return StaffTipGlow->GetComponentLocation();
	}
	if (GunViewMesh->GetStaticMesh() && GunViewMesh->IsVisible())
	{
		return GunViewMesh->GetComponentTransform().TransformPosition(CurrentMuzzleOffset);
	}
	return FirstPersonCamera->GetComponentLocation() - FVector(0.f, 0.f, 15.f);
}

void APlayerCharacter::HandleShotFired(bool /*bHitEnemy*/)
{
	if (!GunViewMesh->IsVisible())
	{
		return;
	}
	// Cone guns (flamethrower) show a flame stream while firing; the others a short flash.
	const FGunRow* Gun = RangedAttackComponent->GetSelectedGun();
	UStaticMeshComponent* Shown = Gun && Gun->FireMode == EGunFireMode::Cone ? GunFlame.Get() : GunMuzzleFlash.Get();
	if (!Shown->GetStaticMesh())
	{
		return;
	}
	Shown->SetVisibility(true);
	const float ShowSeconds = Shown == GunFlame ? FlameStreamSeconds : MuzzleFlashSeconds;
	GetWorldTimerManager().SetTimer(MuzzleFlashTimerHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		GunMuzzleFlash->SetVisibility(false);
		GunFlame->SetVisibility(false);
	}), ShowSeconds, false);
}

// --- Staff (Mage) ---

void APlayerCharacter::RefreshStaff()
{
	const FSpellRow* Spell = IsMage() ? SpellCasterComponent->GetSelectedSpell() : nullptr;
	const bool bShowStaff = Spell != nullptr;
	StaffViewMesh->SetVisibility(bShowStaff);
	StaffTipGlow->SetVisibility(bShowStaff);
	StaffTipLight->SetVisibility(bShowStaff);
	if (!Spell)
	{
		return;
	}
	StaffGlowColor = Spell->GlowColor;
	StaffTipLight->SetLightColor(StaffGlowColor);
	SetStaffFlare(0.f);
}

void APlayerCharacter::SetStaffFlare(float Strength)
{
	// Strength 0 = resting glow, 1 = the bright flash of a cast.
	if (StaffGlowMaterial)
	{
		const float GlowScale = StaffGlowBrightness * FMath::Lerp(1.2f, 4.f, Strength);   // color only, alpha untouched
		StaffGlowMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(StaffGlowColor.R * GlowScale, StaffGlowColor.G * GlowScale, StaffGlowColor.B * GlowScale, StaffGlowColor.A));
	}
	StaffTipGlow->SetRelativeScale3D(FVector(FMath::Lerp(1.f, 1.8f, Strength)));
	StaffTipLight->SetIntensity(StaffLightCandelas * FMath::Lerp(1.f, 10.f, Strength));
}

void APlayerCharacter::HandleSpellCast(const FSpellRow& /*Spell*/)
{
	SetStaffFlare(1.f);
	GetWorldTimerManager().SetTimer(StaffFlareTimerHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		SetStaffFlare(0.f);
	}), StaffFlareSeconds, false);
}
