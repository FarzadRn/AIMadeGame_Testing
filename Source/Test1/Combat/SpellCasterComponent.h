// SpellCasterComponent.h
// USpellCasterComponent: the Mage's spells (see Docs/GDD.md, Phase 2: Mage). Goes on the player;
// does nothing unless the player is a Mage and knows a spell. The Mage's counterpart of
// URangedAttackComponent (the player routes right mouse, 1 to 5 and the wheel to one or the other).
//
// - Known spells: DT_Spells rows whose Spell.* tag the player owns (from Mage talents).
// - Hold right mouse to cast the selected spell at its cast rate. Each cast spends mana; with too
//   little mana nothing is cast (the HUD says "Not enough mana").
// - Stats from UStatsComponent, scoped to the spell tag (and "Spell" for all spells): Damage,
//   AttackSpeed (casts per second), AttackRange, CritChance/CritMultiplier, ExplosionRadius
//   (Fireball), ChainJumps (Chain Lightning).
// - Fireball: an AExplosiveProjectile from the staff tip toward the crosshair.
// - Chain Lightning: instant. Hits what the crosshair points at, then jumps to the closest unhit
//   enemy in sight within the jump range, losing ChainDamageFalloff per jump. ALightningBolt draws it.
// - Never resource nodes (only the pickaxe harvests); no friendly fire.
// - Co-op: firing/casting runs on the server (the player character sends the input there); the
//   selection and magazine state replicate to the owning client, and it is told about each shot/cast.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "SpellCasterComponent.generated.h"

class UStatsComponent;
struct FSpellRow;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSpellStateChangedSignature);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnSpellCastNative, const FSpellRow& /*Spell*/);

UCLASS(ClassGroup = (Test1), meta = (BlueprintSpawnableComponent))
class TEST1_API USpellCasterComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	USpellCasterComponent();

	void StartCasting();
	void StopCasting();

	/** Selects the known spell whose row Slot is SlotNumber (1 to 5). */
	void SelectSlot(int32 SlotNumber);

	/** Selects the next (+1) or previous (-1) known spell, by slot order. */
	void CycleSpell(int32 Direction);

	/** Known spell rows (DT_Spells row names), sorted by Slot. */
	TArray<FName> GetKnownSpellRows() const;
	bool KnowsAnySpell() const { return !GetKnownSpellRows().IsEmpty(); }

	/** The selected spell (the first known one if nothing was selected yet), or null. */
	const FSpellRow* GetSelectedSpell() const;

	/** Mana cost of a cast of this spell. */
	float GetManaCost(const FSpellRow& Spell) const;
	bool CanAfford(const FSpellRow& Spell) const;

	/** Fired on every cast (staff flare). */
	FOnSpellCastNative OnSpellCast;

	/** Selection changed or a spell became known (the HUD refreshes). */
	UPROPERTY(BlueprintAssignable, Category = "Spells")
	FOnSpellStateChangedSignature OnSpellStateChanged;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Co-op: the server tells the owning client about each cast (staff flare). */
	UFUNCTION(Client, Unreliable)
	void ClientSpellCast(FName SpellRow);

	UFUNCTION()
	void OnRep_SelectedSpellRow();

	/** The selected row, or the first known spell if nothing was selected yet (None without spells). */
	FName GetSelectedSpellRow() const;

	void TryCast();
	void CastSpell(const FSpellRow& Spell);
	void CastFireball(const FSpellRow& Spell, const FVector& EyeLocation, const FVector& AimDirection);
	void CastChainLightning(const FSpellRow& Spell, const FVector& EyeLocation, const FVector& AimDirection);

	/** The closest enemy in sight of From within Range that is not in AlreadyHit, or null. */
	AActor* FindNextChainTarget(const FVector& From, float Range, const TArray<AActor*>& AlreadyHit) const;
	bool CanDamage(AActor* Target) const;

	FGameplayTagContainer GetSpellContext(const FSpellRow& Spell) const;
	float GetSpellStat(const FGameplayTag& StatTag, float BaseValue, const FSpellRow& Spell) const;
	/** Where spells leave from: the staff tip. */
	FVector GetCastOrigin(const FVector& EyeLocation) const;

	static const class UDataTable* GetSpellTable();

	UPROPERTY(Transient)
	TObjectPtr<UStatsComponent> OwnerStats;

	/** Replicates to the owning client (co-op HUD); casting runs on the server. */
	UPROPERTY(ReplicatedUsing = OnRep_SelectedSpellRow)
	FName SelectedSpellRow;
	bool bWantsToCast = false;
	double NextCastAllowedTime = 0.0;
	FTimerHandle CastTimerHandle;
};
