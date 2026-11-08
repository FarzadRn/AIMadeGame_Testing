// BuildPreviewActor.h
// ABuildPreviewActor: the translucent ghost shown in build mode. It has no collision and doesn't
// affect navigation. Uses M_BuildPreview (Project Settings > Test1) on every material slot.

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

private:
	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PreviewMaterial;
};
