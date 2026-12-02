// Test1Settings.h
// UTest1Settings: the "Project Settings > Game > Test1" page. Project-wide asset references that
// code outside a level needs (menus, the talent subsystem). Values live in Config/DefaultGame.ini.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "Test1Settings.generated.h"

class UDataTable;
class UMaterialInterface;
class UStaticMesh;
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

	/** DT_ArmorForms (row struct ArmorFormRow). */
	UPROPERTY(Config, EditAnywhere, Category = "Crafting", meta = (RequiredAssetDataTags = "RowStructure=/Script/Test1.ArmorFormRow"))
	TSoftObjectPtr<UDataTable> ArmorFormTable;

	/** DT_Guns (row struct GunRow). */
	UPROPERTY(Config, EditAnywhere, Category = "Crafting", meta = (RequiredAssetDataTags = "RowStructure=/Script/Test1.GunRow"))
	TSoftObjectPtr<UDataTable> GunTable;

	/** DT_GunUpgrades (row struct GunUpgradeRow). */
	UPROPERTY(Config, EditAnywhere, Category = "Crafting", meta = (RequiredAssetDataTags = "RowStructure=/Script/Test1.GunUpgradeRow"))
	TSoftObjectPtr<UDataTable> GunUpgradeTable;

	/** DT_DefenseUpgrades (row struct DefenseUpgradeRow). */
	UPROPERTY(Config, EditAnywhere, Category = "Building", meta = (RequiredAssetDataTags = "RowStructure=/Script/Test1.DefenseUpgradeRow"))
	TSoftObjectPtr<UDataTable> DefenseUpgradeTable;

	/** DT_Buildings (row struct BuildingRow). */
	UPROPERTY(Config, EditAnywhere, Category = "Building", meta = (RequiredAssetDataTags = "RowStructure=/Script/Test1.BuildingRow"))
	TSoftObjectPtr<UDataTable> BuildingTable;

	/** M_BuildPreview: translucent, with a vector parameter named Color that the code sets green or red. */
	UPROPERTY(Config, EditAnywhere, Category = "Building")
	TSoftObjectPtr<UMaterialInterface> BuildPreviewMaterial;

	/** Buildings snap to a floor grid of this cell size. */
	UPROPERTY(Config, EditAnywhere, Category = "Building", meta = (ClampMin = "10", Units = "cm"))
	float BuildGridCellCm = 100.f;

	UPROPERTY(Config, EditAnywhere, Category = "Maps")
	TSoftObjectPtr<UWorld> MainMenuMap;

	/** The streak a hitscan shot shows (points along +X, origin at its front tip). */
	UPROPERTY(Config, EditAnywhere, Category = "Effects")
	TSoftObjectPtr<UStaticMesh> TracerMesh;

	/** How fast the tracer streak flies. */
	UPROPERTY(Config, EditAnywhere, Category = "Effects", meta = (ClampMin = "1000", Units = "cm/s"))
	float TracerSpeed = 15000.f;

	/** DT_OrbTypes (row struct PickupOrbRow): health and mana orbs. */
	UPROPERTY(Config, EditAnywhere, Category = "Pickups", meta = (RequiredAssetDataTags = "RowStructure=/Script/Test1.PickupOrbRow"))
	TSoftObjectPtr<UDataTable> OrbTypeTable;

	/** DT_Spells: the Mage's spells (FSpellRow). */
	UPROPERTY(Config, EditAnywhere, Category = "Combat", meta = (RequiredAssetDataTags = "RowStructure=/Script/Test1.SpellRow"))
	TSoftObjectPtr<UDataTable> SpellTable;

	/** DT_Levels (row struct LevelRow): the playable levels, in order. */
	UPROPERTY(Config, EditAnywhere, Category = "Maps", meta = (RequiredAssetDataTags = "RowStructure=/Script/Test1.LevelRow"))
	TSoftObjectPtr<UDataTable> LevelTable;
};
