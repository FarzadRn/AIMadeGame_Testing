// BuildingBase.h
// ABuildingBase: base of every building (see Docs/GDD.md, Building).
//
// - A mesh plus a UStatsComponent on the Player team; health and armor come from its DT_Buildings
//   row. Health 0 destroys it, with no other penalty. A small health bar shows once it's damaged.
// - The mesh's collision cuts a hole in the navmesh while it exists, so enemies path around it; the
//   touched tiles rebuild when it's placed or destroyed. Children that enemies walk over (the spike
//   trap) turn this off.
// - The mesh can have any pivot: GetPivotOffset tells the placer where to put the actor so the
//   mesh's bottom center sits on the footprint's center.
// - Power (Phase 3): a building inside a power generator's radius is powered. Its stats then also
//   count talent modifiers scoped to Building.Powered (GetModifiedStat), it shows a small blue
//   spark, and with Stat.AuraDamage it shocks enemies next to it (powered walls).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Engine/DataTable.h"
#include "Building/BuildingTypes.h"
#include "BuildingBase.generated.h"

class UBoxComponent;
class UMaterialBillboardComponent;
class UStaticMeshComponent;
class UStatsComponent;
class UWidgetComponent;

UCLASS(Abstract)
class TEST1_API ABuildingBase : public AActor
{
	GENERATED_BODY()

public:
	ABuildingBase();

	/** Call before FinishSpawning. */
	void SetBuildingRow(const FDataTableRowHandle& NewRow) { BuildingRow = NewRow; }

	const FBuildingRow* GetBuildingData() const;
	FGameplayTag GetBuildingTag() const;

	UFUNCTION(BlueprintPure, Category = "Building")
	UStatsComponent* GetStatsComponent() const { return Stats; }

	UStaticMeshComponent* GetMeshComponent() const { return Mesh; }

	/** Everything spent on this building (removing it refunds a share of this). */
	virtual TArray<FResourceCost> GetRefundCosts() const;

	/** False for things enemies ignore and walk over (the spike trap). */
	virtual bool IsEnemyTarget() const { return true; }

	// --- Power ---
	bool IsPowered() const { return bPowered; }

	/** False for buildings power does nothing for (tables, generators, lamps): no spark, no buffs. */
	virtual bool ReceivesPowerBuffs() const { return true; }

	/** Radius of a ring drawn around the build preview (generators show their reach). 0 = none. */
	virtual float GetPreviewRingRadius() const { return 0.f; }

	/**
	 * BaseValue with the player's talent modifiers for this building: scoped to its building tag,
	 * plus Building.Powered while powered, plus ExtraContext (for example a damage source tag).
	 */
	float GetModifiedStat(const FGameplayTag& StatTag, float BaseValue, const FGameplayTag& ExtraContext = FGameplayTag()) const;

	/** The player who placed this building (its owner). If they left: the nearest living player. */
	APawn* GetOwningPlayer() const;

	/** Offset from the footprint's center on the floor to where the actor (mesh pivot) belongs, unrotated. */
	FVector GetPivotOffset() const;

	/** Mesh height in cm, with its scale. */
	float GetMeshHeight() const;

	/**
	 * Footprint in cells along the building's own X and Y. The row only sets the sizes: a 2x1's
	 * long side follows the mesh's long side, whichever axis the mesh was modeled along.
	 */
	FIntPoint GetLocalFootprint(const FBuildingRow& Row) const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Called when the building gains or loses power (also once at BeginPlay if powered). */
	virtual void OnPoweredChanged(bool bNowPowered);

	/** Places Box over the footprint, from the floor up to Height. */
	void FitBoxToFootprint(UBoxComponent& Box, float Height) const;

	/** Called right before an enemy-destroyed building is removed. Use it for effects. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Building")
	void OnDestroyedByEnemy(AActor* Killer);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStatsComponent> Stats;

	/** DT_Buildings row. Set by the placer; set by hand only for a building placed in the level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Replicated, Category = "Building", meta = (RowType = "/Script/Test1.BuildingRow"))
	FDataTableRowHandle BuildingRow;

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void HandleHealthChanged(float CurrentHealth, float MaxHealth);

	UFUNCTION()
	void HandleDeath(AActor* Killer);

	void RefreshPower();
	void ShockNearbyEnemies();

	bool bPowered = false;
	FDelegateHandle PowerChangedHandle;
	FTimerHandle ShockTimerHandle;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialBillboardComponent> PowerSpark;

	UPROPERTY(Transient)
	TObjectPtr<UWidgetComponent> HealthBarComponent;
};
