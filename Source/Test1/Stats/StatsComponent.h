// StatsComponent.h
// UStatsComponent: the one stat system for every damageable actor (player, enemies,
// buildings, the Core, breakable objects, test targets).
//
// - Stats: each stat (Stat.* tag) has a base value plus a list of modifiers.
//   Final value = (Base + sum of flat) * (1 + sum of percent).
//   Modifiers with a ScopeTag only count when the query's context tags match the scope,
//   e.g. a "+10% Stat.Damage, scope Weapon.Gun.Pistol" talent only affects pistol queries.
// - Health and mana: current values, clamped to Stat.MaxHealth / Stat.MaxMana. Both regenerate
//   on one timer (Stat.HealthRegen, Stat.ManaRegen per second). Heal() restores health. SpendMana /
//   RestoreMana for spells and mana orbs.
// - Debuffs: active effects with DamageTakenBonus raise all damage taken (before armor).
// - Damage taken: ApplyDamage() runs the armor formula, then fires OnHealthChanged and OnDeath.
// - Damage over time: ApplyDamageEffect() runs bleed/poison/fire rows (FDamageOverTimeRow)
//   on this actor using a single low-rate timer, only while effects are active.
// - Team: decides who may damage this actor (see CombatTeams::CanDamage).
// - Co-op: only the server changes health, mana and effects (the calls do nothing on a client).
//   Clients get health, mana, their max values, death and the active effect tags replicated, and
//   the same events fire there, so health bars, the HUD and debuff visuals work unchanged.
//
// To make any actor damageable, add this component and set its base stats and team.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Stats/StatTypes.h"
#include "Combat/DamageEffectTypes.h"
#include "StatsComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHealthChangedSignature, float, CurrentHealth, float, MaxHealth);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnManaChangedSignature, float, CurrentMana, float, MaxMana);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnDeathSignature, AActor*, Killer);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnStatsChangedSignature);
/** An effect started or ended (visuals such as flames or sparks follow the active effects). */
DECLARE_MULTICAST_DELEGATE(FOnEffectsChangedNative);
DECLARE_DELEGATE_RetVal_OneParam(float, FIncomingDamageFilter, const FDamageInfo& /*DamageInfo*/);

