#include "Match/MatchGameMode.h"

#include "Test1.h"
#include "Enemies/EnemyBase.h"
#include "Enemies/EnemyProjectile.h"
#include "EngineUtils.h"
#include "Match/Core.h"
#include "Match/MatchGameState.h"
#include "Match/EnemySpawnerComponent.h"
#include "Match/MatchSettings.h"
#include "Engine/GameInstance.h"
#include "Meta/MetaProgressionSubsystem.h"
#include "Player/MatchPlayerController.h"
#include "Player/PlayerCharacter.h"
#include "Stats/StatsComponent.h"
#include "TimerManager.h"
#include "NavigationSystem.h"
#include "NavigationData.h"
#include "Common/NavigationHelpers.h"
#include "Common/FeedbackSubsystem.h"

namespace
{
	constexpr float MatchUpdateIntervalSeconds = 0.25f;
	constexpr float NavmeshPollSeconds = 0.25f;
	constexpr float MaxNavmeshWaitSeconds = 15.f;
}

AMatchGameMode::AMatchGameMode()
{
	// BP_MatchGameMode overrides this with BP_PlayerCharacter.
	DefaultPawnClass = APlayerCharacter::StaticClass();
	PlayerControllerClass = AMatchPlayerController::StaticClass();
	GameStateClass = AMatchGameState::StaticClass();

	EnemySpawner = CreateDefaultSubobject<UEnemySpawnerComponent>(TEXT("EnemySpawner"));
}

void AMatchGameMode::StartPlay()
{
	Super::StartPlay();

	MatchStartTime = GetWorld()->GetTimeSeconds();
	// Rebuild the navmesh from the level as it is now, so a navmesh saved with the map can never be
	// stale (maps get edited and saved). Pickups and spawn spots wait for the build to finish.
	if (UNavigationSystemV1* Navigation = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		if (ANavigationData* NavData = Navigation->GetDefaultNavDataInstance())
		{
			NavData->RebuildAll();
		}
	}
	GetWorldTimerManager().SetTimer(LoosePickupTimerHandle, this, &AMatchGameMode::SpawnLoosePickupsWhenNavmeshReady, NavmeshPollSeconds, true);

	if (!MatchSettings)
	{
		UE_LOG(LogTest1, Warning, TEXT("%s: no MatchSettings asset set; no enemies or waves."), *GetName());
		return;
	}

	EnemySpawner->OnWaveCleared.AddUObject(this, &AMatchGameMode::HandleWaveCleared);
	// Per-level difficulty and rewards (DT_Levels row of this map; defaults if it has none).
	float StrengthMultiplier = 1.f;
	float SpawnRateMultiplier = 1.f;
	if (const UMetaProgressionSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>())
	{
		if (const FLevelRow* Level = Meta->GetLevelRowForWorld(*GetWorld()))
		{
			StrengthMultiplier = Level->EnemyStrengthMultiplier;
			SpawnRateMultiplier = Level->SpawnRateMultiplier;
			PointsPerWaveCleared = Level->PointsPerWaveCleared;
		}
	}
	EnemySpawner->BeginMatch(*MatchSettings, MatchStartTime, StrengthMultiplier, SpawnRateMultiplier);
	GetWorldTimerManager().SetTimer(UpdateTimerHandle, this, &AMatchGameMode::UpdateMatch, MatchUpdateIntervalSeconds, true);
}

