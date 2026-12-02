#include "UI/EnemyHealthBarWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/WidgetComponent.h"

UWidgetComponent* UEnemyHealthBarWidget::AttachTo(AActor& Owner, TSubclassOf<UEnemyHealthBarWidget> BarClass)
{
	if (!BarClass)
	{
		BarClass = UEnemyHealthBarWidget::StaticClass();
	}
	UWidgetComponent* Component = NewObject<UWidgetComponent>(&Owner, TEXT("HealthBar"));
	Component->SetupAttachment(Owner.GetRootComponent());
	Component->SetWidgetSpace(EWidgetSpace::Screen);
	Component->SetWidgetClass(BarClass);
	Component->SetDrawSize(BarClass->GetDefaultObject<UEnemyHealthBarWidget>()->GetBarSize());
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->RegisterComponent();
	Component->InitWidget();
	return Component;
}

void UEnemyHealthBarWidget::BuildLayout()
{
	HealthBar = MakeBar(UIColors::Danger);
	const FVector2D Size = GetBarSize();
	WidgetTree->RootWidget = MakeSized(HealthBar, Size.X, Size.Y);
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
