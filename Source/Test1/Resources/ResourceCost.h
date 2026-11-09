// ResourceCost.h
// FResourceCost: one line of a price (5 Wood). Buildings, crafted forms, guns, ammo and upgrades
// all pay with a list of these, through UResourcesComponent::CanAfford / SpendAll.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "ResourceCost.generated.h"

USTRUCT(BlueprintType)
struct TEST1_API FResourceCost
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (Categories = "Resource"))
	FGameplayTag ResourceTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (ClampMin = "0"))
	int32 Amount = 1;
};
