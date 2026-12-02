// BuildPreviewActor.h
// ABuildPreviewActor: the translucent ghost shown in build mode. It has no collision and doesn't
// affect navigation. Uses M_BuildPreview (Project Settings > Test1) on every material slot.
// Power generators also show their radius ring around it.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BuildPreviewActor.generated.h"

class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS(NotBlueprintable)
class TEST1_API ABuildPreviewActor : public AActor
{
	GENERATED_BODY()

public:
	ABuildPreviewActor();

	void SetPreviewMesh(UStaticMesh* StaticMesh, const FVector& Scale);
	void SetPreviewColor(const FLinearColor& Color);

	/** Shows a flat ring of RadiusCm around the preview (power generators). 0 hides it. */
	void SetRangeRing(float RadiusCm);

private:
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PreviewMaterial;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> RangeRing;

	float RangeRingRadius = 0.f;
};
