// PickupOrbTypes.h
// Data for pickup orbs (see Docs/GDD.md, Phase 0 and Phase 2). An orb type is a row of DT_OrbTypes
// (Project Settings > Test1 > Orb Type Table); a new orb type is a new row, not new code.
//
// - FPickupOrbRow: what the orb restores (health or mana, as a share of the max), its glow
//   material, pickup sound, sparkle and the "+n HP" popup.
// - FOrbDrop: one entry of an enemy type's orb drop list: which orb, chance and count. The
//   player's Stat.OrbDropChance / Stat.OrbDropCount modifiers (scoped by orb tag and enemy type)
//   are added on top, so class or talent bonuses never need special cases in code.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "Common/FeedbackSubsystem.h"
#include "PickupOrbTypes.generated.h"

class UMaterialInterface;

UENUM(BlueprintType)
enum class EOrbRestores : uint8
{
	Health,
	Mana,
};

USTRUCT(BlueprintType)
struct TEST1_API FPickupOrbRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Identifies the orb (Pickup.Health, Pickup.Mana). Also the scope for Stat.DropAmount (bigger restores). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Orb", meta = (Categories = "Pickup"))
	FGameplayTag OrbTag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Orb")
	EOrbRestores Restores = EOrbRestores::Health;

	/** Share of the player's max health or max mana restored by one orb. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Orb", meta = (ClampMin = "0"))
	float RestoreFraction = 0.1f;

	/** Glow sprite of the orb and its tail. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TSoftObjectPtr<UMaterialInterface> Material;

	/** Sound on pickup (by name, /Game/Art/Audio/S_<Name>). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FName PickupSound = TEXT("Heal");

	/** Sparkle burst on the player. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	ETest1Effect SparkleEffect = ETest1Effect::HealSparkle;

	/** Popup text after the amount, e.g. "HP" gives "+10 HP". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FString PopupSuffix = TEXT("HP");

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FLinearColor PopupColor = FLinearColor(0.2f, 0.8f, 0.25f);
};

USTRUCT(BlueprintType)
struct TEST1_API FOrbDrop
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drop", meta = (Categories = "Pickup"))
	FGameplayTag OrbTag;

	/** 0..1, before the player's Stat.OrbDropChance bonus (added on top). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drop", meta = (ClampMin = "0", ClampMax = "1"))
	float Chance = 0.f;

	/** Orbs dropped when the chance hits, before the player's Stat.OrbDropCount bonus. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Drop", meta = (ClampMin = "1"))
	int32 Count = 1;
};
