#include "Combat/RangedAttackComponent.h"

#include "Combat/Tracer.h"
#include "Combat/ExplosiveProjectile.h"
#include "Engine/OverlapResult.h"
#include "Common/FeedbackSubsystem.h"
#include "Common/PlayerQueries.h"
#include "Net/UnrealNetwork.h"
#include "Player/PlayerCharacter.h"
#include "Common/CombatMath.h"
#include "Common/DebugDraw.h"
#include "Common/Test1GameplayTags.h"
#include "Common/Test1Settings.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "Items/CraftingComponent.h"
#include "Items/GunTypes.h"
#include "Resources/ResourceNode.h"
#include "Resources/ResourcesComponent.h"
#include "Stats/StatsComponent.h"
#include "TimerManager.h"

namespace
{
	const UDataTable* GetGunTable()
	{
		return UTest1Settings::Get().GunTable.LoadSynchronous();
	}

	/** How long a Test1.DrawAttacks shot line stays visible. */
	constexpr float DebugGunShotSeconds = 0.15f;
}

URangedAttackComponent::URangedAttackComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void URangedAttackComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(URangedAttackComponent, SelectedGunRow, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(URangedAttackComponent, Magazines, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(URangedAttackComponent, bReloading, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(URangedAttackComponent, ReloadDurationSeconds, COND_OwnerOnly);
}

void URangedAttackComponent::OnRep_RangedState()
{
	OnRangedStateChanged.Broadcast();
}

void URangedAttackComponent::OnRep_Reloading()
{
	ReloadStartTime = GetWorld()->GetTimeSeconds();
	OnRangedStateChanged.Broadcast();
}

void URangedAttackComponent::NotifyShotFired(bool bHitSomething)
{
	OnShotFired.Broadcast(bHitSomething);
	if (Test1Players::IsRemotelyControlled(GetOwner()))
	{
		ClientShotFired(bHitSomething, BloomDegrees);
	}
}

void URangedAttackComponent::ClientShotFired_Implementation(bool bHitSomething, float NewBloomDegrees)
{
	BloomDegrees = NewBloomDegrees;
	BloomTime = GetWorld()->GetTimeSeconds();
	OnShotFired.Broadcast(bHitSomething);
}

int32& URangedAttackComponent::FindOrAddRounds(FName GunRow)
{
	for (FGunMagazine& Magazine : Magazines)
	{
		if (Magazine.GunRow == GunRow)
		{
			return Magazine.Rounds;
		}
	}
	FGunMagazine& Added = Magazines.AddDefaulted_GetRef();
	Added.GunRow = GunRow;
	return Added.Rounds;
}

void URangedAttackComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AActor* Owner = GetOwner())
	{
		OwnerStats = Owner->FindComponentByClass<UStatsComponent>();
		OwnerResources = Owner->FindComponentByClass<UResourcesComponent>();
		OwnerCrafting = Owner->FindComponentByClass<UCraftingComponent>();
	}
}

void URangedAttackComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FireTimerHandle);
		World->GetTimerManager().ClearTimer(ReloadTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

// --- Gun data ---

const FGunRow* URangedAttackComponent::GetSelectedGun() const
{
	const UDataTable* Table = GetGunTable();
	return (Table && !SelectedGunRow.IsNone()) ? Table->FindRow<FGunRow>(SelectedGunRow, TEXT("URangedAttackComponent")) : nullptr;
}

int32 URangedAttackComponent::GetLoadedRounds() const
{
	const FGunMagazine* Magazine = Magazines.FindByPredicate([this](const FGunMagazine& Entry) { return Entry.GunRow == SelectedGunRow; });
	return Magazine ? Magazine->Rounds : 0;
}

float URangedAttackComponent::GetReloadProgress() const
{
	if (!bReloading || ReloadDurationSeconds <= 0.f)
	{
		return 0.f;
	}
	return FMath::Clamp(static_cast<float>((GetWorld()->GetTimeSeconds() - ReloadStartTime) / ReloadDurationSeconds), 0.f, 1.f);
}

TArray<FName> URangedAttackComponent::GetOwnedGunRows() const
{
	TArray<TPair<int32, FName>> SlotsAndRows;
	const UDataTable* Table = GetGunTable();
	if (Table && OwnerCrafting)
	{
		Table->ForeachRow<FGunRow>(TEXT("GetOwnedGunRows"), [&](const FName& RowName, const FGunRow& Gun)
		{
			if (OwnerCrafting->OwnsGun(Gun.GunTag))
			{
				SlotsAndRows.Emplace(Gun.Slot, RowName);
			}
		});
	}
	SlotsAndRows.StableSort([](const TPair<int32, FName>& A, const TPair<int32, FName>& B) { return A.Key < B.Key; });

	TArray<FName> Rows;
	for (const TPair<int32, FName>& Entry : SlotsAndRows)
	{
		Rows.Add(Entry.Value);
	}
	return Rows;
}

FGameplayTagContainer URangedAttackComponent::GetGunContext(const FGunRow& Gun) const
{
	// HasTag matches parents, so Weapon.Gun scoped modifiers apply to every gun.
	return FGameplayTagContainer(Gun.GunTag);
}

float URangedAttackComponent::GetGunStat(const FGameplayTag& StatTag, float BaseValue, const FGunRow& Gun) const
{
	return OwnerStats ? OwnerStats->ApplyModifiers(StatTag, BaseValue, GetGunContext(Gun)) : BaseValue;
}

// --- Selection ---

void URangedAttackComponent::HandleGunCrafted(FName GunRowName)
{
	const UDataTable* Table = GetGunTable();
	const FGunRow* Gun = Table ? Table->FindRow<FGunRow>(GunRowName, TEXT("HandleGunCrafted")) : nullptr;
	if (!Gun)
	{
		return;
	}
	FindOrAddRounds(GunRowName) = GetMagazineSize(*Gun);
	if (SelectedGunRow.IsNone())
	{
		Select(GunRowName);
	}
	OnRangedStateChanged.Broadcast();
}

void URangedAttackComponent::Select(FName GunRowName)
{
	if (GunRowName == SelectedGunRow)
	{
		return;
	}
	CancelReload();
	SelectedGunRow = GunRowName;
	OnRangedStateChanged.Broadcast();
}

void URangedAttackComponent::SelectSlot(int32 SlotNumber)
{
	const UDataTable* Table = GetGunTable();
	for (const FName& RowName : GetOwnedGunRows())
	{
		const FGunRow* Gun = Table->FindRow<FGunRow>(RowName, TEXT("SelectSlot"));
		if (Gun && Gun->Slot == SlotNumber)
		{
			Select(RowName);
			return;
		}
	}
}

void URangedAttackComponent::CycleGun(int32 Direction)
{
	const TArray<FName> Rows = GetOwnedGunRows();
	if (Rows.Num() < 2)
	{
		return;
	}
	const int32 CurrentIndex = FMath::Max(Rows.IndexOfByKey(SelectedGunRow), 0);
	Select(Rows[(CurrentIndex + Direction + Rows.Num()) % Rows.Num()]);
}

// --- Firing ---

void URangedAttackComponent::StartFiring()
{
	bWantsToFire = true;
	if (!GetWorld()->GetTimerManager().IsTimerActive(FireTimerHandle))
	{
		TryFire();
	}
}

void URangedAttackComponent::StopFiring()
{
	// Like melee: the pending timer stays, so quick re-clicks can't beat the fire rate.
	bWantsToFire = false;
}

void URangedAttackComponent::TryFire()
{
	const FGunRow* Gun = GetSelectedGun();
	if (!bWantsToFire || !Gun || bReloading || (OwnerStats && OwnerStats->IsDead()))
	{
		return;
	}

	if (GetLoadedRounds() <= 0)
	{
		Reload();
		return;
	}

	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();
	const double SecondsUntilReady = NextShotAllowedTime - Now;
	if (SecondsUntilReady > KINDA_SMALL_NUMBER)
	{
		World->GetTimerManager().SetTimer(FireTimerHandle, this, &URangedAttackComponent::TryFire, SecondsUntilReady, false);
		return;
	}

	FireShot(*Gun);
	if (GetLoadedRounds() <= 0)
	{
		// Empty: reload right away (if there is ammo), without waiting for the next trigger pull.
		Reload();
	}

	const float ShotsPerSecond = FMath::Max(GetGunStat(Test1Tags::Stat_AttackSpeed, Gun->ShotsPerSecond, *Gun), 0.1f);
	const float ShotInterval = 1.f / ShotsPerSecond;
	NextShotAllowedTime = Now + ShotInterval;
	World->GetTimerManager().SetTimer(FireTimerHandle, this, &URangedAttackComponent::TryFire, ShotInterval, false);
}

void URangedAttackComponent::FireShot(const FGunRow& Gun)
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();

	// Ammo first: a save-chance roll keeps the round in the magazine.
	const float AmmoSaveChance = GetGunStat(Test1Tags::Stat_AmmoSaveChance, 0.f, Gun);
	if (FMath::FRand() >= AmmoSaveChance)
	{
		--FindOrAddRounds(SelectedGunRow);
	}

	FVector EyeLocation;
	FRotator EyeRotation;
	Owner->GetActorEyesViewPoint(EyeLocation, EyeRotation);

	const float BloomBefore = GetBloomNow(Gun);
	const float Spread = FMath::Clamp(GetBaseSpread(Gun) + BloomBefore, 0.f, 45.f);
	BloomDegrees = FMath::Min(BloomBefore + BloomPerShotDegrees, GetBaseSpread(Gun));
	BloomTime = World->GetTimeSeconds();
	const FVector Direction = FMath::VRandCone(EyeRotation.Vector(), FMath::DegreesToRadians(Spread * 0.5f));
	const float Range = GetGunStat(Test1Tags::Stat_AttackRange, Gun.RangeCm, Gun);
	const FVector TraceEnd = EyeLocation + Direction * Range;

	const FGameplayTagContainer Context = GetGunContext(Gun);
	const float Damage = GetGunStat(Test1Tags::Stat_Damage, Gun.Damage, Gun);
	const float CritChance = OwnerStats ? OwnerStats->GetStatValue(Test1Tags::Stat_CritChance, Context) : 0.f;
	const float CritMultiplier = OwnerStats ? OwnerStats->GetStatValue(Test1Tags::Stat_CritMultiplier, Context) : 1.f;
	const int32 MaxTargets = 1 + FMath::Max(0, FMath::RoundToInt(GetGunStat(Test1Tags::Stat_Pierce, 0.f, Gun)));
	const ECombatTeam OwnerTeam = OwnerStats ? OwnerStats->GetTeam() : ECombatTeam::Player;

	if (Gun.FireMode != EGunFireMode::Hitscan)
	{
		const bool bHitSomething = Gun.FireMode == EGunFireMode::Cone
			? FireCone(Gun, EyeLocation, EyeRotation.Vector(), Range, Damage, CritChance, CritMultiplier)
			: FireRocket(Gun, EyeLocation, EyeRotation.Vector(), Range, Damage, CritChance, CritMultiplier);
		if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
		{
			Feedback->PlaySoundByName(Gun.FireSound, FVector::ZeroVector, false, 1.f, GetOwner());
		}
		NotifyShotFired(bHitSomething);
		OnRangedStateChanged.Broadcast();
		return;
	}

	// Trace again past each enemy hit until the pierce count runs out or something solid stops it.
	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(GunShot), false, Owner);
	FVector TraceStart = EyeLocation;
	FVector ShotEnd = TraceEnd;
	int32 TargetsHit = 0;
	while (TargetsHit < MaxTargets)
	{
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, TraceStart, TraceEnd, ECC_Visibility, QueryParams))
		{
			ShotEnd = TraceEnd;
			break;
		}
		ShotEnd = Hit.ImpactPoint;

		AActor* HitActor = Hit.GetActor();
		UStatsComponent* TargetStats = HitActor ? HitActor->FindComponentByClass<UStatsComponent>() : nullptr;
		if (!TargetStats || HitActor->IsA<AResourceNode>() || !TargetStats->CanBeDamagedBy(OwnerTeam))
		{
			break;
		}

		FDamageInfo DamageInfo;
		DamageInfo.DamageInstigator = Owner;
		DamageInfo.SourceTag = Gun.GunTag;
		DamageInfo.Amount = CombatMath::RollOutgoingDamage(Damage, CritChance, CritMultiplier, DamageInfo.bIsCrit);
		TargetStats->ApplyDamage(DamageInfo);

		++TargetsHit;
		QueryParams.AddIgnoredActor(HitActor);
		TraceStart = Hit.ImpactPoint;
	}

	// The visible bullet flies from the gun model (or just below the eye) to where the shot ended.
	const APlayerCharacter* PlayerOwner = Cast<APlayerCharacter>(GetOwner());
	ATracer::Fire(*World, PlayerOwner ? PlayerOwner->GetGunMuzzleLocation() : EyeLocation - FVector(0.f, 0.f, 15.f), ShotEnd);
	if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
	{
		Feedback->PlaySoundByName(Gun.FireSound, FVector::ZeroVector, false, 1.f, GetOwner());
	}
	NotifyShotFired(TargetsHit > 0);

	if (Test1Debug::IsDrawAttacksEnabled())
	{
		// Starts a little below the eye so the line is visible from first person.
		DrawDebugLine(World, EyeLocation - FVector(0.f, 0.f, 15.f), ShotEnd, FColor::Cyan, false, DebugGunShotSeconds, 0, 1.5f);
	}

	OnRangedStateChanged.Broadcast();
}

