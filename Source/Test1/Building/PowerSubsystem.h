// PowerSubsystem.h
// UPowerSubsystem: knows every power generator in the match (see Docs/GDD.md, Phase 3 Power).
//
// - A spot is powered when it lies within any generator's radius (no capacity, no stacking).
// - OnPowerChanged fires whenever a generator is placed or goes away; buildings then ask
//   IsPowered() again (ABuildingBase does this for every building).
// - In build mode the build component turns every generator's radius ring on (SetRingsVisible).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "PowerSubsystem.generated.h"

class APowerGenerator;

DECLARE_MULTICAST_DELEGATE(FOnPowerChanged);

UCLASS()
class TEST1_API UPowerSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UPowerSubsystem* Get(const UObject* WorldContext);

	void RegisterGenerator(APowerGenerator& Generator);
	void UnregisterGenerator(APowerGenerator& Generator);

	/** True if Location (2D) is inside a generator's radius. Ignore skips one generator (the one being removed). */
	bool IsPowered(const FVector& Location, const APowerGenerator* Ignore = nullptr) const;

	/** Shows or hides every generator's radius ring (build mode). */
	void SetRingsVisible(bool bVisible);

	FOnPowerChanged OnPowerChanged;

private:
	TArray<TWeakObjectPtr<APowerGenerator>> Generators;
	bool bRingsVisible = false;
};
