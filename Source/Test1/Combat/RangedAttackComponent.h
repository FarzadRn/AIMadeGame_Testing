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
// - Bloom: each shot adds BloomPerShotDegrees of spread, capped at the gun's spread (so at most
//   double); it recovers fully within BloomRecoverySeconds, so slow guns never build it up.
// - Sounds: shot, reload start and end (UFeedbackSubsystem). OnShotFired tells the player (muzzle
//   flash) and the HUD (hit marker) about each shot.
// - Test1.DrawAttacks draws each shot.
// - Co-op: firing/casting runs on the server (the player character sends the input there); the
//   selection and magazine state replicate to the owning client, and it is told about each shot/cast.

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

/** Rounds in one gun's magazine (an array entry, so it can replicate). */
USTRUCT()
struct FGunMagazine
{
	GENERATED_BODY()

	UPROPERTY()
	FName GunRow;

	UPROPERTY()
	int32 Rounds = 0;
};
DECLARE_MULTICAST_DELEGATE_OneParam(FOnShotFiredNative, bool /*bHitEnemy*/);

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

	/** Owned gun rows, sorted by Slot. */
	TArray<FName> GetOwnedGunRows() const;
	int32 GetLoadedRounds() const;
	bool IsReloading() const { return bReloading; }

	/** 0 to 1 while reloading. */
	float GetReloadProgress() const;

	/** Current spread cone (full angle, degrees) of the selected gun: its spread plus bloom. 0 without a gun. */
	float GetCurrentSpreadDegrees() const;

	/** Magazine size of a gun with modifiers (Stat.MagazineSize scoped to the gun). */
	int32 GetMagazineSize(const FGunRow& Gun) const;

	FOnShotFiredNative OnShotFired;

	/** Spread added per shot (degrees). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = "0", Units = "deg"))
	float BloomPerShotDegrees = 0.4f;

	/** Time for full bloom (double spread) to recover back to normal. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ranged", meta = (ClampMin = "0.05", Units = "s"))
	float BloomRecoverySeconds = 0.5f;

	/** Fired when the selection, magazine or reload state changes (the HUD refreshes). */
	UPROPERTY(BlueprintAssignable, Category = "Ranged")
	FOnRangedStateChangedSignature OnRangedStateChanged;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** Co-op: the server tells the owning client about each shot (muzzle flash, hit marker, bloom). */
	UFUNCTION(Client, Unreliable)
	void ClientShotFired(bool bHitSomething, float NewBloomDegrees);

	void NotifyShotFired(bool bHitSomething);

	UFUNCTION()
	void OnRep_RangedState();

	UFUNCTION()
	void OnRep_Reloading();

	/** The magazine of a gun (added empty if missing). */
	int32& FindOrAddRounds(FName GunRow);

	void TryFire();
	void FireShot(const FGunRow& Gun);
	void FinishReload();
	void Select(FName GunRowName);

	FGameplayTagContainer GetGunContext(const FGunRow& Gun) const;
	float GetGunStat(const FGameplayTag& StatTag, float BaseValue, const FGunRow& Gun) const;
	/** The gun's spread with modifiers, without bloom (degrees, full angle). */
	float GetBaseSpread(const FGunRow& Gun) const;
	/** Fire modes other than hitscan. Return true if something was hit right away (hit marker). */
	bool FireCone(const FGunRow& Gun, const FVector& EyeLocation, const FVector& AimDirection, float Range, float Damage, float CritChance, float CritMultiplier);
	bool FireRocket(const FGunRow& Gun, const FVector& EyeLocation, const FVector& AimDirection, float Range, float Damage, float CritChance, float CritMultiplier);

	/** Bloom left now, after recovering since the last shot (degrees). */
	float GetBloomNow(const FGunRow& Gun) const;

	UPROPERTY(Transient)
	TObjectPtr<UStatsComponent> OwnerStats;

	UPROPERTY(Transient)
	TObjectPtr<UResourcesComponent> OwnerResources;

	UPROPERTY(Transient)
	TObjectPtr<UCraftingComponent> OwnerCrafting;

	// Selection, magazines and reload replicate to the owning client (co-op HUD); firing runs on the server.
	UPROPERTY(ReplicatedUsing = OnRep_RangedState)
	FName SelectedGunRow;

	UPROPERTY(ReplicatedUsing = OnRep_RangedState)
	TArray<FGunMagazine> Magazines;

	bool bWantsToFire = false;

	UPROPERTY(ReplicatedUsing = OnRep_Reloading)
	bool bReloading = false;
	double NextShotAllowedTime = 0.0;
	double ReloadStartTime = 0.0;
	UPROPERTY(Replicated)
	float ReloadDurationSeconds = 0.f;
	float BloomDegrees = 0.f;
	double BloomTime = 0.0;

	FTimerHandle FireTimerHandle;
	FTimerHandle ReloadTimerHandle;
};
