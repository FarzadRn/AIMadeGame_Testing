#include "Enemies/EnemyBase.h"

#include "Test1.h"
#include "AIController.h"
#include "Items/CraftingComponent.h"
#include "Match/MatchGameMode.h"
#include "Common/CombatMath.h"
#include "Common/GameEventsSubsystem.h"
#include "Components/MeshComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/WidgetComponent.h"
#include "UI/EnemyHealthBarWidget.h"
#include "Common/Test1GameplayTags.h"
#include "Components/CapsuleComponent.h"
#include "Enemies/EnemyAIController.h"
#include "Enemies/EnemyProjectile.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Common/PlayerQueries.h"
#include "Combat/RangedAttackComponent.h"
#include "Common/Test1Settings.h"
#include "Engine/DataTable.h"
#include "Items/GunTypes.h"
#include "Resources/PickupOrb.h"
#include "Resources/ResourcesComponent.h"
#include "Stats/StatsComponent.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"

namespace
{
	constexpr float DeathShrinkSeconds = 0.15f;
	constexpr float ElectricGlowCandelas = 8.f;   // electrocuted enemies glow blue
	constexpr float ElectricGlowRadiusCm = 350.f;
	constexpr float StatusSpriteBrightness = 0.2f;   // debuff sprites (burning, electrocuted) glow softly in the dark
	/** Sprite self-glow (the material's Glow): wave enemies are softly visible in the dark, every other
	    enemy only just not invisible (1/15 of the wave glow). */
	constexpr float WaveSpriteGlow = 1.f / 6.f;
	constexpr float BaseSpriteGlow = WaveSpriteGlow / 15.f;
	constexpr float DeathShrinkStepSeconds = 1.f / 60.f;
}

AEnemyBase::AEnemyBase()
{
	PrimaryActorTick.bCanEverTick = false;

	AIControllerClass = AEnemyAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);

	Stats = CreateDefaultSubobject<UStatsComponent>(TEXT("Stats"));
	Stats->SetTeam(ECombatTeam::Enemy);

	Sprite = CreateDefaultSubobject<UMaterialBillboardComponent>(TEXT("Sprite"));
	Sprite->SetupAttachment(GetCapsuleComponent());
	Sprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sprite->SetCastShadow(false);

	SpriteHitbox = CreateDefaultSubobject<UCapsuleComponent>(TEXT("SpriteHitbox"));
	SpriteHitbox->SetupAttachment(GetCapsuleComponent());
	SpriteHitbox->SetCanEverAffectNavigation(false);
	SpriteHitbox->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SpriteHitbox->SetCollisionObjectType(ECC_Pawn);
	SpriteHitbox->SetCollisionResponseToAllChannels(ECR_Ignore);
	SpriteHitbox->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

void AEnemyBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(AEnemyBase, EnemyType, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(AEnemyBase, WaveNumber, COND_InitialOnly);
}

void AEnemyBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Meshes added in Blueprint affect navigation by default; on a moving enemy that makes a hole
	// around its own feet, so it can never find a path.
	TInlineComponentArray<UPrimitiveComponent*> Primitives(this);
	for (UPrimitiveComponent* Primitive : Primitives)
	{
		Primitive->SetCanEverAffectNavigation(false);
	}
}

void AEnemyBase::BeginPlay()
{
	// Stats must be set before the Stats component's BeginPlay fills health to max.
	ApplyEnemyType();
	Super::BeginPlay();

	Stats->OnDeath.AddDynamic(this, &AEnemyBase::HandleDeath);
	Stats->OnEffectsChanged.AddUObject(this, &AEnemyBase::UpdateStatusVisuals);
	CreateHealthBar();
	SetupSprite();

	// Co-op client: the spawner set the wave glow on the server's copy only.
	if (!HasAuthority() && IsWaveEnemy())
	{
		ApplyWaveOverlay(nullptr);
	}
}

void AEnemyBase::CreateHealthBar()
{
	const FEnemyTypeRow* Type = GetEnemyType();
	if (!Type)
	{
		return;
	}

	// Screen space: always faces the camera and keeps a readable size at any distance.
	// Bosses show the big bar all the time; other enemies a tiny thin one once they are hurt.
	bThinHealthBar = !Type->bShowHealthBar;
	HealthBarComponent = UEnemyHealthBarWidget::AttachTo(*this,
		bThinHealthBar ? UEnemyThinHealthBarWidget::StaticClass() : UEnemyHealthBarWidget::StaticClass());
	HealthBarComponent->SetRelativeLocation(FVector(0.f, 0.f, GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() + 30.f));

	Stats->OnHealthChanged.AddDynamic(this, &AEnemyBase::UpdateHealthBar);
	UpdateHealthBar(Stats->GetCurrentHealth(), Stats->GetMaxHealth());
}