// --- Reload ---

void URangedAttackComponent::Reload()
{
	const FGunRow* Gun = GetSelectedGun();
	if (!Gun || bReloading || !OwnerResources)
	{
		return;
	}
	const bool bMagazineFull = GetLoadedRounds() >= GetMagazineSize(*Gun);
	const bool bHasAmmo = OwnerResources->GetResourceAmount(Gun->AmmoTag) >= 1.f;
	if (bMagazineFull || !bHasAmmo)
	{
		return;
	}

	bReloading = true;
	ReloadStartTime = GetWorld()->GetTimeSeconds();
	if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
	{
		Feedback->PlaySound(ETest1Sound::ReloadStart, FVector::ZeroVector, false, GetOwner());
	}
	ReloadDurationSeconds = Gun->ReloadSeconds;
	if (ReloadDurationSeconds > 0.f)
	{
		GetWorld()->GetTimerManager().SetTimer(ReloadTimerHandle, this, &URangedAttackComponent::FinishReload, ReloadDurationSeconds, false);
		OnRangedStateChanged.Broadcast();
	}
	else
	{
		FinishReload();
	}
}

void URangedAttackComponent::CancelReload()
{
	if (!bReloading)
	{
		return;
	}
	bReloading = false;
	GetWorld()->GetTimerManager().ClearTimer(ReloadTimerHandle);
	OnRangedStateChanged.Broadcast();
}

