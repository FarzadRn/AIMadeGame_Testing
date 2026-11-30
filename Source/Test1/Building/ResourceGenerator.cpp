#include "Building/ResourceGenerator.h"

#include "Test1.h"
#include "Common/Test1GameplayTags.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Player/MatchPlayerController.h"
#include "Resources/ResourcesComponent.h"
#include "TimerManager.h"
#include "UI/MatchHUDWidget.h"

namespace
{
	constexpr float ProduceIntervalSeconds = 1.f;

}

void AResourceGenerator::BeginPlay()
{
	Super::BeginPlay();

	if (Levels.IsEmpty())
	{
		UE_LOG(LogTest1, Warning, TEXT("%s: no Levels set; it produces nothing."), *GetName());
		return;
	}
	GetWorldTimerManager().SetTimer(ProduceTimerHandle, this, &AResourceGenerator::Produce, ProduceIntervalSeconds, true);
}

void AResourceGenerator::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(ProduceTimerHandle);
	Super::EndPlay(EndPlayReason);
}

void AResourceGenerator::Produce()
{
	const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (UResourcesComponent* Resources = Player ? Player->FindComponentByClass<UResourcesComponent>() : nullptr)
	{
		Resources->AddResource(ResourceTag, Levels[LevelIndex].AmountPerSecond * ProduceIntervalSeconds);
	}
}

const FGeneratorLevel* AResourceGenerator::GetNextLevel() const
{
	return Levels.IsValidIndex(LevelIndex + 1) ? &Levels[LevelIndex + 1] : nullptr;
}

bool AResourceGenerator::CanInteract(const APawn* Interactor) const
{
	return GetNextLevel() != nullptr;
}

FText AResourceGenerator::GetInteractPrompt(const APawn* Interactor) const
{
	const FGeneratorLevel* Next = GetNextLevel();
	if (!Next)
	{
		return FText::GetEmpty();
	}

	TArray<FString> CostParts;
	for (const FResourceCost& Cost : Next->UpgradeCosts)
	{
		CostParts.Add(FString::Printf(TEXT("%d %s"), Cost.Amount, *Test1Tags::GetShortName(Cost.ResourceTag)));
	}
	return FText::FromString(FString::Printf(TEXT("Upgrade: %s, +%s %s/s"),
		*FString::Join(CostParts, TEXT(", ")), *FString::SanitizeFloat(Next->AmountPerSecond), *Test1Tags::GetShortName(ResourceTag)));
}

void AResourceGenerator::Interact(APawn* Interactor)
{
	const FGeneratorLevel* Next = GetNextLevel();
	UResourcesComponent* Resources = Interactor ? Interactor->FindComponentByClass<UResourcesComponent>() : nullptr;
	if (!Next || !Resources)
	{
		return;
	}

	if (!Resources->SpendAll(Next->UpgradeCosts))
	{
		const AMatchPlayerController* Controller = Cast<AMatchPlayerController>(Interactor->GetController());
		if (Controller && Controller->GetHUDWidget())
		{
			Controller->GetHUDWidget()->ShowMessage(TEXT("Not enough resources"));
		}
		return;
	}

	SpentOnUpgrades.Append(Next->UpgradeCosts);
	++LevelIndex;
	OnUpgraded(LevelIndex + 1);
}

TArray<FResourceCost> AResourceGenerator::GetRefundCosts() const
{
	TArray<FResourceCost> Costs = Super::GetRefundCosts();
	Costs.Append(SpentOnUpgrades);
	return Costs;
}
