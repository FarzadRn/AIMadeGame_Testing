// LoosePickup.h
// ALoosePickup: a loose plank or pebble on the ground, picked up by hand with E
// (see Docs/GDD.md, Loose objects). Works with any melee form and any pickaxe level.
//
// - Default: adds Amount of ResourceTag to the player's UResourcesComponent.
// - If MeleeFormIfWeaker is set (the plank) and the player's melee form has a lower tier
//   (Fist), the melee form becomes that row instead and no resource is added.
// The actor is destroyed after pickup. It blocks only the Visibility trace (used by Interact),
// so the player walks through it. Spawned at match start by LoosePickupSpawning.
// Co-op: spawned on the server and replicated; picking up runs on the server (IInteractable).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Common/Interactable.h"
#include "Engine/DataTable.h"
#include "GameplayTagContainer.h"
#include "LoosePickup.generated.h"

class UStaticMeshComponent;

UCLASS(Abstract)
class TEST1_API ALoosePickup : public AActor, public IInteractable
{
	GENERATED_BODY()

public:
	ALoosePickup();

	// IInteractable
	virtual void Interact(APawn* Interactor) override;
	virtual FText GetInteractPrompt(const APawn* Interactor) const override;

protected:
	/** Optional prompt override. Empty: "Pick up <melee form>" if it would upgrade, else "Pick up <resource>". */
	UPROPERTY(EditDefaultsOnly, Category = "Pickup")
	FText InteractPrompt;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(EditDefaultsOnly, Category = "Pickup", meta = (Categories = "Resource"))
	FGameplayTag ResourceTag;

	UPROPERTY(EditDefaultsOnly, Category = "Pickup", meta = (ClampMin = "0"))
	float Amount = 1.f;

	/** Plank only: becomes the player's melee form if their current form has a lower tier. */
	UPROPERTY(EditDefaultsOnly, Category = "Pickup", meta = (RowType = "/Script/Test1.MeleeFormRow"))
	FDataTableRowHandle MeleeFormIfWeaker;

private:
	/** The form this pickup would grant the interactor, or null if it would give its resource. */
	const struct FMeleeFormRow* GetUpgradeFormFor(const APawn& Interactor) const;
};
