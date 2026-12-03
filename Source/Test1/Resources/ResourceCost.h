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

/** An amount held (the team pool, a player's ammo). Replicates as an array of these: TMap can't replicate. */
USTRUCT()
struct TEST1_API FResourceAmount
{
	GENERATED_BODY()

	UPROPERTY()
	FGameplayTag ResourceTag;

	UPROPERTY()
	float Amount = 0.f;
};

namespace Test1Resources
{
	/** 0 if the list has no entry for the tag. */
	inline float GetAmount(const TArray<FResourceAmount>& Amounts, const FGameplayTag& ResourceTag)
	{
		const FResourceAmount* Found = Amounts.FindByPredicate([&ResourceTag](const FResourceAmount& Entry) { return Entry.ResourceTag == ResourceTag; });
		return Found ? Found->Amount : 0.f;
	}

	inline float& FindOrAddAmount(TArray<FResourceAmount>& Amounts, const FGameplayTag& ResourceTag)
	{
		FResourceAmount* Found = Amounts.FindByPredicate([&ResourceTag](const FResourceAmount& Entry) { return Entry.ResourceTag == ResourceTag; });
		if (!Found)
		{
			Found = &Amounts.AddDefaulted_GetRef();
			Found->ResourceTag = ResourceTag;
		}
		return Found->Amount;
	}

	/** Calls Changed(Tag, NewAmount, Delta) for every amount that differs between two snapshots (client OnReps). */
	template <typename FunctionType>
	void ForEachChange(const TArray<FResourceAmount>& Old, const TArray<FResourceAmount>& New, FunctionType&& Changed)
	{
		for (const FResourceAmount& Entry : New)
		{
			const float Delta = Entry.Amount - GetAmount(Old, Entry.ResourceTag);
			if (!FMath::IsNearlyZero(Delta))
			{
				Changed(Entry.ResourceTag, Entry.Amount, Delta);
			}
		}
	}
}
