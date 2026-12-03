#include "Building/ResourceGenerator.h"

#include "Test1.h"
#include "Common/Test1GameplayTags.h"
#include "GameFramework/Pawn.h"
#include "Common/PlayerQueries.h"
#include "Player/MatchPlayerController.h"
#include "Resources/ResourcesComponent.h"
#include "TimerManager.h"
#include "Match/MatchGameState.h"
#include "Net/UnrealNetwork.h"
#include "Engine/World.h"

namespace
{
	constexpr float ProduceIntervalSeconds = 1.f;

}

void AResourceGenerator::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AResourceGenerator, LevelIndex);
}

void AResourceGenerator::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority())
	{
		return;   // produces on the server only
	}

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
	// Into the team pool. Stat.ProductionRate talents (the placer's; powered generators) scale it.
	AMatchGameState* GameState = AMatchGameState::Get(this);
	if (!GameState)
	{
		return;
	}
	const float Amount = GameState->AddTeamResource(ResourceTag,
		GetModifiedStat(Test1Tags::Stat_ProductionRate, Levels[LevelIndex].AmountPerSecond * ProduceIntervalSeconds));

	// Every player sees the "+n" above this generator, not next to the crosshair.
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (AMatchPlayerController* Controller = Cast<AMatchPlayerController>(It->Get()))
		{
			Controller->ClientShowWorldGain(this, ResourceTag, Amount);
		}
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
		if (AMatchPlayerController* Controller = Cast<AMatchPlayerController>(Interactor->GetController()))
		{
			Controller->ClientShowMessage(TEXT("Not enough resources"));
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
