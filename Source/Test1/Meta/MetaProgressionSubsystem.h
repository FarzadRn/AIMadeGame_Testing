// MetaProgressionSubsystem.h
// UMetaProgressionSubsystem: the permanent talent tree and its save (see Docs/GDD.md, Talent tree).
// Lives on the game instance, so it survives level changes (menu <-> match).
//
// - Loads UTest1SaveGame at startup; saves whenever points are earned or spent.
// - Node ranks, states and buying (parents owned + enough points). No respec in v1.
// - Class unlocks: Gunner always; Mage once a node unlocking Class.Mage is owned.
// - Selected class for the next match (chosen on the class screen every time; Gunner by default
//   so starting a match level directly in the editor still works).
// - ApplyTalents: at match start, gives the player the effects of every unlocked node in Root,
//   Melee, Builder and the selected class's branch, plus the class tag. In co-op a client sends
//   its MakeLoadout() to the server, which uses ApplyLoadout with it.
// - Levels (DT_Levels): unlocked levels and best wave per level. NotifyWaveReached (from the match
//   game mode) records progress for the level being played and unlocks the next one.
// - Debug console commands (development builds): Test1.AddTalentPoints N, Test1.ResetSave,
//   Test1.PlayAsMage (restarts the level as a Mage owning every Mage node; the save is not touched;
//   the -PlayAsMage command-line switch does the same from the start). -OwnBuilder makes every
//   Builder node count as owned (power tests).

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Meta/TalentTypes.h"
#include "Meta/LevelTypes.h"
#include "MetaProgressionSubsystem.generated.h"

class APlayerCharacter;
class UDataTable;
class UTest1SaveGame;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnMetaProgressionChangedSignature);

UCLASS()
class TEST1_API UMetaProgressionSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** DT_TalentNodes from Project Settings > Test1, or null if not set. */
	const UDataTable* GetTalentTable() const;

	UFUNCTION(BlueprintPure, Category = "Talents")
	int32 GetUnspentPoints() const;

	UFUNCTION(BlueprintPure, Category = "Talents")
	bool IsNodeOwned(FName NodeId) const;

	/** 0 = not owned. */
	UFUNCTION(BlueprintPure, Category = "Talents")
	int32 GetNodeRank(FName NodeId) const;

	UFUNCTION(BlueprintPure, Category = "Talents")
	bool IsClassUnlocked(ETalentBranch ClassBranch) const;

	UFUNCTION(BlueprintPure, Category = "Talents")
	ETalentNodeState GetNodeState(FName NodeId) const;

	/** Buys the node's next rank if its state is Buyable. Saves. Returns true on success. */
	UFUNCTION(BlueprintCallable, Category = "Talents")
	bool TryBuyNode(FName NodeId);

	/** Adds earned points (e.g. a cleared wave) and saves immediately. */
	UFUNCTION(BlueprintCallable, Category = "Talents")
	void AddPoints(int32 Points);

	UFUNCTION(BlueprintPure, Category = "Talents")
	ETalentBranch GetSelectedClass() const { return SelectedClass; }

	/** Gunner or Mage. */
	UFUNCTION(BlueprintCallable, Category = "Talents")
	void SetSelectedClass(ETalentBranch NewClass) { SelectedClass = NewClass; }

	/** ApplyLoadout with this game's own save. */
	void ApplyTalents(APlayerCharacter& Player) const;

	/** Class and effective ranks from this game's save (debug switches included). */
	FPlayerLoadout MakeLoadout() const;

	/** Gives the player the class tag and the effects of the loadout's nodes (any player's loadout). */
	void ApplyLoadout(APlayerCharacter& Player, const FPlayerLoadout& Loadout) const;

	// --- Settings ---

	UFUNCTION(BlueprintPure, Category = "Settings")
	float GetMasterVolume() const;

	/** Sets the master volume (0 to 1). bSave false while dragging a slider; save on release. */
	void SetMasterVolume(float NewVolume, bool bSave = true);

	// --- Levels ---

	/** DT_Levels from Project Settings > Test1, or null if not set. */
	const UDataTable* GetLevelTable() const;

	/** Visible (non-hidden) level row names, in table order. */
	TArray<FName> GetVisibleLevels() const;

	bool IsLevelUnlocked(FName LevelId) const;

	/** Highest wave reached in this level (0 = never reached wave 1). */
	int32 GetBestWaveReached(FName LevelId) const;

	/** The visible level before this one, or None for the first. */
	FName GetPreviousLevel(FName LevelId) const;

	/** The DT_Levels row of the map being played, or null (map not in the table). */
	const FLevelRow* GetLevelRowForWorld(const UWorld& World, FName* OutLevelId = nullptr) const;

	/** Called when wave n starts in the current world: saves best wave and unlocks the next level. */
	void NotifyWaveReached(const UWorld& World, int32 WaveNumber);

	/** Wipes points, unlocked nodes and level progress (debug). */
	void ResetSave();

	/** Debug: from now on, matches act as if every node of this class branch were owned at max
	 *  rank (not saved), and that class is selected. */
	void SetDebugOwnAllNodesOf(ETalentBranch ClassBranch);

	/** Fired after points or owned nodes change (menus refresh). */
	UPROPERTY(BlueprintAssignable, Category = "Talents")
	FOnMetaProgressionChangedSignature OnChanged;

private:
	void Save();

	UPROPERTY(Transient)
	TObjectPtr<UTest1SaveGame> SaveData;

	ETalentBranch SelectedClass = ETalentBranch::Gunner;

	/** Debug only (Test1.PlayAsMage): nodes of this branch count as owned at max rank. Root = off. */
	ETalentBranch DebugOwnedBranch = ETalentBranch::Root;

	/** Debug only (-OwnBuilder): Builder nodes count as owned at max rank. */
	bool bDebugOwnBuilder = false;

	/** The rank used at match start: the saved rank, or max rank for the debug branch. */
	int32 GetEffectiveRank(FName NodeId, const FTalentNodeRow& Node) const;
};
