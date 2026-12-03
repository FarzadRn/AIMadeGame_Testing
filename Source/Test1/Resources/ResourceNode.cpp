#include "Resources/ResourceNode.h"

#include "Common/Test1GameplayTags.h"
#include "Components/StaticMeshComponent.h"
#include "Resources/ResourcesComponent.h"
#include "Stats/StatsComponent.h"

AResourceNode::AResourceNode()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;   // co-op: harvesting runs on the server; health and breaking show on clients

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);

	Stats = CreateDefaultSubobject<UStatsComponent>(TEXT("Stats"));
	Stats->SetBaseStatValue(Test1Tags::Stat_MaxHealth, 5.f);
}

void AResourceNode::BeginPlay()
{
	Super::BeginPlay();

	Stats->IncomingDamageFilter.BindUObject(this, &AResourceNode::FilterIncomingDamage);
	Stats->OnDeath.AddDynamic(this, &AResourceNode::HandleBroken);
}

float AResourceNode::FilterIncomingDamage(const FDamageInfo& DamageInfo)
{
	if (DamageInfo.SourceTag != Test1Tags::Weapon_Melee || !DamageInfo.DamageInstigator)
	{
		return 0.f;
	}

	const UResourcesComponent* HarvesterResources = DamageInfo.DamageInstigator->FindComponentByClass<UResourcesComponent>();
	const UStatsComponent* HarvesterStats = DamageInfo.DamageInstigator->FindComponentByClass<UStatsComponent>();
	if (!HarvesterResources || !HarvesterStats || HarvesterResources->GetPickaxeLevel() < MinPickaxeLevel)
	{
		return 0.f;
	}

	const float HarvestDamage = HarvesterStats->GetStatValue(Test1Tags::Stat_HarvestDamage, FGameplayTagContainer::EmptyContainer);
	if (HarvestDamage > 0.f)
	{
		OnHarvestHit(DamageInfo.DamageInstigator);
	}
	return HarvestDamage;
}

void AResourceNode::HandleBroken(AActor* Harvester)
{
	float AmountGranted = 0.f;
	if (Harvester)
	{
		UResourcesComponent* HarvesterResources = Harvester->FindComponentByClass<UResourcesComponent>();
		const UStatsComponent* HarvesterStats = Harvester->FindComponentByClass<UStatsComponent>();
		if (HarvesterResources && HarvesterStats)
		{
			AmountGranted = Amount * HarvesterStats->GetStatValue(Test1Tags::Stat_HarvestYield, FGameplayTagContainer::EmptyContainer);
			HarvesterResources->AddResource(ResourceTag, AmountGranted);
		}
	}

	OnHarvested(Harvester, AmountGranted);
	Destroy();
}
