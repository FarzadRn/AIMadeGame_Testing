#include "Resources/ResourcesComponent.h"

#include "Test1.h"
#include "Common/Test1GameplayTags.h"
#include "Engine/DataTable.h"
#include "Items/ArmorFormTypes.h"
#include "Match/MatchGameState.h"
#include "Net/UnrealNetwork.h"
#include "Resources/PickaxeTypes.h"
#include "Stats/StatsComponent.h"

namespace
{
	constexpr float MaxAmmoHeld = 999999.f;
}

UResourcesComponent::UResourcesComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UResourcesComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UResourcesComponent, OwnAmounts, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UResourcesComponent, PickaxeLevel, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UResourcesComponent, ArmorTier, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UResourcesComponent, ArmorPoints, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UResourcesComponent, ArmorName, COND_OwnerOnly);
}

void UResourcesComponent::BeginPlay()
{
	Super::BeginPlay();
	ApplyPickaxeStats();

	UWorld* World = GetWorld();
	if (World->GetGameState())
	{
		BindToTeamPool(World->GetGameState());
	}
	else
	{
		GameStateSetHandle = World->GameStateSetEvent.AddUObject(this, &UResourcesComponent::BindToTeamPool);
	}
}

void UResourcesComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AMatchGameState* GameState = TeamPool.Get())
	{
		GameState->OnTeamResourceChanged.Remove(TeamPoolHandle);
	}
	GetWorld()->GameStateSetEvent.Remove(GameStateSetHandle);
	Super::EndPlay(EndPlayReason);
}

void UResourcesComponent::BindToTeamPool(AGameStateBase* GameState)
{
	AMatchGameState* MatchGameState = Cast<AMatchGameState>(GameState);
	if (MatchGameState && !TeamPool.IsValid())
	{
		TeamPool = MatchGameState;
		TeamPoolHandle = MatchGameState->OnTeamResourceChanged.AddUObject(this, &UResourcesComponent::HandleTeamResourceChanged);
	}
}

void UResourcesComponent::HandleTeamResourceChanged(const FGameplayTag& ResourceTag, float NewAmount, float Delta)
{
	OnResourceChanged.Broadcast(ResourceTag, NewAmount, Delta, false);
}

void UResourcesComponent::ClientResourceGained_Implementation(FGameplayTag ResourceTag, float Delta)
{
	OnResourceChanged.Broadcast(ResourceTag, GetResourceAmount(ResourceTag), Delta, true);
}

void UResourcesComponent::OnRep_OwnAmounts(const TArray<FResourceAmount>& OldOwnAmounts)
{
	Test1Resources::ForEachChange(OldOwnAmounts, OwnAmounts, [this](const FGameplayTag& ResourceTag, float NewAmount, float Delta)
	{
		OnResourceChanged.Broadcast(ResourceTag, NewAmount, Delta, false);
	});
}

void UResourcesComponent::OnRep_PickaxeLevel()
{
	ApplyPickaxeStats();
	OnPickaxeLevelChanged.Broadcast(PickaxeLevel);
}

void UResourcesComponent::OnRep_Armor()
{
	OnArmorChanged.Broadcast();
}

// --- Resources ---

float UResourcesComponent::GetResourceAmount(FGameplayTag ResourceTag) const
{
	const AMatchGameState* GameState = TeamPool.Get();
	return GameState && AMatchGameState::IsTeamResource(ResourceTag)
		? GameState->GetTeamResource(ResourceTag)
		: Test1Resources::GetAmount(OwnAmounts, ResourceTag);
}

void UResourcesComponent::AddResource(FGameplayTag ResourceTag, float Amount, bool bShowGainPopup)
{
	if (!ResourceTag.IsValid() || Amount <= 0.f || GetOwnerRole() != ROLE_Authority)
	{
		return;
	}

	// Every listener hears the change without a popup; the gainer then gets its own "+n".
	float Gained = 0.f;
	AMatchGameState* GameState = TeamPool.Get();
	if (GameState && AMatchGameState::IsTeamResource(ResourceTag))
	{
		Gained = GameState->AddTeamResource(ResourceTag, Amount);
	}
	else
	{
		float& Current = Test1Resources::FindOrAddAmount(OwnAmounts, ResourceTag);
		const float Previous = Current;
		Current += Amount;
		if (ResourceTag.MatchesTag(Test1Tags::Ammo))
		{
			Current = FMath::Min(Current, MaxAmmoHeld);
		}
		Gained = Current - Previous;
		if (Gained > 0.f)
		{
			OnResourceChanged.Broadcast(ResourceTag, Current, Gained, false);
		}
	}
	if (bShowGainPopup && Gained > 0.f)
	{
		ClientResourceGained(ResourceTag, Gained);
	}
}

