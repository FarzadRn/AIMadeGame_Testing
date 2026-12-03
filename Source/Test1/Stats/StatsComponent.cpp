#include "Stats/StatsComponent.h"

#include "Test1.h"
#include "Common/CombatMath.h"
#include "Common/DebugDraw.h"
#include "DrawDebugHelpers.h"
#include "Common/GameEventsSubsystem.h"
#include "Common/Test1GameplayTags.h"
#include "Engine/Engine.h"
#include "Net/UnrealNetwork.h"
#include "TimerManager.h"

namespace
{
	// Low-rate timers keep per-actor cost small with ~150 enemies alive.
	constexpr float ManaRegenIntervalSeconds = 0.25f;
	constexpr float DamageEffectUpdateIntervalSeconds = 0.1f;

#if !UE_BUILD_SHIPPING
	TAutoConsoleVariable<bool> CVarShowDamageNumbers(
		TEXT("Test1.ShowDamageNumbers"),
		false,
		TEXT("Print every damage event as debug text (development builds only). The HUD shows real damage numbers."));
#endif
}

UStatsComponent::UStatsComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UStatsComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UStatsComponent, CurrentHealth);
	DOREPLIFETIME(UStatsComponent, CurrentMana);
	DOREPLIFETIME(UStatsComponent, bIsDead);
	DOREPLIFETIME(UStatsComponent, ReplicatedMaxHealth);
	DOREPLIFETIME(UStatsComponent, ReplicatedMaxMana);
	DOREPLIFETIME(UStatsComponent, ActiveEffectTags);
}

bool UStatsComponent::HasGameplayAuthority() const
{
	return GetOwner() && GetOwner()->HasAuthority();
}

void UStatsComponent::BeginPlay()
{
	Super::BeginPlay();

	// On a client the replicated values have already arrived; don't overwrite them.
	if (HasGameplayAuthority())
	{
		CurrentHealth = GetMaxHealth();
		CurrentMana = GetMaxMana();
		UpdateReplicatedMaxValues();
		RestartManaRegenTimerIfNeeded();
	}

	// Listeners that bound before BeginPlay (e.g. the HUD) saw 0; tell them the starting values.
	OnHealthChanged.Broadcast(CurrentHealth, GetMaxHealth());
	OnManaChanged.Broadcast(CurrentMana, GetMaxMana());
}

void UStatsComponent::RefillHealthAndMana()
{
	if (HasGameplayAuthority() && !bIsDead)
	{
		CurrentHealth = GetMaxHealth();
		CurrentMana = GetMaxMana();
		UpdateReplicatedMaxValues();
		RestartManaRegenTimerIfNeeded();
		OnHealthChanged.Broadcast(CurrentHealth, GetMaxHealth());
		OnManaChanged.Broadcast(CurrentMana, GetMaxMana());
	}
}

void UStatsComponent::Revive(float HealthFraction)
{
	if (!HasGameplayAuthority() || !bIsDead)
	{
		return;
	}
	bIsDead = false;
	CurrentHealth = FMath::Max(1.f, GetMaxHealth() * FMath::Clamp(HealthFraction, 0.f, 1.f));
	UpdateReplicatedMaxValues();
	RestartManaRegenTimerIfNeeded();
	UE_LOG(LogTest1, Log, TEXT("%s revived with %.0f health."), *GetNameSafe(GetOwner()), CurrentHealth);
	OnRevived.Broadcast();
	OnHealthChanged.Broadcast(CurrentHealth, GetMaxHealth());
}

void UStatsComponent::UpdateReplicatedMaxValues()
{
	ReplicatedMaxHealth = GetMaxHealth();
	ReplicatedMaxMana = GetMaxMana();
}

void UStatsComponent::OnRep_Health()
{
	OnHealthChanged.Broadcast(CurrentHealth, ReplicatedMaxHealth);
}

void UStatsComponent::OnRep_Mana()
{
	OnManaChanged.Broadcast(CurrentMana, ReplicatedMaxMana);
}

void UStatsComponent::OnRep_IsDead()
{
	if (bIsDead)
	{
		OnDeath.Broadcast(nullptr);
	}
	else
	{
		OnRevived.Broadcast();
	}
}

void UStatsComponent::OnRep_ActiveEffectTags()
{
	OnEffectsChanged.Broadcast();
}

void UStatsComponent::HandleEffectsChanged()
{
	ActiveEffectTags.Reset();
	for (const FActiveDamageEffect& Active : ActiveDamageEffects)
	{
		ActiveEffectTags.AddTag(Active.Effect.EffectTag);
	}
	OnEffectsChanged.Broadcast();
}

void UStatsComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ManaRegenTimerHandle);
		World->GetTimerManager().ClearTimer(DamageEffectTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

// --- Stats ---

float UStatsComponent::GetStatValue(FGameplayTag StatTag, const FGameplayTagContainer& ContextTags) const
{
	return CalculateModifiedValue(StatTag, GetBaseStatValue(StatTag), ContextTags);
}

float UStatsComponent::ApplyModifiers(FGameplayTag StatTag, float BaseValue, const FGameplayTagContainer& ContextTags) const
{
	return CalculateModifiedValue(StatTag, BaseValue, ContextTags);
}

float UStatsComponent::CalculateModifiedValue(FGameplayTag StatTag, float BaseValue, const FGameplayTagContainer& ContextTags) const
{
	float FlatTotal = 0.f;
	float PercentTotal = 0.f;
	float Multiplier = 1.f;

	for (const FActiveModifier& Active : ActiveModifiers)
	{
		const FStatModifier& Modifier = Active.Modifier;
		if (Modifier.StatTag != StatTag)
		{
			continue;
		}
		// HasTag matches parents: a Weapon.Gun scope applies to a Weapon.Gun.Pistol context.
		if (Modifier.ScopeTag.IsValid() && !ContextTags.HasTag(Modifier.ScopeTag))
		{
			continue;
		}
		if (Modifier.ExtraScopeTag.IsValid() && !ContextTags.HasTag(Modifier.ExtraScopeTag))
		{
			continue;
		}

		switch (Modifier.ModifierType)
		{
		case EStatModifierType::Flat:
			FlatTotal += Modifier.Value;
			break;
		case EStatModifierType::Percent:
			PercentTotal += Modifier.Value;
			break;
		case EStatModifierType::Multiply:
			Multiplier *= 1.f + Modifier.Value;
			break;
		}
	}

	return (BaseValue + FlatTotal) * (1.f + PercentTotal) * Multiplier;
}

float UStatsComponent::GetBaseStatValue(FGameplayTag StatTag) const
{
	const float* BaseValue = BaseStatValues.Find(StatTag);
	return BaseValue ? *BaseValue : 0.f;
}

void UStatsComponent::SetBaseStatValue(FGameplayTag StatTag, float NewBaseValue)
{
	BaseStatValues.Add(StatTag, NewBaseValue);
	HandleStatsChanged();
}

FStatModifierHandle UStatsComponent::AddModifier(const FStatModifier& Modifier)
{
	FActiveModifier& Active = ActiveModifiers.AddDefaulted_GetRef();
	Active.HandleId = NextModifierHandleId++;
	Active.Modifier = Modifier;

	HandleStatsChanged();

	FStatModifierHandle Handle;
	Handle.Id = Active.HandleId;
	return Handle;
}

bool UStatsComponent::RemoveModifier(FStatModifierHandle Handle)
{
	const int32 RemovedCount = ActiveModifiers.RemoveAll([Handle](const FActiveModifier& Active)
	{
		return Active.HandleId == Handle.Id;
	});

	if (RemovedCount > 0)
	{
		HandleStatsChanged();
		return true;
	}
	return false;
}

void UStatsComponent::HandleStatsChanged()
{
	if (!HasGameplayAuthority())
	{
		OnStatsChanged.Broadcast();   // the owning client's own talents (move speed, magazine sizes)
		return;
	}
	UpdateReplicatedMaxValues();

	// Max values may have dropped below the current ones.
	const float MaxHealth = GetMaxHealth();
	if (CurrentHealth > MaxHealth)
	{
		CurrentHealth = MaxHealth;
		OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);
	}

	const float MaxMana = GetMaxMana();
	if (CurrentMana > MaxMana)
	{
		CurrentMana = MaxMana;
		OnManaChanged.Broadcast(CurrentMana, MaxMana);
	}

	if (HasBegunPlay())
	{
		RestartManaRegenTimerIfNeeded();
	}

	OnStatsChanged.Broadcast();
}

// --- Health and mana ---

float UStatsComponent::GetMaxHealth() const
{
	return HasGameplayAuthority() ? GetStatValue(Test1Tags::Stat_MaxHealth, FGameplayTagContainer::EmptyContainer) : ReplicatedMaxHealth;
}

