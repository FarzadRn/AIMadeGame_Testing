// BuildingTypes.h
// Data for buildings (see Docs/GDD.md, Building). One FBuildingRow per building in DT_Buildings.
// A building is available when the player owns its BuildingTag (granted by talents).
// The row order is the order of the build window.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "BuildingTypes.generated.h"

class ABuildingBase;
class UTexture2D;

USTRUCT(BlueprintType)
struct TEST1_API FResourceCost
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (Categories = "Resource"))
	FGameplayTag ResourceTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (ClampMin = "0"))
	int32 Amount = 1;
};

USTRUCT(BlueprintType)
struct TEST1_API FBuildingRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (Categories = "Building"))
	FGameplayTag BuildingTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	TSubclassOf<ABuildingBase> BuildingClass;

	/** Size in grid cells along the building's own X and Y (rotating 90 degrees swaps them). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building", meta = (ClampMin = "1"))
	FIntPoint Footprint = FIntPoint(1, 1);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	TArray<FResourceCost> Costs;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "1"))
	float MaxHealth = 100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0"))
	float Armor = 0.f;

	/** Optional: replaces the icon generated from the mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Building")
	TObjectPtr<UTexture2D> IconOverride;

	/** Reserved for power after v1 (see Docs/GDD.md). Does nothing yet. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats", meta = (ClampMin = "0"))
	int32 PowerCost = 0;
};
