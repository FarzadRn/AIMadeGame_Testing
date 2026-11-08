#include "UI/EnemyHealthBarWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"

void UEnemyHealthBarWidget::BuildLayout()
{
	HealthBar = MakeBar(UIColors::Danger);
	WidgetTree->RootWidget = MakeSized(HealthBar, 160.f, 12.f);
}

void UEnemyHealthBarWidget::SetHealthFraction(float Fraction)
{
	if (HealthBar)
	{
		HealthBar->SetPercent(FMath::Clamp(Fraction, 0.f, 1.f));
	}
}