float UStatsComponent::GetMaxMana() const
{
	return HasGameplayAuthority() ? GetStatValue(Test1Tags::Stat_MaxMana, FGameplayTagContainer::EmptyContainer) : ReplicatedMaxMana;
}

void UStatsComponent::RestartManaRegenTimerIfNeeded()
{
	UWorld* World = GetWorld();
	if (!World || bIsDead)
	{
		return;
	}

	const bool bShouldRegen = (GetMaxMana() > 0.f && GetStatValue(Test1Tags::Stat_ManaRegen, FGameplayTagContainer::EmptyContainer) > 0.f)
		|| GetStatValue(Test1Tags::Stat_HealthRegen, FGameplayTagContainer::EmptyContainer) > 0.f;

	FTimerManager& TimerManager = World->GetTimerManager();
	if (bShouldRegen && !TimerManager.IsTimerActive(ManaRegenTimerHandle))
	{
		TimerManager.SetTimer(ManaRegenTimerHandle, this, &UStatsComponent::UpdateManaRegen, ManaRegenIntervalSeconds, true);
	}
	else if (!bShouldRegen)
	{
		TimerManager.ClearTimer(ManaRegenTimerHandle);
	}
}

void UStatsComponent::UpdateManaRegen()
{
	// Health and mana regeneration share this timer.
	const float HealthRegenPerSecond = GetStatValue(Test1Tags::Stat_HealthRegen, FGameplayTagContainer::EmptyContainer);
	if (HealthRegenPerSecond > 0.f && !bIsDead)
	{
		Heal(HealthRegenPerSecond * ManaRegenIntervalSeconds);
	}

	const float MaxMana = GetMaxMana();
	if (CurrentMana >= MaxMana)
	{
		return;
	}

	const float RegenPerSecond = GetStatValue(Test1Tags::Stat_ManaRegen, FGameplayTagContainer::EmptyContainer);
	CurrentMana = FMath::Min(MaxMana, CurrentMana + RegenPerSecond * ManaRegenIntervalSeconds);
	OnManaChanged.Broadcast(CurrentMana, MaxMana);
}

float UStatsComponent::Heal(float Amount)
{
	const float MaxHealth = GetMaxHealth();
	if (bIsDead || Amount <= 0.f || CurrentHealth >= MaxHealth || !HasGameplayAuthority())
	{
		return 0.f;
	}
	const float Before = CurrentHealth;
	CurrentHealth = FMath::Min(MaxHealth, CurrentHealth + Amount);
	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);
	return CurrentHealth - Before;
}

// --- Damage ---

bool UStatsComponent::CanBeDamagedBy(ECombatTeam AttackerTeam) const
{
	return !bIsDead && CombatTeams::CanDamage(AttackerTeam, Team);
}

float UStatsComponent::ApplyDamage(const FDamageInfo& DamageInfo)
{
	if (bIsDead || !HasGameplayAuthority())
	{
		return 0.f;
	}

	const float FilteredDamage = IncomingDamageFilter.IsBound() ? IncomingDamageFilter.Execute(DamageInfo) : DamageInfo.Amount;
	if (FilteredDamage <= 0.f)
	{
		return 0.f;
	}
	// Debuffs (e.g. Electrocuted) raise all damage taken, before armor.
	const float IncomingDamage = FilteredDamage * GetDamageTakenMultiplier();

	const float Armor = GetStatValue(Test1Tags::Stat_Armor, FGameplayTagContainer::EmptyContainer);
	const float DamageTaken = FMath::Min(CombatMath::ComputeDamageTaken(IncomingDamage, Armor), CurrentHealth);
	const float MaxHealth = GetMaxHealth();

	CurrentHealth -= DamageTaken;

#if !UE_BUILD_SHIPPING
	if (CVarShowDamageNumbers.GetValueOnGameThread() && GEngine)
	{
		const FString SourceName = DamageInfo.SourceTag.IsValid()
			? DamageInfo.SourceTag.ToString()
			: GetNameSafe(DamageInfo.DamageInstigator);
		GEngine->AddOnScreenDebugMessage(-1, 3.f, DamageInfo.bIsCrit ? FColor::Orange : FColor::White,
			FString::Printf(TEXT("%s -> %s: %.1f%s  (%.0f / %.0f)"),
				*SourceName, *GetNameSafe(GetOwner()), DamageTaken,
				DamageInfo.bIsCrit ? TEXT(" CRIT") : TEXT(""), CurrentHealth, MaxHealth));
	}
#endif

	OnHealthChanged.Broadcast(CurrentHealth, MaxHealth);

	if (UGameEventsSubsystem* GameEvents = GetWorld() ? GetWorld()->GetSubsystem<UGameEventsSubsystem>() : nullptr)
	{
		GameEvents->OnDamageDealt.Broadcast(this, DamageInfo, DamageTaken);
	}

	if (CurrentHealth <= 0.f)
	{
		HandleDeath(DamageInfo.DamageInstigator);
	}
	return DamageTaken;
}

