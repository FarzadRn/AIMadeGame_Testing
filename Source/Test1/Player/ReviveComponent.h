// ReviveComponent.h
// UReviveComponent: reviving downed teammates in co-op (see Docs/GDD.md, Multiplayer > Death).
// Goes on the player.
//
// In co-op a player at 0 health is downed: their Stats component counts as dead, so enemies, orbs
// and spawn checks ignore them, and APlayerCharacter stops them moving and acting. A teammate who
// holds E within ReviveRangeCm of them for ReviveSeconds gets them back up with
// ReviveHealthFraction of their max health. Downed players don't bleed out.
//
// - FindDownedTeammate: the nearest downed teammate in reach (the HUD prompt and the E key use it).
// - StartReviving / StopReviving: E pressed and released, on the reviver's machine. The server keeps
//   the count and stops it when the reviver lets go, walks away or goes down, or the teammate is
//   up again. The progress replicates to the reviver for the HUD prompt.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "ReviveComponent.generated.h"

UCLASS(ClassGroup = (Test1), meta = (BlueprintSpawnableComponent))
class TEST1_API UReviveComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UReviveComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** The nearest downed teammate within ReviveRangeCm, or null. */
	APawn* FindDownedTeammate() const;

	/** E pressed next to a downed teammate (runs on the server, or asks it to). */
	void StartReviving(APawn* Teammate);

	/** E released. */
	void StopReviving();

	bool IsReviving() const { return ReviveTarget != nullptr; }

	/** 0 to 1 while reviving. */
	float GetReviveProgress() const { return ReviveProgress; }

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** How long E must be held. */
	UPROPERTY(EditDefaultsOnly, Category = "Revive", meta = (ClampMin = "0.1", Units = "s"))
	float ReviveSeconds = 3.f;

	/** How close the reviver must stay (center to center). */
	UPROPERTY(EditDefaultsOnly, Category = "Revive", meta = (ClampMin = "50", Units = "cm"))
	float ReviveRangeCm = 200.f;

	/** Share of max health the teammate gets back. */
	UPROPERTY(EditDefaultsOnly, Category = "Revive", meta = (ClampMin = "0.01", ClampMax = "1"))
	float ReviveHealthFraction = 0.3f;

private:
	UFUNCTION(Server, Reliable)
	void ServerStartReviving(APawn* Teammate);

	UFUNCTION(Server, Reliable)
	void ServerStopReviving();

	/** Server: starts counting. */
	void BeginReviving(APawn* Teammate);

	/** Server: stops counting and clears the progress. */
	void EndReviving();

	/** Server timer: counts up, checks the conditions, revives at the end. */
	void UpdateRevive();

	/** Both are players, the owner is up, the teammate is down, and they are within RangeCm. */
	bool CanRevive(const APawn* Teammate, float RangeCm) const;

	UPROPERTY(Replicated)
	TObjectPtr<APawn> ReviveTarget;

	UPROPERTY(Replicated)
	float ReviveProgress = 0.f;

	FTimerHandle ReviveTimerHandle;
};
