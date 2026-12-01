// RangedAttackComponent.h
// URangedAttackComponent: the player's guns (see Docs/GDD.md, Guns). Goes on the player.
//
// - Fires the selected gun while right mouse is held, at the gun row's fire rate. Each shot is a
//   line trace from the camera, randomly inside the gun's spread cone.
// - Each owned gun keeps its own loaded magazine. Reload (R) fills it from the ammo held
//   (UResourcesComponent, the gun's Ammo.* tag). Firing with an empty magazine reloads by itself.
// - Switching guns or a melee attack cancels a reload; sprinting doesn't.
// - Stats from UStatsComponent, scoped to the gun tag (so Weapon.Gun modifiers apply to all guns):
//   Damage, AttackSpeed (fire rate), AttackRange, CritChance/CritMultiplier, Spread,
//   Pierce (extra enemies passed through) and AmmoSaveChance (chance a shot uses no ammo).
// - Walls, buildings and resource nodes stop bullets; enemies and neutral targets take damage.
// - Owned guns come from UCraftingComponent; a newly crafted gun arrives with a full magazine.
// - Test1.DrawAttacks draws each shot.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "RangedAttackComponent.generated.h"

class UCraftingComponent;
class UResourcesComponent;
class UStatsComponent;
struct FGunRow;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnRangedStateChangedSignature);

UCLASS(ClassGroup = (Test1), meta = (BlueprintSpawnableComponent))
class TEST1_API URangedAttackComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	URangedAttackComponent();

	void StartFiring();
	void StopFiring();

	/** Starts reloading the selected gun if its magazine isn't full and ammo is held. */
	void Reload();
	void CancelReload();

	/** Selects the owned gun whose row Slot is SlotNumber (1 to 5). */
	void SelectSlot(int32 SlotNumber);

	/** Selects the next (+1) or previous (-1) owned gun, by slot order. */
	void CycleGun(int32 Direction);

	/** Called when a gun is crafted: gives it a full magazine and selects it if nothing is selected. */
	void HandleGunCrafted(FName GunRowName);

	const FGunRow* GetSelectedGun() const;
	int32 GetLoadedRounds() const;
	bool IsReloading() const { return bReloading; }

	/** 0 to 1 while reloading. */
	float GetReloadProgress() const;

	/** Fired when the selection, magazine or reload state changes (the HUD refreshes). */
	UPROPERTY(BlueprintAssignable, Category = "Ranged")
	FOnRangedStateChangedSignature OnRangedStateChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void TryFire();
	void FireShot(const FGunRow& Gun);
	void FinishReload();
	void Select(FName GunRowName);

	/** Owned gun rows, sorted by Slot. */
	TArray<FName> GetOwnedGunRows() const;
	FGameplayTagContainer GetGunContext(const FGunRow& Gun) const;
	float GetGunStat(const FGameplayTag& StatTag, float BaseValue, const FGunRow& Gun) const;

	UPROPERTY(Transient)
	TObjectPtr<UStatsComponent> OwnerStats;

	UPROPERTY(Transient)
	TObjectPtr<UResourcesComponent> OwnerResources;

	UPROPERTY(Transient)
	TObjectPtr<UCraftingComponent> OwnerCrafting;

	FName SelectedGunRow;

	/** Gun row name -> rounds in its magazine. */
	TMap<FName, int32> LoadedRounds;

	bool bWantsToFire = false;
	bool bReloading = false;
	double NextShotAllowedTime = 0.0;
	double ReloadStartTime = 0.0;
	float ReloadDurationSeconds = 0.f;

	FTimerHandle FireTimerHandle;
	FTimerHandle ReloadTimerHandle;
};
