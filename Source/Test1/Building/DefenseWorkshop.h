// DefenseWorkshop.h
// ADefenseWorkshop: the building that sells match upgrades for defensive structures
// (see Docs/GDD.md, Building). E opens the crafting menu in its upgrades-only mode, listing
// DT_DefenseUpgrades rows through UCraftingComponent.

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingBase.h"
#include "Common/Interactable.h"
#include "DefenseWorkshop.generated.h"

UCLASS(Abstract)
class TEST1_API ADefenseWorkshop : public ABuildingBase, public IInteractable
{
	GENERATED_BODY()

public:
	virtual bool ReceivesPowerBuffs() const override { return false; }
	// IInteractable
	virtual void Interact(APawn* Interactor) override;
	virtual bool IsUsedLocally() const override { return true; }
	virtual FText GetInteractPrompt(const APawn* Interactor) const override;
};
