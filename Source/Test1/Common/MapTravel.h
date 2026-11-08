// MapTravel.h
// One place for switching between the main menu and the match level (maps set in
// Project Settings > Test1).

#pragma once

#include "CoreMinimal.h"

namespace MapTravel
{
	void OpenMainMenu(const UObject* WorldContext);
	void OpenMatch(const UObject* WorldContext);
}
