// Definitions of the native GameplayTags declared in Test1GameplayTags.h.

#include "Common/Test1GameplayTags.h"

namespace Test1Tags
{
	// --- Stats ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat, "Stat", "Any stat handled by UStatsComponent.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_MaxHealth, "Stat.MaxHealth", "Maximum health.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_MaxMana, "Stat.MaxMana", "Maximum mana.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_ManaRegen, "Stat.ManaRegen", "Mana regenerated per second.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_HealthRegen, "Stat.HealthRegen", "Health regenerated per second.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_MagazineSize, "Stat.MagazineSize", "Magazine size of a gun (scope by gun tag).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_ExplosionRadius, "Stat.ExplosionRadius", "Blast radius of explosive guns (scope by gun tag).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_OrbDropChance, "Stat.OrbDropChance", "Added to enemy orb drop chances (scope by orb tag and enemy type).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_OrbDropCount, "Stat.OrbDropCount", "Added to how many orbs an enemy drops (scope by orb tag and enemy type).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_ChainJumps, "Stat.ChainJumps", "Extra jumps of chaining spells (scope by spell tag).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Pickup_Health, "Pickup.Health", "Health orb dropped by enemies; scope Stat.DropAmount to it for bigger heals.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Pickup_Mana, "Pickup.Mana", "Mana orb dropped by enemies.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Spell, "Spell", "All Mage spells (scope for spell modifiers).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Spell_Fireball, "Spell.Fireball", "Fire projectile that bursts and sets enemies burning.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Spell_ChainLightning, "Spell.ChainLightning", "Instant bolt that jumps between enemies and electrocutes them.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_Armor, "Stat.Armor", "Damage taken = Incoming * 100 / (100 + Armor).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_CritChance, "Stat.CritChance", "Crit chance as a fraction (0.01 = 1%).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_CritMultiplier, "Stat.CritMultiplier", "Damage multiplier on a crit (2 = double).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_Damage, "Stat.Damage", "Outgoing damage. Weapon base damage plus these modifiers.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_AttackSpeed, "Stat.AttackSpeed", "Attacks per second. Weapon base rate plus these modifiers.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_AttackRange, "Stat.AttackRange", "Attack reach in cm. Weapon base range plus these modifiers.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_MeleeArcAngle, "Stat.MeleeArcAngle", "Melee swing arc in degrees. Form base arc plus these modifiers.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_WalkSpeed, "Stat.WalkSpeed", "Walk speed in cm/s.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_SprintSpeed, "Stat.SprintSpeed", "Sprint speed in cm/s.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_HarvestDamage, "Stat.HarvestDamage", "Damage per swing to breakable objects (base set by pickaxe level).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_HarvestYield, "Stat.HarvestYield", "Multiplier on resources gained from breaking objects (base set by pickaxe level).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_Spread, "Stat.Spread", "Gun spread cone in degrees (the gun row's Spread Degrees plus modifiers). Scope by gun tag.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_Pierce, "Stat.Pierce", "Extra enemies one bullet passes through (base 0). Scope by gun tag.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_ProductionRate, "Stat.ProductionRate", "Resource generator output per tick. Scope by building tag (and Building.Powered).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_AuraDamage, "Stat.AuraDamage", "Damage per second a building deals to enemies right next to it (base 0; powered walls).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_StunSeconds, "Stat.StunSeconds", "Seconds a spike trap stuns an enemy stepping on it (base 0; powered traps).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_AmmoSaveChance, "Stat.AmmoSaveChance", "Chance (0-1) a shot uses no ammo (base 0). Scope by gun tag.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Stat_DropAmount,"Stat.DropAmount", "Player modifiers on enemy drop amounts; scope by drop tag (e.g. Resource.Iron) or enemy type.");

