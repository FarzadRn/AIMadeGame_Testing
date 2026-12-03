// Interactable.h
// IInteractable: anything the player can use with the Interact key (E) while aiming at it.
// Used by loose pickups (planks, pebbles) and later by the crafting table.
// The player traces from the camera and calls Interact on the first hit actor that implements this.
// Co-op: Interact runs on the server (a client's E is sent there and checked), except for things
// that only open a menu on the user's own screen (IsUsedLocally), which run where E was pressed.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Interactable.generated.h"

class APawn;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UInteractable : public UInterface
{
	GENERATED_BODY()
};

class TEST1_API IInteractable
{
	GENERATED_BODY()

public:
	virtual bool CanInteract(const APawn* Interactor) const { return true; }
	virtual void Interact(APawn* Interactor) = 0;

	/** True if Interact only opens UI for the local player (crafting table), so it runs on that machine. */
	virtual bool IsUsedLocally() const { return false; }

	/** Text after "[E]" on the HUD while the player aims at this, e.g. "Pick up Plank". */
	virtual FText GetInteractPrompt(const APawn* Interactor) const { return NSLOCTEXT("Test1", "DefaultInteractPrompt", "Interact"); }
};
