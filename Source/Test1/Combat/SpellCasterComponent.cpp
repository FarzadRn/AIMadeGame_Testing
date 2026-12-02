#include "Combat/SpellCasterComponent.h"

#include "Test1.h"

#include "Combat/ChainTargeting.h"
#include "Combat/ExplosiveProjectile.h"
#include "Combat/LightningBolt.h"
#include "Combat/SpellTypes.h"
#include "Common/CombatMath.h"
#include "Common/FeedbackSubsystem.h"
#include "Common/PlayerQueries.h"
#include "Net/UnrealNetwork.h"
#include "Common/Test1GameplayTags.h"
#include "Common/Test1Settings.h"
#include "Engine/DataTable.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameplayTagAssetInterface.h"
#include "Materials/MaterialInterface.h"
#include "Player/PlayerCharacter.h"
#include "Resources/ResourceNode.h"
#include "Stats/StatsComponent.h"
#include "Stats/StatTypes.h"
#include "TimerManager.h"

namespace
{
	constexpr float SpellRetrySeconds = 0.15f;    // while holding with too little mana
	constexpr float ChainAimRadius = 25.f;        // forgiving aim for the first lightning target
}

USpellCasterComponent::USpellCasterComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void USpellCasterComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(USpellCasterComponent, SelectedSpellRow, COND_OwnerOnly);
}

void USpellCasterComponent::OnRep_SelectedSpellRow()
{
	OnSpellStateChanged.Broadcast();
}

void USpellCasterComponent::ClientSpellCast_Implementation(FName SpellRow)
{
	const UDataTable* Table = GetSpellTable();
	if (const FSpellRow* Spell = Table ? Table->FindRow<FSpellRow>(SpellRow, TEXT("ClientSpellCast"), false) : nullptr)
	{
		OnSpellCast.Broadcast(*Spell);
	}
}

void USpellCasterComponent::BeginPlay()
{
	Super::BeginPlay();
	OwnerStats = GetOwner()->FindComponentByClass<UStatsComponent>();

	// Talents (spell unlocks) are applied around now; let the HUD pick the spells up next tick.
	GetWorld()->GetTimerManager().SetTimerForNextTick([WeakThis = TWeakObjectPtr<USpellCasterComponent>(this)]()
	{
		if (WeakThis.IsValid())
		{
			WeakThis->OnSpellStateChanged.Broadcast();
		}
	});
}

void USpellCasterComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorld()->GetTimerManager().ClearTimer(CastTimerHandle);
	Super::EndPlay(EndPlayReason);
}

const UDataTable* USpellCasterComponent::GetSpellTable()
{
	return UTest1Settings::Get().SpellTable.LoadSynchronous();
}

// --- Known spells and selection ---

TArray<FName> USpellCasterComponent::GetKnownSpellRows() const
{
	TArray<FName> Known;
	const UDataTable* Table = GetSpellTable();
	const IGameplayTagAssetInterface* TagOwner = Cast<IGameplayTagAssetInterface>(GetOwner());
	if (!Table || !TagOwner)
	{
		return Known;
	}

	TMap<FName, int32> Slots;
	Table->ForeachRow<FSpellRow>(TEXT("GetKnownSpellRows"), [&](const FName& RowName, const FSpellRow& Spell)
	{
		if (Spell.SpellTag.IsValid() && TagOwner->HasMatchingGameplayTag(Spell.SpellTag))
		{
			Known.Add(RowName);
			Slots.Add(RowName, Spell.Slot);
		}
	});
	Known.Sort([&Slots](const FName& A, const FName& B) { return Slots[A] < Slots[B]; });
	return Known;
}

const FSpellRow* USpellCasterComponent::GetSelectedSpell() const
{
	const UDataTable* Table = GetSpellTable();
	if (!Table)
	{
		return nullptr;
	}
	const FName Row = GetSelectedSpellRow();
	return Row.IsNone() ? nullptr : Table->FindRow<FSpellRow>(Row, TEXT("GetSelectedSpell"));
}

FName USpellCasterComponent::GetSelectedSpellRow() const
{
	const TArray<FName> Known = GetKnownSpellRows();
	if (Known.IsEmpty())
	{
		return NAME_None;
	}
	return Known.Contains(SelectedSpellRow) ? SelectedSpellRow : Known[0];
}

void USpellCasterComponent::SelectSlot(int32 SlotNumber)
{
	const UDataTable* Table = GetSpellTable();
	for (const FName& RowName : GetKnownSpellRows())
	{
		const FSpellRow* Spell = Table->FindRow<FSpellRow>(RowName, TEXT("SelectSlot"));
		if (Spell && Spell->Slot == SlotNumber && RowName != SelectedSpellRow)
		{
			SelectedSpellRow = RowName;
			OnSpellStateChanged.Broadcast();
			return;
		}
	}
}

