#include "UI/EnemyHealthBarWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/ProgressBar.h"
#include "Components/SizeBox.h"
#include "Components/WidgetComponent.h"

UWidgetComponent* UEnemyHealthBarWidget::AttachTo(AActor& Owner)
{
	UWidgetComponent* Component = NewObject<UWidgetComponent>(&Owner, TEXT("HealthBar"));
	Component->SetupAttachment(Owner.GetRootComponent());
	Component->SetWidgetSpace(EWidgetSpace::Screen);
	Component->SetWidgetClass(UEnemyHealthBarWidget::StaticClass());
	Component->SetDrawSize(FVector2D(160.f, 15.f));
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->RegisterComponent();
	Component->InitWidget();
	return Component;
}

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
