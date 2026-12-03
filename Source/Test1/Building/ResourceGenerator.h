// ResourceGenerator.h
// AResourceGenerator: a building that adds a resource to the player every second
// (see Docs/GDD.md, Building). Stone and Wood generators are Blueprints of this class.
//
// - Levels (in the Blueprint): level 1 is what gets built; each later level has an upgrade cost.
// - Each generator upgrades on its own: aiming at it shows "[E] Upgrade: 10 Wood, +2 Stone/s",
//   and E buys the next level if affordable. Nothing else of the same type changes.
// - Each gain shows as "+n" floating above the generator, only while it's in view.
// - Removing it refunds part of everything spent on it, upgrades included.

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingBase.h"
#include "Common/Interactable.h"
#include "Resources/ResourceCost.h"
#include "ResourceGenerator.generated.h"

USTRUCT(BlueprintType)
struct TEST1_API FGeneratorLevel
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator", meta = (ClampMin = "0"))
	float AmountPerSecond = 1.f;

	/** Price to reach this level. Ignored for the first level (that's the building's cost). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Generator")
	TArray<FResourceCost> UpgradeCosts;
};

UCLASS(Abstract)
class TEST1_API AResourceGenerator : public ABuildingBase, public IInteractable
{
	GENERATED_BODY()

public:
	// IInteractable
	virtual bool CanInteract(const APawn* Interactor) const override;
	virtual void Interact(APawn* Interactor) override;
	virtual FText GetInteractPrompt(const APawn* Interactor) const override;

	virtual TArray<FResourceCost> GetRefundCosts() const override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Fired after an upgrade (1-based level). Use it for effects or a bigger mesh. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Generator")
	void OnUpgraded(int32 NewLevel);

	UPROPERTY(EditDefaultsOnly, Category = "Generator", meta = (Categories = "Resource"))
	FGameplayTag ResourceTag;

	UPROPERTY(EditDefaultsOnly, Category = "Generator")
	TArray<FGeneratorLevel> Levels;

private:
	void Produce();
	const FGeneratorLevel* GetNextLevel() const;

	UFUNCTION()
	void OnRep_LevelIndex() { OnUpgraded(LevelIndex + 1); }

	/** Replicated: clients show the right upgrade prompt and level visuals. */
	UPROPERTY(ReplicatedUsing = OnRep_LevelIndex)
	int32 LevelIndex = 0;
	TArray<FResourceCost> SpentOnUpgrades;
	FTimerHandle ProduceTimerHandle;
};
