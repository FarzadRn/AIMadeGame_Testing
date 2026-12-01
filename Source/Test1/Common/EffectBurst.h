// EffectBurst.h
// AEffectBurst: a short code-driven particle burst (no Niagara yet): a few small glowing or dusty
// pieces fly out from a point, fall or rise, shrink and disappear. Spawned by UFeedbackSubsystem.
// Pieces use /Game/Art/Meshes/SM_Particle with the preset's /Game/Art/Materials/MI_FX_* material.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Common/FeedbackSubsystem.h"
#include "EffectBurst.generated.h"

class UStaticMeshComponent;

UCLASS()
class TEST1_API AEffectBurst : public AActor
{
	GENERATED_BODY()

public:
	AEffectBurst();

	static void Spawn(UWorld& World, ETest1Effect Effect, const FVector& Location, const FVector& Direction);

	virtual void Tick(float DeltaSeconds) override;

private:
	struct FPiece
	{
		UStaticMeshComponent* Mesh = nullptr;   // kept alive by PieceComponents
		FVector Velocity;
		float StartScale = 1.f;
	};

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> PieceComponents;

	TArray<FPiece> Pieces;
	float Gravity = 0.f;
	float Lifetime = 0.5f;
	float Age = 0.f;
	bool bGrow = false;
};
