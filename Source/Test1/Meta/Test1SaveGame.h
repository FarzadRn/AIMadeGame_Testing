// Test1SaveGame.h
// UTest1SaveGame: the permanent save (see Docs/GDD.md, Saving): unspent talent points and the
// owned rank of each talent node (row name -> rank). Also level progress: unlocked levels and
// the best wave reached per level (DT_Levels row names). Read and written only by UMetaProgressionSubsystem.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Test1SaveGame.generated.h"

UCLASS()
class TEST1_API UTest1SaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	int32 UnspentPoints = 0;

	/** Owned rank per talent node (row name). Missing = not owned. */
	UPROPERTY()
	TMap<FName, int32> NodeRanks;

	/** Old saves (before ranks): moved into NodeRanks at rank 1 on load. */
	UPROPERTY()
	TArray<FName> UnlockedNodes;

	/** Levels unlocked beyond the first one (row names of DT_Levels). */
	UPROPERTY()
	TArray<FName> UnlockedLevels;

	/** Highest wave reached per level. */
	UPROPERTY()
	TMap<FName, int32> BestWaveReached;

	/** Master volume for all game sounds, 0 to 1 (pause and main menu slider). */
	UPROPERTY()
	float MasterVolume = 1.f;
};
