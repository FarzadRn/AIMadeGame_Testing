#include "Player/PlayerCharacter.h"

#include "Test1.h"
#include "Building/BuildComponent.h"
#include "Items/CraftingComponent.h"
#include "Camera/CameraComponent.h"
#include "Player/MatchPlayerController.h"
#include "UI/MatchHUDWidget.h"
#include "Combat/MeleeAttackComponent.h"
#include "Combat/RangedAttackComponent.h"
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
	const FVector GunViewOffset(35.f, 18.f, -18.f);
	/** Muzzle position in the gun model's own space (gun models point along +X). */
	const FVector GunViewMuzzle(20.f, 0.f, 5.5f);
	constexpr float MuzzleFlashSeconds = 0.05f;
	constexpr float PlayerGlowCandelas = 16.f;
	constexpr float PlayerGlowRadiusCm = 850.f;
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
	GunViewMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GunViewMesh->SetCastShadow(false);
	GunViewMesh->SetVisibility(false);

	GunMuzzleFlash = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GunMuzzleFlash"));
	GunMuzzleFlash->SetupAttachment(GunViewMesh);
	GunMuzzleFlash->SetRelativeLocation(GunViewMuzzle);
	GunMuzzleFlash->SetRelativeScale3D(FVector(0.14f, 0.07f, 0.07f));
	GunMuzzleFlash->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GunMuzzleFlash->SetCastShadow(false);
	GunMuzzleFlash->SetVisibility(false);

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
	ResourcesComponent = CreateDefaultSubobject<UResourcesComponent>(TEXT("Resources"));
	BuildComponent = CreateDefaultSubobject<UBuildComponent>(TEXT("Build"));
	CraftingComponent = CreateDefaultSubobject<UCraftingComponent>(TEXT("Crafting"));

	// Starting stats from Docs/GDD.md. Override per stat in BP_PlayerCharacter.
	StatsComponent->SetBaseStatValue(Test1Tags::Stat_MaxHealth, 100.f);
	StatsComponent->SetBaseStatValue(Test1Tags::Stat_MaxMana, 5.f);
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
	if (const UMetaProgressionSubsystem* Meta = GetGameInstance() ? GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>() : nullptr)
	{
		Meta->ApplyTalents(*this);
	}

	Super::BeginPlay();

	StatsComponent->OnStatsChanged.AddDynamic(this, &APlayerCharacter::RefreshMovementSpeed);
	RangedAttackComponent->OnRangedStateChanged.AddDynamic(this, &APlayerCharacter::RefreshGunViewMesh);
	RangedAttackComponent->OnShotFired.AddUObject(this, &APlayerCharacter::HandleShotFired);
	GunMuzzleFlash->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_FlameCone.SM_FlameCone")));
	GunMuzzleFlash->SetMaterial(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/Materials/MI_MuzzleFlash.MI_MuzzleFlash")));
	RefreshGunViewMesh();
	StatsComponent->OnDeath.AddDynamic(this, &APlayerCharacter::HandleDeath);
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
	bIsSprinting = true;
	RefreshMovementSpeed();
}

void APlayerCharacter::HandleSprintStopped()
{
	bIsSprinting = false;
	RefreshMovementSpeed();
}

void APlayerCharacter::SetInputBlockedByMenu(bool bBlocked)
{
	bInputBlockedByMenu = bBlocked;
	if (bBlocked)
	{
		MeleeAttackComponent->StopAttacking();
		RangedAttackComponent->StopFiring();
		BuildComponent->ExitBuildMode();
	}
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
	RangedAttackComponent->CancelReload();
	MeleeAttackComponent->StartAttacking();
}

void APlayerCharacter::HandleMeleeAttackStopped()
{
	MeleeAttackComponent->StopAttacking();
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
	RangedAttackComponent->StartFiring();
}

void APlayerCharacter::HandleRangedAttackStopped()
{
	RangedAttackComponent->StopFiring();
}

void APlayerCharacter::HandleGunSlotPressed(int32 SlotNumber)
{
	if (!bInputBlockedByMenu)
	{
		RangedAttackComponent->SelectSlot(SlotNumber);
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

	MeleeAttackComponent->StopAttacking();
	RangedAttackComponent->StopFiring();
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
		RangedAttackComponent->Reload();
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
		RangedAttackComponent->CycleGun(Direction);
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

	if (IInteractable* Interactable = Cast<IInteractable>(FindInteractable()))
	{
		Interactable->Interact(this);
	}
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
}

bool APlayerCharacter::GetInteractPrompt(FText& OutPrompt) const
{
	const IInteractable* Interactable = Cast<IInteractable>(FocusedInteractable.Get());
	if (!Interactable)
	{
		return false;
	}
	OutPrompt = Interactable->GetInteractPrompt(this);
	return true;
}

// --- Stats and death ---

void APlayerCharacter::RefreshMovementSpeed()
{
	const FGameplayTag SpeedStat = bIsSprinting ? Test1Tags::Stat_SprintSpeed : Test1Tags::Stat_WalkSpeed;
	GetCharacterMovement()->MaxWalkSpeed = StatsComponent->GetStatValue(SpeedStat, FGameplayTagContainer::EmptyContainer);
}

void APlayerCharacter::HandleDeath(AActor* Killer)
{
	MeleeAttackComponent->StopAttacking();
	RangedAttackComponent->StopFiring();
	BuildComponent->ExitBuildMode();
	GetCharacterMovement()->DisableMovement();

	if (APlayerController* PlayerController = Cast<APlayerController>(Controller))
	{
		DisableInput(PlayerController);
	}

	if (AMatchGameMode* MatchGameMode = GetWorld()->GetAuthGameMode<AMatchGameMode>())
	{
		MatchGameMode->HandlePlayerDeath(this, Killer);
	}
}

void APlayerCharacter::RefreshGunViewMesh()
{
	const FGunRow* Gun = RangedAttackComponent->GetSelectedGun();
	UStaticMesh* ViewMesh = Gun ? Gun->ViewMesh.LoadSynchronous() : nullptr;
	if (GunViewMesh->GetStaticMesh() != ViewMesh)
	{
		GunViewMesh->SetStaticMesh(ViewMesh);
	}
	GunViewMesh->SetVisibility(ViewMesh != nullptr);
}

FVector APlayerCharacter::GetGunMuzzleLocation() const
{
	if (GunViewMesh->GetStaticMesh() && GunViewMesh->IsVisible())
	{
		return GunViewMesh->GetComponentTransform().TransformPosition(GunViewMuzzle);
	}
	return FirstPersonCamera->GetComponentLocation() - FVector(0.f, 0.f, 15.f);
}

void APlayerCharacter::HandleShotFired(bool /*bHitEnemy*/)
{
	if (!GunMuzzleFlash->GetStaticMesh() || !GunViewMesh->IsVisible())
	{
		return;
	}
	GunMuzzleFlash->SetVisibility(true);
	GetWorldTimerManager().SetTimer(MuzzleFlashTimerHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		GunMuzzleFlash->SetVisibility(false);
	}), MuzzleFlashSeconds, false);
}
