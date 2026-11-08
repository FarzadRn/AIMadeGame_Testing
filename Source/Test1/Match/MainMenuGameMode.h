// MainMenuGameMode.h
// AMainMenuGameMode: game mode of L_MainMenu (mapped by the GameModeMapPrefixes entry in
// Config/DefaultEngine.ini, so the level itself needs no setup). No pawn; the controller shows
// the main menu.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "MainMenuGameMode.generated.h"

UCLASS()
class TEST1_API AMainMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMainMenuGameMode();
};