APawn* AMatchGameMode::SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot)
{
	if (!StartSpot)
	{
		return Super::SpawnDefaultPawnFor_Implementation(NewPlayer, StartSpot);
	}
	// Players 2-4 stand next to the first.

	// The map has one PlayerStart; each extra player takes the next free place around it.
	int32 PlayersAlreadyIn = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (It->Get() != NewPlayer && It->Get()->GetPawn())
		{
			++PlayersAlreadyIn;
		}
	}
	const FTransform Start = StartSpot->GetActorTransform();
	const FVector Directions[] = { FVector::ZeroVector, Start.GetUnitAxis(EAxis::Y), -Start.GetUnitAxis(EAxis::Y), -Start.GetUnitAxis(EAxis::X) };
	const FVector Offset = Directions[PlayersAlreadyIn % UE_ARRAY_COUNT(Directions)] * ExtraPlayerSpawnOffsetCm;
	const FTransform SpawnTransform(Start.GetRotation(), Start.GetLocation() + Offset);
	UE_LOG(LogTest1, Log, TEXT("Player %d (%s) spawns at %s."), PlayersAlreadyIn + 1, *GetNameSafe(NewPlayer), *SpawnTransform.GetLocation().ToCompactString());
	// The controller owns its pawn from the start, so the pawn knows at BeginPlay whose save to use.
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = NewPlayer;
	SpawnParams.Instigator = GetInstigator();
	SpawnParams.ObjectFlags |= RF_Transient;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	return GetWorld()->SpawnActor<APawn>(GetDefaultPawnClassForController(NewPlayer), SpawnTransform, SpawnParams);
}

// --- Queries ---

float AMatchGameMode::GetMatchSeconds() const
{
	if (IsMatchOver())
	{
		return FinalMatchSeconds;
	}
	return bEnemiesFrozen ? FrozenAtMatchSeconds : static_cast<float>(GetWorld()->GetTimeSeconds() - MatchStartTime);
}

void AMatchGameMode::SetEnemiesFrozen(bool bFrozen)
{
	if (bEnemiesFrozen == bFrozen || IsMatchOver())
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (bFrozen)
	{
		FrozenAtMatchSeconds = GetMatchSeconds();
		FrozenAtWorldSeconds = Now;
		EnemySpawner->PauseSpawning();
	}
	else
	{
		// The clock skips the frozen time, as if it never passed.
		const double FrozenSeconds = Now - FrozenAtWorldSeconds;
		MatchStartTime += FrozenSeconds;
		EnemySpawner->ResumeSpawning(FrozenSeconds);
	}
	bEnemiesFrozen = bFrozen;

	const float ActorTimeDilation = bFrozen ? 0.f : 1.f;
	for (TActorIterator<AEnemyBase> Enemy(GetWorld()); Enemy; ++Enemy)
	{
		Enemy->CustomTimeDilation = ActorTimeDilation;
	}
	for (TActorIterator<AEnemyProjectile> Projectile(GetWorld()); Projectile; ++Projectile)
	{
		Projectile->CustomTimeDilation = ActorTimeDilation;
	}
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
	if (IsMatchOver() || bEnemiesFrozen)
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

	if (UMetaProgressionSubsystem* Meta = GetGameInstance()->GetSubsystem<UMetaProgressionSubsystem>())
	{
		Meta->NotifyWaveReached(*GetWorld(), WaveNumber);
	}

	if (UFeedbackSubsystem* Feedback = UFeedbackSubsystem::Get(this))
	{
		Feedback->PlaySound(ETest1Sound::WaveHorn);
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
			Meta->AddPoints(PointsPerWaveCleared);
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

void AMatchGameMode::SpawnLoosePickupsWhenNavmeshReady()
{
	// First poll is one interval after StartPlay, so a runtime navmesh build has had time to start.
	NavmeshWaitSeconds += NavmeshPollSeconds;
	UNavigationSystemV1* NavigationSystem = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
	if (NavigationSystem && NavigationSystem->IsNavigationBuildInProgress() && NavmeshWaitSeconds < MaxNavmeshWaitSeconds)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(LoosePickupTimerHandle);
	UE_LOG(LogTest1, Log, TEXT("Loose pickups: navmesh ready after %.2f s."), NavmeshWaitSeconds);
	LoosePickupSpawning::SpawnAll(*GetWorld(), LoosePickupSpawns);
	Test1Nav::LogWalkableTops(*GetWorld());
}