	// --- Weapons (modifier scopes) ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon, "Weapon", "Any weapon. Scope for modifiers that affect all weapons.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon_Melee, "Weapon.Melee", "The melee weapon in any form (Fist to Iron sword).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon_Gun, "Weapon.Gun", "Any gun. Scope for modifiers that affect all guns.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon_Gun_Pistol, "Weapon.Gun.Pistol", "Hitscan pistol. Also the key for its ammo.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon_Gun_Uzi, "Weapon.Gun.Uzi", "Fast hitscan gun; shares 9mm with the pistol.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon_Gun_Flamethrower, "Weapon.Gun.Flamethrower", "Cone gun that sets enemies burning; uses fuel.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon_Gun_RPG, "Weapon.Gun.RPG", "Rocket launcher; rockets explode.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Armor, "Armor", "The player's armor in any form (Wood to Mythical).");

	// --- Resources ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Resource, "Resource", "Any resource number.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Resource_Stone, "Resource.Stone", "From pebbles and stone nodes.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Resource_Wood, "Resource.Wood", "From planks, shelves and chests.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Resource_Iron, "Resource.Iron", "Dropped by enemies only.");

	// --- Ammo types ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ammo, "Ammo", "Any ammo type. Each gun uses one ammo type.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ammo_9mm, "Ammo.9mm", "Pistol and Uzi ammo.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ammo_Fuel, "Ammo.Fuel", "Flamethrower fuel.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ammo_Rocket, "Ammo.Rocket", "RPG rockets.");

	// --- Buildings ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building, "Building", "Any building. Scope for modifiers that affect all buildings.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_CraftingTable, "Building.CraftingTable", "Opens the crafting menu.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_Wall, "Building.Wall", "Blocks enemies.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_SpikeTrap, "Building.SpikeTrap", "Damages enemies standing on it.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_GunTurret, "Building.GunTurret", "Turret that shoots the nearest enemy.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_FlameTower, "Building.FlameTower", "Turret with a fire cone attack.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_StoneGenerator, "Building.StoneGenerator", "Produces Stone over time.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_WoodGenerator, "Building.WoodGenerator", "Produces Wood over time.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_PowerGenerator, "Building.PowerGenerator", "Powers every building within its radius (Phase 3).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_Lamp, "Building.Lamp", "Lights an area; needs power.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_Powered, "Building.Powered", "Context tag only, never a building: present while a building is powered, so talent modifiers can scope to it.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Building_DefenseWorkshop, "Building.DefenseWorkshop", "Sells match upgrades for defensive structures.");

	// --- Player classes ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Class, "Class", "Player class chosen before a match.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Class_Gunner, "Class.Gunner", "Uses guns on right click.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Class_Mage, "Class.Mage", "Casts spells on right click. Unlocked by the Mage talent node.");

	// --- Mechanics ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mechanic, "Mechanic", "A gameplay mechanic unlocked by a talent.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Mechanic_Melee_SwingArea, "Mechanic.Melee.SwingArea", "Melee swings hit every enemy in an arc.");

	// --- Damage-over-time effects ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Effect, "Effect", "Any damage-over-time effect.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Effect_Bleed, "Effect.Bleed", "Bleed damage over time.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Effect_Poison, "Effect.Poison", "Poison damage over time.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Effect_Fire, "Effect.Fire", "Fire damage over time.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Effect_Electrocuted, "Effect.Electrocuted", "Debuff from Chain Lightning: the target takes more damage from all sources.");

	// --- Enemy types ---
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Enemy_Type, "Enemy.Type", "Any enemy type.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Enemy_Type_Melee, "Enemy.Type.Melee", "Close-range swarm enemy.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Enemy_Type_Ranged, "Enemy.Type.Ranged", "Fires physical projectiles.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Enemy_Type_Magic, "Enemy.Type.Magic", "Data variant of Ranged with a magic projectile (v1).");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Enemy_Type_Boss, "Enemy.Type.Boss", "Joker slot in v1: heavy melee, can drop Mythical armor.");
}