UCLASS(ClassGroup = (Test1), meta = (BlueprintSpawnableComponent))
class TEST1_API UStatsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UStatsComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// --- Stats ---

	/**
	 * Final value of a stat. ContextTags select scoped modifiers (e.g. Weapon.Melee);
	 * pass FGameplayTagContainer::EmptyContainer to use only unscoped modifiers.
	 */
	UFUNCTION(BlueprintPure, Category = "Stats", meta = (AutoCreateRefTerm = "ContextTags"))
	float GetStatValue(FGameplayTag StatTag, const FGameplayTagContainer& ContextTags) const;

	/**
	 * Applies this actor's modifiers for StatTag to a base value that comes from somewhere else,
	 * such as a weapon's base damage: (BaseValue + flat) * (1 + percent).
	 */
	UFUNCTION(BlueprintPure, Category = "Stats", meta = (AutoCreateRefTerm = "ContextTags"))
	float ApplyModifiers(FGameplayTag StatTag, float BaseValue, const FGameplayTagContainer& ContextTags) const;

	UFUNCTION(BlueprintPure, Category = "Stats")
	float GetBaseStatValue(FGameplayTag StatTag) const;

	UFUNCTION(BlueprintCallable, Category = "Stats")
	void SetBaseStatValue(FGameplayTag StatTag, float NewBaseValue);

	UFUNCTION(BlueprintCallable, Category = "Stats")
	FStatModifierHandle AddModifier(const FStatModifier& Modifier);

	/** Returns false if the handle was not found (already removed or invalid). */
	UFUNCTION(BlueprintCallable, Category = "Stats")
	bool RemoveModifier(FStatModifierHandle Handle);

	// --- Health and mana ---

	UFUNCTION(BlueprintPure, Category = "Stats|Health")
	float GetCurrentHealth() const { return CurrentHealth; }

	UFUNCTION(BlueprintPure, Category = "Stats|Health")
	float GetMaxHealth() const;

	UFUNCTION(BlueprintPure, Category = "Stats|Mana")
	float GetCurrentMana() const { return CurrentMana; }

	UFUNCTION(BlueprintPure, Category = "Stats|Mana")
	float GetMaxMana() const;

	UFUNCTION(BlueprintPure, Category = "Stats|Health")
	bool IsDead() const { return bIsDead; }

	// --- Damage ---

	UFUNCTION(BlueprintPure, Category = "Stats|Damage")
	ECombatTeam GetTeam() const { return Team; }

	/** For classes that always belong to one team (enemies, the Core). */
	void SetTeam(ECombatTeam NewTeam) { Team = NewTeam; }

	/** Server: health and mana to their max (after talents arrive late, for a co-op player). */
	void RefillHealthAndMana();

	/** Server: brings a dead (co-op: downed) owner back with HealthFraction of max health. Fires OnRevived. */
	void Revive(float HealthFraction);

	/** True if an attacker on AttackerTeam may damage this actor, and it is still alive. */
	UFUNCTION(BlueprintPure, Category = "Stats|Damage")
	bool CanBeDamagedBy(ECombatTeam AttackerTeam) const;

	/** Restores health (clamped to max), fires OnHealthChanged. Returns the health actually gained. */
	UFUNCTION(BlueprintCallable, Category = "Stats|Health")
	float Heal(float Amount);

	/** Applies armor, reduces health, fires events. Returns the damage actually taken. */
	UFUNCTION(BlueprintCallable, Category = "Stats|Damage")
	float ApplyDamage(const FDamageInfo& DamageInfo);

	/** Spends mana if there is enough. Returns false (and spends nothing) otherwise. */
	bool SpendMana(float Amount);

	/** Restores mana (clamped to max), fires OnManaChanged. Returns the mana actually gained. */
	float RestoreMana(float Amount);

	/** True while an effect with this tag (or a child tag) is active. */
	bool HasActiveEffect(const FGameplayTag& EffectTag) const;

	/** Fired when an effect starts or ends. */
	FOnEffectsChangedNative OnEffectsChanged;

	/** Starts (or stacks/refreshes) a damage-over-time effect on this actor. */
	void ApplyDamageEffect(const FDamageOverTimeRow& Effect, AActor* EffectInstigator);

	/** Applies every DamageOverTimeRow in the list (on-hit effects of weapons and enemies). */
	void ApplyDamageEffectRows(const TArray<FDataTableRowHandle>& EffectRows, AActor* EffectInstigator);

	/**
	 * Optional C++ hook that replaces the incoming amount before armor (e.g. resource nodes only
	 * take pickaxe damage). Returning 0 or less ignores the hit.
	 */
	FIncomingDamageFilter IncomingDamageFilter;

	// --- Events ---

	UPROPERTY(BlueprintAssignable, Category = "Stats")
	FOnHealthChangedSignature OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Stats")
	FOnManaChangedSignature OnManaChanged;

	/** Fired once when health reaches 0. */
	UPROPERTY(BlueprintAssignable, Category = "Stats")
	FOnDeathSignature OnDeath;

	/** Fired when a downed player is revived (on the server and every client). */
	FSimpleMulticastDelegate OnRevived;

	/** Fired when a base value or modifier changes (e.g. to refresh move speed). */
	UPROPERTY(BlueprintAssignable, Category = "Stats")
	FOnStatsChangedSignature OnStatsChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Base value per stat. Stats not listed have a base of 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ForceInlineRow, Categories = "Stat"))
	TMap<FGameplayTag, float> BaseStatValues;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats|Damage")
	ECombatTeam Team = ECombatTeam::Neutral;

	/** Destroy the owning actor when it dies (breakables, test dummies). The player keeps this off. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats|Damage")
	bool bDestroyOwnerOnDeath = false;

private:
	struct FActiveModifier
	{
		int32 HandleId = INDEX_NONE;
		FStatModifier Modifier;
	};

	struct FActiveDamageEffect
	{
		FDamageOverTimeRow Effect;
		TWeakObjectPtr<AActor> EffectInstigator;
		float RemainingSeconds = 0.f;
		float SecondsUntilNextTick = 0.f;
		int32 StackCount = 1;
	};

	/** Shared by GetStatValue and ApplyModifiers. */
	float CalculateModifiedValue(FGameplayTag StatTag, float BaseValue, const FGameplayTagContainer& ContextTags) const;

	void HandleStatsChanged();
	void HandleDeath(AActor* Killer);

	/** True on the server and in solo play: only there do health, mana and effects change. */
	bool HasGameplayAuthority() const;

	/** Server: copies the max values for clients. */
	void UpdateReplicatedMaxValues();

	/** Server: refreshes ActiveEffectTags and fires OnEffectsChanged. */
	void HandleEffectsChanged();

	UFUNCTION()
	void OnRep_Health();

	UFUNCTION()
	void OnRep_Mana();

	UFUNCTION()
	void OnRep_IsDead();

	UFUNCTION()
	void OnRep_ActiveEffectTags();

	/** 1 + the DamageTakenBonus of the active debuffs. */
	float GetDamageTakenMultiplier() const;
	void UpdateManaRegen();
	void RestartManaRegenTimerIfNeeded();

	void UpdateDamageEffects();
	/** Test1.DrawAttacks placeholder: a colored sphere above the owner per active effect. */
	void DrawDamageEffectMarker(const FGameplayTag& EffectTag, int32 MarkerIndex) const;

	TArray<FActiveModifier> ActiveModifiers;
	int32 NextModifierHandleId = 0;

	UPROPERTY(ReplicatedUsing = OnRep_Health)
	float CurrentHealth = 0.f;

	UPROPERTY(ReplicatedUsing = OnRep_Mana)
	float CurrentMana = 0.f;

	UPROPERTY(ReplicatedUsing = OnRep_IsDead)
	bool bIsDead = false;

	/** Clients can't compute these (modifiers live on the server). */
	UPROPERTY(ReplicatedUsing = OnRep_Health)
	float ReplicatedMaxHealth = 0.f;

	UPROPERTY(ReplicatedUsing = OnRep_Mana)
	float ReplicatedMaxMana = 0.f;

	/** The tags of the active damage-over-time effects, for debuff visuals on clients. */
	UPROPERTY(ReplicatedUsing = OnRep_ActiveEffectTags)
	FGameplayTagContainer ActiveEffectTags;

	TArray<FActiveDamageEffect> ActiveDamageEffects;

	FTimerHandle ManaRegenTimerHandle;
	FTimerHandle DamageEffectTimerHandle;
};
