#include "Building/BuildingBase.h"

#include "Test1.h"
#include "Common/Test1GameplayTags.h"
#include "Common/Test1Settings.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "NavigationSystem.h"
#include "Stats/StatsComponent.h"
#include "UI/EnemyHealthBarWidget.h"

ABuildingBase::ABuildingBase()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
	Mesh->SetCanEverAffectNavigation(false);

	NavObstacle = CreateDefaultSubobject<UBoxComponent>(TEXT("NavObstacle"));
	NavObstacle->SetupAttachment(Mesh);
	NavObstacle->SetUsingAbsoluteScale(true);
	NavObstacle->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	NavObstacle->SetGenerateOverlapEvents(false);
	NavObstacle->SetCanEverAffectNavigation(true);
	NavObstacle->bDynamicObstacle = true;

	Stats = CreateDefaultSubobject<UStatsComponent>(TEXT("Stats"));
	Stats->SetTeam(ECombatTeam::Player);
}

void ABuildingBase::BeginPlay()
{
	// Stats must be set before the Stats component's BeginPlay fills health to max.
	if (const FBuildingRow* Data = GetBuildingData())
	{
		Stats->SetBaseStatValue(Test1Tags::Stat_MaxHealth, Data->MaxHealth);
		Stats->SetBaseStatValue(Test1Tags::Stat_Armor, Data->Armor);
	}
	else
	{
		UE_LOG(LogTest1, Warning, TEXT("%s: no valid BuildingRow."), *GetName());
	}

	Super::BeginPlay();

	Stats->OnHealthChanged.AddDynamic(this, &ABuildingBase::HandleHealthChanged);
	Stats->OnDeath.AddDynamic(this, &ABuildingBase::HandleDeath);

	if (NavObstacle->CanEverAffectNavigation())
	{
		FitBoxToFootprint(*NavObstacle, GetMeshHeight());
		FNavigationSystem::UpdateComponentData(*NavObstacle);
	}
}

const FBuildingRow* ABuildingBase::GetBuildingData() const
{
	return BuildingRow.IsNull() ? nullptr : BuildingRow.GetRow<FBuildingRow>(TEXT("ABuildingBase"));
}

FGameplayTag ABuildingBase::GetBuildingTag() const
{
	const FBuildingRow* Data = GetBuildingData();
	return Data ? Data->BuildingTag : FGameplayTag();
}

FVector ABuildingBase::GetPivotOffset() const
{
	const UStaticMesh* StaticMesh = Mesh->GetStaticMesh();
	if (!StaticMesh)
	{
		return FVector::ZeroVector;
	}
	const FBoxSphereBounds Bounds = StaticMesh->GetBounds();
	const FVector Scale = Mesh->GetRelativeScale3D();
	return FVector(-Bounds.Origin.X * Scale.X, -Bounds.Origin.Y * Scale.Y, (Bounds.BoxExtent.Z - Bounds.Origin.Z) * Scale.Z);
}

float ABuildingBase::GetMeshHeight() const
{
	const UStaticMesh* StaticMesh = Mesh->GetStaticMesh();
	return StaticMesh ? StaticMesh->GetBounds().BoxExtent.Z * 2.f * Mesh->GetRelativeScale3D().Z : 100.f;
}

FIntPoint ABuildingBase::GetLocalFootprint(const FBuildingRow& Row) const
{
	const UStaticMesh* StaticMesh = Mesh->GetStaticMesh();
	if (!StaticMesh || Row.Footprint.X == Row.Footprint.Y)
	{
		return Row.Footprint;
	}

	const FVector Extent = StaticMesh->GetBounds().BoxExtent * Mesh->GetRelativeScale3D().GetAbs();
	const bool bMeshLongerAlongX = Extent.X > Extent.Y;
	const bool bFootprintLongerAlongX = Row.Footprint.X > Row.Footprint.Y;
	return bMeshLongerAlongX == bFootprintLongerAlongX ? Row.Footprint : FIntPoint(Row.Footprint.Y, Row.Footprint.X);
}

void ABuildingBase::FitBoxToFootprint(UBoxComponent& Box, float Height) const
{
	const FBuildingRow* Data = GetBuildingData();
	const FIntPoint Footprint = Data ? GetLocalFootprint(*Data) : FIntPoint(1, 1);
	const float CellSize = UTest1Settings::Get().BuildGridCellCm;

	Box.SetBoxExtent(FVector(Footprint.X * CellSize * 0.5f, Footprint.Y * CellSize * 0.5f, Height * 0.5f));

	const FVector FloorCenter = GetActorLocation() - GetActorRotation().RotateVector(GetPivotOffset());
	Box.SetWorldLocation(FloorCenter + FVector(0.f, 0.f, Height * 0.5f));
}

void ABuildingBase::HandleHealthChanged(float CurrentHealth, float MaxHealth)
{
	if (!HealthBarComponent && CurrentHealth < MaxHealth)
	{
		HealthBarComponent = UEnemyHealthBarWidget::AttachTo(*this);
		FVector Origin;
		FVector Extent;
		GetActorBounds(true, Origin, Extent);
		HealthBarComponent->SetWorldLocation(Origin + FVector(0.f, 0.f, Extent.Z + 30.f));
	}

	if (HealthBarComponent)
	{
		if (UEnemyHealthBarWidget* HealthBar = Cast<UEnemyHealthBarWidget>(HealthBarComponent->GetUserWidgetObject()))
		{
			HealthBar->SetHealthFraction(MaxHealth > 0.f ? CurrentHealth / MaxHealth : 0.f);
		}
	}
}

void ABuildingBase::HandleDeath(AActor* Killer)
{
	OnDestroyedByEnemy(Killer);
	Destroy();
}
