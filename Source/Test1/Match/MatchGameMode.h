// MatchGameMode.h
// AMatchGameMode: runs a single match (see Docs/GDD.md, Match flow).
//
// - Clock: match time starts at StartPlay. Waves start at n * WaveIntervalSeconds (UMatchSettings);
//   the last wave ends normal spawning, then the match is won once no spawned enemy is left.
// - Lose: the Core is destroyed, or the player dies (solo) / every player is downed at once (co-op).
// - Co-op: a player at 0 health is downed (APlayerCharacter, UReviveComponent); a teammate can
//   revive them. Enemy numbers scale with the player count (UEnemySpawnerComponent, UMatchSettings).
// - Spawning is done by UEnemySpawnerComponent; the Core grants a point per cleared wave.
// - Loose pickups are spread over the navmesh at match start (LoosePickupSpawns), after the
//   navmesh has finished building.
// - Everything the UI shows (clock, waves, state, points, Core) is written to AMatchGameState, which
//   every machine has; UI listens to its OnWaveStarted / OnWaveCleared / OnMatchEnded.
// - The player controller is AMatchPlayerController (HUD, pause menu, end screen).

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Match/MatchGameState.h"
#include "Resources/LoosePickupSpawning.h"
#include "MatchGameMode.generated.h"

class ACore;
class APlayerCharacter;
class UEnemySpawnerComponent;
class UMatchSettings;

UCLASS()
class TEST1_API AMatchGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMatchGameMode();

	virtual void StartPlay() override;
	virtual void Logout(AController* Exiting) override;

	/** Co-op: the 2nd to 4th player spawn around the PlayerStart instead of on top of the first. */
	virtual APawn* SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot) override;

	/** Called by the player when its health reaches 0. Solo: the match is lost. Co-op: the player is
	 *  downed, and the match is lost once every player is down. */
	void HandlePlayerDeath(APlayerCharacter* DeadPlayer, AActor* Killer);

	/** The Core calls this at BeginPlay. One Core per level. */
	void RegisterCore(ACore* InCore);

	/** The level's Core, or null if none was placed. */
	ACore* GetCore() const { return Core.Get(); }

	/** Test cheat: stops enemies, projectiles, spawning and the match clock. The player keeps acting. */
	void SetEnemiesFrozen(bool bFrozen);
	bool AreEnemiesFrozen() const { return bEnemiesFrozen; }

	/** Test cheat (Test1.NextWave): starts the next wave now. */
	void StartNextWaveForTesting();

	const UMatchSettings* GetMatchSettings() const { return MatchSettings; }

	/** The match state every machine sees (clock, waves, points). Valid from StartPlay. */
	AMatchGameState* GetMatchGameState() const { return GetGameState<AMatchGameState>(); }

	float GetMatchSeconds() const;
	bool IsMatchOver() const;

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

	/** Co-op: ends the match once no player is left standing. */
	void CheckEveryoneDown();

	/** Spawns loose pickups once the navmesh has finished building (a level without saved
	 *  navmesh data builds it at runtime). Gives up waiting after MaxNavmeshWaitSeconds. */
	void SpawnLoosePickupsWhenNavmeshReady();

	UFUNCTION()
	void HandleCoreDestroyed(AActor* Killer);

	TWeakObjectPtr<ACore> Core;

	/** World time the clock counts from (moved forward by frozen time). */
	double MatchStartTime = 0.0;
	bool bEnemiesFrozen = false;
	double FrozenAtWorldSeconds = 0.0;
	FTimerHandle UpdateTimerHandle;
	FTimerHandle LoosePickupTimerHandle;
	float NavmeshWaitSeconds = 0.f;
};
