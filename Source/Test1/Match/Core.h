// Core.h
// ACore: the Core the player defends, placed once in the level by the designer
// (see Docs/GDD.md, The Core).
//
// - A mesh plus a UStatsComponent on the Player team, so enemies walk to it and attack it.
// - Registers itself with AMatchGameMode, which enemies ask for the Core and which ends the
//   match (defeat) when the Core's health reaches 0.
// - Grants 1 talent point per cleared wave, up to MaxPointsPerMatch. Phase 6 saves them to disk.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core.generated.h"

class UStaticMeshComponent;
class UStatsComponent;

UCLASS()
class TEST1_API ACore : public AActor
{
	GENERATED_BODY()

public:
	ACore();

	UFUNCTION(BlueprintPure, Category = "Core")
	UStatsComponent* GetStatsComponent() const { return Stats; }

	UFUNCTION(BlueprintPure, Category = "Core")
	int32 GetPointsEarned() const { return PointsEarned; }

	/** Called when a wave is cleared. Returns true if a point was granted (cap not reached). */
	bool GrantWaveClearPoint();

protected:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Core", meta = (ClampMin = "0"))
	int32 MaxPointsPerMatch = 4;

	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Health and armor (Stat.MaxHealth, Stat.Armor). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStatsComponent> Stats;

private:
	int32 PointsEarned = 0;
};
