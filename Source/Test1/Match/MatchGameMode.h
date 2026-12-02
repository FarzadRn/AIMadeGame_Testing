// MatchGameMode.h
// AMatchGameMode: runs a single match (see Docs/GDD.md, Match flow).
//
// - Clock: match time starts at StartPlay. Waves start at n * WaveIntervalSeconds (UMatchSettings);
//   the last wave ends normal spawning, then the match is won once no spawned enemy is left.
// - Lose: the player dies or the Core is destroyed.
// - Spawning is done by UEnemySpawnerComponent; the Core grants a point per cleared wave.
// - Loose pickups are spread over the navmesh at match start (LoosePickupSpawns), after the
//   navmesh has finished building.
// - UI listens to OnWaveStarted / OnWaveCleared / OnMatchEnded and reads the getters.
// - The player controller is AMatchPlayerController (HUD, pause menu, end screen).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Resources/LoosePickupSpawning.h"
#include "MatchGameMode.generated.h"

class ACore;
class APlayerCharacter;
class UEnemySpawnerComponent;
class UMatchSettings;

UENUM(BlueprintType)
enum class EMatchState : uint8
{
	InProgress,
	/** The final wave has started; kill everything to win. */
	ClearRemaining,
	Victory,
	Defeat
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnWaveEventSignature, int32, WaveNumber);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnMatchEndedSignature, bool, bVictory);

UCLASS()
class TEST1_API AMatchGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMatchGameMode();

	virtual void StartPlay() override;

	/** Co-op: the 2nd to 4th player spawn around the PlayerStart instead of on top of the first. */
	virtual APawn* SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot) override;

	/** Called by the player when its health reaches 0. The match is lost. */
	void HandlePlayerDeath(APlayerCharacter* DeadPlayer, AActor* Killer);

	/** The Core calls this at BeginPlay. One Core per level. */
	void RegisterCore(ACore* InCore);

	/** The level's Core, or null if none was placed. */
	ACore* GetCore() const { return Core.Get(); }

	/** Test cheat: stops enemies, projectiles, spawning and the match clock. The player keeps acting. */
	void SetEnemiesFrozen(bool bFrozen);
	bool AreEnemiesFrozen() const { return bEnemiesFrozen; }

	// --- Queries for UI ---

	UFUNCTION(BlueprintPure, Category = "Match")
	const UMatchSettings* GetMatchSettings() const { return MatchSettings; }

	/** Seconds since the match started; frozen when the match ends. */
	UFUNCTION(BlueprintPure, Category = "Match")
	float GetMatchSeconds() const;

	UFUNCTION(BlueprintPure, Category = "Match")
	EMatchState GetMatchState() const { return MatchState; }

	UFUNCTION(BlueprintPure, Category = "Match")
	bool IsMatchOver() const { return MatchState == EMatchState::Victory || MatchState == EMatchState::Defeat; }

	UFUNCTION(BlueprintPure, Category = "Match")
	int32 GetWavesStarted() const { return WavesStarted; }

	UFUNCTION(BlueprintPure, Category = "Match")
	int32 GetWavesCleared() const { return WavesCleared; }

	/** Talent points each cleared wave gives on this level (DT_Levels). */
	int32 GetPointsPerWaveCleared() const { return PointsPerWaveCleared; }

	/** Spawned enemies alive plus wave enemies still waiting to spawn. */
	UFUNCTION(BlueprintPure, Category = "Match")
	int32 GetEnemiesRemaining() const;

	/** Talent points earned this match (saved in Phase 6). */
	UFUNCTION(BlueprintPure, Category = "Match")
	int32 GetPointsEarned() const;

	UPROPERTY(BlueprintAssignable, Category = "Match")
	FOnWaveEventSignature OnWaveStarted;

	UPROPERTY(BlueprintAssignable, Category = "Match")
	FOnWaveEventSignature OnWaveCleared;

	UPROPERTY(BlueprintAssignable, Category = "Match")
	FOnMatchEndedSignature OnMatchEnded;

protected:
	/** DA_MatchSettings: waves, spawn rates, scaling, enemy mix, cap. */
	UPROPERTY(EditDefaultsOnly, Category = "Match")
	TObjectPtr<UMatchSettings> MatchSettings;

	UPROPERTY(VisibleAnywhere, Category = "Match")
	TObjectPtr<UEnemySpawnerComponent> EnemySpawner;

	/** Loose planks and pebbles spread over the navmesh at match start. */
	UPROPERTY(EditDefaultsOnly, Category = "Resources")
	TArray<FLoosePickupSpawnEntry> LoosePickupSpawns;

	/** How far from the PlayerStart the 2nd to 4th player appear (right, left, behind). */
	UPROPERTY(EditDefaultsOnly, Category = "Players", meta = (ClampMin = "50", Units = "cm"))
	float ExtraPlayerSpawnOffsetCm = 150.f;

private:
	void UpdateMatch();
	void StartWave(int32 WaveNumber);
	void HandleWaveCleared(int32 WaveNumber);
	void EndMatch(bool bVictory);

	/** Spawns loose pickups once the navmesh has finished building (a level without saved
	 *  navmesh data builds it at runtime). Gives up waiting after MaxNavmeshWaitSeconds. */
	void SpawnLoosePickupsWhenNavmeshReady();

	UFUNCTION()
	void HandleCoreDestroyed(AActor* Killer);

	TWeakObjectPtr<ACore> Core;

	EMatchState MatchState = EMatchState::InProgress;
	double MatchStartTime = 0.0;
	float FinalMatchSeconds = 0.f;
	bool bEnemiesFrozen = false;
	double FrozenAtWorldSeconds = 0.0;
	float FrozenAtMatchSeconds = 0.f;
	int32 WavesStarted = 0;
	int32 WavesCleared = 0;
	int32 PointsPerWaveCleared = 1;
	FTimerHandle UpdateTimerHandle;
	FTimerHandle LoosePickupTimerHandle;
	float NavmeshWaitSeconds = 0.f;
};