void URangedAttackComponent::FinishReload()
{
	bReloading = false;
	const FGunRow* Gun = GetSelectedGun();
	if (Gun && OwnerResources)
	{
		int32& Loaded = FindOrAddRounds(SelectedGunRow);
		const int32 Held = FMath::FloorToInt(OwnerResources->GetResourceAmount(Gun->AmmoTag));
		const int32 RoundsToLoad = FMath::Min(GetMagazineSize(*Gun) - Loaded, Held);
		if (RoundsToLoad > 0 && OwnerResources->SpendResource(Gun->AmmoTag, static_cast<float>(RoundsToLoad)))
		{
			Loaded += RoundsToLoad;
			if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
			{
				Feedback->PlaySound(ETest1Sound::ReloadEnd, FVector::ZeroVector, false, GetOwner());
			}
		}
	}
	OnRangedStateChanged.Broadcast();

	// Still holding the trigger: keep shooting.
	if (bWantsToFire)
	{
		TryFire();
	}
}

// --- Spread and bloom ---

float URangedAttackComponent::GetBaseSpread(const FGunRow& Gun) const
{
	return FMath::Clamp(GetGunStat(Test1Tags::Stat_Spread, Gun.SpreadDegrees, Gun), 0.f, 45.f);
}

float URangedAttackComponent::GetBloomNow(const FGunRow& Gun) const
{
	// Full bloom equals the base spread and recovers within BloomRecoverySeconds.
	const float RecoveryPerSecond = GetBaseSpread(Gun) / FMath::Max(BloomRecoverySeconds, 0.05f);
	const float Elapsed = static_cast<float>(GetWorld()->GetTimeSeconds() - BloomTime);
	return FMath::Max(0.f, BloomDegrees - RecoveryPerSecond * Elapsed);
}

float URangedAttackComponent::GetCurrentSpreadDegrees() const
{
	const FGunRow* Gun = GetSelectedGun();
	return Gun ? FMath::Clamp(GetBaseSpread(*Gun) + GetBloomNow(*Gun), 0.f, 45.f) : 0.f;
}

// --- Cone and rocket fire modes ---

