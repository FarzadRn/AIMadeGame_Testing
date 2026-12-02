#include "Combat/LightningBolt.h"

#include "Common/NetRelayComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

namespace
{
	const TCHAR* BeamMeshPath = TEXT("/Game/Art/Meshes/SM_Beam.SM_Beam");   // 100 cm along +X, thin
	constexpr float BoltLifetime = 0.22f;
	constexpr float RejagInterval = 0.06f;
	constexpr int32 KinksPerLink = 5;          // jagged points between two targets
	constexpr float KinkOffsetFraction = 0.08f; // sideways jitter, share of the link length
	constexpr float MaxKinkOffset = 45.f;
	constexpr float BoltThickness = 1.6f;      // beam scale across
	constexpr float BoltFlashCandelas = 25.f;
}

ALightningBolt::ALightningBolt()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void ALightningBolt::Spawn(UWorld& World, const TArray<FVector>& InPoints, UMaterialInterface* Material, const FLinearColor& LightColor)
{
	UNetRelayComponent::ForEachRemoteClient(World, [&](UNetRelayComponent& Relay)
	{
		Relay.ClientShowLightning(TArray<FVector_NetQuantize>(InPoints), Material, LightColor);
	});

	UStaticMesh* BeamMesh = LoadObject<UStaticMesh>(nullptr, BeamMeshPath);
	if (!BeamMesh || InPoints.Num() < 2)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ALightningBolt* Bolt = World.SpawnActor<ALightningBolt>(ALightningBolt::StaticClass(), InPoints[0], FRotator::ZeroRotator, SpawnParams);
	if (!Bolt)
	{
		return;
	}
	Bolt->Points = InPoints;

	const int32 SegmentCount = (InPoints.Num() - 1) * (KinksPerLink + 1);
	for (int32 Index = 0; Index < SegmentCount; ++Index)
	{
		UStaticMeshComponent* Segment = NewObject<UStaticMeshComponent>(Bolt);
		Segment->SetStaticMesh(BeamMesh);
		if (Material)
		{
			Segment->SetMaterial(0, Material);
		}
		Segment->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Segment->SetCanEverAffectNavigation(false);
		Segment->SetCastShadow(false);
		Segment->SetupAttachment(Bolt->GetRootComponent());
		Segment->SetUsingAbsoluteLocation(true);
		Segment->SetUsingAbsoluteRotation(true);
		Segment->SetUsingAbsoluteScale(true);
		Segment->RegisterComponent();
		Bolt->Segments.Add(Segment);
	}

	// A flash at every target the bolt reached (not the staff).
	for (int32 Index = 1; Index < InPoints.Num(); ++Index)
	{
		UPointLightComponent* Flash = NewObject<UPointLightComponent>(Bolt);
		Flash->SetupAttachment(Bolt->GetRootComponent());
		Flash->SetUsingAbsoluteLocation(true);
		Flash->SetIntensityUnits(ELightUnits::Candelas);
		Flash->SetIntensity(BoltFlashCandelas);
		Flash->SetAttenuationRadius(450.f);
		Flash->SetLightColor(LightColor);
		Flash->SetCastShadows(false);
		Flash->RegisterComponent();
		Flash->SetWorldLocation(InPoints[Index]);
		Bolt->Flashes.Add(Flash);
	}

	Bolt->Rejag();
	Bolt->SetLifeSpan(BoltLifetime);
}

void ALightningBolt::Rejag()
{
	TArray<FVector> Path;
	for (int32 Link = 0; Link + 1 < Points.Num(); ++Link)
	{
		const FVector From = Points[Link];
		const FVector To = Points[Link + 1];
		const float Offset = FMath::Min(MaxKinkOffset, FVector::Dist(From, To) * KinkOffsetFraction);
		Path.Add(From);
		for (int32 Kink = 1; Kink <= KinksPerLink; ++Kink)
		{
			Path.Add(FMath::Lerp(From, To, Kink / (KinksPerLink + 1.f)) + FMath::VRand() * Offset);
		}
	}
	Path.Add(Points.Last());

	for (int32 Index = 0; Index < Segments.Num() && Index + 1 < Path.Num(); ++Index)
	{
		const FVector Delta = Path[Index + 1] - Path[Index];
		Segments[Index]->SetWorldLocationAndRotation(Path[Index], Delta.Rotation());
		Segments[Index]->SetWorldScale3D(FVector(Delta.Size() / 100.f, BoltThickness, BoltThickness));
	}
	NextRejagAge = Age + RejagInterval;
}

void ALightningBolt::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Age += DeltaSeconds;
	if (Age >= NextRejagAge)
	{
		Rejag();
	}
	const float Fade = FMath::Max(0.f, 1.f - Age / BoltLifetime);
	for (UPointLightComponent* Flash : Flashes)
	{
		Flash->SetIntensity(BoltFlashCandelas * Fade);
	}
}
