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

	FAutoConsoleCommandWithWorldAndArgs PlayAsMageCommand(
		TEXT("Test1.PlayAsMage"),
		TEXT("Test1.PlayAsMage: restarts the current level as a Mage owning every Mage talent (testing; the save is not changed)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (UMetaProgressionSubsystem* Meta = FindSubsystem(World))
			{
				Meta->SetDebugOwnAllNodesOf(ETalentBranch::Mage);
				UGameplayStatics::OpenLevel(World, FName(*UGameplayStatics::GetCurrentLevelName(World)));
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
	// Saves from before ranks: every owned node is rank 1.
	for (const FName& NodeId : SaveData->UnlockedNodes)
	{
		int32& Rank = SaveData->NodeRanks.FindOrAdd(NodeId);
		Rank = FMath::Max(1, Rank);
	}
	SaveData->UnlockedNodes.Reset();

#if !UE_BUILD_SHIPPING
	// Automated tests: "-PlayAsMage" on the command line works like Test1.PlayAsMage from the start.
	if (FParse::Param(FCommandLine::Get(), TEXT("PlayAsMage")))
	{
		SetDebugOwnAllNodesOf(ETalentBranch::Mage);
	}
	// "-OwnBuilder": every Builder node counts as owned (power tests); the save is not changed.
	bDebugOwnBuilder = FParse::Param(FCommandLine::Get(), TEXT("OwnBuilder"));
#endif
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

int32 UMetaProgressionSubsystem::GetNodeRank(FName NodeId) const
{
	return SaveData->NodeRanks.FindRef(NodeId);
}

bool UMetaProgressionSubsystem::IsNodeOwned(FName NodeId) const
{
	return GetNodeRank(NodeId) > 0;
}

bool UMetaProgressionSubsystem::IsClassUnlocked(ETalentBranch ClassBranch) const
{
	if (ClassBranch == ETalentBranch::Gunner)
	{
		return true;
	}
	const FGameplayTag ClassTag = ClassBranch == ETalentBranch::Mage ? Test1Tags::Class_Mage : FGameplayTag();
	const UDataTable* Table = GetTalentTable();
	if (!Table || !ClassTag.IsValid())
	{
		return false;
	}
	for (const TPair<FName, int32>& Owned : SaveData->NodeRanks)
	{
		const FTalentNodeRow* Node = Owned.Value > 0 ? Table->FindRow<FTalentNodeRow>(Owned.Key, TEXT("IsClassUnlocked"), false) : nullptr;
		if (Node && Node->Effects.ContainsByPredicate([&ClassTag](const FTalentEffect& Effect)
			{ return Effect.EffectType == ETalentEffectType::Unlock && Effect.UnlockTag == ClassTag; }))
		{
			return true;
		}
	}
	return false;
}

ETalentNodeState UMetaProgressionSubsystem::GetNodeState(FName NodeId) const
{
	const UDataTable* Table = GetTalentTable();
	const FTalentNodeRow* Node = Table ? Table->FindRow<FTalentNodeRow>(NodeId, TEXT("GetNodeState")) : nullptr;
	if (!Node)
	{
		return ETalentNodeState::Locked;
	}
	if (GetNodeRank(NodeId) >= Node->MaxRanks)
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
	++SaveData->NodeRanks.FindOrAdd(NodeId);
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
	SaveData->NodeRanks.Reset();
	SaveData->UnlockedLevels.Reset();
	SaveData->BestWaveReached.Reset();
	Save();
	UE_LOG(LogTest1, Log, TEXT("Save reset (talents and level progress)."));
}

// --- Match start ---

void UMetaProgressionSubsystem::SetDebugOwnAllNodesOf(ETalentBranch ClassBranch)
{
	DebugOwnedBranch = ClassBranch;
	SelectedClass = ClassBranch;
}

int32 UMetaProgressionSubsystem::GetEffectiveRank(FName NodeId, const FTalentNodeRow& Node) const
{
	const bool bDebugOwned = (DebugOwnedBranch != ETalentBranch::Root && Node.Branch == DebugOwnedBranch)
		|| (bDebugOwnBuilder && Node.Branch == ETalentBranch::Builder);
	if (bDebugOwned && !Node.bComingSoon)
	{
		return Node.MaxRanks;
	}
	return FMath::Min(GetNodeRank(NodeId), Node.MaxRanks);
}

void UMetaProgressionSubsystem::ApplyTalents(APlayerCharacter& Player) const
{
	ApplyLoadout(Player, MakeLoadout());
}

FPlayerLoadout UMetaProgressionSubsystem::MakeLoadout() const
{
	FPlayerLoadout Loadout;
	Loadout.Class = SelectedClass;
	if (const UDataTable* Table = GetTalentTable())
	{
		Table->ForeachRow<FTalentNodeRow>(TEXT("MakeLoadout"), [&](const FName& NodeId, const FTalentNodeRow& NodeRow)
		{
			if (const int32 Rank = GetEffectiveRank(NodeId, NodeRow); Rank > 0)
			{
				Loadout.NodeIds.Add(NodeId);
				Loadout.NodeRanks.Add(Rank);
			}
		});
	}
	return Loadout;
}

void UMetaProgressionSubsystem::ApplyLoadout(APlayerCharacter& Player, const FPlayerLoadout& Loadout) const
{
	const ETalentBranch PlayerClass = Loadout.Class == ETalentBranch::Mage ? ETalentBranch::Mage : ETalentBranch::Gunner;
	Player.AddUnlockedTag(PlayerClass == ETalentBranch::Mage ? Test1Tags::Class_Mage : Test1Tags::Class_Gunner);

	const UDataTable* Table = GetTalentTable();
	if (!Table)
	{
		UE_LOG(LogTest1, Warning, TEXT("No talent table set in Project Settings > Test1; no talents applied."));
		return;
	}

	for (int32 NodeIndex = 0; NodeIndex < Loadout.NodeIds.Num() && NodeIndex < Loadout.NodeRanks.Num(); ++NodeIndex)
	{
		const FTalentNodeRow* Node = Table->FindRow<FTalentNodeRow>(Loadout.NodeIds[NodeIndex], TEXT("ApplyLoadout"), false);
		const int32 Rank = Node ? FMath::Clamp(Loadout.NodeRanks[NodeIndex], 0, FMath::Max(1, Node->MaxRanks)) : 0;
		if (Rank <= 0 || !(IsSharedBranch(Node->Branch) || Node->Branch == PlayerClass))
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
				for (int32 Index = 0; Index < Rank; ++Index)   // stat effects stack per rank
				{
					Player.GetStatsComponent()->AddModifier(Effect.StatModifier);
				}
			}
		}
	}

	const UStatsComponent* Stats = Player.GetStatsComponent();
	UE_LOG(LogTest1, Log, TEXT("Talents applied to %s: %s, %d nodes, max mana %.0f, mana regen %.2f/s."), *Player.GetName(),
		PlayerClass == ETalentBranch::Mage ? TEXT("Mage") : TEXT("Gunner"), Loadout.NodeIds.Num(),
		Stats->GetStatValue(Test1Tags::Stat_MaxMana, FGameplayTagContainer::EmptyContainer),
		Stats->GetStatValue(Test1Tags::Stat_ManaRegen, FGameplayTagContainer::EmptyContainer));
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
