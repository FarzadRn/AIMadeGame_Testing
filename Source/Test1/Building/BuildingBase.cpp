#include "Building/BuildingBase.h"

#include "Test1.h"
#include "Building/PowerSubsystem.h"
#include "Building/PowerVisuals.h"
#include "Common/Test1GameplayTags.h"
#include "Common/Test1Settings.h"
#include "Components/BoxComponent.h"
#include "Components/MaterialBillboardComponent.h"
#include "Enemies/EnemyBase.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "Common/PlayerQueries.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/StaticMesh.h"
#include "Stats/StatsComponent.h"
#include "Stats/StatTypes.h"
#include "TimerManager.h"
#include "Net/UnrealNetwork.h"
#include "UI/EnemyHealthBarWidget.h"

namespace
{
	constexpr float ShockIntervalSeconds = 0.5f;
	constexpr float ShockReachCm = 150.f;   // past the footprint's edge
}

ABuildingBase::ABuildingBase()
{
	PrimaryActorTick.bCanEverTick = false;
	// Co-op: placed on the server and replicated (row, health). Each machine works out power itself
	// from the replicated generators; attacks, production and shocks run on the server only.
	bReplicates = true;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
	Mesh->SetCanEverAffectNavigation(true);

	Stats = CreateDefaultSubobject<UStatsComponent>(TEXT("Stats"));
	Stats->SetTeam(ECombatTeam::Player);
}

void ABuildingBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ABuildingBase, BuildingRow, COND_InitialOnly);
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

	if (UPowerSubsystem* Power = UPowerSubsystem::Get(this))
	{
		PowerChangedHandle = Power->OnPowerChanged.AddUObject(this, &ABuildingBase::RefreshPower);
	}
	RefreshPower();
}

void ABuildingBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UPowerSubsystem* Power = UPowerSubsystem::Get(this))
	{
		Power->OnPowerChanged.Remove(PowerChangedHandle);
	}
	GetWorldTimerManager().ClearTimer(ShockTimerHandle);
	Super::EndPlay(EndPlayReason);
}

APawn* ABuildingBase::GetOwningPlayer() const
{
	APawn* Placer = Test1Players::GetResponsiblePlayer(this);
	return Placer ? Placer : Test1Players::FindNearestLivingPlayer(this, GetActorLocation());
}

float ABuildingBase::GetModifiedStat(const FGameplayTag& StatTag, float BaseValue, const FGameplayTag& ExtraContext) const
{
	// Talents live on the player who placed this building.
	const APawn* Player = GetOwningPlayer();
	const UStatsComponent* PlayerStats = Player ? Player->FindComponentByClass<UStatsComponent>() : nullptr;
	if (!PlayerStats)
	{
		return BaseValue;
	}
	FGameplayTagContainer Context;
	Context.AddTag(GetBuildingTag());
	if (bPowered)
	{
		Context.AddTag(Test1Tags::Building_Powered);
	}
	if (ExtraContext.IsValid())
	{
		Context.AddTag(ExtraContext);
	}
	return PlayerStats->ApplyModifiers(StatTag, BaseValue, Context);
}

void ABuildingBase::RefreshPower()
{
	const UPowerSubsystem* Power = UPowerSubsystem::Get(this);
	const bool bNowPowered = Power && Power->IsPowered(GetActorLocation());
	if (bNowPowered != bPowered)
	{
		bPowered = bNowPowered;
		OnPoweredChanged(bPowered);
	}
}

void ABuildingBase::OnPoweredChanged(bool bNowPowered)
{
	UE_LOG(LogTest1, Log, TEXT("%s %s."), *GetName(), bNowPowered ? TEXT("powered") : TEXT("lost power"));
	if (!ReceivesPowerBuffs())
	{
		return;
	}
	if (!PowerSpark && bNowPowered)
	{
		FVector Origin;
		FVector Extent;
		GetActorBounds(true, Origin, Extent);
		PowerSpark = Test1Power::MakeSpark(*this, GetActorRotation().UnrotateVector(Origin + FVector(0.f, 0.f, Extent.Z + 15.f) - GetActorLocation()));
	}
	if (PowerSpark)
	{
		PowerSpark->SetVisibility(bNowPowered);
	}

	// Powered walls (Stat.AuraDamage talents) shock enemies right next to them.
	if (bNowPowered && HasAuthority() && GetModifiedStat(Test1Tags::Stat_AuraDamage, 0.f) > 0.f)
	{
		GetWorldTimerManager().SetTimer(ShockTimerHandle, this, &ABuildingBase::ShockNearbyEnemies, ShockIntervalSeconds, true);
	}
	else
	{
		GetWorldTimerManager().ClearTimer(ShockTimerHandle);
	}
}

void ABuildingBase::ShockNearbyEnemies()
{
	const float DamagePerSecond = GetModifiedStat(Test1Tags::Stat_AuraDamage, 0.f);
	if (DamagePerSecond <= 0.f)
	{
		return;
	}
	const FBuildingRow* Data = GetBuildingData();
	const FIntPoint Footprint = Data ? GetLocalFootprint(*Data) : FIntPoint(1, 1);
	const float CellSize = UTest1Settings::Get().BuildGridCellCm;
	const FVector HalfSize(Footprint.X * CellSize * 0.5f + ShockReachCm, Footprint.Y * CellSize * 0.5f + ShockReachCm, GetMeshHeight() * 0.5f + 50.f);
	const FVector Center = GetActorLocation() - GetActorRotation().RotateVector(GetPivotOffset()) + FVector(0.f, 0.f, HalfSize.Z);

	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, Center, GetActorQuat(), FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeBox(HalfSize), FCollisionQueryParams(SCENE_QUERY_STAT(BuildingShock), false, this));

	TSet<AActor*> Shocked;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AEnemyBase* Enemy = Cast<AEnemyBase>(Overlap.GetActor());
		if (!Enemy || Enemy->IsDead() || Shocked.Contains(Enemy))
		{
			continue;
		}
		Shocked.Add(Enemy);
		if (UStatsComponent* EnemyStats = Enemy->GetStatsComponent(); EnemyStats && EnemyStats->CanBeDamagedBy(ECombatTeam::Player))
		{
			FDamageInfo Damage;
			Damage.Amount = DamagePerSecond * ShockIntervalSeconds;
			Damage.DamageInstigator = this;
			Damage.SourceTag = GetBuildingTag();
			EnemyStats->ApplyDamage(Damage);
		}
	}
	UE_LOG(LogTest1, Verbose, TEXT("%s shocked %d enemies."), *GetName(), Shocked.Num());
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

TArray<FResourceCost> ABuildingBase::GetRefundCosts() const
{
	const FBuildingRow* Data = GetBuildingData();
	return Data ? Data->Costs : TArray<FResourceCost>();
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
	if (HasAuthority())
	{
		Destroy();
	}
}
