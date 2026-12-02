// LightningBolt.h
// ALightningBolt: the short-lived visual of a chain lightning cast (see Docs/GDD.md, Phase 2).
// Draws a jagged bolt through a list of points (staff tip -> first enemy -> next enemy ...), made
// of thin SM_Beam segments, re-jagged a few times while it lives, with a flash of light at each
// target. Visual only: the damage is dealt by USpellCasterComponent. In co-op the server also
// shows it on every client (UNetRelayComponent).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LightningBolt.generated.h"

class UMaterialInterface;
class UPointLightComponent;
class UStaticMeshComponent;

UCLASS()
class TEST1_API ALightningBolt : public AActor
{
	GENERATED_BODY()

public:
	ALightningBolt();

	static void Spawn(UWorld& World, const TArray<FVector>& Points, UMaterialInterface* Material, const FLinearColor& LightColor);

	virtual void Tick(float DeltaSeconds) override;

private:
	/** Places the beam segments along a new random jagged path through Points. */
	void Rejag();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Segments;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPointLightComponent>> Flashes;

	TArray<FVector> Points;
	float Age = 0.f;
	float NextRejagAge = 0.f;
};