void AEnemyBase::UpdateHealthBar(float CurrentHealth, float MaxHealth)
{
	if (UEnemyHealthBarWidget* HealthBar = HealthBarComponent ? Cast<UEnemyHealthBarWidget>(HealthBarComponent->GetUserWidgetObject()) : nullptr)
	{
		HealthBar->SetHealthFraction(MaxHealth > 0.f ? CurrentHealth / MaxHealth : 0.f);
	}
	if (bThinHealthBar && HealthBarComponent)
	{
		HealthBarComponent->SetVisibility(!IsDead() && CurrentHealth < MaxHealth);
	}
}

void AEnemyBase::ApplyWaveOverlay(UMaterialInterface* OverlayMaterial)
{
	if (SpriteMaterialInstance)
	{
		SpriteMaterialInstance->SetScalarParameterValue(TEXT("Glow"), WaveSpriteGlow);
		return;
	}
	if (!OverlayMaterial)
	{
		return;
	}
	TInlineComponentArray<UMeshComponent*> MeshComponents(this);
	for (UMeshComponent* MeshComponent : MeshComponents)
	{
		MeshComponent->SetOverlayMaterial(OverlayMaterial);
	}
}

void AEnemyBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(AttackWindupTimerHandle);
	GetWorldTimerManager().ClearTimer(DeathShrinkTimerHandle);
	Super::EndPlay(EndPlayReason);
}

const FEnemyTypeRow* AEnemyBase::GetEnemyType() const
{
	return EnemyType.IsNull() ? nullptr : EnemyType.GetRow<FEnemyTypeRow>(TEXT("AEnemyBase"));
}

void AEnemyBase::ApplyEnemyType()
{
	const FEnemyTypeRow* Type = GetEnemyType();
	if (!Type)
	{
		UE_LOG(LogTest1, Warning, TEXT("%s: no valid EnemyType row (set it to a DT_EnemyTypes row)."), *GetName());
		return;
	}

	SetActorScale3D(FVector(Type->Scale));

	Stats->SetBaseStatValue(Test1Tags::Stat_MaxHealth, Type->MaxHealth * Strength * HealthMultiplier);
	Stats->SetBaseStatValue(Test1Tags::Stat_Damage, Type->Damage * Strength);
	Stats->SetBaseStatValue(Test1Tags::Stat_AttackSpeed, Type->AttacksPerSecond);
	Stats->SetBaseStatValue(Test1Tags::Stat_AttackRange, Type->AttackRangeCm);
	Stats->SetBaseStatValue(Test1Tags::Stat_Armor, Type->Armor);
	Stats->SetBaseStatValue(Test1Tags::Stat_WalkSpeed, Type->MoveSpeed);

	GetCharacterMovement()->MaxWalkSpeed = Stats->GetStatValue(Test1Tags::Stat_WalkSpeed, FGameplayTagContainer::EmptyContainer);
}

// --- Queries ---

bool AEnemyBase::IsDead() const
{
	return Stats->IsDead();
}

float AEnemyBase::GetAttackRange() const
{
	return Stats->GetStatValue(Test1Tags::Stat_AttackRange, FGameplayTagContainer::EmptyContainer);
}

float AEnemyBase::GetAggroRange() const
{
	const FEnemyTypeRow* Type = GetEnemyType();
	return Type ? Type->AggroRangeCm : 0.f;
}

bool AEnemyBase::IsInAttackRange(const AActor& Target) const
{
	const FBox TargetBounds = Target.GetComponentsBoundingBox();
	const float DistanceToBounds = FMath::Sqrt(TargetBounds.ComputeSquaredDistanceToPoint(GetActorLocation()));
	return DistanceToBounds - GetCapsuleComponent()->GetScaledCapsuleRadius() <= GetAttackRange();
}

bool AEnemyBase::IsAttacking() const
{
	return GetWorldTimerManager().IsTimerActive(AttackWindupTimerHandle);
}

// --- Attack ---

