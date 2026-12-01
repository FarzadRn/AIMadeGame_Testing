#include "Resources/ResourcesComponent.h"

#include "Test1.h"
#include "Common/Test1GameplayTags.h"
#include "Engine/DataTable.h"
#include "Items/ArmorFormTypes.h"
#include "Resources/PickaxeTypes.h"
#include "Stats/StatsComponent.h"

namespace
{
	constexpr float MaxAmmoHeld = 999999.f;
}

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

void UResourcesComponent::AddResource(FGameplayTag ResourceTag, float Amount, bool bShowGainPopup)
{
	if (!ResourceTag.IsValid() || Amount <= 0.f)
	{
		return;
	}

	float& Current = ResourceAmounts.FindOrAdd(ResourceTag);
	const float Previous = Current;
	Current += Amount;
	if (ResourceTag.MatchesTag(Test1Tags::Ammo))
	{
		Current = FMath::Min(Current, MaxAmmoHeld);
	}
	if (Current > Previous)
	{
		OnResourceChanged.Broadcast(ResourceTag, Current, Current - Previous, bShowGainPopup);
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
	if (!CanAfford(Costs))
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
	OnResourceChanged.Broadcast(ResourceTag, Current, -Amount, false);
	return true;
}

// --- Pickaxe ---

void UResourcesComponent::SetPickaxeLevel(int32 NewLevel)
{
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
