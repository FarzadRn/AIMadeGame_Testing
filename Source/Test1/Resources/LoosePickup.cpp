#include "Resources/LoosePickup.h"

#include "Common/FeedbackSubsystem.h"
#include "Combat/MeleeAttackComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "Items/MeleeFormTypes.h"
#include "Resources/ResourcesComponent.h"

ALoosePickup::ALoosePickup()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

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

	if (GetUpgradeFormFor(*Interactor))
	{
		Interactor->FindComponentByClass<UMeleeAttackComponent>()->SetMeleeForm(MeleeFormIfWeaker);
	}
	else if (UResourcesComponent* Resources = Interactor->FindComponentByClass<UResourcesComponent>())
	{
		Resources->AddResource(ResourceTag, Amount);
	}
	if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
	{
		Feedback->PlaySound(ETest1Sound::Pickup, FVector::ZeroVector, false, Interactor);
	}

	Destroy();
}

FText ALoosePickup::GetInteractPrompt(const APawn* Interactor) const
{
	if (!InteractPrompt.IsEmpty())
	{
		return InteractPrompt;
	}

	const FMeleeFormRow* UpgradeForm = Interactor ? GetUpgradeFormFor(*Interactor) : nullptr;
	if (UpgradeForm && !UpgradeForm->DisplayName.IsEmpty())
	{
		return FText::Format(NSLOCTEXT("Test1", "PickUpThing", "Pick up {0}"), UpgradeForm->DisplayName);
	}

	// "Resource.Wood" -> "Wood".
	FString ResourceName = ResourceTag.GetTagName().ToString();
	int32 LastDot = INDEX_NONE;
	if (ResourceName.FindLastChar(TEXT('.'), LastDot))
	{
		ResourceName.RightChopInline(LastDot + 1);
	}
	return FText::Format(NSLOCTEXT("Test1", "PickUpThing", "Pick up {0}"), FText::FromString(ResourceName));
}

const FMeleeFormRow* ALoosePickup::GetUpgradeFormFor(const APawn& Interactor) const
{
	const FMeleeFormRow* GrantedForm = MeleeFormIfWeaker.IsNull() ? nullptr : MeleeFormIfWeaker.GetRow<FMeleeFormRow>(TEXT("LoosePickup"));
	const UMeleeAttackComponent* MeleeAttack = Interactor.FindComponentByClass<UMeleeAttackComponent>();
	if (!GrantedForm || !MeleeAttack)
	{
		return nullptr;
	}

	const FMeleeFormRow* CurrentForm = MeleeAttack->GetCurrentForm();
	return (CurrentForm && CurrentForm->Tier >= GrantedForm->Tier) ? nullptr : GrantedForm;
}
