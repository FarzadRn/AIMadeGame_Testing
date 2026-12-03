// CraftingTable.h
// ACraftingTable: the building E opens the crafting menu at (see Docs/GDD.md, Crafting).
// AMatchPlayerController runs the menu; UCraftingComponent decides what can be made.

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
	virtual bool ReceivesPowerBuffs() const override { return false; }
	// IInteractable
	virtual void Interact(APawn* Interactor) override;
	virtual FText GetInteractPrompt(const APawn* Interactor) const override;
	virtual bool IsUsedLocally() const override { return true; }
};
