#include "Building/BuildComponent.h"

#include "Common/FeedbackSubsystem.h"
#include "Test1.h"
#include "Building/BuildPreviewActor.h"
#include "Building/BuildingBase.h"
#include "Building/BuildingIconStudio.h"
#include "Building/BuildingTypes.h"
#include "Building/PowerSubsystem.h"
#include "Common/Test1Settings.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DataTable.h"
#include "Engine/OverlapResult.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameplayTagAssetInterface.h"
#include "Resources/LoosePickup.h"
#include "Resources/ResourcesComponent.h"
#include "Stats/StatsComponent.h"

namespace
{
	const FLinearColor ValidPreviewColor(0.1f, 1.f, 0.2f);
	const FLinearColor InvalidPreviewColor(1.f, 0.08f, 0.05f);

	constexpr float FloorSearchUpCm = 200.f;
	constexpr float FloorSearchDownCm = 500.f;
	/** Actor tag on level pieces you can stand on but not build on. */
	const FName NoBuildActorTag(TEXT("NoBuild"));
	/** The overlap test floats this far above the floor and stays this far inside the footprint. */
	constexpr float FootprintLiftCm = 5.f;
	constexpr float FootprintInsetCm = 2.f;

	/** Even cell counts center on a grid line, odd ones on a cell's middle, so edges sit on grid lines. */
	double SnapToGrid(double Value, int32 CellCount, double CellSize)
	{
		return CellCount % 2 == 0
			? FMath::RoundToDouble(Value / CellSize) * CellSize
			: (FMath::FloorToDouble(Value / CellSize) + 0.5) * CellSize;
	}
}

UBuildComponent::UBuildComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UBuildComponent::BeginPlay()
{
	Super::BeginPlay();
	FindAvailableBuildings();
}

void UBuildComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (PreviewActor)
	{
		PreviewActor->Destroy();
	}
	Super::EndPlay(EndPlayReason);
}

void UBuildComponent::FindAvailableBuildings()
{
	BuildingTable = UTest1Settings::Get().BuildingTable.LoadSynchronous();
	if (!BuildingTable)
	{
		UE_LOG(LogTest1, Warning, TEXT("No building table found (Project Settings > Test1); nothing can be built."));
		return;
	}

	const IGameplayTagAssetInterface* TagOwner = Cast<IGameplayTagAssetInterface>(GetOwner());
	for (const FName& RowName : BuildingTable->GetRowNames())
	{
		const FBuildingRow* Row = BuildingTable->FindRow<FBuildingRow>(RowName, TEXT("FindAvailableBuildings"));
		if (!Row || !Row->BuildingClass || !TagOwner || !TagOwner->HasMatchingGameplayTag(Row->BuildingTag))
		{
			continue;
		}

		AvailableRows.Add(RowName);
		if (Icons.Contains(RowName))
		{
			continue;
		}
		if (Row->IconOverride)
		{
			Icons.Add(RowName, Row->IconOverride);
		}
		else if (UTexture2D* GeneratedIcon = ABuildingIconStudio::RenderIcon(*GetWorld(), *Row->BuildingClass.GetDefaultObject()))
		{
			Icons.Add(RowName, GeneratedIcon);
		}
	}
}

void UBuildComponent::RefreshAvailableBuildings()
{
	AvailableRows.Reset();
	FindAvailableBuildings();
	SelectedIndex = AvailableRows.IsEmpty() ? 0 : FMath::Min(SelectedIndex, AvailableRows.Num() - 1);
	if (bInBuildMode)
	{
		ApplySelectionToPreview();
	}
	OnBuildSelectionChanged.Broadcast();
}

// --- Selection ---

FName UBuildComponent::GetRowNameAt(int32 Offset) const
{
	if (AvailableRows.IsEmpty())
	{
		return NAME_None;
	}
	const int32 Count = AvailableRows.Num();
	return AvailableRows[((SelectedIndex + Offset) % Count + Count) % Count];
}

const FBuildingRow* UBuildComponent::GetBuildingAt(int32 Offset) const
{
	const FName RowName = GetRowNameAt(Offset);
	return RowName.IsNone() ? nullptr : BuildingTable->FindRow<FBuildingRow>(RowName, TEXT("GetBuildingAt"));
}

UTexture* UBuildComponent::GetIconAt(int32 Offset) const
{
	const TObjectPtr<UTexture>* Icon = Icons.Find(GetRowNameAt(Offset));
	return Icon ? Icon->Get() : nullptr;
}

const ABuildingBase* UBuildComponent::GetSelectedDefaults() const
{
	const FBuildingRow* Row = GetBuildingAt(0);
	return Row && Row->BuildingClass ? Row->BuildingClass.GetDefaultObject() : nullptr;
}

UResourcesComponent* UBuildComponent::GetOwnerResources() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UResourcesComponent>() : nullptr;
}

