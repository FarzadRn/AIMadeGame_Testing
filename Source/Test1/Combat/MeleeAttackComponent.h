// MeleeAttackComponent.h
// UMeleeAttackComponent: melee swings for any actor (the player now, enemies can reuse it).
//
// - Holds the current melee form (an FMeleeFormRow from DT_MeleeForms). Upgrading the weapon
//   (picking up a plank, crafting a sword) calls SetMeleeForm; nothing is equipped or carried.
// - While attacking is held, swings at the form's rate (Stat.AttackSpeed applies).
// - Each swing is one sphere overlap plus an angle filter around the owner's view direction:
//   cheap even with ~150 enemies around.
//     * Default: hits the one valid target closest to the crosshair.
//     * If the owner has the tag Mechanic.Melee.SwingArea (via IGameplayTagAssetInterface),
//       hits every valid target in the arc.
// - Damage uses the owner's UStatsComponent (Stat.Damage, crit) with context Weapon.Melee,
//   so melee talents scoped to Weapon.Melee apply. On-hit damage-over-time effects are applied
//   to every target hit.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DataTable.h"
#include "MeleeAttackComponent.generated.h"

class UStatsComponent;
struct FMeleeFormRow;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMeleeSwingSignature, int32, TargetsHit);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMeleeFormChangedSignature);

UCLASS(ClassGroup = (Test1), meta = (BlueprintSpawnableComponent))
class TEST1_API UMeleeAttackComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMeleeAttackComponent();

	/** Begin swinging; keeps swinging at the swing rate until StopAttacking. */
	UFUNCTION(BlueprintCallable, Category = "Melee")
	void StartAttacking();

	UFUNCTION(BlueprintCallable, Category = "Melee")
	void StopAttacking();

	/** Replaces the current melee form (e.g. Fist -> Plank). */
	UFUNCTION(BlueprintCallable, Category = "Melee")
	void SetMeleeForm(const FDataTableRowHandle& NewForm);

	UFUNCTION(BlueprintPure, Category = "Melee")
	const FDataTableRowHandle& GetMeleeFormHandle() const { return CurrentForm; }

	/** Current form data, or null if no valid form is assigned. */
	const FMeleeFormRow* GetCurrentForm() const;

	/** Fired after every swing, with the number of targets hit (0 = whiff). Hook for effects/sounds. */
	UPROPERTY(BlueprintAssignable, Category = "Melee")
	FOnMeleeSwingSignature OnSwing;

	UPROPERTY(BlueprintAssignable, Category = "Melee")
	FOnMeleeFormChangedSignature OnMeleeFormChanged;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** The current form. Set this to the Fist row of DT_MeleeForms in the owner's Blueprint.
	 *  Co-op: set on the server, replicated to the owning client (its HUD and crafting menu). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, ReplicatedUsing = OnRep_CurrentForm, Category = "Melee", meta = (RowType = "/Script/Test1.MeleeFormRow"))
	FDataTableRowHandle CurrentForm;

	UFUNCTION()
	void OnRep_CurrentForm() { OnMeleeFormChanged.Broadcast(); }

	/** Damage-over-time effects applied to every target hit (talents add these later). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Melee", meta = (RowType = "/Script/Test1.DamageOverTimeRow"))
	TArray<FDataTableRowHandle> OnHitEffects;

private:
	/** Swings if the cooldown is over, then schedules the next swing while attacking is held. */
	void TrySwing();
	void PerformSwing(const FMeleeFormRow& Form);
	void FindTargets(const FMeleeFormRow& Form, TArray<UStatsComponent*>& OutTargets) const;
	void DamageTarget(UStatsComponent& Target) const;

	float GetSwingIntervalSeconds(const FMeleeFormRow& Form) const;
	bool HasSwingAreaUnlocked() const;

	/** Owner's stats (may be null: then base form values are used and crits never happen). */
	UPROPERTY(Transient)
	TObjectPtr<UStatsComponent> OwnerStats;

	FTimerHandle SwingTimerHandle;
	double NextSwingAllowedTime = 0.0;
	bool bWantsToAttack = false;
};
