#include "Building/BuildPreviewActor.h"

#include "Test1.h"
#include "Building/PowerVisuals.h"
#include "Common/Test1Settings.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	const FName PreviewColorParameter(TEXT("Color"));
}

ABuildPreviewActor::ABuildPreviewActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);
}

void ABuildPreviewActor::SetPreviewMesh(UStaticMesh* StaticMesh, const FVector& Scale)
{
	Mesh->SetStaticMesh(StaticMesh);
	Mesh->SetRelativeScale3D(Scale);

	if (!PreviewMaterial)
	{
		UMaterialInterface* BaseMaterial = UTest1Settings::Get().BuildPreviewMaterial.LoadSynchronous();
		if (!BaseMaterial)
		{
			UE_LOG(LogTest1, Warning, TEXT("Build preview: M_BuildPreview not found (Project Settings > Test1)."));
			return;
		}
		PreviewMaterial = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	}

	for (int32 SlotIndex = 0; SlotIndex < Mesh->GetNumMaterials(); ++SlotIndex)
	{
		Mesh->SetMaterial(SlotIndex, PreviewMaterial);
	}
}

void ABuildPreviewActor::SetPreviewColor(const FLinearColor& Color)
{
	if (PreviewMaterial)
	{
		PreviewMaterial->SetVectorParameterValue(PreviewColorParameter, Color);
	}
}

void ABuildPreviewActor::SetRangeRing(float RadiusCm)
{
	if (RangeRing && !FMath::IsNearlyEqual(RadiusCm, RangeRingRadius))
	{
		RangeRing->DestroyComponent();
		RangeRing = nullptr;
	}
	RangeRingRadius = RadiusCm;
	if (RadiusCm <= 0.f)
	{
		return;
	}
	if (!RangeRing)
	{
		RangeRing = Test1Power::MakeRangeRing(*this, RadiusCm);
	}
	if (RangeRing)
	{
		RangeRing->SetVisibility(true);
	}
}
