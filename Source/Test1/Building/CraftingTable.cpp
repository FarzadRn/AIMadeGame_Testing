#include "Building/CraftingTable.h"

#include "GameFramework/Pawn.h"
#include "Player/MatchPlayerController.h"
#include "UI/MatchHUDWidget.h"

void ACraftingTable::Interact(APawn* Interactor)
{
	const AMatchPlayerController* Controller = Interactor ? Cast<AMatchPlayerController>(Interactor->GetController()) : nullptr;
	if (Controller && Controller->GetHUDWidget())
	{
		Controller->GetHUDWidget()->ShowMessage(TEXT("Crafting menu comes in Phase 8"));
	}
}

FText ACraftingTable::GetInteractPrompt(const APawn* Interactor) const
{
	return NSLOCTEXT("Test1", "UseCraftingTable", "Use crafting table");
}
