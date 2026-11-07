// Definitions of the native GameplayTags declared in Test1GameplayTags.h.

#include "Common/Test1GameplayTags.h"

namespace Test1Tags
{
	// --- Weapons, tools, armor ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon, "Weapon", "Any weapon. Scope for modifiers that affect all weapons.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon_Sword, "Weapon.Sword", "Melee sword (all tiers).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon_Pistol, "Weapon.Pistol", "Hitscan pistol.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Tool, "Tool", "Any gathering tool.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Tool_Pickaxe, "Tool.Pickaxe", "Pickaxe (tier 0 is the wooden stick).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Armor, "Armor", "The single armor slot (all tiers, including Mythical).");

	// --- Resources ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Resource, "Resource", "Any resource counter.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Resource_Stone, "Resource.Stone", "Gathered from rock nodes.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Resource_Wood, "Resource.Wood", "Gathered from chests and shelves.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Resource_Iron, "Resource.Iron", "Dropped by enemies only.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Resource_Ammo, "Resource.Ammo", "Shared ammo for all guns. Dropped or crafted.");

	// --- Buildings ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building, "Building", "Any building. Scope for modifiers that affect all buildings.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_CraftingTable, "Building.CraftingTable", "Opens the crafting menu.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_Wall, "Building.Wall", "Blocks enemies.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_SpikeTrap, "Building.SpikeTrap", "Damages enemies standing on it.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_GunTurret, "Building.GunTurret", "Turret that shoots the nearest enemy.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_FlameTower, "Building.FlameTower", "Turret with a fire cone attack.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_StoneGenerator, "Building.StoneGenerator", "Produces Stone over time.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_WoodGenerator, "Building.WoodGenerator", "Produces Wood over time.");

	// --- Enemy types ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Enemy_Type, "Enemy.Type", "Any enemy type.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Enemy_Type_Melee, "Enemy.Type.Melee", "Close-range swarm enemy.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Enemy_Type_Ranged, "Enemy.Type.Ranged", "Fires physical projectiles.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Enemy_Type_Magic, "Enemy.Type.Magic", "Data variant of Ranged with a magic projectile (v1).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Enemy_Type_Boss, "Enemy.Type.Boss", "Joker slot in v1: heavy melee, can drop Mythical armor.");
}
