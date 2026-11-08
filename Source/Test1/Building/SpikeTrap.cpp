#include "Building/SpikeTrap.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Enemies/EnemyBase.h"
#include "Common/Test1GameplayTags.h"
#include "Stats/StatsComponent.h"
#include "TimerManager.h"

namespace
{
	constexpr float TriggerHeightCm = 60.f;
}

ASpikeTrap::ASpikeTrap()
{
	NavObstacle->SetCanEverAffectNavigation(false);

	// The interact and remove traces can still hit it; nothing collides with it physically.
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	TriggerBox = CreateDefaultSubobject<UBoxComponent>(TEXT("TriggerBox"));
	TriggerBox->SetupAttachment(Mesh);
	TriggerBox->SetUsingAbsoluteScale(true);
	TriggerBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TriggerBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	TriggerBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	TriggerBox->SetGenerateOverlapEvents(true);
	TriggerBox->SetCanEverAffectNavigation(false);
}

void ASpikeTrap::BeginPlay()
{
	Super::BeginPlay();

	FitBoxToFootprint(*TriggerBox, TriggerHeightCm);
	GetWorldTimerManager().SetTimer(DamageTimerHandle, this, &ASpikeTrap::DamageEnemiesOnTop, DamageIntervalSeconds, true);
}

void ASpikeTrap::DamageEnemiesOnTop()
{
	TArray<AActor*> Enemies;
	TriggerBox->GetOverlappingActors(Enemies, AEnemyBase::StaticClass());
	if (Enemies.IsEmpty())
	{
		return;
	}

	FDamageInfo DamageInfo;
	DamageInfo.DamageInstigator = this;
	DamageInfo.SourceTag = GetBuildingTag();
	DamageInfo.Amount = DamagePerSecond * DamageIntervalSeconds;

	// Talents live on the player who placed it, scoped by this building's tag.
	if (const UStatsComponent* OwnerStats = GetOwner() ? GetOwner()->FindComponentByClass<UStatsComponent>() : nullptr)
	{
		FGameplayTagContainer Context;
		if (DamageInfo.SourceTag.IsValid())
		{
			Context.AddTag(DamageInfo.SourceTag);
		}
		DamageInfo.Amount = OwnerStats->ApplyModifiers(Test1Tags::Stat_Damage, DamageInfo.Amount, Context);
	}

	for (AActor* Enemy : Enemies)
	{
		if (UStatsComponent* EnemyStats = Enemy->FindComponentByClass<UStatsComponent>())
		{
			if (EnemyStats->CanBeDamagedBy(ECombatTeam::Player))
			{
				EnemyStats->ApplyDamage(DamageInfo);
				EnemyStats->ApplyDamageEffectRows(OnHitEffects, this);
			}
		}
	}
}
