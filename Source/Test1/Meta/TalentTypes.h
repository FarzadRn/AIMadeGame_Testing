// TalentTypes.h
// Data for the permanent talent tree (see Docs/GDD.md, Talent tree).
//
// - FTalentNodeRow: one node per row in DT_TalentNodes. The row name is the node ID.
// - FTalentEffect: an Unlock (a building, weapon, mechanic tag) or a StatModifier.
// - ETalentBranch: Root (Workshop), Mage, Gunner, Melee, Builder. At match start the effects of
//   unlocked nodes in Root, Melee, Builder and the chosen class's branch are applied.
// - MaxRanks: a node can be bought several times (e.g. Mana, 5 ranks); stat effects apply once per
//   rank, unlocks once. A class branch's first node unlocks its Class tag (Mage).
// - UIPosition: grid cell on the talent screen. Workshop is (0,0); X grows right, Y grows down.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Stats/StatTypes.h"
#include "TalentTypes.generated.h"

UENUM(BlueprintType)
enum class ETalentBranch : uint8
{
	Root,
	Mage,
	Gunner,
	Melee,
	Builder
};

/**
 * One player's class and talent ranks for a match, made from their own save. In co-op each client
 * sends theirs to the server, which applies it to that player's character.
 */
USTRUCT()
struct FPlayerLoadout
{
	GENERATED_BODY()

	UPROPERTY()
	ETalentBranch Class = ETalentBranch::Gunner;

	/** Owned nodes (rank > 0); NodeRanks holds their ranks at the same index. */
	UPROPERTY()
	TArray<FName> NodeIds;

	UPROPERTY()
	TArray<int32> NodeRanks;
};

UENUM(BlueprintType)
enum class ETalentEffectType : uint8
{
	/** Grants a tag: a building, weapon, mechanic, class or spell becomes available. */
	Unlock,
	/** Adds a stat modifier to the player for the match. */
	StatModifier
};

/** How a node looks and behaves on the talent screen. */
UENUM(BlueprintType)
enum class ETalentNodeState : uint8
{
	/** Every rank owned. */
	Owned,
	/** Next rank can be bought now. */
	Buyable,
	/** Parents owned, but not enough points. */
	NotEnoughPoints,
	/** A parent is not owned yet. */
	Locked,
	ComingSoon
};

USTRUCT(BlueprintType)
struct TEST1_API FTalentEffect
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Talent")
	ETalentEffectType EffectType = ETalentEffectType::Unlock;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Talent", meta = (Categories = "Building,Weapon,Mechanic,Class,Spell", EditCondition = "EffectType == ETalentEffectType::Unlock", EditConditionHides))
	FGameplayTag UnlockTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Talent", meta = (EditCondition = "EffectType == ETalentEffectType::StatModifier", EditConditionHides))
	FStatModifier StatModifier;
};

USTRUCT(BlueprintType)
struct TEST1_API FTalentNodeRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Talent")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Talent", meta = (MultiLine = true))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Talent")
	ETalentBranch Branch = ETalentBranch::Root;

	/** Points per rank. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Talent", meta = (ClampMin = "0"))
	int32 Cost = 1;

	/** How many times the node can be bought. Stat effects stack once per rank; unlocks apply once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Talent", meta = (ClampMin = "1"))
	int32 MaxRanks = 1;

	/** Row names of the nodes that must be owned first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Talent")
	TArray<FName> Parents;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Talent")
	TArray<FTalentEffect> Effects;

	/** Grid cell on the talent screen; Workshop is (0,0), X right, Y down. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Talent")
	FIntPoint UIPosition = FIntPoint::ZeroValue;

	/** Shown but never buyable. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Talent")
	bool bComingSoon = false;
};
