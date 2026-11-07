// Test1GameplayTags.h
// Native GameplayTags for the whole game, declared in C++ so they appear in every
// editor tag picker without any .ini setup.
//
// Tags are the single identifier system (see Docs/GDD.md, Technical plan):
//  - Items, buildings, resources and enemy types are identified by their tag.
//  - Talent "Unlock" effects reference the item's own tag (e.g. Building.CraftingTable).
//  - Stat modifiers can be scoped to a tag. The hierarchy matters: a modifier scoped to
//    "Weapon" applies to every weapon, one scoped to "Weapon.Pistol" only to the pistol.
//
// Stat tags (Stat.*) are added in Phase 2 together with the stat system.

#pragma once

#include "NativeGameplayTags.h"

namespace Test1Tags
{
	// --- Weapons, tools, armor ---
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon_Sword);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon_Pistol);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tool);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Tool_Pickaxe);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Armor);

	// --- Resources ---
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Resource);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Resource_Stone);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Resource_Wood);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Resource_Iron);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Resource_Ammo);

	// --- Buildings ---
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_CraftingTable);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_Wall);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_SpikeTrap);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_GunTurret);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_FlameTower);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_StoneGenerator);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_WoodGenerator);

	// --- Enemy types ---
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Enemy_Type);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Enemy_Type_Melee);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Enemy_Type_Ranged);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Enemy_Type_Magic);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Enemy_Type_Boss);
}
