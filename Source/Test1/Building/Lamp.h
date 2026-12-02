// Lamp.h
// ALamp: a building that only gives light (see Docs/GDD.md, Phase 3 Power). Its DT_Buildings row
// has bNeedsPower, so it can only be placed inside a power generator's radius. It goes dark when
// it loses power and lights again when power returns.

#pragma once

#include "CoreMinimal.h"
#include "Building/BuildingBase.h"
#include "Lamp.generated.h"

class UPointLightComponent;

UCLASS(Abstract)
class TEST1_API ALamp : public ABuildingBase
{
	GENERATED_BODY()

public:
	ALamp();

	virtual bool ReceivesPowerBuffs() const override { return false; }

protected:
	virtual void OnPoweredChanged(bool bNowPowered) override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components")
	TObjectPtr<UPointLightComponent> Light;
};
