// LightFixture.h
// ALightFixture: a placed light source of the level (see Docs/GDD.md, Lighting): a mesh (torch,
// brazier, lantern), an animated flame sprite and a warm point light that flickers a tiny bit.
// Placed by Scripts/build_lighting.py; move, copy or delete them freely in the editor.
// The flame uses /Game/Art/Materials/MI_FX_Burn. Only a few fixtures should cast shadows (cost).
// Fixtures with BurnDamagePerSecond > 0 (braziers) hurt the player standing on them (fire damage).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LightFixture.generated.h"

class UMaterialBillboardComponent;
class UPointLightComponent;
class UStaticMeshComponent;

UCLASS()
class TEST1_API ALightFixture : public AActor
{
	GENERATED_BODY()

public:
	ALightFixture();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPointLightComponent> Light;

	/** Flame sprite size (width, height, cm). Zero for no flame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light Fixture")
	FVector2D FlameSize = FVector2D(30.f, 45.f);

	/** Where the flame sits, relative to the fixture. The light sits here too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light Fixture")
	FVector FlameOffset = FVector(0.f, 0.f, 50.f);

	/** How much the light brightness varies (0.05 = up to 5%). 0 for a steady light. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light Fixture", meta = (ClampMin = "0", ClampMax = "0.5"))
	float FlickerAmount = 0.05f;

	/** Fire damage per second to the player standing on this fixture (braziers). 0 = safe to stand on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Light Fixture", meta = (ClampMin = "0"))
	float BurnDamagePerSecond = 0.f;

protected:
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

private:
	void Flicker();
	/** Burns the player if they stand on the mesh. */
	void CheckStandingPlayer();

	UPROPERTY(Transient)
	TObjectPtr<UMaterialBillboardComponent> Flame;

	float BaseIntensity = 0.f;
	float FlickerTarget = 1.f;
	float FlickerCurrent = 1.f;
	FTimerHandle FlickerTimerHandle;
	FTimerHandle BurnTimerHandle;
};
