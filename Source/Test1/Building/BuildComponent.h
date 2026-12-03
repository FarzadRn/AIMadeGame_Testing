// BuildComponent.h
// UBuildComponent: the player's build mode (see Docs/GDD.md, Building). Goes on the player.
//
// - B enters build mode; a translucent preview follows the crosshair, moving in grid steps.
// - Only buildings whose tag the player owns (talents) are available; the mouse wheel picks one.
// - The preview is red when overlapping something, on a steep slope, on the Core, on a NoBuild-tagged
//   level piece (ruins, ledges), unaffordable, or (bNeedsPower rows: the lamp) outside every power
//   generator's radius. In build mode every generator shows its radius ring.
//   Otherwise left click spends the resources and places it. R rotates 90 degrees.
// - X removes the building under the crosshair and refunds part of its cost.
// - Ticks only while in build mode. Icons for the build window are made once, at BeginPlay.
// - Co-op: the preview runs on the builder's own machine. Placing and removing go to the server
//   (row, floor spot, rotation / the building), which checks the spot, range, unlock and price
//   again before it pays from the team pool and spawns the (replicated) building.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "BuildComponent.generated.h"

class ABuildPreviewActor;
class ABuildingBase;
class UDataTable;
class UResourcesComponent;
class UTexture;
struct FBuildingRow;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnBuildModeChangedSignature, bool, bInBuildMode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnBuildSelectionChangedSignature);

UCLASS(ClassGroup = (Test1), meta = (BlueprintSpawnableComponent))
class TEST1_API UBuildComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBuildComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Re-reads which buildings the owner has unlocked (after an upgrade grants a building tag). */
	void RefreshAvailableBuildings();

	/** Returns false if no building is unlocked. */
	bool EnterBuildMode();
	void ExitBuildMode();

	UFUNCTION(BlueprintPure, Category = "Building")
	bool IsInBuildMode() const { return bInBuildMode; }

	/** Direction: +1 next, -1 previous. The list wraps around. */
	void CycleSelection(int32 Direction);
	void RotatePreview();

	/** Places the selected building if the current spot is valid. */
	void TryPlaceSelected();

	/** Removes the building under the crosshair, if any, and refunds part of its cost. */
	void RemoveAimedBuilding();

	// --- For the build window: Offset is relative to the selection (-1 previous, 0 selected, +1 next) ---

	const FBuildingRow* GetBuildingAt(int32 Offset) const;
	UTexture* GetIconAt(int32 Offset) const;

	UPROPERTY(BlueprintAssignable, Category = "Building")
	FOnBuildModeChangedSignature OnBuildModeChanged;

	UPROPERTY(BlueprintAssignable, Category = "Building")
	FOnBuildSelectionChangedSignature OnBuildSelectionChanged;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, Category = "Building", meta = (ClampMin = "0", Units = "cm"))
	float BuildRangeCm = 800.f;

	UPROPERTY(EditDefaultsOnly, Category = "Building", meta = (ClampMin = "0", ClampMax = "89"))
	float MaxSlopeDegrees = 30.f;

	/** Share of the cost returned when removing a building (rounded down). */
	UPROPERTY(EditDefaultsOnly, Category = "Building", meta = (ClampMin = "0", ClampMax = "1"))
	float RemoveRefundFraction = 0.5f;

private:
	void FindAvailableBuildings();
	FName GetRowNameAt(int32 Offset) const;
	const ABuildingBase* GetSelectedDefaults() const;
	UResourcesComponent* GetOwnerResources() const;

	void ApplySelectionToPreview();
	void UpdatePreview();

	/** Footprint in cells with a rotation (quarter turns) applied. */
	FIntPoint GetRotatedFootprint(const FBuildingRow& Row, int32 Rotation) const;
	/** Where the crosshair puts the footprint, snapped to the grid. False if there's no floor there. */
	bool FindFloorSpot(const FBuildingRow& Row, FVector& OutFloorCenter, FVector& OutFloorNormal) const;
	/** The floor straight below Point. A floor that can't be built on gets a vertical normal (too steep). */
	bool TraceFloorAt(const FVector& Point, FVector& OutFloorCenter, FVector& OutFloorNormal) const;
	/** Whether the building fits on this floor spot: slope, power, price and free footprint. Fills OutTransform. */
	bool CheckSpot(const FBuildingRow& Row, int32 Rotation, const FVector& FloorCenter, const FVector& FloorNormal, FTransform& OutTransform) const;
	bool IsFootprintClear(const FBuildingRow& Row, const ABuildingBase& Defaults, int32 Rotation, const FVector& FloorCenter, float SlopeDegrees) const;
	bool CanAfford(const FBuildingRow& Row) const;

	/** Server: checks everything again, pays and spawns. */
	void PlaceBuilding(FName RowName, const FVector& FloorCenter, int32 Rotation);
	/** Server: refunds part of the cost and removes it, if the owner is in reach. */
	void RemoveBuilding(ABuildingBase* Building);

	UFUNCTION(Server, Reliable)
	void ServerPlaceBuilding(FName RowName, FVector_NetQuantize FloorCenter, uint8 Rotation);

	UFUNCTION(Server, Reliable)
	void ServerRemoveBuilding(ABuildingBase* Building);

	UPROPERTY(Transient)
	TObjectPtr<const UDataTable> BuildingTable;

	/** Row names of the unlocked buildings, in table order. */
	TArray<FName> AvailableRows;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UTexture>> Icons;

	UPROPERTY(Transient)
	TObjectPtr<ABuildPreviewActor> PreviewActor;

	bool bInBuildMode = false;
	int32 SelectedIndex = 0;
	int32 YawSteps = 0;

	bool bPlacementValid = false;
	FTransform PlacementTransform;
	FVector PlacementFloorCenter = FVector::ZeroVector;
};
