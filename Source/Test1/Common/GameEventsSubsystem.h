// GameEventsSubsystem.h
// UGameEventsSubsystem: a per-world hub for gameplay events that many unrelated objects raise
// and few listen to (mainly the HUD). Raisers don't need to know who listens.
//
// - OnDamageDealt: every damage event applied by any UStatsComponent (HUD damage numbers).
// - OnMythicalArmorDropped: a boss dropped Mythical armor for this pawn (HUD popup).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GameEventsSubsystem.generated.h"

class APawn;
class UStatsComponent;
struct FDamageInfo;

DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnDamageDealtNative, const UStatsComponent* /*Target*/, const FDamageInfo& /*DamageInfo*/, float /*DamageTaken*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnMythicalArmorDroppedNative, APawn* /*Receiver*/);

UCLASS()
class TEST1_API UGameEventsSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	FOnDamageDealtNative OnDamageDealt;
	FOnMythicalArmorDroppedNative OnMythicalArmorDropped;
};
