// Test1SaveGame.h
// UTest1SaveGame: the permanent save (see Docs/GDD.md, Saving): unspent talent points and the
// IDs (row names) of unlocked talent nodes. Read and written only by UMetaProgressionSubsystem.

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

	UPROPERTY()
	TArray<FName> UnlockedNodes;
};
