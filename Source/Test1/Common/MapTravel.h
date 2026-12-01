// MapTravel.h
// One place for switching between the main menu (Project Settings > Test1) and a match level
// (picked in level select, from DT_Levels).

#pragma once

#include "CoreMinimal.h"
#include "UObject/SoftObjectPtr.h"

class UWorld;

namespace MapTravel
{
	void OpenMainMenu(const UObject* WorldContext);
	void OpenMatch(const UObject* WorldContext, const TSoftObjectPtr<UWorld>& LevelMap);
}
