// PowerVisuals.h
// Shared look of power (see Docs/GDD.md, Phase 3 Power): the blue color, the radius ring on the
// floor (generators and the generator build preview) and the small spark on powered buildings.
// Assets come from Scripts/build_power.py.

#pragma once

#include "CoreMinimal.h"

class AActor;
class UMaterialBillboardComponent;
class UStaticMeshComponent;

namespace Test1Power
{
	inline const FLinearColor PowerColor(0.35f, 0.6f, 1.f);

	/** Flat ring of RadiusCm around Owner's root, just above the floor, hidden until shown. */
	UStaticMeshComponent* MakeRangeRing(AActor& Owner, float RadiusCm);

	/** Small soft blue spark sprite at RelativeLocation, hidden until shown. */
	UMaterialBillboardComponent* MakeSpark(AActor& Owner, const FVector& RelativeLocation);
}