void UBuildComponent::CycleSelection(int32 Direction)
{
	if (!bInBuildMode || AvailableRows.IsEmpty())
	{
		return;
	}
	const int32 Count = AvailableRows.Num();
	SelectedIndex = ((SelectedIndex + Direction) % Count + Count) % Count;
	ApplySelectionToPreview();
	OnBuildSelectionChanged.Broadcast();
}

void UBuildComponent::RotatePreview()
{
	if (bInBuildMode)
	{
		YawSteps = (YawSteps + 1) % 4;
	}
}

// --- Build mode ---

bool UBuildComponent::EnterBuildMode()
{
	if (bInBuildMode)
	{
		return true;
	}
	if (AvailableRows.IsEmpty())
	{
		return false;
	}

	if (!PreviewActor)
	{
		PreviewActor = GetWorld()->SpawnActor<ABuildPreviewActor>();
	}
	bInBuildMode = true;
	ApplySelectionToPreview();
	if (UPowerSubsystem* Power = UPowerSubsystem::Get(this))
	{
		Power->SetRingsVisible(true);
	}
	SetComponentTickEnabled(true);
	OnBuildModeChanged.Broadcast(true);
	return true;
}

void UBuildComponent::ExitBuildMode()
{
	if (!bInBuildMode)
	{
		return;
	}
	bInBuildMode = false;
	bPlacementValid = false;
	SetComponentTickEnabled(false);
	if (PreviewActor)
	{
		PreviewActor->SetActorHiddenInGame(true);
	}
	if (UPowerSubsystem* Power = UPowerSubsystem::Get(this))
	{
		Power->SetRingsVisible(false);
	}
	OnBuildModeChanged.Broadcast(false);
}

void UBuildComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	UpdatePreview();
}

void UBuildComponent::ApplySelectionToPreview()
{
	const ABuildingBase* Defaults = GetSelectedDefaults();
	if (PreviewActor && Defaults)
	{
		const UStaticMeshComponent* SourceMesh = Defaults->GetMeshComponent();
		PreviewActor->SetPreviewMesh(SourceMesh->GetStaticMesh(), SourceMesh->GetRelativeScale3D());
		PreviewActor->SetRangeRing(Defaults->GetPreviewRingRadius());
	}
}

void UBuildComponent::UpdatePreview()
{
	bPlacementValid = false;

	const FBuildingRow* Row = GetBuildingAt(0);
	const ABuildingBase* Defaults = GetSelectedDefaults();
	if (!Row || !Defaults || !PreviewActor)
	{
		return;
	}

	FVector FloorNormal;
	if (!FindFloorSpot(*Row, PlacementFloorCenter, FloorNormal))
	{
		PreviewActor->SetActorHiddenInGame(true);
		return;
	}

	bPlacementValid = CheckSpot(*Row, YawSteps, PlacementFloorCenter, FloorNormal, PlacementTransform);
	PreviewActor->SetActorHiddenInGame(false);
	PreviewActor->SetActorLocationAndRotation(PlacementTransform.GetLocation(), PlacementTransform.GetRotation());
	PreviewActor->SetPreviewColor(bPlacementValid ? ValidPreviewColor : InvalidPreviewColor);
}

bool UBuildComponent::CheckSpot(const FBuildingRow& Row, int32 Rotation, const FVector& FloorCenter, const FVector& FloorNormal,
	FTransform& OutTransform) const
{
	const ABuildingBase* Defaults = Row.BuildingClass ? Row.BuildingClass.GetDefaultObject() : nullptr;
	if (!Defaults)
	{
		return false;
	}
	const FRotator Rotator(0.f, Rotation * 90.f, 0.f);
	OutTransform = FTransform(Rotator, FloorCenter + Rotator.RotateVector(Defaults->GetPivotOffset()));

	const float SlopeDegrees = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FloorNormal.GetSafeNormal().Z, -1.0, 1.0)));
	const UPowerSubsystem* Power = UPowerSubsystem::Get(this);
	const bool bPowerOk = !Row.bNeedsPower || (Power && Power->IsPowered(FloorCenter));
	return SlopeDegrees <= MaxSlopeDegrees
		&& bPowerOk
		&& CanAfford(Row)
		&& IsFootprintClear(Row, *Defaults, Rotation, FloorCenter, SlopeDegrees);
}

FIntPoint UBuildComponent::GetRotatedFootprint(const FBuildingRow& Row, int32 Rotation) const
{
	const ABuildingBase* Defaults = Row.BuildingClass ? Row.BuildingClass.GetDefaultObject() : nullptr;
	const FIntPoint LocalFootprint = Defaults ? Defaults->GetLocalFootprint(Row) : Row.Footprint;
	return Rotation % 2 == 0 ? LocalFootprint : FIntPoint(LocalFootprint.Y, LocalFootprint.X);
}

