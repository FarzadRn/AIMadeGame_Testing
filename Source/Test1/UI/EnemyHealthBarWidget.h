// EnemyHealthBarWidget.h
// UEnemyHealthBarWidget: the small red bar shown above bosses (rows with bShowHealthBar).
// Created by AEnemyBase through a screen-space UWidgetComponent, so it always faces the camera.

#pragma once

#include "CoreMinimal.h"
#include "UI/CodeBuiltWidget.h"
#include "EnemyHealthBarWidget.generated.h"

UCLASS()
class TEST1_API UEnemyHealthBarWidget : public UCodeBuiltWidget
{
	GENERATED_BODY()

public:
	void SetHealthFraction(float Fraction);

protected:
	virtual void BuildLayout() override;
	virtual void NativeConstruct() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HealthBar;
};
