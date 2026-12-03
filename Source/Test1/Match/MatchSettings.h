// MatchSettings.h
// UMatchSettings: every match number in one Data Asset (DA_MatchSettings), so difficulty or test
// setups are just different assets (see Docs/GDD.md, Match flow).
//
// - Waves: wave n starts at n * WaveIntervalSeconds with EnemiesPerWaveStep * n enemies (wave 1:
//   times FirstWaveEnemyMultiplier) from
//   EnemyMix, plus one extra boss from BossPerWave. The last wave ends normal spawning.
// - Normal spawning: SpawnsPerMinute(t) = BaseSpawnsPerMinute * SpawnRateGrowthPerMinute^(t/60).
// - Strength(t) = StrengthGrowthPerMinute^(t/60), applied to enemy health and damage at spawn.
// - Spawn locations: the outer band of the walkable area (far from the map's center), away from
//   the player and out of their view.
// - Co-op scaling: with N players, wave sizes, normal spawn rate and the alive cap are multiplied
//   by 1 + ExtraEnemiesPerExtraPlayer * (N - 1); wave bosses get 1 + ExtraBossHealthPerExtraPlayer
//   * (N - 1) times the health.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/DataTable.h"
#include "MatchSettings.generated.h"

class AEnemyBase;
class UMaterialInterface;

/** One choice in a weighted enemy pick. Weight is relative: 60/25/15 means 60%, 25%, 15%. */
USTRUCT(BlueprintType)
struct TEST1_API FEnemySpawnEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
	TSubclassOf<AEnemyBase> EnemyClass;

	/** Optional: use this DT_EnemyTypes row instead of the Blueprint's own (e.g. Boss_Wave2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (RowType = "/Script/Test1.EnemyTypeRow"))
	FDataTableRowHandle EnemyTypeOverride;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0"))
	float Weight = 1.f;

	/** Multiplies the spawned enemy's max health (e.g. a weaker first-wave boss). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0.01"))
	float HealthMultiplier = 1.f;
};

UCLASS(BlueprintType)
class TEST1_API UMatchSettings : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// --- Waves ---

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waves", meta = (ClampMin = "1"))
	int32 WaveCount = 4;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waves", meta = (ClampMin = "1", Units = "s"))
	float WaveIntervalSeconds = 300.f;

	/** Wave n has EnemiesPerWaveStep * n enemies (not counting its boss). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waves", meta = (ClampMin = "0"))
	int32 EnemiesPerWaveStep = 20;

	/** Wave 1's enemy count is multiplied by this (a gentler first wave); later waves are unchanged. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waves", meta = (ClampMin = "0"))
	float FirstWaveEnemyMultiplier = 0.5f;

	/** Boss added to each wave: entry 0 for wave 1, and so on. Later waves reuse the last entry. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waves")
	TArray<FEnemySpawnEntry> BossPerWave;

	/** Overlay (orange glow) put on every wave enemy's meshes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waves")
	TObjectPtr<UMaterialInterface> WaveOverlayMaterial;

	/** Wave enemies spawn spread out at this rate, so a big wave doesn't stall a frame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Waves", meta = (ClampMin = "1"))
	float WaveSpawnsPerSecond = 40.f;

	// --- Normal spawning and scaling ---

	/** Normal spawns and wave enemies (bosses excluded) are picked from this list by weight. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawning")
	TArray<FEnemySpawnEntry> EnemyMix;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawning", meta = (ClampMin = "0"))
	float BaseSpawnsPerMinute = 2.75f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawning", meta = (ClampMin = "1"))
	float SpawnRateGrowthPerMinute = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawning", meta = (ClampMin = "1"))
	float StrengthGrowthPerMinute = 1.1f;

	/** Spawns wait while this many spawned enemies are alive. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawning", meta = (ClampMin = "1"))
	int32 MaxAliveEnemies = 150;

	// --- Co-op ---

	/** Extra enemies per player beyond the first (0.5: 2 players 1.5x, 4 players 2.5x). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Co-op", meta = (ClampMin = "0"))
	float ExtraEnemiesPerExtraPlayer = 0.5f;

	/** Extra wave boss health per player beyond the first (0.5: 2 players 1.5x). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Co-op", meta = (ClampMin = "0"))
	float ExtraBossHealthPerExtraPlayer = 0.5f;

	// --- Spawn locations ---

	/** Random walkable points sampled at match start to find the map's edge. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Locations", meta = (ClampMin = "10"))
	int32 EdgeSampleCount = 400;

	/** Fraction of samples, farthest from the map center, used as spawn spots (0.2 = outer 20%). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Locations", meta = (ClampMin = "0.01", ClampMax = "1"))
	float EdgeBandFraction = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Locations", meta = (ClampMin = "0", Units = "cm"))
	float MinSpawnDistanceFromPlayerCm = 2000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn Locations")
	bool bAvoidPlayerView = true;

	// --- Formulas ---

	float GetWaveStartTime(int32 WaveNumber) const { return WaveNumber * WaveIntervalSeconds; }
	float GetFinalWaveTime() const { return GetWaveStartTime(WaveCount); }
	int32 GetWaveEnemyCount(int32 WaveNumber) const
	{
		const int32 Count = EnemiesPerWaveStep * WaveNumber;
		return WaveNumber == 1 ? FMath::RoundToInt(Count * FirstWaveEnemyMultiplier) : Count;
	}
	float GetSpawnsPerMinute(float MatchSeconds) const { return BaseSpawnsPerMinute * FMath::Pow(SpawnRateGrowthPerMinute, MatchSeconds / 60.f); }
	float GetStrength(float MatchSeconds) const { return FMath::Pow(StrengthGrowthPerMinute, MatchSeconds / 60.f); }
	float GetEnemyScale(int32 PlayerCount) const { return 1.f + ExtraEnemiesPerExtraPlayer * FMath::Max(PlayerCount - 1, 0); }
	float GetBossHealthScale(int32 PlayerCount) const { return 1.f + ExtraBossHealthPerExtraPlayer * FMath::Max(PlayerCount - 1, 0); }
};
