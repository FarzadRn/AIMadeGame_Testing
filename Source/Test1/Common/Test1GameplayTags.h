// Test1GameplayTags.h
// Native GameplayTags for the whole game, declared in C++ so they appear in every
// editor tag picker without any .ini setup.
//
// Tags are the single identifier system (see Docs/GDD.md, Technical plan):
//  - Guns, buildings, resources, classes, mechanics, effects and enemy types are identified by their tag.
//  - Talent "Unlock" effects reference the thing's own tag (e.g. Building.CraftingTable,
//    Mechanic.Melee.SwingArea). There are no separate Unlock.* tags.
//  - Stat modifiers can be scoped to a tag. The hierarchy matters: a modifier scoped to
//    "Weapon.Gun" applies to every gun, one scoped to "Weapon.Gun.Pistol" only to the pistol.
//  - Ammo is stored per gun, keyed by the gun's tag.
//
// There is no inventory: melee and armor forms (Fist, Plank, Wooden sword...) are data rows,
// not tags. Stat.* tags name the stats handled by UStatsComponent.

#pragma once

#include "NativeGameplayTags.h"

namespace Test1Tags
{
	// --- Stats (keys for UStatsComponent base values and modifiers) ---
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_MaxHealth);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_MaxMana);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_ManaRegen);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_HealthRegen);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_MagazineSize);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_ExplosionRadius);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_OrbDropChance);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_OrbDropCount);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_ChainJumps);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_Armor);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_CritChance);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_CritMultiplier);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_Damage);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_AttackSpeed);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_AttackRange);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_MeleeArcAngle);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_WalkSpeed);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_SprintSpeed);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_HarvestDamage);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_HarvestYield);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_DropAmount);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_Spread);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_Pierce);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_AmmoSaveChance);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_ProductionRate);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_AuraDamage);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Stat_StunSeconds);

	// --- Weapons (modifier scopes) ---
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon_Melee);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon_Gun);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon_Gun_Pistol);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon_Gun_Uzi);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon_Gun_Flamethrower);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon_Gun_RPG);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Armor);

	// --- Resources (plain numbers on the player) ---
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Resource);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Resource_Stone);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Resource_Wood);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Resource_Iron);

	// --- Ammo types (stored like resources; each gun row names the ammo type it uses) ---
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ammo);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ammo_9mm);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ammo_Fuel);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ammo_Rocket);

	// --- Buildings ---
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_CraftingTable);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_Wall);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_SpikeTrap);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_GunTurret);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_FlameTower);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_StoneGenerator);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_WoodGenerator);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_DefenseWorkshop);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_PowerGenerator);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_Lamp);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Building_Powered);

	// --- Player classes (chosen before each match) ---
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Class);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Class_Gunner);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Class_Mage);

	// --- Mechanics unlocked by talents ---
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Mechanic);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Mechanic_Melee_SwingArea);

	// --- Damage-over-time effects ---
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Effect);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Effect_Bleed);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Effect_Poison);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Effect_Fire);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Effect_Electrocuted);

	/** Health orbs dropped by enemies (scope for Stat.DropAmount: bigger heals). */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Pickup_Health);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Pickup_Mana);

	/** Mage spells (unlocked by talents; scope for spell stat modifiers). */
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Spell);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Spell_Fireball);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Spell_ChainLightning);

	// --- Enemy types ---
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Enemy_Type);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Enemy_Type_Melee);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Enemy_Type_Ranged);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Enemy_Type_Magic);
	UE_DECLARE_GAMEPLAY_TAG_EXTERN(Enemy_Type_Boss);

	/** The last part of a tag, for UI text: "Resource.Wood" -> "Wood", "Ammo.9mm" -> "9mm". */
	inline FString GetShortName(const FGameplayTag& Tag)
	{
		FString Name = Tag.GetTagName().ToString();
		int32 LastDot = INDEX_NONE;
		if (Name.FindLastChar(TEXT('.'), LastDot))
		{
			Name.RightChopInline(LastDot + 1);
		}
		return Name;
	}
}
