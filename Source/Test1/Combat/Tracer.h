// Tracer.h
// ATracer: the visible bullet of a hitscan shot (player guns, gun turret). Damage is instant;
// this is only the look: a glowing streak flies from the muzzle to where the shot ended and
// disappears there. Mesh and speed come from Project Settings > Test1 > Effects.
// In co-op the server also shows it on every client (UNetRelayComponent).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Tracer.generated.h"

class UStaticMeshComponent;

UCLASS()
class TEST1_API ATracer : public AActor
{
	GENERATED_BODY()

public:
	ATracer();

	/** Spawns a tracer flying from Start to End. Does nothing if no tracer mesh is set. */
	static void Fire(UWorld& World, const FVector& Start, const FVector& End);

	virtual void Tick(float DeltaSeconds) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	FVector EndLocation = FVector::ZeroVector;
	float RemainingDistance = 0.f;
	float Speed = 0.f;
};
