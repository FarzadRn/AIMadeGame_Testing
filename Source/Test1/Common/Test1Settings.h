// Test1Settings.h
// UTest1Settings: the "Project Settings > Game > Test1" page. Project-wide asset references that
// code outside a level needs (menus, the talent subsystem). Values live in Config/DefaultGame.ini.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Test1Settings.generated.h"

class UDataTable;
class UWorld;

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Test1"))
class TEST1_API UTest1Settings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	static const UTest1Settings& Get() { return *GetDefault<UTest1Settings>(); }

	/** DT_TalentNodes (row struct TalentNodeRow). */
	UPROPERTY(Config, EditAnywhere, Category = "Talents", meta = (RequiredAssetDataTags = "RowStructure=/Script/Test1.TalentNodeRow"))
	TSoftObjectPtr<UDataTable> TalentTable;

	UPROPERTY(Config, EditAnywhere, Category = "Maps")
	TSoftObjectPtr<UWorld> MainMenuMap;

	/** The level a match is played in. */
	UPROPERTY(Config, EditAnywhere, Category = "Maps")
	TSoftObjectPtr<UWorld> MatchMap;
};