bool UBuildComponent::FindFloorSpot(const FBuildingRow& Row, FVector& OutFloorCenter, FVector& OutFloorNormal) const
{
	const AActor* Owner = GetOwner();
	FVector EyeLocation;
	FRotator EyeRotation;
	Owner->GetActorEyesViewPoint(EyeLocation, EyeRotation);

	// Only level geometry: the aim passes through pawns, buildings and pickups to the floor behind them.
	const FCollisionObjectQueryParams FloorQuery(ECC_WorldStatic);
	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(BuildPlacement), false, Owner);

	FHitResult AimHit;
	const FVector AimEnd = EyeLocation + EyeRotation.Vector() * BuildRangeCm;
	const bool bAimHit = GetWorld()->LineTraceSingleByObjectType(AimHit, EyeLocation, AimEnd, FloorQuery, QueryParams);
	const FVector AimPoint = bAimHit ? AimHit.ImpactPoint : AimEnd;

	const FIntPoint Cells = GetRotatedFootprint(Row, YawSteps);
	const double CellSize = UTest1Settings::Get().BuildGridCellCm;
	const FVector SnappedPoint(SnapToGrid(AimPoint.X, Cells.X, CellSize), SnapToGrid(AimPoint.Y, Cells.Y, CellSize), AimPoint.Z);
	return TraceFloorAt(SnappedPoint, OutFloorCenter, OutFloorNormal);
}

bool UBuildComponent::TraceFloorAt(const FVector& Point, FVector& OutFloorCenter, FVector& OutFloorNormal) const
{
	const FCollisionObjectQueryParams FloorQuery(ECC_WorldStatic);
	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(BuildFloor), false, GetOwner());
	FHitResult FloorHit;
	const FVector TraceStart = Point + FVector(0.f, 0.f, FloorSearchUpCm);
	const FVector TraceEnd = Point - FVector(0.f, 0.f, FloorSearchDownCm);
	if (!GetWorld()->LineTraceSingleByObjectType(FloorHit, TraceStart, TraceEnd, FloorQuery, QueryParams))
	{
		return false;
	}

	OutFloorCenter = FloorHit.ImpactPoint;
	OutFloorNormal = FloorHit.ImpactNormal;

	// Only real floor counts: not things with health (the Core, resource nodes) and not level pieces
	// tagged NoBuild (ruins, rubble, ledges, ramps; see Docs/GDD.md, Levels).
	const AActor* FloorActor = FloorHit.GetActor();
	if (FloorActor && (FloorActor->FindComponentByClass<UStatsComponent>() || FloorActor->ActorHasTag(NoBuildActorTag)))
	{
		OutFloorNormal = FVector::ForwardVector;
	}
	return true;
}

bool UBuildComponent::IsFootprintClear(const FBuildingRow& Row, const ABuildingBase& Defaults, int32 Rotation, const FVector& FloorCenter, float SlopeDegrees) const
{
	const FIntPoint Cells = GetRotatedFootprint(Row, Rotation);
	const float CellSize = UTest1Settings::Get().BuildGridCellCm;
	const float HalfX = Cells.X * CellSize * 0.5f - FootprintInsetCm;
	const float HalfY = Cells.Y * CellSize * 0.5f - FootprintInsetCm;
	const float HalfHeight = FMath::Max(Defaults.GetMeshHeight() * 0.5f, 10.f);

	// Lift above sloped floor, so the floor itself doesn't count as an overlap.
	const float Lift = FootprintLiftCm + FMath::Max(HalfX, HalfY) * FMath::Tan(FMath::DegreesToRadians(SlopeDegrees));
	const FVector BoxCenter = FloorCenter + FVector(0.f, 0.f, Lift + HalfHeight);

	FCollisionObjectQueryParams ObjectQuery;
	ObjectQuery.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectQuery.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjectQuery.AddObjectTypesToQuery(ECC_Pawn);

	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByObjectType(Overlaps, BoxCenter, FQuat::Identity, ObjectQuery,
		FCollisionShape::MakeBox(FVector(HalfX, HalfY, HalfHeight)), FCollisionQueryParams(SCENE_QUERY_STAT(BuildFootprint), false));

	for (const FOverlapResult& Overlap : Overlaps)
	{
		const AActor* OverlappedActor = Overlap.GetActor();
		// Loose pickups are small and don't block building.
		if (OverlappedActor && !OverlappedActor->IsA<ALoosePickup>())
		{
			return false;
		}
	}
	return true;
}

bool UBuildComponent::CanAfford(const FBuildingRow& Row) const
{
	const UResourcesComponent* Resources = GetOwnerResources();
	return Resources && Resources->CanAfford(Row.Costs);
}

// --- Placing and removing ---

