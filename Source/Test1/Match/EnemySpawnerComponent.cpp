#include "Match/EnemySpawnerComponent.h"
#include "Stats/StatsComponent.h"

#include "Test1.h"
#include "Components/CapsuleComponent.h"
#include "Enemies/EnemyBase.h"
#include "Enemies/EnemyTypes.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Common/PlayerQueries.h"
#include "GameFramework/PlayerController.h"
#include "NavigationSystem.h"
#include "Common/NavigationHelpers.h"
#include "TimerManager.h"
#include "GameFramework/GameStateBase.h"

namespace
{
	constexpr float UpdateIntervalSeconds = 0.1f;
	constexpr int32 SpawnLocationAttempts = 12;
	/** Roughly half the horizontal field of view, with margin. */
	const float ViewConeMinDot = FMath::Cos(FMath::DegreesToRadians(55.f));
	const FVector EnemyEyeOffset(0.f, 0.f, 100.f);
}

UEnemySpawnerComponent::UEnemySpawnerComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UEnemySpawnerComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopAll();
	Super::EndPlay(EndPlayReason);
}

float UEnemySpawnerComponent::GetMatchSeconds() const
{
	return static_cast<float>(GetWorld()->GetTimeSeconds() - MatchStartTime);
}

// --- Match control ---

void UEnemySpawnerComponent::BeginMatch(const UMatchSettings& InSettings, double InMatchStartTime, float InStrengthMultiplier, float InSpawnRateMultiplier)
{
	Settings = &InSettings;
	StrengthMultiplier = InStrengthMultiplier;
	SpawnRateMultiplier = InSpawnRateMultiplier;
	MatchStartTime = InMatchStartTime;
	NextNormalSpawnTime = MatchStartTime;
	bNormalSpawning = true;

	// Spawn spots are sampled on the first update after the runtime navmesh has finished building.
	GetWorld()->GetTimerManager().SetTimer(UpdateTimerHandle, this, &UEnemySpawnerComponent::UpdateSpawning, UpdateIntervalSeconds, true);
}

void UEnemySpawnerComponent::StopAll()
{
	bNormalSpawning = false;
	WaveQueue.Reset();
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpdateTimerHandle);
	}
}

void UEnemySpawnerComponent::StartWave(int32 WaveNumber)
{
	if (!Settings)
	{
		return;
	}

	FWaveProgress& Progress = Waves.FindOrAdd(WaveNumber);
	const int32 EnemyCount = FMath::RoundToInt(Settings->GetWaveEnemyCount(WaveNumber) * Settings->GetEnemyScale(GetPlayerCount()));
	for (int32 Index = 0; Index < EnemyCount; ++Index)
	{
		if (const FEnemySpawnEntry* Entry = PickFromMix())
		{
			WaveQueue.Add({*Entry, WaveNumber, false});
			++Progress.Pending;
		}
	}

	if (!Settings->BossPerWave.IsEmpty())
	{
		const int32 BossIndex = FMath::Min(WaveNumber - 1, Settings->BossPerWave.Num() - 1);
		WaveQueue.Add({Settings->BossPerWave[BossIndex], WaveNumber, true});
		++Progress.Pending;
	}
	UE_LOG(LogTest1, Log, TEXT("Wave %d: %d enemies plus boss for %d player(s)."), WaveNumber, EnemyCount, GetPlayerCount());

	CheckWaveCleared(WaveNumber);
}

// --- Spawning ---

void UEnemySpawnerComponent::ResumeSpawning(double FrozenSeconds)
{
	bPaused = false;
	MatchStartTime += FrozenSeconds;
	NextNormalSpawnTime += FrozenSeconds;
}

void UEnemySpawnerComponent::UpdateSpawning()
{
	if (bPaused)
	{
		return;
	}
	if (SpawnSpots.IsEmpty())
	{
		BuildSpawnSpots();
	}

	const float PlayerScale = Settings->GetEnemyScale(GetPlayerCount());
	const int32 MaxAlive = FMath::RoundToInt(Settings->MaxAliveEnemies * PlayerScale);

	// Wave enemies first, spread out over time.
	WaveSpawnBudget = WaveQueue.IsEmpty() ? 0.f : WaveSpawnBudget + Settings->WaveSpawnsPerSecond * UpdateIntervalSeconds;
	while (!WaveQueue.IsEmpty() && WaveSpawnBudget >= 1.f && AliveCount < MaxAlive)
	{
		const FPendingSpawn Pending = WaveQueue[0];
		WaveQueue.RemoveAt(0);
		WaveSpawnBudget -= 1.f;
		--Waves.FindOrAdd(Pending.WaveNumber).Pending;

		if (!TrySpawn(Pending.Entry, Pending.WaveNumber, Pending.bBoss))
		{
			CheckWaveCleared(Pending.WaveNumber);
		}
	}

	// Normal spawns only use room the wave queue doesn't need.
	const double Now = GetWorld()->GetTimeSeconds();
	if (bNormalSpawning && Now >= NextNormalSpawnTime && AliveCount + WaveQueue.Num() < MaxAlive)
	{
		if (const FEnemySpawnEntry* Entry = PickFromMix())
		{
			TrySpawn(*Entry, 0);
		}
		NextNormalSpawnTime = Now + 60.0 / FMath::Max(Settings->GetSpawnsPerMinute(GetMatchSeconds()) * SpawnRateMultiplier * PlayerScale, 0.01f);
	}
}

