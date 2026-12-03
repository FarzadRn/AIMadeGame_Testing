// MatchGameState.h
// AMatchGameState: the match state the whole team shares (see Docs/GDD.md, Multiplayer).
//
// - The team pool: Wood, Stone and Iron (Resource.*) belong to the team, not to one player.
//   UResourcesComponent reads and spends them here; ammo stays on each player.
// - Defense Workshop purchases: bought once for the whole team. UCraftingComponent applies each
//   purchase's effects to every player (OnDefenseUpgradeBought).
// Changes happen on the server only. Both lists replicate to every client, whose OnReps compare old
// and new values and fire the same events the server fired, so HUDs and menus work on every machine.
// - Match progress: clock, waves, state, enemies left, points, the Core and the match settings.
//   AMatchGameMode runs the match on the server and writes them here; the HUD, menus and end screen
//   of every player read them here. Wave and match-end events reach every machine as multicasts,
//   which also save each player's own meta points (wave-clear points, level progress) locally.
// Solo play uses it the same way.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "GameplayTagContainer.h"
#include "Items/PurchaseCount.h"
#include "Resources/ResourceCost.h"
#include "MatchGameState.generated.h"

class ACore;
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

DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnTeamResourceChangedSignature, const FGameplayTag& /*ResourceTag*/, float /*NewAmount*/, float /*Delta*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnDefenseUpgradeBoughtSignature, FName /*RowName*/);

UCLASS()
class TEST1_API AMatchGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	/** Null outside a match (main menu). */
	static AMatchGameState* Get(const UObject* WorldContextObject);

	/** True for tags kept in the team pool (Resource.*). */
	static bool IsTeamResource(const FGameplayTag& ResourceTag);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** True with more than one player in the match (co-op rules: downed instead of dead). */
	bool IsCoop() const { return PlayerArray.Num() > 1; }

	// --- Match progress (read anywhere; written by AMatchGameMode on the server) ---

	UFUNCTION(BlueprintPure, Category = "Match")
	const UMatchSettings* GetMatchSettings() const { return MatchSettings; }

	/** The level's Core, or null if none was placed. */
	ACore* GetCore() const { return Core; }

	/** Seconds since the match started; stops while frozen (cheat) and when the match ends. */
	UFUNCTION(BlueprintPure, Category = "Match")
	float GetMatchSeconds() const;

	UFUNCTION(BlueprintPure, Category = "Match")
	EMatchState GetMatchState() const { return MatchState; }

	UFUNCTION(BlueprintPure, Category = "Match")
	bool IsMatchOver() const { return MatchState == EMatchState::Victory || MatchState == EMatchState::Defeat; }

	int32 GetWavesStarted() const { return WavesStarted; }
	int32 GetWavesCleared() const { return WavesCleared; }
	/** Talent points each cleared wave gives on this level (DT_Levels). */
	int32 GetPointsPerWaveCleared() const { return PointsPerWaveCleared; }
	/** Spawned enemies alive plus wave enemies still waiting to spawn (updated 4 times a second). */
	int32 GetEnemiesRemaining() const { return EnemiesRemaining; }
	/** Talent points earned this match. */
	int32 GetPointsEarned() const { return PointsEarned; }

	// Server only:
	void InitMatch(const UMatchSettings* InSettings, int32 InPointsPerWaveCleared);
	void SetCore(ACore* InCore) { Core = InCore; }
	/** FrozenSeconds >= 0 stops the clock at that time; < 0 runs it from StartServerSeconds. */
	void SetClock(double StartServerSeconds, float FrozenSeconds);
	void SetMatchState(EMatchState NewState) { MatchState = NewState; }
	void SetEnemiesRemaining(int32 Count) { EnemiesRemaining = Count; }

	// --- Events on every machine (the game mode calls these on the server) ---

	UFUNCTION(NetMulticast, Reliable)
	void MulticastWaveStarted(int32 WaveNumber);

	/** PointsGranted: talent points this clear gave each player (0 when the Core gives no more). */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastWaveCleared(int32 WaveNumber, int32 PointsGranted, int32 TotalWavesCleared, int32 TotalPointsEarned);

	UFUNCTION(NetMulticast, Reliable)
	void MulticastMatchEnded(bool bVictory, float FinalSeconds, int32 FinalWavesCleared, int32 FinalPointsEarned);

	UPROPERTY(BlueprintAssignable, Category = "Match")
	FOnWaveEventSignature OnWaveStarted;

	UPROPERTY(BlueprintAssignable, Category = "Match")
	FOnWaveEventSignature OnWaveCleared;

	UPROPERTY(BlueprintAssignable, Category = "Match")
	FOnMatchEndedSignature OnMatchEnded;

	// --- Team pool ---

	float GetTeamResource(const FGameplayTag& ResourceTag) const { return Test1Resources::GetAmount(TeamResources, ResourceTag); }

	/** Server only. Returns the amount added. */
	float AddTeamResource(const FGameplayTag& ResourceTag, float Amount);

	/** Server only. Returns false (and changes nothing) if the pool has less. */
	bool SpendTeamResource(const FGameplayTag& ResourceTag, float Amount);

	FOnTeamResourceChangedSignature OnTeamResourceChanged;

	// --- Defense Workshop ---

	int32 GetDefensePurchaseCount(FName RowName) const { return Test1Purchases::GetCount(DefensePurchases, RowName); }
	const TArray<FPurchaseCount>& GetDefensePurchases() const { return DefensePurchases; }

	/** Server only: counts one purchase and fires OnDefenseUpgradeBought. */
	void AddDefensePurchase(FName RowName);

	/** Fires once per purchase, on the server and on every client. */
	FOnDefenseUpgradeBoughtSignature OnDefenseUpgradeBought;

private:
	UFUNCTION()
	void OnRep_TeamResources(const TArray<FResourceAmount>& OldTeamResources);

	UFUNCTION()
	void OnRep_DefensePurchases(const TArray<FPurchaseCount>& OldDefensePurchases);

	UPROPERTY(ReplicatedUsing = OnRep_TeamResources)
	TArray<FResourceAmount> TeamResources;

	UPROPERTY(ReplicatedUsing = OnRep_DefensePurchases)
	TArray<FPurchaseCount> DefensePurchases;

	/** True on a machine with a local player (not on a dedicated server): it keeps that player's save. */
	bool HasLocalPlayer() const;

	UPROPERTY(Replicated)
	TObjectPtr<const UMatchSettings> MatchSettings;

	UPROPERTY(Replicated)
	TObjectPtr<ACore> Core;

	UPROPERTY(Replicated)
	EMatchState MatchState = EMatchState::InProgress;

	UPROPERTY(Replicated)
	double MatchStartServerSeconds = 0.0;

	UPROPERTY(Replicated)
	float FrozenMatchSeconds = 0.f;

	UPROPERTY(Replicated)
	int32 WavesStarted = 0;

	UPROPERTY(Replicated)
	int32 WavesCleared = 0;

	UPROPERTY(Replicated)
	int32 PointsPerWaveCleared = 1;

	UPROPERTY(Replicated)
	int32 EnemiesRemaining = 0;

	UPROPERTY(Replicated)
	int32 PointsEarned = 0;
};
