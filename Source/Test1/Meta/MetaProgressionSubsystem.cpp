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
	Save();
	UE_LOG(LogTest1, Log, TEXT("Talent save reset."));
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
