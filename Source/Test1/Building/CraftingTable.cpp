#include "Building/CraftingTable.h"

#include "GameFramework/Pawn.h"
#include "Player/MatchPlayerController.h"

void ACraftingTable::Interact(APawn* Interactor)
{
	if (AMatchPlayerController* Controller = Interactor ? Cast<AMatchPlayerController>(Interactor->GetController()) : nullptr)
	{
		Controller->OpenCraftingMenu(*this);
	}
}

FText ACraftingTable::GetInteractPrompt(const APawn* Interactor) const
{
	return NSLOCTEXT("Test1", "UseCraftingTable", "Use crafting table");
}
