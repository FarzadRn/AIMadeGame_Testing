#include "Meta/MetaProgressionSubsystem.h"

#include "Test1.h"
#include "Common/Test1GameplayTags.h"
#include "Common/Test1Settings.h"
#include "Engine/DataTable.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Meta/Test1SaveGame.h"
#include "Player/PlayerCharacter.h"
#include "Stats/StatsComponent.h"

namespace
{
	const FString SaveSlotName = TEXT("Test1Save");
	constexpr int32 SaveUserIndex = 0;

	UMetaProgressionSubsystem* FindSubsystem(const UWorld* World)
	{
		const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
		return GameInstance ? GameInstance->GetSubsystem<UMetaProgressionSubsystem>() : nullptr;
	}

	/** Branches whose nodes apply to every class. */
	bool IsSharedBranch(ETalentBranch Branch)
	{
		return Branch == ETalentBranch::Root || Branch == ETalentBranch::Melee || Branch == ETalentBranch::Builder;
	}

#if !UE_BUILD_SHIPPING
	FAutoConsoleCommandWithWorldAndArgs AddTalentPointsCommand(
		TEXT("Test1.AddTalentPoints"),
		TEXT("Test1.AddTalentPoints N: adds N talent points to the save."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			if (UMetaProgressionSubsystem* Meta = FindSubsystem(World))
			{
				Meta->AddPoints(Args.IsEmpty() ? 1 : FCString::Atoi(*Args[0]));
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs ResetSaveCommand(
		TEXT("Test1.ResetSave"),
		TEXT("Test1.ResetSave: removes all talent points and unlocked talents."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UMetaProgressionSubsystem* Meta = FindSubsystem(World))
			{
				Meta->ResetSave();
			}
		}));
#endif
}

void UMetaProgressionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	SaveData = Cast<UTest1SaveGame>(UGameplayStatics::LoadGameFromSlot(SaveSlotName, SaveUserIndex));
	if (!SaveData)
	{
		SaveData = Cast<UTest1SaveGame>(UGameplayStatics::CreateSaveGameObject(UTest1SaveGame::StaticClass()));
	}
}

void UMetaProgressionSubsystem::Save()
{
	UGameplayStatics::SaveGameToSlot(SaveData, SaveSlotName, SaveUserIndex);
	OnChanged.Broadcast();
}

const UDataTable* UMetaProgressionSubsystem::GetTalentTable() const
{
	return UTest1Settings::Get().TalentTable.LoadSynchronous();
}

// --- Points and nodes ---

int32 UMetaProgressionSubsystem::GetUnspentPoints() const
{
	return SaveData->UnspentPoints;
}

bool UMetaProgressionSubsystem::IsNodeOwned(FName NodeId) const
{
	return SaveData->UnlockedNodes.Contains(NodeId);
}

ETalentNodeState UMetaProgressionSubsystem::GetNodeState(FName NodeId) const
{
	const UDataTable* Table = GetTalentTable();
	const FTalentNodeRow* Node = Table ? Table->FindRow<FTalentNodeRow>(NodeId, TEXT("GetNodeState")) : nullptr;
	if (!Node)
	{
		return ETalentNodeState::Locked;
	}
	if (IsNodeOwned(NodeId))
	{
		return ETalentNodeState::Owned;
	}
	if (Node->bComingSoon)
	{
		return ETalentNodeState::ComingSoon;
	}
	for (const FName& Parent : Node->Parents)
	{
		if (!IsNodeOwned(Parent))
		{
			return ETalentNodeState::Locked;
		}
	}
	return SaveData->UnspentPoints >= Node->Cost ? ETalentNodeState::Buyable : ETalentNodeState::NotEnoughPoints;
}

bool UMetaProgressionSubsystem::TryBuyNode(FName NodeId)
{
	if (GetNodeState(NodeId) != ETalentNodeState::Buyable)
	{
		return false;
	}

	const FTalentNodeRow* Node = GetTalentTable()->FindRow<FTalentNodeRow>(NodeId, TEXT("TryBuyNode"));
	SaveData->UnspentPoints -= Node->Cost;
	SaveData->UnlockedNodes.Add(NodeId);
	Save();
	return true;
}

void UMetaProgressionSubsystem::AddPoints(int32 Points)
{
	if (Points == 0)
	{
		return;
	}
	SaveData->UnspentPoints = FMath::Max(0, SaveData->UnspentPoints + Points);
	Save();
}

void UMetaProgressionSubsystem::ResetSave()
{
	SaveData->UnspentPoints = 0;
	SaveData->UnlockedNodes.Reset();
	SaveData->UnlockedLevels.Reset();
	SaveData->BestWaveReached.Reset();
	Save();
	UE_LOG(LogTest1, Log, TEXT("Save reset (talents and level progress)."));
}

// --- Match start ---

