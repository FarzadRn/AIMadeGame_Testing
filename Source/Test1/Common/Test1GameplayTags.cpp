// Definitions of the native GameplayTags declared in Test1GameplayTags.h.

#include "Common/Test1GameplayTags.h"

namespace Test1Tags
{
	// --- Weapons (modifier scopes) ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon, "Weapon", "Any weapon. Scope for modifiers that affect all weapons.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon_Melee, "Weapon.Melee", "The melee weapon in any form (Fist to Iron sword).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon_Gun, "Weapon.Gun", "Any gun. Scope for modifiers that affect all guns.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon_Gun_Pistol, "Weapon.Gun.Pistol", "Hitscan pistol. Also the key for its ammo.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Armor, "Armor", "The player's armor in any form (Wood to Mythical).");

	// --- Resources ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Resource, "Resource", "Any resource number.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Resource_Stone, "Resource.Stone", "From pebbles and stone nodes.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Resource_Wood, "Resource.Wood", "From planks, shelves and chests.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Resource_Iron, "Resource.Iron", "Dropped by enemies only.");

	// --- Buildings ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building, "Building", "Any building. Scope for modifiers that affect all buildings.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_CraftingTable, "Building.CraftingTable", "Opens the crafting menu.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_Wall, "Building.Wall", "Blocks enemies.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_SpikeTrap, "Building.SpikeTrap", "Damages enemies standing on it.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_GunTurret, "Building.GunTurret", "Turret that shoots the nearest enemy.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_FlameTower, "Building.FlameTower", "Turret with a fire cone attack.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_StoneGenerator, "Building.StoneGenerator", "Produces Stone over time.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_WoodGenerator, "Building.WoodGenerator", "Produces Wood over time.");

	// --- Player classes ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Class, "Class", "Player class chosen before a match.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Class_Gunner, "Class.Gunner", "Uses guns on right click.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Class_Mage, "Class.Mage", "Casts spells on right click. Locked in v1.");

	// --- Mechanics ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mechanic, "Mechanic", "A gameplay mechanic unlocked by a talent.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mechanic_Melee_SwingArea, "Mechanic.Melee.SwingArea", "Melee swings hit every enemy in an arc.");

	// --- Damage-over-time effects ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Effect, "Effect", "Any damage-over-time effect.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Effect_Bleed, "Effect.Bleed", "Bleed damage over time.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Effect_Poison, "Effect.Poison", "Poison damage over time.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Effect_Fire, "Effect.Fire", "Fire damage over time.");

	// --- Enemy types ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Enemy_Type, "Enemy.Type", "Any enemy type.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Enemy_Type_Melee, "Enemy.Type.Melee", "Close-range swarm enemy.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Enemy_Type_Ranged, "Enemy.Type.Ranged", "Fires physical projectiles.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Enemy_Type_Magic, "Enemy.Type.Magic", "Data variant of Ranged with a magic projectile (v1).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Enemy_Type_Boss, "Enemy.Type.Boss", "Joker slot in v1: heavy melee, can drop Mythical armor.");
}
