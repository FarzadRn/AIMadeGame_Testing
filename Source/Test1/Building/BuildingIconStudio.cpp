#include "Building/BuildingIconStudio.h"

#include "Building/BuildingBase.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "TimerManager.h"

namespace
{
	constexpr int32 IconResolution = 128;
	constexpr float CaptureFieldOfView = 30.f;
	/** Three-quarter view from above, so the shape reads. */
	const FVector ViewDirection = FVector(-1.f, -1.f, 0.9f).GetSafeNormal();
	/** Far from the level; the show-only list keeps everything else out of the shot anyway. */
	const FVector StudioLocation(0.f, 0.f, 500000.f);
	constexpr float StudioLifeSeconds = 1.f;
}

ABuildingIconStudio::ABuildingIconStudio()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCanEverAffectNavigation(false);
	Mesh->SetCastShadow(false);

	SceneCapture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("SceneCapture"));
	SceneCapture->SetupAttachment(Mesh);
	SceneCapture->SetUsingAbsoluteScale(true);
	SceneCapture->bCaptureEveryFrame = false;
	SceneCapture->bCaptureOnMovement = false;
	SceneCapture->CaptureSource = ESceneCaptureSource::SCS_BaseColor;
	SceneCapture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	SceneCapture->FOVAngle = CaptureFieldOfView;
}

UTextureRenderTarget2D* ABuildingIconStudio::RenderIcon(UWorld& World, const ABuildingBase& BuildingDefaults)
{
	const UStaticMeshComponent* SourceMesh = BuildingDefaults.GetMeshComponent();
	UStaticMesh* StaticMesh = SourceMesh->GetStaticMesh();
	if (!StaticMesh)
	{
		return nullptr;
	}

	UTextureRenderTarget2D* Icon = UKismetRenderingLibrary::CreateRenderTarget2D(&World, IconResolution, IconResolution, RTF_RGBA8);
	ABuildingIconStudio* Studio = World.SpawnActor<ABuildingIconStudio>(StudioLocation, FRotator::ZeroRotator);
	if (!Icon || !Studio)
	{
		return nullptr;
	}

	Studio->Mesh->SetStaticMesh(StaticMesh);
	Studio->Mesh->SetRelativeScale3D(SourceMesh->GetRelativeScale3D());
	for (int32 SlotIndex = 0; SlotIndex < SourceMesh->GetNumMaterials(); ++SlotIndex)
	{
		Studio->Mesh->SetMaterial(SlotIndex, SourceMesh->GetMaterial(SlotIndex));
	}

	// Frame the whole mesh: back off until its bounding sphere fits the view.
	const FBoxSphereBounds Bounds = Studio->Mesh->CalcBounds(Studio->Mesh->GetComponentTransform());
	const float Distance = Bounds.SphereRadius / FMath::Sin(FMath::DegreesToRadians(CaptureFieldOfView * 0.5f));
	const FVector CameraLocation = Bounds.Origin + ViewDirection * Distance;
	Studio->SceneCapture->SetWorldLocationAndRotation(CameraLocation, (-ViewDirection).Rotation());
	Studio->SceneCapture->TextureTarget = Icon;
	Studio->SceneCapture->ShowOnlyComponents.Add(Studio->Mesh);

	// Next tick, so the renderer knows about the new mesh.
	Studio->GetWorldTimerManager().SetTimerForNextTick(Studio, &ABuildingIconStudio::Capture);
	Studio->SetLifeSpan(StudioLifeSeconds);
	return Icon;
}

void ABuildingIconStudio::Capture()
{
	SceneCapture->CaptureScene();
}