bool URangedAttackComponent::FireCone(const FGunRow& Gun, const FVector& EyeLocation, const FVector& AimDirection, float Range,
	float Damage, float CritChance, float CritMultiplier)
{
	// Every damageable target in the cone that the player can see is hit; walls and buildings block.
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(Gun.ConeAngleDegrees * 0.5f));
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, EyeLocation, FQuat::Identity, Objects, FCollisionShape::MakeSphere(Range),
		FCollisionQueryParams(SCENE_QUERY_STAT(GunCone), false, Owner));

	TSet<UStatsComponent*> Hit;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Target = Overlap.GetActor();
		UStatsComponent* TargetStats = Target ? Target->FindComponentByClass<UStatsComponent>() : nullptr;
		// Never resource nodes: only the pickaxe harvests.
		if (!TargetStats || Hit.Contains(TargetStats) || Target->IsA<AResourceNode>() || !TargetStats->CanBeDamagedBy(ECombatTeam::Player))
		{
			continue;
		}
		const FVector ToTarget = (Target->GetActorLocation() - EyeLocation).GetSafeNormal();
		if (FVector::DotProduct(AimDirection, ToTarget) < MinDot)
		{
			continue;
		}
		FHitResult Block;
		FCollisionQueryParams SightParams(SCENE_QUERY_STAT(GunConeSight), false, Owner);
		SightParams.AddIgnoredActor(Target);
		FCollisionObjectQueryParams Solid;
		Solid.AddObjectTypesToQuery(ECC_WorldStatic);
		if (World->LineTraceSingleByObjectType(Block, EyeLocation, Target->GetActorLocation(), Solid, SightParams))
		{
			continue;
		}

		Hit.Add(TargetStats);
		FDamageInfo DamageInfo;
		DamageInfo.DamageInstigator = Owner;
		DamageInfo.SourceTag = Gun.GunTag;
		DamageInfo.Amount = CombatMath::RollOutgoingDamage(Damage, CritChance, CritMultiplier, DamageInfo.bIsCrit);
		TargetStats->ApplyDamage(DamageInfo);
		TargetStats->ApplyDamageEffectRows(Gun.HitEffects, Owner);
	}

	if (Test1Debug::IsDrawAttacksEnabled())
	{
		const float HalfAngle = FMath::DegreesToRadians(Gun.ConeAngleDegrees * 0.5f);
		DrawDebugCone(World, EyeLocation, AimDirection, Range, HalfAngle, HalfAngle, 16, FColor::Orange, false, DebugGunShotSeconds, 0, 1.5f);
	}
	return Hit.Num() > 0;
}

bool URangedAttackComponent::FireRocket(const FGunRow& Gun, const FVector& EyeLocation, const FVector& AimDirection, float Range,
	float Damage, float CritChance, float CritMultiplier)
{
	// The rocket leaves the gun model and flies toward what the crosshair points at.
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	FHitResult AimHit;
	FCollisionQueryParams AimParams(SCENE_QUERY_STAT(RocketAim), false, Owner);
	const FVector AimEnd = EyeLocation + AimDirection * Range;
	const FVector AimPoint = World->LineTraceSingleByChannel(AimHit, EyeLocation, AimEnd, ECC_Visibility, AimParams) ? AimHit.ImpactPoint : AimEnd;
	const APlayerCharacter* PlayerOwner = Cast<APlayerCharacter>(Owner);
	const FVector Start = PlayerOwner ? PlayerOwner->GetGunMuzzleLocation() : EyeLocation;

	FExplosiveProjectileSettings Settings;
	Settings.Damage = Damage;
	Settings.CritChance = CritChance;
	Settings.CritMultiplier = CritMultiplier;
	Settings.Radius = GetGunStat(Test1Tags::Stat_ExplosionRadius, Gun.ExplosionRadiusCm, Gun);
	Settings.EdgeDamageFraction = Gun.ExplosionEdgeDamage;
	Settings.Speed = Gun.ProjectileSpeed;
	Settings.Range = Range;
	Settings.SourceTag = Gun.GunTag;
	Settings.HitEffects = Gun.HitEffects;
	Settings.Look = Gun.ProjectileLook;
	AExplosiveProjectile::Fire(*World, *Owner, Start, AimPoint - Start, Settings);
	return false;   // the hit marker shows for hitscan and cone hits
}

int32 URangedAttackComponent::GetMagazineSize(const FGunRow& Gun) const
{
	return FMath::Max(1, FMath::RoundToInt(GetGunStat(Test1Tags::Stat_MagazineSize, static_cast<float>(Gun.MagazineSize), Gun)));
}
