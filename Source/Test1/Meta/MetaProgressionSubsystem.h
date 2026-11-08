// MetaProgressionSubsystem.h
// UMetaProgressionSubsystem: the permanent talent tree and its save (see Docs/GDD.md, Talent tree).
// Lives on the game instance, so it survives level changes (menu <-> match).
//
// - Loads UTest1SaveGame at startup; saves whenever points are earned or spent.
// - Node states and buying (parents owned + enough points). No respec in v1.
// - Selected class for the next match (chosen on the class screen every time; Gunner by default
//   so starting a match level directly in the editor still works).
// - ApplyTalents: at match start, gives the player the effects of every unlocked node in Root,
//   Melee, Builder and the selected class's branch, plus the class tag.
// - Debug console commands (development builds): Test1.AddTalentPoints N, Test1.ResetSave.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Meta/TalentTypes.h"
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

	UFUNCTION(BlueprintPure, Category = "Talents")
	ETalentNodeState GetNodeState(FName NodeId) const;

	/** Buys the node if its state is Buyable. Saves. Returns true on success. */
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

	void ApplyTalents(APlayerCharacter& Player) const;

	/** Wipes points and unlocked nodes (debug). */
	void ResetSave();

	/** Fired after points or owned nodes change (menus refresh). */
	UPROPERTY(BlueprintAssignable, Category = "Talents")
	FOnMetaProgressionChangedSignature OnChanged;

private:
	void Save();

	UPROPERTY(Transient)
	TObjectPtr<UTest1SaveGame> SaveData;

	ETalentBranch SelectedClass = ETalentBranch::Gunner;
};