void UMetaProgressionSubsystem::ApplyTalents(APlayerCharacter& Player) const
{
	Player.AddUnlockedTag(SelectedClass == ETalentBranch::Mage ? Test1Tags::Class_Mage : Test1Tags::Class_Gunner);

	const UDataTable* Table = GetTalentTable();
	if (!Table)
	{
		UE_LOG(LogTest1, Warning, TEXT("No talent table set in Project Settings > Test1; no talents applied."));
		return;
	}

	for (const FName& NodeId : SaveData->UnlockedNodes)
	{
		const FTalentNodeRow* Node = Table->FindRow<FTalentNodeRow>(NodeId, TEXT("ApplyTalents"), false);
		if (!Node || !(IsSharedBranch(Node->Branch) || Node->Branch == SelectedClass))
		{
			continue;
		}

		for (const FTalentEffect& Effect : Node->Effects)
		{
			if (Effect.EffectType == ETalentEffectType::Unlock)
			{
				Player.AddUnlockedTag(Effect.UnlockTag);
			}
			else
			{
				Player.GetStatsComponent()->AddModifier(Effect.StatModifier);
			}
		}
	}
}

// --- Levels ---

const UDataTable* UMetaProgressionSubsystem::GetLevelTable() const
{
	return UTest1Settings::Get().LevelTable.LoadSynchronous();
}

TArray<FName> UMetaProgressionSubsystem::GetVisibleLevels() const
{
	TArray<FName> Visible;
	if (const UDataTable* Table = GetLevelTable())
	{
		Table->ForeachRow<FLevelRow>(TEXT("GetVisibleLevels"), [&Visible](const FName& RowName, const FLevelRow& Row)
		{
			if (!Row.bHidden)
			{
				Visible.Add(RowName);
			}
		});
	}
	return Visible;
}

FName UMetaProgressionSubsystem::GetPreviousLevel(FName LevelId) const
{
	const TArray<FName> Visible = GetVisibleLevels();
	const int32 Index = Visible.IndexOfByKey(LevelId);
	return Index > 0 ? Visible[Index - 1] : NAME_None;
}

bool UMetaProgressionSubsystem::IsLevelUnlocked(FName LevelId) const
{
	const TArray<FName> Visible = GetVisibleLevels();
	return (!Visible.IsEmpty() && Visible[0] == LevelId) || SaveData->UnlockedLevels.Contains(LevelId);
}

int32 UMetaProgressionSubsystem::GetBestWaveReached(FName LevelId) const
{
	const int32* Best = SaveData->BestWaveReached.Find(LevelId);
	return Best ? *Best : 0;
}

void UMetaProgressionSubsystem::NotifyWaveReached(const UWorld& World, int32 WaveNumber)
{
	FName CurrentLevel = NAME_None;
	const FLevelRow* CurrentRow = GetLevelRowForWorld(World, &CurrentLevel);
	if (!CurrentRow || WaveNumber <= GetBestWaveReached(CurrentLevel))
	{
		return;
	}

	SaveData->BestWaveReached.Add(CurrentLevel, WaveNumber);
	if (!CurrentRow->bHidden && WaveNumber >= CurrentRow->WaveToUnlockNext)
	{
		const TArray<FName> Visible = GetVisibleLevels();
		const int32 Index = Visible.IndexOfByKey(CurrentLevel);
		if (Visible.IsValidIndex(Index + 1) && !SaveData->UnlockedLevels.Contains(Visible[Index + 1]))
		{
			SaveData->UnlockedLevels.Add(Visible[Index + 1]);
			UE_LOG(LogTest1, Log, TEXT("Level %s unlocked."), *Visible[Index + 1].ToString());
		}
	}
	Save();
}

const FLevelRow* UMetaProgressionSubsystem::GetLevelRowForWorld(const UWorld& World, FName* OutLevelId) const
{
	const UDataTable* Table = GetLevelTable();
	if (!Table)
	{
		return nullptr;
	}

	// Find the row whose map is the world being played (PIE adds a prefix to the package name).
	const FString CurrentPackage = UWorld::RemovePIEPrefix(World.GetOutermost()->GetName());
	const FLevelRow* Found = nullptr;
	Table->ForeachRow<FLevelRow>(TEXT("GetLevelRowForWorld"), [&](const FName& RowName, const FLevelRow& Row)
	{
		if (!Found && Row.Map.ToSoftObjectPath().GetLongPackageName() == CurrentPackage)
		{
			Found = &Row;
			if (OutLevelId)
			{
				*OutLevelId = RowName;
			}
		}
	});
	return Found;
}

// --- Settings ---

float UMetaProgressionSubsystem::GetMasterVolume() const
{
	return SaveData->MasterVolume;
}

void UMetaProgressionSubsystem::SetMasterVolume(float NewVolume, bool bSave)
{
	SaveData->MasterVolume = FMath::Clamp(NewVolume, 0.f, 1.f);
	if (bSave)
	{
		UGameplayStatics::SaveGameToSlot(SaveData, SaveSlotName, SaveUserIndex);
	}
}