void UBuildComponent::TryPlaceSelected()
{
	if (!bInBuildMode || !bPlacementValid)
	{
		return;
	}
	if (GetOwnerRole() == ROLE_Authority)
	{
		PlaceBuilding(GetRowNameAt(0), PlacementFloorCenter, YawSteps);
	}
	else
	{
		ServerPlaceBuilding(GetRowNameAt(0), PlacementFloorCenter, static_cast<uint8>(YawSteps));
	}
}

void UBuildComponent::ServerPlaceBuilding_Implementation(FName RowName, FVector_NetQuantize FloorCenter, uint8 Rotation)
{
	PlaceBuilding(RowName, FloorCenter, Rotation % 4);
}

void UBuildComponent::PlaceBuilding(FName RowName, const FVector& FloorCenter, int32 Rotation)
{
	// Everything is checked again here: a client only proposes the spot.
	constexpr float ReachSlackCm = 300.f;   // the footprint's size and the client being slightly ahead
	const FBuildingRow* Row = BuildingTable ? BuildingTable->FindRow<FBuildingRow>(RowName, TEXT("PlaceBuilding"), false) : nullptr;
	const IGameplayTagAssetInterface* TagOwner = Cast<IGameplayTagAssetInterface>(GetOwner());
	UResourcesComponent* Resources = GetOwnerResources();
	if (!Row || !Row->BuildingClass || !TagOwner || !TagOwner->HasMatchingGameplayTag(Row->BuildingTag) || !Resources
		|| FVector::Dist(FloorCenter, GetOwner()->GetActorLocation()) > BuildRangeCm + ReachSlackCm)
	{
		return;
	}

	FVector CheckedFloorCenter;
	FVector FloorNormal;
	FTransform Transform;
	if (!TraceFloorAt(FloorCenter, CheckedFloorCenter, FloorNormal)
		|| !CheckSpot(*Row, Rotation, CheckedFloorCenter, FloorNormal, Transform)
		|| !Resources->SpendAll(Row->Costs))
	{
		UE_LOG(LogTest1, Log, TEXT("%s: can't place %s there."), *GetNameSafe(GetOwner()), *RowName.ToString());
		return;
	}

	FDataTableRowHandle RowHandle;
	RowHandle.DataTable = BuildingTable;
	RowHandle.RowName = RowName;

	ABuildingBase* Building = GetWorld()->SpawnActorDeferred<ABuildingBase>(Row->BuildingClass, Transform, GetOwner(), Cast<APawn>(GetOwner()),
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (Building)
	{
		Building->SetBuildingRow(RowHandle);
		Building->FinishSpawning(Transform);
		UE_LOG(LogTest1, Log, TEXT("%s placed %s."), *GetNameSafe(GetOwner()), *Building->GetName());
		if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
		{
			Feedback->PlaySound(ETest1Sound::BuildingPlaced, Transform.GetLocation(), true);
		}
	}
}

void UBuildComponent::RemoveAimedBuilding()
{
	const AActor* Owner = GetOwner();
	FVector EyeLocation;
	FRotator EyeRotation;
	Owner->GetActorEyesViewPoint(EyeLocation, EyeRotation);

	FHitResult Hit;
	const FVector TraceEnd = EyeLocation + EyeRotation.Vector() * BuildRangeCm;
	const FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(BuildRemove), false, Owner);
	if (!GetWorld()->LineTraceSingleByChannel(Hit, EyeLocation, TraceEnd, ECC_Visibility, QueryParams))
	{
		return;
	}

	ABuildingBase* Building = Cast<ABuildingBase>(Hit.GetActor());
	if (!Building)
	{
		return;
	}
	if (GetOwnerRole() == ROLE_Authority)
	{
		RemoveBuilding(Building);
	}
	else
	{
		ServerRemoveBuilding(Building);
	}
}

void UBuildComponent::ServerRemoveBuilding_Implementation(ABuildingBase* Building)
{
	RemoveBuilding(Building);
}

void UBuildComponent::RemoveBuilding(ABuildingBase* Building)
{
	constexpr float ReachSlackCm = 300.f;
	if (!IsValid(Building) || FVector::Dist(Building->GetActorLocation(), GetOwner()->GetActorLocation()) > BuildRangeCm + ReachSlackCm)
	{
		return;
	}

	if (UResourcesComponent* Resources = GetOwnerResources())
	{
		// Total per resource first, so rounding down happens once per resource.
		TMap<FGameplayTag, int32> SpentPerResource;
		for (const FResourceCost& Cost : Building->GetRefundCosts())
		{
			SpentPerResource.FindOrAdd(Cost.ResourceTag) += Cost.Amount;
		}
		for (const TPair<FGameplayTag, int32>& Spent : SpentPerResource)
		{
			Resources->AddResource(Spent.Key, FMath::FloorToFloat(Spent.Value * RemoveRefundFraction));
		}
	}
	Building->Destroy();
}