bool UResourcesComponent::CanAfford(const TArray<FResourceCost>& Costs) const
{
	for (const FResourceCost& Cost : Costs)
	{
		if (!HasEnoughResource(Cost.ResourceTag, Cost.Amount))
		{
			return false;
		}
	}
	return true;
}

bool UResourcesComponent::SpendAll(const TArray<FResourceCost>& Costs)
{
	if (GetOwnerRole() != ROLE_Authority || !CanAfford(Costs))
	{
		return false;
	}
	for (const FResourceCost& Cost : Costs)
	{
		SpendResource(Cost.ResourceTag, Cost.Amount);
	}
	return true;
}

// --- Armor ---

void UResourcesComponent::SetArmorForm(const FArmorFormRow& Form)
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}
	ArmorTier = Form.Tier;
	ArmorPoints = Form.ArmorPoints;
	ArmorName = Form.DisplayName;

	UStatsComponent* OwnerStats = GetOwner() ? GetOwner()->FindComponentByClass<UStatsComponent>() : nullptr;
	if (!OwnerStats)
	{
		return;
	}

	OwnerStats->RemoveModifier(ArmorModifierHandle);
	FStatModifier ArmorModifier;
	ArmorModifier.StatTag = Test1Tags::Stat_Armor;
	ArmorModifier.ModifierType = EStatModifierType::Flat;
	ArmorModifier.Value = Form.ArmorPoints;
	ArmorModifierHandle = OwnerStats->AddModifier(ArmorModifier);
	OnArmorChanged.Broadcast();
}

bool UResourcesComponent::HasEnoughResource(FGameplayTag ResourceTag, float Amount) const
{
	return GetResourceAmount(ResourceTag) >= Amount;
}

bool UResourcesComponent::SpendResource(FGameplayTag ResourceTag, float Amount)
{
	if (Amount <= 0.f || GetOwnerRole() != ROLE_Authority || !HasEnoughResource(ResourceTag, Amount))
	{
		return false;
	}

	AMatchGameState* GameState = TeamPool.Get();
	if (GameState && AMatchGameState::IsTeamResource(ResourceTag))
	{
		return GameState->SpendTeamResource(ResourceTag, Amount);   // its event reaches every player
	}
	float& Current = Test1Resources::FindOrAddAmount(OwnAmounts, ResourceTag);
	Current -= Amount;
	OnResourceChanged.Broadcast(ResourceTag, Current, -Amount, false);
	return true;
}

// --- Pickaxe ---

void UResourcesComponent::SetPickaxeLevel(int32 NewLevel)
{
	if (GetOwnerRole() != ROLE_Authority)
	{
		return;
	}
	PickaxeLevel = FMath::Max(0, NewLevel);
	ApplyPickaxeStats();
	OnPickaxeLevelChanged.Broadcast(PickaxeLevel);
}

const FPickaxeLevelRow* UResourcesComponent::FindPickaxeLevel(int32 Level) const
{
	const FPickaxeLevelRow* FoundRow = nullptr;
	if (PickaxeLevelsTable)
	{
		PickaxeLevelsTable->ForeachRow<FPickaxeLevelRow>(TEXT("FindPickaxeLevel"),
			[Level, &FoundRow](const FName&, const FPickaxeLevelRow& Row)
			{
				if (Row.Level == Level)
				{
					FoundRow = &Row;
				}
			});
	}
	return FoundRow;
}

void UResourcesComponent::ApplyPickaxeStats()
{
	UStatsComponent* OwnerStats = GetOwner() ? GetOwner()->FindComponentByClass<UStatsComponent>() : nullptr;
	if (!OwnerStats)
	{
		return;
	}

	const FPickaxeLevelRow* LevelRow = FindPickaxeLevel(PickaxeLevel);

	if (!LevelRow)
	{
		UE_LOG(LogTest1, Warning, TEXT("%s: no DT_PickaxeLevels row for level %d; harvesting disabled."), *GetNameSafe(GetOwner()), PickaxeLevel);
	}

	OwnerStats->SetBaseStatValue(Test1Tags::Stat_HarvestDamage, LevelRow ? LevelRow->HarvestDamage : 0.f);
	OwnerStats->SetBaseStatValue(Test1Tags::Stat_HarvestYield, LevelRow ? LevelRow->HarvestYield : 0.f);
}
