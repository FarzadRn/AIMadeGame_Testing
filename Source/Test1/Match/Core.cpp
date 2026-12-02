#include "Match/Core.h"

#include "Common/Test1GameplayTags.h"
#include "Components/StaticMeshComponent.h"
#include "Match/MatchGameMode.h"
#include "Stats/StatsComponent.h"

ACore::ACore()
{
	PrimaryActorTick.bCanEverTick = false;

	bReplicates = true;   // co-op: clients see its health
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);

	Stats = CreateDefaultSubobject<UStatsComponent>(TEXT("Stats"));
	Stats->SetTeam(ECombatTeam::Player);
	Stats->SetBaseStatValue(Test1Tags::Stat_MaxHealth, 1000.f);
}

void ACore::BeginPlay()
{
	Super::BeginPlay();

	if (AMatchGameMode* MatchGameMode = GetWorld()->GetAuthGameMode<AMatchGameMode>())
	{
		MatchGameMode->RegisterCore(this);
	}
}

bool ACore::GrantWaveClearPoint()
{
	if (PointsEarned >= MaxPointsPerMatch)
	{
		return false;
	}
	++PointsEarned;
	return true;
}