void AEnemyBase::Stun(float Seconds)
{
	if (IsDead() || Seconds <= 0.f)
	{
		return;
	}
	StunnedUntil = FMath::Max(StunnedUntil, GetWorld()->GetTimeSeconds() + Seconds);
	UE_LOG(LogTest1, Verbose, TEXT("%s stunned for %.2f s."), *GetName(), Seconds);
	GetCharacterMovement()->StopMovementImmediately();
	if (AController* EnemyController = GetController())
	{
		EnemyController->StopMovement();
	}
	if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
	{
		Feedback->SpawnEffect(ETest1Effect::LightningSparks, GetActorLocation());
	}
}

bool AEnemyBase::IsStunned() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < StunnedUntil;
}

bool AEnemyBase::TryAttack(AActor* Target)
{
	const FEnemyTypeRow* Type = GetEnemyType();
	const double Now = GetWorld()->GetTimeSeconds();
	if (!Target || !Type || IsDead() || IsStunned() || IsAttacking() || Now < NextAttackTime)
	{
		return false;
	}

	const FVector ToTarget = Target->GetActorLocation() - GetActorLocation();
	SetActorRotation(FRotator(0.f, ToTarget.Rotation().Yaw, 0.f));

	const float AttacksPerSecond = FMath::Max(Stats->GetStatValue(Test1Tags::Stat_AttackSpeed, FGameplayTagContainer::EmptyContainer), 0.05f);
	NextAttackTime = Now + 1.0 / AttacksPerSecond;
	AttackTarget = Target;
	OnAttackStarted(Target);

	if (Type->AttackWindupSeconds > 0.f)
	{
		GetWorldTimerManager().SetTimer(AttackWindupTimerHandle, this, &AEnemyBase::ResolveAttack, Type->AttackWindupSeconds, false);
	}
	else
	{
		ResolveAttack();
	}
	return true;
}

void AEnemyBase::ResolveAttack()
{
	const FEnemyTypeRow* Type = GetEnemyType();
	AActor* Target = AttackTarget.Get();
	UStatsComponent* TargetStats = Target ? Target->FindComponentByClass<UStatsComponent>() : nullptr;
	if (!Type || IsDead() || !TargetStats || !TargetStats->CanBeDamagedBy(Stats->GetTeam()))
	{
		return;
	}

	// Test cheat: a windup that ends during Test1.PauseTime doesn't land.
	const AMatchGameMode* MatchGameMode = GetWorld()->GetAuthGameMode<AMatchGameMode>();
	if (MatchGameMode && MatchGameMode->AreEnemiesFrozen())
	{
		return;
	}

	FDamageInfo DamageInfo;
	DamageInfo.DamageInstigator = this;
	DamageInfo.SourceTag = Type->TypeTag;
	DamageInfo.Amount = CombatMath::RollOutgoingDamage(
		Stats->GetStatValue(Test1Tags::Stat_Damage, FGameplayTagContainer::EmptyContainer),
		Stats->GetStatValue(Test1Tags::Stat_CritChance, FGameplayTagContainer::EmptyContainer),
		Stats->GetStatValue(Test1Tags::Stat_CritMultiplier, FGameplayTagContainer::EmptyContainer),
		DamageInfo.bIsCrit);

	if (Type->AttackKind == EEnemyAttackKind::Projectile)
	{
		FireProjectile(*Type, *Target, DamageInfo);
	}
	else if (IsInAttackRange(*Target))
	{
		TargetStats->ApplyDamage(DamageInfo);
		TargetStats->ApplyDamageEffectRows(Type->OnHitEffects, this);
	}
}

void AEnemyBase::FireProjectile(const FEnemyTypeRow& Type, AActor& Target, const FDamageInfo& DamageInfo)
{
	if (!Type.ProjectileClass)
	{
		UE_LOG(LogTest1, Warning, TEXT("%s: projectile attack without a ProjectileClass in its EnemyType row."), *GetName());
		return;
	}

	const FVector SpawnLocation = GetPawnViewLocation() + GetActorForwardVector() * GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector AimPoint = Target.GetComponentsBoundingBox().GetCenter();

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	if (AEnemyProjectile* Projectile = GetWorld()->SpawnActor<AEnemyProjectile>(Type.ProjectileClass, SpawnLocation, (AimPoint - SpawnLocation).Rotation(), SpawnParams))
	{
		Projectile->Launch(DamageInfo, Stats->GetTeam(), Type.OnHitEffects);
	}
}

