#include "Building/DefenseWorkshop.h"

#include "GameFramework/Pawn.h"
#include "Player/MatchPlayerController.h"

void ADefenseWorkshop::Interact(APawn* Interactor)
{
	if (AMatchPlayerController* Controller = Interactor ? Cast<AMatchPlayerController>(Interactor->GetController()) : nullptr)
	{
		Controller->OpenCraftingMenu(*this, ECraftingMenuMode::DefenseWorkshop);
	}
}

FText ADefenseWorkshop::GetInteractPrompt(const APawn* Interactor) const
{
	return NSLOCTEXT("Test1", "UseDefenseWorkshop", "Use defense workshop");
}
