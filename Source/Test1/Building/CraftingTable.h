// CraftingTable.h
// ACraftingTable: the building E opens the crafting menu at (see Docs/GDD.md, Crafting).
// Phase 7: the prompt works and using it shows a message; Phase 8 opens the real menu.

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingBase.h"
#include "Common/Interactable.h"
#include "CraftingTable.generated.h"

UCLASS(Abstract)
class TEST1_API ACraftingTable : public ABuildingBase, public IInteractable
{
	GENERATED_BODY()

public:
	// IInteractable
	virtual void Interact(APawn* Interactor) override;
	virtual FText GetInteractPrompt(const APawn* Interactor) const override;
};
