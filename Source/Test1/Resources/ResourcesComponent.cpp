#include "Resources/ResourcesComponent.h"

#include "Test1.h"
#include "Common/Test1GameplayTags.h"
#include "Engine/DataTable.h"
#include "Resources/PickaxeTypes.h"
#include "Stats/StatsComponent.h"

UResourcesComponent::UResourcesComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UResourcesComponent::BeginPlay()
{
	Super::BeginPlay();
	ApplyPickaxeStats();
}

// --- Resources ---

float UResourcesComponent::GetResourceAmount(FGameplayTag ResourceTag) const
{
	const float* Amount = ResourceAmounts.Find(ResourceTag);
	return Amount ? *Amount : 0.f;
}

void UResourcesComponent::AddResource(FGameplayTag ResourceTag, float Amount)
{
	if (!ResourceTag.IsValid() || Amount <= 0.f)
	{
		return;
	}

	float& Current = ResourceAmounts.FindOrAdd(ResourceTag);
	Current += Amount;
	OnResourceChanged.Broadcast(ResourceTag, Current, Amount);
}

bool UResourcesComponent::HasEnoughResource(FGameplayTag ResourceTag, float Amount) const
{
	return GetResourceAmount(ResourceTag) >= Amount;
}

bool UResourcesComponent::SpendResource(FGameplayTag ResourceTag, float Amount)
{
	if (Amount <= 0.f || !HasEnoughResource(ResourceTag, Amount))
	{
		return false;
	}

	float& Current = ResourceAmounts.FindChecked(ResourceTag);
	Current -= Amount;
	OnResourceChanged.Broadcast(ResourceTag, Current, -Amount);
	return true;
}

// --- Pickaxe ---

void UResourcesComponent::SetPickaxeLevel(int32 NewLevel)
{
	PickaxeLevel = FMath::Max(0, NewLevel);
	ApplyPickaxeStats();
	OnPickaxeLevelChanged.Broadcast(PickaxeLevel);
}

void UResourcesComponent::ApplyPickaxeStats()
{
	UStatsComponent* OwnerStats = GetOwner() ? GetOwner()->FindComponentByClass<UStatsComponent>() : nullptr;
	if (!OwnerStats)
	{
		return;
	}

	const FPickaxeLevelRow* LevelRow = nullptr;
	if (PickaxeLevelsTable)
	{
		PickaxeLevelsTable->ForeachRow<FPickaxeLevelRow>(TEXT("ApplyPickaxeStats"),
			[this, &LevelRow](const FName&, const FPickaxeLevelRow& Row)
			{
				if (Row.Level == PickaxeLevel)
				{
					LevelRow = &Row;
				}
			});
	}

	if (!LevelRow)
	{
		UE_LOG(LogTest1, Warning, TEXT("%s: no DT_PickaxeLevels row for level %d; harvesting disabled."), *GetNameSafe(GetOwner()), PickaxeLevel);
	}

	OwnerStats->SetBaseStatValue(Test1Tags::Stat_HarvestDamage, LevelRow ? LevelRow->HarvestDamage : 0.f);
	OwnerStats->SetBaseStatValue(Test1Tags::Stat_HarvestYield, LevelRow ? LevelRow->HarvestYield : 0.f);
}