const FEnemySpawnEntry* UEnemySpawnerComponent::PickFromMix() const
{
	float TotalWeight = 0.f;
	for (const FEnemySpawnEntry& Entry : Settings->EnemyMix)
	{
		TotalWeight += Entry.EnemyClass ? Entry.Weight : 0.f;
	}
	if (TotalWeight <= 0.f)
	{
		return nullptr;
	}

	float Roll = FMath::FRand() * TotalWeight;
	for (const FEnemySpawnEntry& Entry : Settings->EnemyMix)
	{
		if (!Entry.EnemyClass)
		{
			continue;
		}
		Roll -= Entry.Weight;
		if (Roll <= 0.f)
		{
			return &Entry;
		}
	}
	return &Settings->EnemyMix.Last();
}

int32 UEnemySpawnerComponent::GetPlayerCount() const
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	return GameState ? FMath::Max(GameState->PlayerArray.Num(), 1) : 1;
}

bool UEnemySpawnerComponent::TrySpawn(const FEnemySpawnEntry& Entry, int32 WaveNumber, bool bBoss)
{
	FVector Location;
	if (!Entry.EnemyClass || !FindSpawnLocation(Location))
	{
		return false;
	}

	const AEnemyBase* Defaults = Entry.EnemyClass->GetDefaultObject<AEnemyBase>();
	const FDataTableRowHandle& TypeHandle = Entry.EnemyTypeOverride.IsNull() ? Defaults->GetEnemyTypeHandle() : Entry.EnemyTypeOverride;
	const FEnemyTypeRow* Type = TypeHandle.IsNull() ? nullptr : TypeHandle.GetRow<FEnemyTypeRow>(TEXT("EnemySpawner"));

	// Spawn spots are on the floor; lift by the (scaled) capsule so the enemy stands on it.
	Location.Z += Defaults->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() * (Type ? Type->Scale : 1.f) + 5.f;
	const FTransform SpawnTransform(FRotator(0.f, FMath::FRandRange(0.f, 360.f), 0.f), Location);

	AEnemyBase* Enemy = GetWorld()->SpawnActorDeferred<AEnemyBase>(Entry.EnemyClass, SpawnTransform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Enemy)
	{
		return false;
	}

	Enemy->SetEnemyType(TypeHandle);
	Enemy->SetStrength(Settings->GetStrength(GetMatchSeconds()) * StrengthMultiplier);
	const float HealthMultiplier = Entry.HealthMultiplier * (bBoss ? Settings->GetBossHealthScale(GetPlayerCount()) : 1.f);
	if (!FMath::IsNearlyEqual(HealthMultiplier, 1.f))
	{
		Enemy->SetHealthMultiplier(HealthMultiplier);
	}
	Enemy->SetWaveNumber(WaveNumber);
	Enemy->FinishSpawning(SpawnTransform);
	if (bBoss)
	{
		const UStatsComponent* BossStats = Enemy->FindComponentByClass<UStatsComponent>();
		UE_LOG(LogTest1, Log, TEXT("Wave %d boss spawned with %.0f max health."), WaveNumber, BossStats ? BossStats->GetMaxHealth() : 0.f);
	}

	if (WaveNumber > 0)
	{
		Enemy->ApplyWaveOverlay(Settings->WaveOverlayMaterial);
		++Waves.FindOrAdd(WaveNumber).Alive;
	}
	Enemy->OnEnemyDied.AddUObject(this, &UEnemySpawnerComponent::HandleEnemyDied);
	++AliveCount;
	return true;
}

void UEnemySpawnerComponent::HandleEnemyDied(AEnemyBase* Enemy)
{
	AliveCount = FMath::Max(0, AliveCount - 1);

	const int32 WaveNumber = Enemy ? Enemy->GetWaveNumber() : 0;
	if (WaveNumber > 0)
	{
		FWaveProgress& Progress = Waves.FindOrAdd(WaveNumber);
		Progress.Alive = FMath::Max(0, Progress.Alive - 1);
		CheckWaveCleared(WaveNumber);
	}
}

