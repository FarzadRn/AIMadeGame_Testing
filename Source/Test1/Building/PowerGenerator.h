// PowerGenerator.h
// APowerGenerator: a building that powers everything inside its radius (see Docs/GDD.md, Phase 3 Power).
// Power never gates a building; powered buildings get the Builder talents' powered buffs and lamps
// light up. No capacity and no fuel. It registers with UPowerSubsystem while it exists.
// Its radius shows as a faint ring on the floor in build mode (and on the build preview).

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingBase.h"
#include "PowerGenerator.generated.h"

class UPointLightComponent;

UCLASS(Abstract)
class TEST1_API APowerGenerator : public ABuildingBase
{
	GENERATED_BODY()

public:
	APowerGenerator();

	float GetPowerRadius() const { return PowerRadiusCm; }
	void SetRingVisible(bool bVisible);

	virtual float GetPreviewRingRadius() const override { return PowerRadiusCm; }
	virtual bool ReceivesPowerBuffs() const override { return false; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Everything whose center lies within this distance (cm, measured flat) is powered. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Power", meta = (ClampMin = "100", Units = "cm"))
	float PowerRadiusCm = 800.f;

	/** Soft blue glow of the generator itself. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPointLightComponent> Glow;

private:
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> RangeRing;
};