// --- Death and drops ---

void AEnemyBase::HandleDeath(AActor* Killer)
{
	UpdateStatusVisuals();   // IsDead() is true now: debuff visuals go away
	GetWorldTimerManager().ClearTimer(AttackWindupTimerHandle);
	GetCharacterMovement()->DisableMovement();
	SetActorEnableCollision(false);

	if (AAIController* AIController = Cast<AAIController>(GetController()))
	{
		AIController->StopMovement();
	}

	if (HealthBarComponent)
	{
		HealthBarComponent->SetVisibility(false);
	}

	const FEnemyTypeRow* Type = GetEnemyType();
	if (Type && HasAuthority())
	{
		// Drops use the stats of the player who got the kill (a turret's kill counts for its placer);
		// kills by no player (lava) go to the nearest one.
		APawn* KillerPlayer = Test1Players::GetResponsiblePlayer(Killer);
		GrantDrops(*Type, KillerPlayer ? KillerPlayer : Test1Players::FindNearestLivingPlayer(this, GetActorLocation()));
	}

	if (HasAuthority())
	{
		OnEnemyDied.Broadcast(this);
	}
	OnDied(Killer);

	DeathStartScale = GetActorScale3D().X;
	DeathFeetZ = GetActorLocation().Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	DeathShrinkElapsed = 0.f;
	GetWorldTimerManager().SetTimer(DeathShrinkTimerHandle, this, &AEnemyBase::UpdateDeathShrink, DeathShrinkStepSeconds, true);

	if (HasAuthority())
	{
		SetLifeSpan(DeathShrinkSeconds + FMath::Max(Type ? Type->CorpseSeconds : 2.f, 0.f) + 0.01f);
	}
}

void AEnemyBase::UpdateDeathShrink()
{
	DeathShrinkElapsed += DeathShrinkStepSeconds;
	const float Alpha = FMath::Clamp(DeathShrinkElapsed / DeathShrinkSeconds, 0.f, 1.f);
	const float NewScale = DeathStartScale * FMath::Lerp(1.f, 0.5f, Alpha);

	SetActorScale3D(FVector(NewScale));
	FVector Location = GetActorLocation();
	Location.Z = DeathFeetZ + GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * NewScale;
	SetActorLocation(Location);

	if (Alpha >= 1.f)
	{
		GetWorldTimerManager().ClearTimer(DeathShrinkTimerHandle);
	}
}

