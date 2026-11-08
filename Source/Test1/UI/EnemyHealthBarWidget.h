// EnemyHealthBarWidget.h
// UEnemyHealthBarWidget: the small red bar above bosses (rows with bShowHealthBar) and damaged
// buildings. AttachTo adds it through a screen-space UWidgetComponent, so it always faces the camera.

#pragma once

#include "CoreMinimal.h"
#include "UI/CodeBuiltWidget.h"
#include "EnemyHealthBarWidget.generated.h"

class UWidgetComponent;

UCLASS()
class TEST1_API UEnemyHealthBarWidget : public UCodeBuiltWidget
{
	GENERATED_BODY()

public:
	/** Adds a bar to Owner's root component. The caller positions the returned component. */
	static UWidgetComponent* AttachTo(AActor& Owner);

	void SetHealthFraction(float Fraction);

protected:
	virtual void BuildLayout() override;
	virtual void NativeConstruct() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HealthBar;
};
