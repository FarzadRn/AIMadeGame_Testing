// BuildingIconStudio.h
// ABuildingIconStudio: turns a building's mesh into a build window icon, with no assets needed.
// A short-lived actor that photographs one mesh (a single scene capture, nothing else in the shot),
// copies the picture into a texture with a transparent background, then removes itself.
// Base color capture: flat colors, no lighting, so the result doesn't depend on the level's lights.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BuildingIconStudio.generated.h"

class ABuildingBase;
class UStaticMeshComponent;
class USceneCaptureComponent2D;
class UTexture2D;
class UTextureRenderTarget2D;

UCLASS(NotBlueprintable)
class TEST1_API ABuildingIconStudio : public AActor
{
	GENERATED_BODY()

public:
	ABuildingIconStudio();

	/** Starts rendering an icon of this building and returns the texture it will fill. */
	static UTexture2D* RenderIcon(UWorld& World, const ABuildingBase& BuildingDefaults);

private:
	void CaptureIntoIcon();

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<USceneCaptureComponent2D> SceneCapture;

	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> Icon;
};
