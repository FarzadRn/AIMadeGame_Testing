#include "Match/MatchGameMode.h"

#include "Test1.h"
#include "Match/Core.h"
#include "Match/EnemySpawnerComponent.h"
#include "Match/MatchSettings.h"
#include "Engine/GameInstance.h"
#include "Meta/MetaProgressionSubsystem.h"
#include "Player/MatchPlayerController.h"
#include "Player/PlayerCharacter.h"
#include "Stats/StatsComponent.h"
#include "TimerManager.h"

namespace
{
	constexpr float MatchUpdateIntervalSeconds = 0.25f;
}

AMatchGameMode::AMatchGameMode()
{
	// BP_MatchGameMode overrides this with BP_PlayerCharacter.
	DefaultPawnClass = APlayerCharacter::StaticClass();
	PlayerControllerClass = AMatchPlayerController::StaticClass();

	EnemySpawner = CreateDefaultSubobject<UEnemySpawnerComponent>(TEXT("EnemySpawner"));
}

void AMatchGameMode::StartPlay()
{
	Super::StartPlay();

	MatchStartTime = GetWorld()->GetTimeSeconds();
	LoosePickupSpawning::SpawnAll(*GetWorld(), LoosePickupSpawns);

	if (!MatchSettings)
	{
		UE_LOG(LogTest1, Warning, TEXT("%s: no MatchSettings asset set; no enemies or waves."), *GetName());
		return;
	}

	EnemySpawner->OnWaveCleared.AddUObject(this, &AMatchGameMode::HandleWaveCleared);
	EnemySpawner->BeginMatch(*MatchSettings, MatchStartTime);
	GetWorldTimerManager().SetTimer(UpdateTimerHandle, this, &AMatchGameMode::UpdateMatch, MatchUpdateIntervalSeconds, true);
}

// --- Queries ---

float AMatchGameMode::GetMatchSeconds() const
{
	return IsMatchOver() ? FinalMatchSeconds : static_cast<float>(GetWorld()->GetTimeSeconds() - MatchStartTime);
}

int32 AMatchGameMode::GetEnemiesRemaining() const
{
	return EnemySpawner->GetRemainingCount();
}

int32 AMatchGameMode::GetPointsEarned() const
{
	return Core.IsValid() ? Core->GetPointsEarned() : 0;
}

// --- Match flow ---

void AMatchGameMode::UpdateMatch()
{
	if (IsMatchOver())
	{
		return;
	}

	const float MatchSeconds = GetMatchSeconds();
	while (WavesStarted < MatchSettings->WaveCount && MatchSeconds >= MatchSettings->GetWaveStartTime(WavesStarted + 1))
	{
		StartWave(WavesStarted + 1);
	}

	if (MatchState == EMatchState::ClearRemaining && EnemySpawner->GetRemainingCount() == 0)
	{
		EndMatch(true);
	}
}

void AMatchGameMode::StartWave(int32 WaveNumber)
{
	WavesStarted = WaveNumber;
	EnemySpawner->StartWave(WaveNumber);

	if (WaveNumber >= MatchSettings->WaveCount)
	{
		EnemySpawner->StopNormalSpawning();
		MatchState = EMatchState::ClearRemaining;
	}

	UE_LOG(LogTest1, Log, TEXT("Wave %d started."), WaveNumber);
	OnWaveStarted.Broadcast(WaveNumber);
}

void AMatchGameMode::HandleWaveCleared(int32 WaveNumber)
{
	if (IsMatchOver())
	{
		return;
	}

	++WavesCleared;
	if (Core.IsValid() && Core->GrantWaveClearPoint())
	{
		// Saved immediately, so the point is kept even if the match is lost or left.
		if (UMetaProgressionSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>())
		{
			Meta->AddPoints(1);
		}
	}

	UE_LOG(LogTest1, Log, TEXT("Wave %d cleared."), WaveNumber);
	OnWaveCleared.Broadcast(WaveNumber);
}

void AMatchGameMode::EndMatch(bool bVictory)
{
	if (IsMatchOver())
	{
		return;
	}

	FinalMatchSeconds = GetMatchSeconds();
	MatchState = bVictory ? EMatchState::Victory : EMatchState::Defeat;
	EnemySpawner->StopAll();
	GetWorldTimerManager().ClearTimer(UpdateTimerHandle);

	UE_LOG(LogTest1, Log, TEXT("Match over: %s after %.0f s."), bVictory ? TEXT("Victory") : TEXT("Defeat"), FinalMatchSeconds);
	OnMatchEnded.Broadcast(bVictory);
}

// --- Defeat sources ---

void AMatchGameMode::RegisterCore(ACore* InCore)
{
	if (Core.IsValid() && Core.Get() != InCore)
	{
		UE_LOG(LogTest1, Warning, TEXT("More than one Core in the level; using %s."), *GetNameSafe(InCore));
	}
	Core = InCore;
	if (InCore)
	{
		InCore->GetStatsComponent()->OnDeath.AddDynamic(this, &AMatchGameMode::HandleCoreDestroyed);
	}
}

void AMatchGameMode::HandleCoreDestroyed(AActor* Killer)
{
	UE_LOG(LogTest1, Warning, TEXT("Defeat: the Core was destroyed by %s."), *GetNameSafe(Killer));
	EndMatch(false);
}

void AMatchGameMode::HandlePlayerDeath(APlayerCharacter* DeadPlayer, AActor* Killer)
{
	UE_LOG(LogTest1, Warning, TEXT("Defeat: %s was killed by %s."), *GetNameSafe(DeadPlayer), *GetNameSafe(Killer));
	EndMatch(false);
}
