#include "Building/PowerVisuals.h"

#include "Components/MaterialBillboardComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace
{
	const TCHAR* PowerRingMeshPath = TEXT("/Game/Art/Meshes/SM_PowerRing.SM_PowerRing");   // 100 cm radius, flat
	const TCHAR* PowerSparkMaterialPath = TEXT("/Game/Art/Materials/MI_FX_PowerSpark.MI_FX_PowerSpark");
	constexpr float RingMeshRadiusCm = 100.f;
	constexpr float RingHeightCm = 3.f;
	constexpr float SparkSizeCm = 14.f;
}

UStaticMeshComponent* Test1Power::MakeRangeRing(AActor& Owner, float RadiusCm)
{
	UStaticMesh* RingMesh = LoadObject<UStaticMesh>(nullptr, PowerRingMeshPath);
	if (!RingMesh || !Owner.GetRootComponent())
	{
		return nullptr;
	}
	UStaticMeshComponent* Ring = NewObject<UStaticMeshComponent>(&Owner);
	Ring->SetStaticMesh(RingMesh);
	Ring->SetupAttachment(Owner.GetRootComponent());
	// World scale and rotation: the ring stays round and flat whatever the building's scale or yaw.
	Ring->SetUsingAbsoluteScale(true);
	Ring->SetUsingAbsoluteRotation(true);
	Ring->SetWorldScale3D(FVector(RadiusCm / RingMeshRadiusCm, RadiusCm / RingMeshRadiusCm, 1.f));
	Ring->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ring->SetCanEverAffectNavigation(false);
	Ring->SetCastShadow(false);
	Ring->SetVisibility(false);
	Ring->RegisterComponent();
	// The root sits at the building's floor center (meshes are built from their base).
	Ring->SetWorldLocation(Owner.GetActorLocation() + FVector(0.f, 0.f, RingHeightCm));
	return Ring;
}

UMaterialBillboardComponent* Test1Power::MakeSpark(AActor& Owner, const FVector& RelativeLocation)
{
	UMaterialInterface* SparkMaterial = LoadObject<UMaterialInterface>(nullptr, PowerSparkMaterialPath);
	if (!SparkMaterial || !Owner.GetRootComponent())
	{
		return nullptr;
	}
	UMaterialBillboardComponent* Spark = NewObject<UMaterialBillboardComponent>(&Owner);
	Spark->SetupAttachment(Owner.GetRootComponent());
	Spark->SetUsingAbsoluteScale(true);
	Spark->SetRelativeLocation(RelativeLocation);
	Spark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Spark->SetCastShadow(false);
	Spark->AddElement(SparkMaterial, nullptr, false, SparkSizeCm * 0.5f, SparkSizeCm * 0.5f, nullptr);   // half sizes
	Spark->SetVisibility(false);
	Spark->RegisterComponent();
	return Spark;
}
