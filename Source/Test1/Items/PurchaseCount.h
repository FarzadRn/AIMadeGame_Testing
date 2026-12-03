// PurchaseCount.h
// FPurchaseCount: how often an upgrade row was bought this match. Gun upgrades keep one list per
// player (UCraftingComponent), Defense Workshop upgrades one list for the team (AMatchGameState).
// A replicated array of these stands in for a TMap, which can't replicate.

#pragma once

#include "CoreMinimal.h"
#include "PurchaseCount.generated.h"

USTRUCT()
struct TEST1_API FPurchaseCount
{
	GENERATED_BODY()

	UPROPERTY()
	FName RowName;

	UPROPERTY()
	int32 Count = 0;
};

namespace Test1Purchases
{
	inline int32 GetCount(const TArray<FPurchaseCount>& Purchases, FName RowName)
	{
		const FPurchaseCount* Found = Purchases.FindByPredicate([RowName](const FPurchaseCount& Entry) { return Entry.RowName == RowName; });
		return Found ? Found->Count : 0;
	}

	inline void AddOne(TArray<FPurchaseCount>& Purchases, FName RowName)
	{
		FPurchaseCount* Found = Purchases.FindByPredicate([RowName](const FPurchaseCount& Entry) { return Entry.RowName == RowName; });
		if (!Found)
		{
			Found = &Purchases.AddDefaulted_GetRef();
			Found->RowName = RowName;
		}
		++Found->Count;
	}
}