void AEnemyBase::GrantDrops(const FEnemyTypeRow& Type, APawn* Killer)
{
	DropOrbs(Type, Killer);

	APawn* Player = Killer;
	UResourcesComponent* PlayerResources = Player ? Player->FindComponentByClass<UResourcesComponent>() : nullptr;
	if (!PlayerResources)
	{
		return;
	}
	const UStatsComponent* PlayerStats = Player->FindComponentByClass<UStatsComponent>();

	// A drop tagged just "Ammo" means ammo for a random gun the player has crafted this match,
	// MinAmount..MaxAmount times, each the gun row's AmmoDropMin..Max. No guns: nothing.
	const URangedAttackComponent* PlayerGuns = Player->FindComponentByClass<URangedAttackComponent>();
	const TArray<FName> OwnedGuns = PlayerGuns ? PlayerGuns->GetOwnedGunRows() : TArray<FName>();
	const UDataTable* GunTable = UTest1Settings::Get().GunTable.LoadSynchronous();

	TArray<TPair<FGameplayTag, int32>> Grants;
	for (const FEnemyDrop& Drop : Type.Drops)
	{
		if (!Drop.DropTag.IsValid() || FMath::FRand() >= Drop.Chance)
		{
			continue;
		}
		const int32 Rolled = FMath::RandRange(Drop.MinAmount, FMath::Max(Drop.MinAmount, Drop.MaxAmount));
		if (Drop.DropTag != Test1Tags::Ammo)
		{
			Grants.Emplace(Drop.DropTag, Rolled);
			continue;
		}
		for (int32 Pack = 0; Pack < Rolled && !OwnedGuns.IsEmpty() && GunTable; ++Pack)
		{
			const FGunRow* Gun = GunTable->FindRow<FGunRow>(OwnedGuns[FMath::RandRange(0, OwnedGuns.Num() - 1)], TEXT("Ammo drop"), false);
			if (Gun && Gun->AmmoTag.IsValid())
			{
				Grants.Emplace(Gun->AmmoTag, FMath::RandRange(Gun->AmmoDropMin, FMath::Max(Gun->AmmoDropMin, Gun->AmmoDropMax)));
			}
		}
	}

	TArray<FEnemyDropResult> Results;
	for (const TPair<FGameplayTag, int32>& Grant : Grants)
	{
		FEnemyDrop Drop;
		Drop.DropTag = Grant.Key;
		float Amount = static_cast<float>(Grant.Value);
		if (PlayerStats)
		{
			// Talents and upgrades scope Stat.DropAmount by drop tag or enemy type.
			FGameplayTagContainer DropContext(Drop.DropTag);
			if (Type.TypeTag.IsValid())
			{
				DropContext.AddTag(Type.TypeTag);
			}
			Amount = PlayerStats->ApplyModifiers(Test1Tags::Stat_DropAmount, Amount, DropContext);
		}

		const int32 FinalAmount = FMath::RoundToInt(Amount);
		if (FinalAmount > 0)
		{
			PlayerResources->AddResource(Drop.DropTag, static_cast<float>(FinalAmount));
			FEnemyDropResult& Result = Results.AddDefaulted_GetRef();
			Result.DropTag = Drop.DropTag;
			Result.Amount = FinalAmount;
		}
	}

	if (!Results.IsEmpty())
	{
		OnDropsCollected(Player, Results);
	}

	if (Type.MythicalArmorChance > 0.f && FMath::FRand() < Type.MythicalArmorChance)
	{
		UE_LOG(LogTest1, Log, TEXT("%s dropped Mythical armor."), *GetName());
		if (UCraftingComponent* PlayerCrafting = Player->FindComponentByClass<UCraftingComponent>())
		{
			PlayerCrafting->GrantMythicalArmor();
		}
		OnMythicalArmorDropped(Player);
		if (UGameEventsSubsystem* GameEvents = GetWorld()->GetSubsystem<UGameEventsSubsystem>())
		{
			GameEvents->OnMythicalArmorDropped.Broadcast(Player);
		}
	}
}