void UStatsComponent::HandleDeath(AActor* Killer)
{
	bIsDead = true;
	CurrentHealth = 0.f;
	ActiveDamageEffects.Reset();
	HandleEffectsChanged();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ManaRegenTimerHandle);
		World->GetTimerManager().ClearTimer(DamageEffectTimerHandle);
	}

	UE_LOG(LogTest1, Log, TEXT("%s died (killer: %s)"), *GetNameSafe(GetOwner()), *GetNameSafe(Killer));
	OnDeath.Broadcast(Killer);

	if (bDestroyOwnerOnDeath && GetOwner())
	{
		GetOwner()->Destroy();
	}
}

// --- Damage over time ---

void UStatsComponent::ApplyDamageEffect(const FDamageOverTimeRow& Effect, AActor* EffectInstigator)
{
	UWorld* World = GetWorld();
	if (bIsDead || !World || !HasGameplayAuthority())
	{
		return;
	}

	FActiveDamageEffect* ExistingEffect = nullptr;
	if (Effect.Stacking != EDamageEffectStacking::Independent)
	{
		ExistingEffect = ActiveDamageEffects.FindByPredicate([&Effect](const FActiveDamageEffect& Active)
		{
			return Active.Effect.EffectTag == Effect.EffectTag;
		});
	}

	if (ExistingEffect)
	{
		ExistingEffect->RemainingSeconds = Effect.DurationSeconds;
		ExistingEffect->EffectInstigator = EffectInstigator;
		if (Effect.Stacking == EDamageEffectStacking::StackIntensity)
		{
			ExistingEffect->StackCount = FMath::Min(ExistingEffect->StackCount + 1, FMath::Max(1, Effect.MaxStacks));
		}
	}
	else
	{
		FActiveDamageEffect& NewEffect = ActiveDamageEffects.AddDefaulted_GetRef();
		NewEffect.Effect = Effect;
		NewEffect.EffectInstigator = EffectInstigator;
		NewEffect.RemainingSeconds = Effect.DurationSeconds;
		NewEffect.SecondsUntilNextTick = Effect.TickIntervalSeconds;
		HandleEffectsChanged();
	}

	FTimerManager& TimerManager = World->GetTimerManager();
	if (!TimerManager.IsTimerActive(DamageEffectTimerHandle))
	{
		TimerManager.SetTimer(DamageEffectTimerHandle, this, &UStatsComponent::UpdateDamageEffects, DamageEffectUpdateIntervalSeconds, true);
	}
}

void UStatsComponent::ApplyDamageEffectRows(const TArray<FDataTableRowHandle>& EffectRows, AActor* EffectInstigator)
{
	for (const FDataTableRowHandle& EffectRow : EffectRows)
	{
		if (bIsDead)
		{
			return;
		}
		if (const FDamageOverTimeRow* Effect = EffectRow.IsNull() ? nullptr : EffectRow.GetRow<FDamageOverTimeRow>(TEXT("ApplyDamageEffectRows")))
		{
			ApplyDamageEffect(*Effect, EffectInstigator);
		}
	}
}

void UStatsComponent::DrawDamageEffectMarker(const FGameplayTag& EffectTag, int32 MarkerIndex) const
{
	const AActor* Owner = GetOwner();
	FColor Color = FColor::Purple;
	if (EffectTag.MatchesTag(Test1Tags::Effect_Fire))
	{
		Color = FColor::Orange;
	}
	else if (EffectTag.MatchesTag(Test1Tags::Effect_Bleed))
	{
		Color = FColor::Red;
	}
	else if (EffectTag.MatchesTag(Test1Tags::Effect_Poison))
	{
		Color = FColor::Green;
	}
	// Above the head, stacked if several effects are active; redrawn every update while it lasts.
	const FVector Location = Owner->GetActorLocation() + FVector(0.f, 0.f, 120.f + 30.f * MarkerIndex);
	DrawDebugSphere(GetWorld(), Location, 12.f, 8, Color, false, DamageEffectUpdateIntervalSeconds * 1.5f, 0, 2.f);
}

