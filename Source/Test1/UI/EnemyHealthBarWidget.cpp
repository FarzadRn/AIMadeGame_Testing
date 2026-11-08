#include "UI/EnemyHealthBarWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"

void UEnemyHealthBarWidget::BuildLayout()
{
	HealthBar = MakeBar(UIColors::Danger);
	WidgetTree->RootWidget = MakeSized(HealthBar, 160.f, 15.f);
}

void UEnemyHealthBarWidget::SetHealthFraction(float Fraction)
{
	SetBarFraction(HealthBar, Fraction);
}

void UEnemyHealthBarWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetBarFraction(HealthBar, HealthBar ? HealthBar->GetPercent() : 1.f);
}
