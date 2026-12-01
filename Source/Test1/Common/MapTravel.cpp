#include "Common/MapTravel.h"

#include "Test1.h"
#include "Common/Test1Settings.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	void OpenMap(const UObject* WorldContext, const TSoftObjectPtr<UWorld>& Map, const TCHAR* SettingName)
	{
		if (Map.IsNull())
		{
			UE_LOG(LogTest1, Error, TEXT("Project Settings > Test1 > %s is not set."), SettingName);
			return;
		}
		UGameplayStatics::OpenLevelBySoftObjectPtr(WorldContext, Map);
	}
}

void MapTravel::OpenMainMenu(const UObject* WorldContext)
{
	OpenMap(WorldContext, UTest1Settings::Get().MainMenuMap, TEXT("Main Menu Map"));
}

void MapTravel::OpenMatch(const UObject* WorldContext, const TSoftObjectPtr<UWorld>& LevelMap)
{
	OpenMap(WorldContext, LevelMap, TEXT("DT_Levels row Map"));
}
