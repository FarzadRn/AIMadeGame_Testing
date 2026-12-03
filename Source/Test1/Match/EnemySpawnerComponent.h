// EnemySpawnerComponent.h
// UEnemySpawnerComponent: spawns every enemy of a match (lives on AMatchGameMode).
// Uses UMatchSettings for all numbers (see Docs/GDD.md, Match flow).
//
// - Spawn spots: once the navmesh has finished building, samples random walkable points connected
//   to the Core and keeps the outer band (those
//   farthest from the center of the walkable area), so enemies come from the map's edges on small
//   and huge maps alike. Each spawn picks a spot away from the player and out of their view.
// - Normal spawning: one enemy at a time; the next delay comes from SpawnsPerMinute(t).
// - Waves: queued, then spawned spread out (WaveSpawnsPerSecond). Queued wave enemies go first.
// - Cap: nothing spawns while MaxAliveEnemies spawned enemies are alive.
// - Co-op: wave sizes, spawn rate and the cap grow with the number of players in the match (counted
//   when each wave starts and each spawn happens); wave bosses get extra health (UMatchSettings).
// - Every spawn gets Strength(t); wave enemies get their wave number and the wave overlay.
// - Tracks living enemies per wave and fires OnWaveCleared when a wave's last enemy dies.
// Enemies placed by hand in the level are not counted.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Match/MatchSettings.h"
#include "EnemySpawnerComponent.generated.h"

class AEnemyBase;
class APlayerController;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnWaveClearedNative, int32 /*WaveNumber*/);

UCLASS(ClassGroup = (Test1))
class TEST1_API UEnemySpawnerComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UEnemySpawnerComponent();

	/** Starts normal spawning (spawn spots are built on the first update with a ready navmesh). MatchStartTime is in world seconds. */
	void BeginMatch(const UMatchSettings& InSettings, double InMatchStartTime, float InStrengthMultiplier = 1.f, float InSpawnRateMultiplier = 1.f);

	/** Queues wave n: its share of EnemyMix plus its boss. */
	void StartWave(int32 WaveNumber);

	void StopNormalSpawning() { bNormalSpawning = false; }

	/** Stops everything (match over). */
	void StopAll();

	/** Test cheat: holds all spawning, then carries on as if FrozenSeconds never passed. */
	void PauseSpawning() { bPaused = true; }
	void ResumeSpawning(double FrozenSeconds);

	int32 GetAliveCount() const { return AliveCount; }

	/** Living spawned enemies plus wave enemies still waiting to spawn. */
	int32 GetRemainingCount() const { return AliveCount + WaveQueue.Num(); }

	FOnWaveClearedNative OnWaveCleared;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FPendingSpawn
	{
		FEnemySpawnEntry Entry;
		int32 WaveNumber = 0;
		bool bBoss = false;
	};

	/** Players in the match right now (at least 1). */
	int32 GetPlayerCount() const;

	struct FWaveProgress
	{
		int32 Pending = 0;
		int32 Alive = 0;
		bool bCleared = false;
	};

	void BuildSpawnSpots();
	void UpdateSpawning();
	bool TrySpawn(const FEnemySpawnEntry& Entry, int32 WaveNumber, bool bBoss = false);
	bool FindSpawnLocation(FVector& OutLocation) const;
	bool IsVisibleToAnyPlayer(const FVector& Location) const;
	bool IsVisibleTo(const APlayerController& PlayerController, const FVector& Location) const;
	const FEnemySpawnEntry* PickFromMix() const;
	void HandleEnemyDied(AEnemyBase* Enemy);
	void CheckWaveCleared(int32 WaveNumber);
	float GetMatchSeconds() const;

	UPROPERTY(Transient)
	TObjectPtr<const UMatchSettings> Settings;

	TArray<FVector> SpawnSpots;
	bool bWarnedNoNavmesh = false;
	TArray<FPendingSpawn> WaveQueue;
	TMap<int32, FWaveProgress> Waves;

	int32 AliveCount = 0;
	bool bNormalSpawning = false;
	bool bPaused = false;
	double MatchStartTime = 0.0;
	/** Per-level difficulty (DT_Levels row). */
	float StrengthMultiplier = 1.f;
	float SpawnRateMultiplier = 1.f;
	double NextNormalSpawnTime = 0.0;
	float WaveSpawnBudget = 0.f;
	FTimerHandle UpdateTimerHandle;
};
