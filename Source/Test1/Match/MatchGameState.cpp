#include "Match/MatchGameState.h"

#include "Common/Test1GameplayTags.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

AMatchGameState* AMatchGameState::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetGameState<AMatchGameState>() : nullptr;
}

bool AMatchGameState::IsTeamResource(const FGameplayTag& ResourceTag)
{
	return ResourceTag.MatchesTag(Test1Tags::Resource);
}

void AMatchGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMatchGameState, TeamResources);
	DOREPLIFETIME(AMatchGameState, DefensePurchases);
}

// --- Team pool ---

float AMatchGameState::AddTeamResource(const FGameplayTag& ResourceTag, float Amount)
{
	if (!HasAuthority() || !ResourceTag.IsValid() || Amount <= 0.f)
	{
		return 0.f;
	}
	float& Current = Test1Resources::FindOrAddAmount(TeamResources, ResourceTag);
	Current += Amount;
	OnTeamResourceChanged.Broadcast(ResourceTag, Current, Amount);
	return Amount;
}

bool AMatchGameState::SpendTeamResource(const FGameplayTag& ResourceTag, float Amount)
{
	if (!HasAuthority() || Amount <= 0.f || GetTeamResource(ResourceTag) < Amount)
	{
		return false;
	}
	float& Current = Test1Resources::FindOrAddAmount(TeamResources, ResourceTag);
	Current -= Amount;
	OnTeamResourceChanged.Broadcast(ResourceTag, Current, -Amount);
	return true;
}

void AMatchGameState::OnRep_TeamResources(const TArray<FResourceAmount>& OldTeamResources)
{
	Test1Resources::ForEachChange(OldTeamResources, TeamResources, [this](const FGameplayTag& ResourceTag, float NewAmount, float Delta)
	{
		OnTeamResourceChanged.Broadcast(ResourceTag, NewAmount, Delta);
	});
}

// --- Defense Workshop ---

void AMatchGameState::AddDefensePurchase(FName RowName)
{
	if (HasAuthority())
	{
		Test1Purchases::AddOne(DefensePurchases, RowName);
		OnDefenseUpgradeBought.Broadcast(RowName);
	}
}

void AMatchGameState::OnRep_DefensePurchases(const TArray<FPurchaseCount>& OldDefensePurchases)
{
	for (const FPurchaseCount& Purchase : DefensePurchases)
	{
		for (int32 Index = Test1Purchases::GetCount(OldDefensePurchases, Purchase.RowName); Index < Purchase.Count; ++Index)
		{
			OnDefenseUpgradeBought.Broadcast(Purchase.RowName);
		}
	}
}