void AEnemyBase::SetupSprite()
{
	if (!SpriteMaterial)
	{
		return;
	}

	// The Blueprint's mesh parts are replaced by the sprite and its hitbox.
	TInlineComponentArray<UStaticMeshComponent*> MeshParts(this);
	for (UStaticMeshComponent* MeshPart : MeshParts)
	{
		MeshPart->SetHiddenInGame(true);
		MeshPart->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	// Sizes are in the capsule's local space, so the sprite follows the actor scale (type size, death shrink).
	const float CapsuleHalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	const float Height = CapsuleHalfHeight * 2.f * SpriteHeightScale;
	const float Width = Height * SpriteWidthToHeight;
	SpriteMaterialInstance = UMaterialInstanceDynamic::Create(SpriteMaterial, this);
	SpriteMaterialInstance->SetScalarParameterValue(TEXT("Glow"), BaseSpriteGlow);   // wave enemies raise it (ApplyWaveOverlay)
	// Billboard element sizes are half sizes (the quad spans -size..+size).
	Sprite->AddElement(SpriteMaterialInstance, nullptr, false, Width * 0.5f, Height * 0.5f, nullptr);
	// Feet on the floor: the sprite's bottom edge sits at the capsule's bottom.
	const FVector SpriteCenter(0.f, 0.f, Height * 0.5f - CapsuleHalfHeight);
	Sprite->SetRelativeLocation(SpriteCenter);

	// Same place as the sprite, a bit bigger (local space too, so it scales with the actor).
	SpriteHitbox->SetRelativeLocation(SpriteCenter);
	SpriteHitbox->SetCapsuleSize(Width * 0.5f * SpriteHitboxScale, Height * 0.5f * SpriteHitboxScale);
	SpriteHitbox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
}

// --- Status visuals ---

UMaterialBillboardComponent* AEnemyBase::MakeStatusSprite(const TCHAR* MaterialPath, float WidthScale, float HeightScale, float HeightOffset, float Brightness)
{
	UMaterialInterface* BaseMaterial = LoadObject<UMaterialInterface>(nullptr, MaterialPath);
	if (!BaseMaterial)
	{
		return nullptr;
	}
	// Own copy with a dimmer color: the shared material also lights torches and spells.
	UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	FLinearColor Color;
	if (Material->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Color")), Color))
	{
		Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(Color.R * Brightness, Color.G * Brightness, Color.B * Brightness, Color.A));
	}
	// Sized from the capsule (local space, so it follows the enemy's scale like the sprite).
	const float HalfHeight = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	UMaterialBillboardComponent* StatusSprite = NewObject<UMaterialBillboardComponent>(this);
	StatusSprite->SetupAttachment(GetCapsuleComponent());
	StatusSprite->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StatusSprite->SetCastShadow(false);
	StatusSprite->SetRelativeLocation(FVector(0.f, 0.f, HalfHeight * HeightOffset));
	StatusSprite->AddElement(Material, nullptr, false, HalfHeight * WidthScale, HalfHeight * HeightScale, nullptr);   // half sizes
	StatusSprite->RegisterComponent();
	return StatusSprite;
}

void AEnemyBase::UpdateStatusVisuals()
{
	// One visual per debuff; several can show at once (on fire and electrocuted).
	const bool bAlive = !IsDead();
	const bool bBurning = bAlive && Stats->HasActiveEffect(Test1Tags::Effect_Fire);
	const bool bElectrocuted = bAlive && Stats->HasActiveEffect(Test1Tags::Effect_Electrocuted);

	if (bBurning && !BurnSprite)
	{
		BurnSprite = MakeStatusSprite(TEXT("/Game/Art/Materials/MI_FX_Burn.MI_FX_Burn"), 0.675f, 0.975f, -0.025f, StatusSpriteBrightness);   // bottom edge at the feet
	}
	if (bElectrocuted && !ElectricSprite)
	{
		// Wider and taller than the enemy, so the sparks show around its whole outline.
		ElectricSprite = MakeStatusSprite(TEXT("/Game/Art/Materials/MI_FX_Electric.MI_FX_Electric"), 0.83f, 0.97f, 0.05f, StatusSpriteBrightness);
	}
	if (bElectrocuted && !ElectricGlow)
	{
		ElectricGlow = NewObject<UPointLightComponent>(this);
		ElectricGlow->SetupAttachment(GetCapsuleComponent());
		ElectricGlow->SetIntensityUnits(ELightUnits::Candelas);
		ElectricGlow->SetIntensity(ElectricGlowCandelas);
		ElectricGlow->SetAttenuationRadius(ElectricGlowRadiusCm);
		ElectricGlow->SetLightColor(FLinearColor(0.45f, 0.65f, 1.f));
		ElectricGlow->SetCastShadows(false);
		ElectricGlow->RegisterComponent();
	}
	if (ElectricGlow)
	{
		ElectricGlow->SetVisibility(bElectrocuted);
	}
	if (BurnSprite)
	{
		BurnSprite->SetVisibility(bBurning);
	}
	if (ElectricSprite)
	{
		ElectricSprite->SetVisibility(bElectrocuted);
	}
}

void AEnemyBase::DropOrbs(const FEnemyTypeRow& Type, const APawn* Killer)
{
	// Orbs stay on the ground where the enemy fell; the player has to go get them. The player's
	// Stat.OrbDropChance / Stat.OrbDropCount (scoped by orb tag and enemy type) are added on top:
	// that is how the Mage and the mana talent get better mana orb drops. The killer's stats count.
	const APawn* Player = Killer;
	const UStatsComponent* PlayerStats = Player ? Player->FindComponentByClass<UStatsComponent>() : nullptr;
	for (const FOrbDrop& Drop : Type.OrbDrops)
	{
		FGameplayTagContainer Context(Drop.OrbTag);
		if (Type.TypeTag.IsValid())
		{
			Context.AddTag(Type.TypeTag);
		}
		const float Chance = PlayerStats ? PlayerStats->ApplyModifiers(Test1Tags::Stat_OrbDropChance, Drop.Chance, Context) : Drop.Chance;
		if (FMath::FRand() >= Chance)
		{
			continue;
		}
		const float Count = PlayerStats ? PlayerStats->ApplyModifiers(Test1Tags::Stat_OrbDropCount, static_cast<float>(Drop.Count), Context) : Drop.Count;
		APickupOrb::SpawnOrbs(*GetWorld(), GetActorLocation(), Drop.OrbTag, FMath::Max(1, FMath::RoundToInt(Count)));
	}
}