void USpellCasterComponent::CycleSpell(int32 Direction)
{
	const TArray<FName> Rows = GetKnownSpellRows();
	if (Rows.Num() < 2)
	{
		return;
	}
	const int32 CurrentIndex = FMath::Max(Rows.IndexOfByKey(SelectedSpellRow), 0);
	SelectedSpellRow = Rows[(CurrentIndex + Direction + Rows.Num()) % Rows.Num()];
	OnSpellStateChanged.Broadcast();
}

// --- Stats ---

FGameplayTagContainer USpellCasterComponent::GetSpellContext(const FSpellRow& Spell) const
{
	FGameplayTagContainer Context;
	Context.AddTag(Spell.SpellTag);   // HasTag matches parents, so "Spell" scopes apply too
	return Context;
}

float USpellCasterComponent::GetSpellStat(const FGameplayTag& StatTag, float BaseValue, const FSpellRow& Spell) const
{
	return OwnerStats ? OwnerStats->ApplyModifiers(StatTag, BaseValue, GetSpellContext(Spell)) : BaseValue;
}

float USpellCasterComponent::GetManaCost(const FSpellRow& Spell) const
{
	return Spell.ManaCost;
}

bool USpellCasterComponent::CanAfford(const FSpellRow& Spell) const
{
	return OwnerStats && OwnerStats->GetCurrentMana() >= GetManaCost(Spell);
}

FVector USpellCasterComponent::GetCastOrigin(const FVector& EyeLocation) const
{
	const APlayerCharacter* PlayerOwner = Cast<APlayerCharacter>(GetOwner());
	return PlayerOwner ? PlayerOwner->GetGunMuzzleLocation() : EyeLocation - FVector(0.f, 0.f, 15.f);
}

bool USpellCasterComponent::CanDamage(AActor* Target) const
{
	const UStatsComponent* Stats = Target ? Target->FindComponentByClass<UStatsComponent>() : nullptr;
	const ECombatTeam Team = OwnerStats ? OwnerStats->GetTeam() : ECombatTeam::Player;
	return Stats && !Stats->IsDead() && !Target->IsA<AResourceNode>() && Stats->CanBeDamagedBy(Team);
}

// --- Casting ---

void USpellCasterComponent::StartCasting()
{
	bWantsToCast = true;
	if (!GetWorld()->GetTimerManager().IsTimerActive(CastTimerHandle))
	{
		TryCast();
	}
}

void USpellCasterComponent::StopCasting()
{
	// The pending timer stays, so quick re-clicks can't beat the cast rate.
	bWantsToCast = false;
}

void USpellCasterComponent::TryCast()
{
	const FSpellRow* Spell = GetSelectedSpell();
	if (!bWantsToCast || !Spell || !OwnerStats || OwnerStats->IsDead())
	{
		return;
	}

	FTimerManager& Timers = GetWorld()->GetTimerManager();
	const double Now = GetWorld()->GetTimeSeconds();
	const double SecondsUntilReady = NextCastAllowedTime - Now;
	if (SecondsUntilReady > KINDA_SMALL_NUMBER)
	{
		Timers.SetTimer(CastTimerHandle, this, &USpellCasterComponent::TryCast, SecondsUntilReady, false);
		return;
	}
	if (!OwnerStats->SpendMana(GetManaCost(*Spell)))
	{
		// Keep trying while the button is held: mana regenerates.
		Timers.SetTimer(CastTimerHandle, this, &USpellCasterComponent::TryCast, SpellRetrySeconds, false);
		return;
	}

	CastSpell(*Spell);

	const float CastsPerSecond = FMath::Max(GetSpellStat(Test1Tags::Stat_AttackSpeed, Spell->CastsPerSecond, *Spell), 0.1f);
	NextCastAllowedTime = Now + 1.f / CastsPerSecond;
	Timers.SetTimer(CastTimerHandle, this, &USpellCasterComponent::TryCast, 1.f / CastsPerSecond, false);
}

void USpellCasterComponent::CastSpell(const FSpellRow& Spell)
{
	FVector EyeLocation;
	FRotator EyeRotation;
	GetOwner()->GetActorEyesViewPoint(EyeLocation, EyeRotation);

	switch (Spell.Kind)
	{
	case ESpellKind::ExplosiveProjectile:
		CastFireball(Spell, EyeLocation, EyeRotation.Vector());
		break;
	case ESpellKind::ChainLightning:
		CastChainLightning(Spell, EyeLocation, EyeRotation.Vector());
		break;
	}

	if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
	{
		Feedback->PlaySoundByName(Spell.CastSound, FVector::ZeroVector, false, 1.f, GetOwner());
	}
	OnSpellCast.Broadcast(Spell);
	if (Test1Players::IsRemotelyControlled(GetOwner()))
	{
		ClientSpellCast(GetSelectedSpellRow());   // casts are always the selected spell
	}
}