void UStatsComponent::UpdateDamageEffects()
{
	// Copy the damage to deal first: ApplyDamage can kill the owner and clear the array.
	struct FPendingTick
	{
		float Amount;
		TWeakObjectPtr<AActor> EffectInstigator;
		FGameplayTag EffectTag;
	};
	TArray<FPendingTick, TInlineAllocator<8>> PendingTicks;
	bool bEffectEnded = false;

	for (int32 Index = ActiveDamageEffects.Num() - 1; Index >= 0; --Index)
	{
		FActiveDamageEffect& Active = ActiveDamageEffects[Index];
		if (Test1Debug::IsDrawAttacksEnabled())
		{
			DrawDamageEffectMarker(Active.Effect.EffectTag, Index);
		}
		const float TickInterval = FMath::Max(Active.Effect.TickIntervalSeconds, DamageEffectUpdateIntervalSeconds);

		Active.SecondsUntilNextTick -= DamageEffectUpdateIntervalSeconds;
		Active.RemainingSeconds -= DamageEffectUpdateIntervalSeconds;

		while (Active.SecondsUntilNextTick <= KINDA_SMALL_NUMBER)
		{
			const float TickDamage = Active.Effect.DamagePerSecond * TickInterval * Active.StackCount;
			if (TickDamage > 0.f)   // pure debuffs (Electrocuted) deal no damage
			{
				PendingTicks.Add({TickDamage, Active.EffectInstigator, Active.Effect.EffectTag});
			}
			Active.SecondsUntilNextTick += TickInterval;
		}

		if (Active.RemainingSeconds <= KINDA_SMALL_NUMBER)
		{
			ActiveDamageEffects.RemoveAtSwap(Index);
			bEffectEnded = true;
		}
	}

	if (ActiveDamageEffects.IsEmpty())
	{
		GetWorld()->GetTimerManager().ClearTimer(DamageEffectTimerHandle);
	}
	if (bEffectEnded)
	{
		HandleEffectsChanged();
	}

	// Damage over time is reduced by armor (inside ApplyDamage) and never crits.
	for (const FPendingTick& Tick : PendingTicks)
	{
		if (bIsDead)
		{
			break;
		}
		FDamageInfo DamageInfo;
		DamageInfo.Amount = Tick.Amount;
		DamageInfo.DamageInstigator = Tick.EffectInstigator.Get();
		DamageInfo.SourceTag = Tick.EffectTag;
		ApplyDamage(DamageInfo);
	}
}

// --- Mana and debuffs ---

bool UStatsComponent::SpendMana(float Amount)
{
	if (Amount <= 0.f)
	{
		return true;
	}
	if (bIsDead || CurrentMana < Amount || !HasGameplayAuthority())
	{
		return false;
	}
	CurrentMana -= Amount;
	OnManaChanged.Broadcast(CurrentMana, GetMaxMana());
	return true;
}

float UStatsComponent::RestoreMana(float Amount)
{
	const float MaxMana = GetMaxMana();
	if (bIsDead || Amount <= 0.f || CurrentMana >= MaxMana || !HasGameplayAuthority())
	{
		return 0.f;
	}
	const float Before = CurrentMana;
	CurrentMana = FMath::Min(MaxMana, CurrentMana + Amount);
	OnManaChanged.Broadcast(CurrentMana, MaxMana);
	return CurrentMana - Before;
}

bool UStatsComponent::HasActiveEffect(const FGameplayTag& EffectTag) const
{
	if (!HasGameplayAuthority())
	{
		return ActiveEffectTags.HasTag(EffectTag);
	}
	return ActiveDamageEffects.ContainsByPredicate([&EffectTag](const FActiveDamageEffect& Active)
	{
		return Active.Effect.EffectTag.MatchesTag(EffectTag);
	});
}

float UStatsComponent::GetDamageTakenMultiplier() const
{
	// Each effect type counts once (its strongest instance); different debuffs add up.
	TMap<FGameplayTag, float> BonusPerEffect;
	for (const FActiveDamageEffect& Active : ActiveDamageEffects)
	{
		float& Bonus = BonusPerEffect.FindOrAdd(Active.Effect.EffectTag, 0.f);
		Bonus = FMath::Max(Bonus, Active.Effect.DamageTakenBonus);
	}
	float Total = 1.f;
	for (const TPair<FGameplayTag, float>& Entry : BonusPerEffect)
	{
		Total += Entry.Value;
	}
	return Total;
}
