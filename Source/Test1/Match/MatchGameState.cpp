#include "Match/MatchGameState.h"

#include "Test1.h"
#include "Common/Test1GameplayTags.h"
#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Match/Core.h"
#include "Match/MatchSettings.h"
#include "Meta/MetaProgressionSubsystem.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"

AMatchGameState* AMatchGameState::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetGameState<AMatchGameState>() : nullptr;
}

bool AMatchGameState::IsTeamResource(const FGameplayTag& ResourceTag)
{
	return ResourceTag.MatchesTag(Test1Tags::Resource);
}

void AMatchGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(AMatchGameState, TeamResources);
	DOREPLIFETIME(AMatchGameState, DefensePurchases);
	DOREPLIFETIME(AMatchGameState, MatchSettings);
	DOREPLIFETIME(AMatchGameState, Core);
	DOREPLIFETIME(AMatchGameState, MatchState);
	DOREPLIFETIME(AMatchGameState, MatchStartServerSeconds);
	DOREPLIFETIME(AMatchGameState, FrozenMatchSeconds);
	DOREPLIFETIME(AMatchGameState, WavesStarted);
	DOREPLIFETIME(AMatchGameState, WavesCleared);
	DOREPLIFETIME(AMatchGameState, PointsPerWaveCleared);
	DOREPLIFETIME(AMatchGameState, EnemiesRemaining);
	DOREPLIFETIME(AMatchGameState, PointsEarned);
}

// --- Match progress ---

float AMatchGameState::GetMatchSeconds() const
{
	return FrozenMatchSeconds >= 0.f ? FrozenMatchSeconds : static_cast<float>(GetServerWorldTimeSeconds() - MatchStartServerSeconds);
}

void AMatchGameState::InitMatch(const UMatchSettings* InSettings, int32 InPointsPerWaveCleared)
{
	MatchSettings = InSettings;
	PointsPerWaveCleared = InPointsPerWaveCleared;
}

void AMatchGameState::SetClock(double StartServerSeconds, float FrozenSeconds)
{
	MatchStartServerSeconds = StartServerSeconds;
	FrozenMatchSeconds = FrozenSeconds;
}

bool AMatchGameState::HasLocalPlayer() const
{
	const APlayerController* PlayerController = GetGameInstance() ? GetGameInstance()->GetFirstLocalPlayerController(GetWorld()) : nullptr;
	return PlayerController != nullptr;
}

void AMatchGameState::MulticastWaveStarted_Implementation(int32 WaveNumber)
{
	WavesStarted = FMath::Max(WavesStarted, WaveNumber);
	if (UMetaProgressionSubsystem* Meta = HasLocalPlayer() ? GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>() : nullptr)
	{
		Meta->NotifyWaveReached(*GetWorld(), WaveNumber);   // this player's level progress
	}
	OnWaveStarted.Broadcast(WaveNumber);
}

void AMatchGameState::MulticastWaveCleared_Implementation(int32 WaveNumber, int32 PointsGranted, int32 TotalWavesCleared, int32 TotalPointsEarned)
{
	WavesCleared = TotalWavesCleared;
	PointsEarned = TotalPointsEarned;
	if (UMetaProgressionSubsystem* Meta = HasLocalPlayer() && PointsGranted > 0 ? GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>() : nullptr)
	{
		// Saved immediately into this player's own save, so the point is kept even if the match is lost or left.
		Meta->AddPoints(PointsGranted);
	}
	OnWaveCleared.Broadcast(WaveNumber);
}

void AMatchGameState::MulticastMatchEnded_Implementation(bool bVictory, float FinalSeconds, int32 FinalWavesCleared, int32 FinalPointsEarned)
{
	// Set here too, so the end screen has the final numbers even before replication catches up.
	MatchState = bVictory ? EMatchState::Victory : EMatchState::Defeat;
	FrozenMatchSeconds = FinalSeconds;
	WavesCleared = FinalWavesCleared;
	PointsEarned = FinalPointsEarned;
	UE_LOG(LogTest1, Log, TEXT("Match ended here: %s after %.0f s, %d waves cleared, %d points."),
		bVictory ? TEXT("victory") : TEXT("defeat"), FinalSeconds, FinalWavesCleared, FinalPointsEarned);
	OnMatchEnded.Broadcast(bVictory);
}

// --- Team pool ---

float AMatchGameState::AddTeamResource(const FGameplayTag& ResourceTag, float Amount)
{
	if (!HasAuthority() || !ResourceTag.IsValid() || Amount <= 0.f)
	{
		return 0.f;
	}
	float& Current = Test1Resources::FindOrAddAmount(TeamResources, ResourceTag);
	Current += Amount;
	OnTeamResourceChanged.Broadcast(ResourceTag, Current, Amount);
	return Amount;
}

bool AMatchGameState::SpendTeamResource(const FGameplayTag& ResourceTag, float Amount)
{
	if (!HasAuthority() || Amount <= 0.f || GetTeamResource(ResourceTag) < Amount)
	{
		return false;
	}
	float& Current = Test1Resources::FindOrAddAmount(TeamResources, ResourceTag);
	Current -= Amount;
	OnTeamResourceChanged.Broadcast(ResourceTag, Current, -Amount);
	return true;
}

void AMatchGameState::OnRep_TeamResources(const TArray<FResourceAmount>& OldTeamResources)
{
	Test1Resources::ForEachChange(OldTeamResources, TeamResources, [this](const FGameplayTag& ResourceTag, float NewAmount, float Delta)
	{
		OnTeamResourceChanged.Broadcast(ResourceTag, NewAmount, Delta);
	});
}

// --- Defense Workshop ---

void AMatchGameState::AddDefensePurchase(FName RowName)
{
	if (HasAuthority())
	{
		Test1Purchases::AddOne(DefensePurchases, RowName);
		OnDefenseUpgradeBought.Broadcast(RowName);
	}
}

void AMatchGameState::OnRep_DefensePurchases(const TArray<FPurchaseCount>& OldDefensePurchases)
{
	for (const FPurchaseCount& Purchase : DefensePurchases)
	{
		for (int32 Index = Test1Purchases::GetCount(OldDefensePurchases, Purchase.RowName); Index < Purchase.Count; ++Index)
		{
			OnDefenseUpgradeBought.Broadcast(Purchase.RowName);
		}
	}
}