void USpellCasterComponent::CastFireball(const FSpellRow& Spell, const FVector& EyeLocation, const FVector& AimDirection)
{
	// Leaves the staff tip and flies toward what the crosshair points at.
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	const float Range = GetSpellStat(Test1Tags::Stat_AttackRange, Spell.RangeCm, Spell);
	FHitResult AimHit;
	const FVector AimEnd = EyeLocation + AimDirection * Range;
	const FVector AimPoint = World->LineTraceSingleByChannel(AimHit, EyeLocation, AimEnd, ECC_Visibility,
		FCollisionQueryParams(SCENE_QUERY_STAT(SpellAim), false, Owner)) ? AimHit.ImpactPoint : AimEnd;
	const FVector Start = GetCastOrigin(EyeLocation);
	const FGameplayTagContainer Context = GetSpellContext(Spell);

	FExplosiveProjectileSettings Settings;
	Settings.Damage = GetSpellStat(Test1Tags::Stat_Damage, Spell.Damage, Spell);
	Settings.CritChance = OwnerStats->GetStatValue(Test1Tags::Stat_CritChance, Context);
	Settings.CritMultiplier = OwnerStats->GetStatValue(Test1Tags::Stat_CritMultiplier, Context);
	Settings.Radius = GetSpellStat(Test1Tags::Stat_ExplosionRadius, Spell.ExplosionRadiusCm, Spell);
	Settings.EdgeDamageFraction = Spell.ExplosionEdgeDamage;
	Settings.Speed = Spell.ProjectileSpeed;
	Settings.Range = Range;
	Settings.SourceTag = Spell.SpellTag;
	Settings.HitEffects = Spell.HitEffects;
	Settings.Look = Spell.ProjectileLook;
	AExplosiveProjectile::Fire(*World, *Owner, Start, AimPoint - Start, Settings);
}

void USpellCasterComponent::CastChainLightning(const FSpellRow& Spell, const FVector& EyeLocation, const FVector& AimDirection)
{
	UWorld* World = GetWorld();
	AActor* Owner = GetOwner();
	const float Range = GetSpellStat(Test1Tags::Stat_AttackRange, Spell.RangeCm, Spell);
	const int32 Jumps = FMath::Max(0, FMath::RoundToInt(GetSpellStat(Test1Tags::Stat_ChainJumps, static_cast<float>(Spell.ChainJumps), Spell)));
	const FGameplayTagContainer Context = GetSpellContext(Spell);
	const float CritChance = OwnerStats->GetStatValue(Test1Tags::Stat_CritChance, Context);
	const float CritMultiplier = OwnerStats->GetStatValue(Test1Tags::Stat_CritMultiplier, Context);
	float Damage = GetSpellStat(Test1Tags::Stat_Damage, Spell.Damage, Spell);

	// First target: what the crosshair points at (a thin sweep, so it is a little forgiving).
	TArray<FVector> BoltPoints = {GetCastOrigin(EyeLocation)};
	TArray<AActor*> Hit;
	FHitResult AimHit;
	const FVector AimEnd = EyeLocation + AimDirection * Range;
	const bool bAimHit = World->SweepSingleByChannel(AimHit, EyeLocation, AimEnd, FQuat::Identity, ECC_Visibility,
		FCollisionShape::MakeSphere(ChainAimRadius), FCollisionQueryParams(SCENE_QUERY_STAT(ChainAim), false, Owner));
	AActor* Target = bAimHit && CanDamage(AimHit.GetActor()) ? AimHit.GetActor() : nullptr;
	if (!Target)
	{
		BoltPoints.Add(bAimHit ? AimHit.ImpactPoint : AimEnd);   // a bolt into the wall / air
	}

	while (Target && Hit.Num() <= Jumps)
	{
		Hit.Add(Target);
		BoltPoints.Add(Target->GetActorLocation());

		FDamageInfo DamageInfo;
		DamageInfo.DamageInstigator = Owner;
		DamageInfo.SourceTag = Spell.SpellTag;
		DamageInfo.Amount = CombatMath::RollOutgoingDamage(Damage, CritChance, CritMultiplier, DamageInfo.bIsCrit);
		if (UStatsComponent* TargetStats = Target->FindComponentByClass<UStatsComponent>())
		{
			TargetStats->ApplyDamage(DamageInfo);
			TargetStats->ApplyDamageEffectRows(Spell.HitEffects, Owner);
		}

		Damage *= 1.f - Spell.ChainDamageFalloff;
		Target = Hit.Num() <= Jumps ? FindNextChainTarget(BoltPoints.Last(), Spell.ChainJumpRangeCm, Hit) : nullptr;
	}
	UE_LOG(LogTest1, Log, TEXT("Chain lightning: %d target(s) hit."), Hit.Num());

	ALightningBolt::Spawn(*World, BoltPoints, Spell.BoltMaterial.LoadSynchronous(), Spell.GlowColor);
	if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
	{
		for (AActor* Struck : Hit)
		{
			Feedback->SpawnEffect(ETest1Effect::LightningSparks, Struck->GetActorLocation());
		}
	}
}

AActor* USpellCasterComponent::FindNextChainTarget(const FVector& From, float Range, const TArray<AActor*>& AlreadyHit) const
{
	return Test1Chain::FindNextTarget(*GetWorld(), From, Range, AlreadyHit, GetOwner(),
		[this](AActor* Candidate) { return CanDamage(Candidate); });
}
