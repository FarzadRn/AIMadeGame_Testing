// EnemyHealthBarWidget.h
// UEnemyHealthBarWidget: the small red bar above bosses (rows with bShowHealthBar) and damaged
// buildings. AttachTo adds it through a screen-space UWidgetComponent, so it always faces the camera.
// UEnemyThinHealthBarWidget: the tiny thin version over normal enemies once they are hurt.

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
	static UWidgetComponent* AttachTo(AActor& Owner, TSubclassOf<UEnemyHealthBarWidget> BarClass = nullptr);

	void SetHealthFraction(float Fraction);

protected:
	/** Bar size in pixels. */
	virtual FVector2D GetBarSize() const { return FVector2D(160.f, 15.f); }
	virtual void BuildLayout() override;
	virtual void NativeConstruct() override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UProgressBar> HealthBar;
};

UCLASS()
class TEST1_API UEnemyThinHealthBarWidget : public UEnemyHealthBarWidget
{
	GENERATED_BODY()

protected:
	virtual FVector2D GetBarSize() const override { return FVector2D(60.f, 4.f); }
};
