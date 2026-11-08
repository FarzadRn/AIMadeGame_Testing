// Core.h
// ACore: the Core the player defends, placed once in the level by the designer
// (see Docs/GDD.md, The Core).
//
// Phase 4 (basic): a mesh plus a UStatsComponent on the Player team, so enemies walk to it and
// attack it. It registers itself with AMatchGameMode, which enemies ask for the Core.
// Phase 5 adds: Core destroyed = defeat, wave clear tracking and meta point grants.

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

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Health and armor (Stat.MaxHealth, Stat.Armor). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStatsComponent> Stats;
};
