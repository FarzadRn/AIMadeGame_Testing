#include "Building/BuildingIconStudio.h"

#include "Test1.h"
#include "Building/BuildingBase.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Texture2D.h"
#include "TextureResource.h"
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

UTexture2D* ABuildingIconStudio::RenderIcon(UWorld& World, const ABuildingBase& BuildingDefaults)
{
	const UStaticMeshComponent* SourceMesh = BuildingDefaults.GetMeshComponent();
	UStaticMesh* StaticMesh = SourceMesh->GetStaticMesh();
	if (!StaticMesh)
	{
		return nullptr;
	}

	UTextureRenderTarget2D* RenderTarget = UKismetRenderingLibrary::CreateRenderTarget2D(&World, IconResolution, IconResolution, RTF_RGBA8);
	UTexture2D* NewIcon = UTexture2D::CreateTransient(IconResolution, IconResolution, PF_B8G8R8A8);
	ABuildingIconStudio* Studio = World.SpawnActor<ABuildingIconStudio>(StudioLocation, FRotator::ZeroRotator);
	if (!RenderTarget || !NewIcon || !Studio)
	{
		return nullptr;
	}

	// The capture holds plain linear color values.
	NewIcon->SRGB = false;
	NewIcon->UpdateResource();
	Studio->Icon = NewIcon;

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
	Studio->SceneCapture->TextureTarget = RenderTarget;
	Studio->SceneCapture->ShowOnlyComponents.Add(Studio->Mesh);

	// Next tick, so the renderer knows about the new mesh.
	Studio->GetWorldTimerManager().SetTimerForNextTick(Studio, &ABuildingIconStudio::CaptureIntoIcon);
	Studio->SetLifeSpan(StudioLifeSeconds);
	return NewIcon;
}

void ABuildingIconStudio::CaptureIntoIcon()
{
	SceneCapture->CaptureScene();

	FTextureRenderTargetResource* RenderTargetResource = SceneCapture->TextureTarget->GameThread_GetRenderTargetResource();
	TArray<FColor> Pixels;
	if (!RenderTargetResource || !RenderTargetResource->ReadPixels(Pixels) || Pixels.Num() != IconResolution * IconResolution)
	{
		UE_LOG(LogTest1, Warning, TEXT("Building icon: could not read the capture of %s."), *GetNameSafe(Mesh->GetStaticMesh()));
		return;
	}

	// A base color capture leaves alpha at 0 everywhere, which would draw as fully transparent.
	// Everything the mesh covers becomes opaque; the black background stays transparent.
	int32 CoveredPixels = 0;
	for (FColor& Pixel : Pixels)
	{
		const bool bCovered = Pixel.R > 0 || Pixel.G > 0 || Pixel.B > 0;
		Pixel.A = bCovered ? 255 : 0;
		CoveredPixels += bCovered ? 1 : 0;
	}
	if (CoveredPixels == 0)
	{
		UE_LOG(LogTest1, Warning, TEXT("Building icon: the capture of %s came out empty."), *GetNameSafe(Mesh->GetStaticMesh()));
	}

	FTexture2DMipMap& TopMip = Icon->GetPlatformData()->Mips[0];
	void* MipData = TopMip.BulkData.Lock(LOCK_READ_WRITE);
	FMemory::Memcpy(MipData, Pixels.GetData(), Pixels.Num() * sizeof(FColor));
	TopMip.BulkData.Unlock();
	Icon->UpdateResource();
}