void UEnemySpawnerComponent::CheckWaveCleared(int32 WaveNumber)
{
	FWaveProgress& Progress = Waves.FindOrAdd(WaveNumber);
	if (!Progress.bCleared && Progress.Pending <= 0 && Progress.Alive <= 0)
	{
		Progress.bCleared = true;
		OnWaveCleared.Broadcast(WaveNumber);
	}
}

// --- Spawn locations ---

void UEnemySpawnerComponent::BuildSpawnSpots()
{
	SpawnSpots.Reset();

	UWorld& World = *GetWorld();
	if (Test1Nav::IsNavmeshBuilding(World))
	{
		return;
	}

	// Only navmesh connected to the Core: never on top of ruins or props.
	FVector CoreLocation = FVector::ZeroVector;
	const bool bHasCore = Test1Nav::FindCoreNavLocation(World, CoreLocation);

	TArray<FVector> Samples;
	Samples.Reserve(Settings->EdgeSampleCount);
	FVector Center = FVector::ZeroVector;
	for (int32 Index = 0; Index < Settings->EdgeSampleCount; ++Index)
	{
		FNavLocation Sample;
		if (Test1Nav::GetRandomPoint(World, bHasCore, CoreLocation, Sample))
		{
			Samples.Add(Sample.Location);
			Center += Sample.Location;
		}
	}
	if (Samples.IsEmpty())
	{
		// Retried every update; warn once.
		UE_CLOG(!bWarnedNoNavmesh, LogTest1, Warning, TEXT("Enemy spawner: the level has no navmesh; no enemies will spawn."));
		bWarnedNoNavmesh = true;
		return;
	}
	Center /= Samples.Num();

	// Farthest from the center of the walkable area first; keep the outer band.
	Samples.Sort([&Center](const FVector& A, const FVector& B)
	{
		return FVector::DistSquared2D(A, Center) > FVector::DistSquared2D(B, Center);
	});
	const int32 KeepCount = FMath::Max(1, FMath::CeilToInt(Samples.Num() * Settings->EdgeBandFraction));
	SpawnSpots.Append(Samples.GetData(), KeepCount);
}

bool UEnemySpawnerComponent::FindSpawnLocation(FVector& OutLocation) const
{
	if (SpawnSpots.IsEmpty())
	{
		return false;
	}

	const TArray<APawn*> Players = Test1Players::GetPlayerPawns(this);
	const float MinDistanceSquared = FMath::Square(Settings->MinSpawnDistanceFromPlayerCm);

	// Fallback if every try is too close or visible: the spot farthest from every player we saw.
	FVector FarthestSpot = SpawnSpots[0];
	float FarthestDistanceSquared = -1.f;

	for (int32 Attempt = 0; Attempt < SpawnLocationAttempts; ++Attempt)
	{
		const FVector& Spot = SpawnSpots[FMath::RandRange(0, SpawnSpots.Num() - 1)];
		float DistanceSquared = TNumericLimits<float>::Max();   // to the closest player
		for (const APawn* Player : Players)
		{
			DistanceSquared = FMath::Min(DistanceSquared, FVector::DistSquared(Spot, Player->GetActorLocation()));
		}
		if (DistanceSquared > FarthestDistanceSquared)
		{
			FarthestSpot = Spot;
			FarthestDistanceSquared = DistanceSquared;
		}

		if (DistanceSquared >= MinDistanceSquared && !(Settings->bAvoidPlayerView && IsVisibleToAnyPlayer(Spot)))
		{
			OutLocation = Spot;
			return true;
		}
	}

	OutLocation = FarthestSpot;
	return true;
}

bool UEnemySpawnerComponent::IsVisibleToAnyPlayer(const FVector& Location) const
{
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APlayerController* PlayerController = It->Get(); PlayerController && IsVisibleTo(*PlayerController, Location))
		{
			return true;
		}
	}
	return false;
}

bool UEnemySpawnerComponent::IsVisibleTo(const APlayerController& PlayerController, const FVector& Location) const
{

	FVector ViewLocation;
	FRotator ViewRotation;
	PlayerController.GetPlayerViewPoint(ViewLocation, ViewRotation);

	const FVector TargetPoint = Location + EnemyEyeOffset;
	const FVector ToTarget = (TargetPoint - ViewLocation).GetSafeNormal();
	if (FVector::DotProduct(ViewRotation.Vector(), ToTarget) < ViewConeMinDot)
	{
		return false;
	}

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(SpawnVisibility), false, PlayerController.GetPawn());
	return !GetWorld()->LineTraceTestByChannel(ViewLocation, TargetPoint, ECC_Visibility, QueryParams);
}
