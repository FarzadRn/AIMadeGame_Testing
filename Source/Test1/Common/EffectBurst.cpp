#include "Common/EffectBurst.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"

namespace
{
	const TCHAR* ParticleMeshPath = TEXT("/Game/Art/Meshes/SM_Particle.SM_Particle");

	struct FBurstPreset
	{
		int32 Count;
		float MinSpeed;
		float MaxSpeed;
		float ConeHalfAngleDegrees;
		float Gravity;          // cm/s^2, negative falls
		float Lifetime;         // seconds
		float Scale;            // of the 10 cm particle mesh
		bool bGrow;             // puffs grow, sparks shrink
		const TCHAR* Material;
	};

	FBurstPreset GetPreset(ETest1Effect Effect)
	{
		switch (Effect)
		{
		case ETest1Effect::HitSparks:     return {7, 250.f, 520.f, 60.f, -980.f, 0.35f, 0.4f, false, TEXT("/Game/Art/Materials/MI_FX_Spark.MI_FX_Spark")};
		case ETest1Effect::DeathPuff:     return {10, 60.f, 170.f, 80.f, 60.f, 0.8f, 2.0f, true, TEXT("/Game/Art/Materials/MI_FX_Dust.MI_FX_Dust")};
		case ETest1Effect::BuildingDust:  return {6, 150.f, 300.f, 70.f, -980.f, 0.5f, 0.9f, false, TEXT("/Game/Art/Materials/MI_FX_Dust.MI_FX_Dust")};
		case ETest1Effect::HarvestSparks: return {8, 200.f, 420.f, 55.f, -600.f, 0.4f, 0.45f, false, TEXT("/Game/Art/Materials/MI_FX_Harvest.MI_FX_Harvest")};
		case ETest1Effect::Explosion:     return {18, 300.f, 900.f, 180.f, -600.f, 0.6f, 0.8f, false, TEXT("/Game/Art/Materials/MI_FX_Spark.MI_FX_Spark")};
		case ETest1Effect::HealSparkle:  return {10, 80.f, 200.f, 50.f, 250.f, 0.6f, 0.3f, false, TEXT("/Game/Art/Materials/MI_FX_Heal.MI_FX_Heal")};
		case ETest1Effect::LightningSparks: return {9, 300.f, 650.f, 180.f, -400.f, 0.3f, 0.35f, false, TEXT("/Game/Art/Materials/MI_FX_Lightning.MI_FX_Lightning")};
		case ETest1Effect::ManaSparkle:  return {10, 80.f, 200.f, 50.f, 250.f, 0.6f, 0.3f, false, TEXT("/Game/Art/Materials/MI_FX_Mana.MI_FX_Mana")};
		}
		return {0, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, false, TEXT("")};
	}
}

AEffectBurst::AEffectBurst()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AEffectBurst::Spawn(UWorld& World, ETest1Effect Effect, const FVector& Location, const FVector& Direction)
{
	const FBurstPreset Preset = GetPreset(Effect);
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, ParticleMeshPath);
	UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Preset.Material);
	if (!Mesh || Preset.Count <= 0)
	{
		return;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AEffectBurst* Burst = World.SpawnActor<AEffectBurst>(AEffectBurst::StaticClass(), Location, FRotator::ZeroRotator, SpawnParams);
	if (!Burst)
	{
		return;
	}
	Burst->Gravity = Preset.Gravity;
	Burst->Lifetime = Preset.Lifetime;
	Burst->bGrow = Preset.bGrow;

	const FVector Aim = Direction.IsNearlyZero() ? FVector::UpVector : Direction.GetSafeNormal();
	for (int32 Index = 0; Index < Preset.Count; ++Index)
	{
		UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(Burst);
		Piece->SetStaticMesh(Mesh);
		if (Material)
		{
			Piece->SetMaterial(0, Material);
		}
		Piece->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Piece->SetCanEverAffectNavigation(false);
		Piece->SetCastShadow(false);
		Piece->SetupAttachment(Burst->GetRootComponent());
		Piece->RegisterComponent();
		const float StartScale = Preset.Scale * FMath::FRandRange(0.7f, 1.2f);
		Piece->SetRelativeScale3D(FVector(StartScale));
		Piece->SetRelativeRotation(FRotator(FMath::FRandRange(0.f, 360.f), FMath::FRandRange(0.f, 360.f), 0.f));

		const FVector Velocity = FMath::VRandCone(Aim, FMath::DegreesToRadians(Preset.ConeHalfAngleDegrees))
			* FMath::FRandRange(Preset.MinSpeed, Preset.MaxSpeed);
		Burst->PieceComponents.Add(Piece);
		Burst->Pieces.Add({Piece, Velocity, StartScale});
	}
}

void AEffectBurst::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Age += DeltaSeconds;
	if (Age >= Lifetime)
	{
		Destroy();
		return;
	}

	const float Progress = Age / Lifetime;
	const float ScaleFactor = bGrow ? (1.f + Progress) * (1.f - Progress * Progress) : 1.f - Progress;
	for (FPiece& Piece : Pieces)
	{
		Piece.Velocity.Z += Gravity * DeltaSeconds;
		Piece.Velocity *= 1.f - FMath::Min(1.f, 2.f * DeltaSeconds);   // a little air drag
		Piece.Mesh->AddRelativeLocation(Piece.Velocity * DeltaSeconds);
		Piece.Mesh->SetRelativeScale3D(FVector(FMath::Max(0.01f, Piece.StartScale * ScaleFactor)));
	}
}
