#include "Resources/LoosePickup.h"

#include "Combat/MeleeAttackComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "Items/MeleeFormTypes.h"
#include "Resources/ResourcesComponent.h"

ALoosePickup::ALoosePickup()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);

	// Only the interact trace hits it; nothing collides with it physically.
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Mesh->SetCollisionObjectType(ECC_WorldDynamic);
	Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
}

void ALoosePickup::Interact(APawn* Interactor)
{
	if (!Interactor || IsActorBeingDestroyed())
	{
		return;
	}

	if (!TryUpgradeMeleeForm(*Interactor))
	{
		if (UResourcesComponent* Resources = Interactor->FindComponentByClass<UResourcesComponent>())
		{
			Resources->AddResource(ResourceTag, Amount);
		}
	}

	Destroy();
}

bool ALoosePickup::TryUpgradeMeleeForm(APawn& Interactor) const
{
	const FMeleeFormRow* GrantedForm = MeleeFormIfWeaker.IsNull() ? nullptr : MeleeFormIfWeaker.GetRow<FMeleeFormRow>(TEXT("LoosePickup"));
	UMeleeAttackComponent* MeleeAttack = Interactor.FindComponentByClass<UMeleeAttackComponent>();
	if (!GrantedForm || !MeleeAttack)
	{
		return false;
	}

	const FMeleeFormRow* CurrentForm = MeleeAttack->GetCurrentForm();
	if (CurrentForm && CurrentForm->Tier >= GrantedForm->Tier)
	{
		return false;
	}

	MeleeAttack->SetMeleeForm(MeleeFormIfWeaker);
	return true;
}
