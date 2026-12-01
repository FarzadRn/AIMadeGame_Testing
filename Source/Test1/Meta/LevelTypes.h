// LevelTypes.h
// FLevelRow: one playable level, a row of DT_Levels (see Docs/GDD.md, Levels). Row order in the
// table is level order: the first visible row is always unlocked, and each level unlocks the
// next visible one once a match in it reaches WaveToUnlockNext. Hidden rows (test maps) never
// show in level select.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "LevelTypes.generated.h"

class UTexture2D;
class UWorld;

USTRUCT(BlueprintType)
struct TEST1_API FLevelRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Name on the level card, e.g. "Dwarven Escape". */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level")
	TSoftObjectPtr<UWorld> Map;

	/** Optional picture on the level card. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level")
	TSoftObjectPtr<UTexture2D> PreviewImage;

	/** Reaching (spawning) this wave in this level unlocks the next level. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level", meta = (ClampMin = "1"))
	int32 WaveToUnlockNext = 2;

	/** Test maps: playable from the editor, never shown in level select. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Level")
	bool bHidden = false;
};
