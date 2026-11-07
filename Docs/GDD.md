# Dwarven Ruins Survival — Game Design Doc

Nov 8, 2026 · @Farzad

## Overview

Build spec for Claude Code. Single-player, first-person survival roguelite in giant underground dwarven ruins. A match lasts 20 minutes: gather, craft, build defenses and protect the Core while enemies scale every second. Clearing waves earns meta points, spent on a permanent talent tree between matches.

**Project facts**

- Project: Test1. Unreal Engine 5.8.4. C++. IDE: Rider.
- Single-player only. No networking code.
- Performance target: 80+ fps on an AMD RX 6600 XT. Hardware ray tracing and Substrate are off. Keep code cheap per frame.
- v1 scope: systems and functionality only. Placeholder visuals. Magic is not built (locked talent node only).
- All numeric values are placeholders, default 1 unless this spec gives a value. The designer tunes them.

**Design pillars**

- Difficulty ramps continuously: minute 5 is easy, minute 20 is very hard.
- Buildings (turrets, traps, walls) decide survival.
- Every run makes the player permanently stronger through the talent tree.

**Spec conventions**

- `Default:` = implement this unless the designer changes it.
- `UNDECIDED (phase N):` = ask the designer before implementing that part, during phase N.

## Match flow

A match is 20 minutes of rising pressure, then a final clean-up fight. Win: every enemy dead after the minute-20 wave. Lose: player health 0 or Core health 0.

**Timeline**

1. 0:00: player spawns at a PlayerStart near the Core with the starting sword and a wooden stick. Normal spawning starts.
2. 5:00: wave 1 spawns 20 wave enemies.
3. 10:00: wave 2 spawns 40.
4. 15:00: wave 3 spawns 60.
5. 20:00: wave 4 (final) spawns 80. Normal spawning stops permanently.
6. After 20:00: HUD shows "Clear all enemies". When no enemies remain (normal and wave), the player wins.

**Formulas** (t = seconds since match start; all constants in data)

```
WaveEnemies(n)       = 20 * n                  // n = 1..4, wave n spawns at n * 300 s
SpawnsPerMinute(t)   = BaseRate * 1.2^(t / 60) // normal spawning, continuous; Default BaseRate = 2.75
Strength(t)          = 1.1^(t / 60)            // multiplies enemy health and damage
```

- Normal spawning is continuous (spawn timer recomputed from the current rate), not in batches.
- Strength is evaluated once, at the enemy's spawn time. The enemy keeps it for life. Applies to normal and wave enemies.
- Reference numbers: about 10 normal spawns in minutes 0 to 3, about 54 in minutes 12 to 14, about 560 normal spawns total plus 200 wave enemies.
- `UNDECIDED (phase 5):` cap on enemies alive at once. Default proposal: 150; spawns wait while the cap is full.

**Waves**

- Each wave enemy stores its wave number. Waves can overlap; each wave is tracked separately.
- When the last living enemy of wave n dies, that wave is cleared (see The Core).

**End of match**

- Win and lose both show the end screen: result, time survived, waves cleared, points earned.
- Meta points earned during the match are kept on a loss (they are saved the moment they are earned).
- After the end screen: return to the main menu. All in-match items, tiers, buildings, buffs and resources are discarded.

## Player

Own C++ character (APlayerCharacter, derived from ACharacter). Do **not** use the First Person template or any template code or assets. Input uses Enhanced Input.

**Starting stats**

| Stat | Start value | Notes |
| --- | --- | --- |
| Health | 100 | 0 = death = match lost |
| Mana | 5 | `UNDECIDED (phase 2):` what mana does before magic exists. Default: regen 0.5/s, no use yet |
| Armor | 0 | See damage taken formula |
| Crit chance | 1% | Applies to all player damage (melee, guns) |
| Crit damage | 2x | Multiplier on a crit |
| Walk speed | 600 cm/s | Default |

**Controls** (Default bindings except WASD, mouse look and Space, which are fixed)

| Input | Action |
| --- | --- |
| W A S D | Move |
| Mouse | Look (first-person camera) |
| Space | Jump |
| Left Shift | Sprint. `UNDECIDED (phase 2):` keep sprint, and does it use stamina |
| Left mouse | Use held item: sword swing, gather, shoot |
| Right mouse | Aim down sights (guns) |
| R | Reload gun; rotate building in build mode |
| 1 to 9, mouse wheel | Hotbar slot |
| B | Build mode |
| E | Interact (crafting table) |
| Tab | Inventory and stats |
| Esc | Pause |

Input assets (`IA_*`, `IMC_*`) are made by the designer in the editor. Give an exact checklist of the assets and their settings when the phase needs them.

**Damage formulas** (shared by player, enemies, buildings, Core)

```
Damage      = BaseDamage * (1 + DamageBonus) * (IsCrit ? CritMultiplier : 1)
DamageTaken = IncomingDamage * 100 / (100 + Armor)
```

**Stat system:** every stat = base value + list of modifiers. A modifier is flat or percent, with an optional GameplayTag scope (Weapon.Pistol, Building.GunTurret). Talents, armor, tiers and buffs all go through this one system.

**Death:** health 0 ends the match immediately. No respawn.

## Resources and gathering

Four resources, stored as integer counters on the player (no slots, no weight).

| Resource | Source | How |
| --- | --- | --- |
| Stone | Rock nodes | Hit with pickaxe or starting stick |
| Wood | Broken chests and shelves | Hit with any tool or weapon |
| Iron | Enemy drops only | Auto-collected on enemy death |
| Ammo | Enemy drops; crafted at the crafting table | Auto-collected on enemy death |

**Gathering**

- Resource nodes and props have health. Each hit removes health and grants resources. At 0 they are destroyed.
- Pickaxe tier sets gather speed and yield per hit.
- Map resources are finite per match. They do not respawn.

**Auto-collect**

- On enemy death, its drops are added to the player's counters instantly, at any distance. Nothing is left on the ground.
- Default feedback: a small effect from the enemy toward the player and a "+3 Iron" style popup. Effects are assets made by the designer; code exposes the hook.

## Crafting, tools, weapons and armor

All in-match upgrades happen at the crafting table. The table requires the Workshop talent, so a player with no talents plays with only the starting sword and stick.

**Crafting table**

- A building placed in build mode. Cost: Wood.
- E at the table opens the crafting menu.
- Multiple tables allowed.

**Tiers** (crafting the next tier replaces the current one)

| Item | Tier 0 (start) | Tier 1 | Tier 2 | Tier 3 | Special |
| --- | --- | --- | --- | --- | --- |
| Pickaxe | Wooden stick | Wooden pickaxe | Stone pickaxe | Iron pickaxe | none |
| Sword | Starting sword | Wooden sword | Stone sword | Iron sword | none |
| Armor | None | Wood | Stone | Iron | Mythical |
| Pistol | Locked (talent) | Pistol | none | none | none |

- `UNDECIDED (phase 2):` is the starting sword the wooden sword (then the sword starts at tier 1)?
- `UNDECIDED (phase 8):` can the pistol be upgraded in-match at the table, or only through talents?
- Pickaxe stats: gather speed, yield per hit. Sword stats: damage, swing speed, range.
- Armor: one slot. Each tier adds armor points.
- Mythical armor: not craftable. Dropped by Bosses with a random chance (Default 5%). Best armor. Lasts only for the match.

**Ammo**

- One shared ammo type for all guns.
- Crafted at the table from Stone + Iron. Also dropped by enemies.
- Guns have magazine size and reload time. Reload draws from the ammo counter.
- Stat to support: chance to not consume ammo per shot (added later by talents).

**Guns**

- v1: Pistol only. Unlocked by the Ranged branch talent, then crafted at the table.
- Hitscan (line trace). Stats: damage, fire rate, magazine size, reload time, range.
- A new gun must be a new data row, not new code.

## Building

Buildings snap to a floor grid, cost resources, have health, and can be attacked and destroyed by enemies. A destroyed building has no other penalty.

**Placement**

- B enters build mode: pick a building; a translucent preview follows the camera.
- Preview valid/invalid state (Default green/red): invalid when overlapping, on a steep slope, on the Core, or resources are insufficient.
- Left click places, R rotates 90 degrees, right click or Esc cancels.
- Grid cell: 100 cm. Footprints: 1x1 or 2x2 (per building, in data).
- Remove: look at a building + key; refund 50% of cost.
- Navigation updates when buildings are placed or destroyed (dynamic navmesh obstacles).
- No repair in v1.

**Buildings in v1**

| Building | Behavior | Unlocked by |
| --- | --- | --- |
| Crafting table | Opens crafting menu | Workshop talent |
| Wall | Blocks enemies; high health | Workshop talent (see UNDECIDED) |
| Spike trap | Damage per second to enemies standing on it | Workshop talent (see UNDECIDED) |
| Gun turret | Shoots nearest enemy in range | Building branch unlock |
| Flame tower | Fire cone, damage over time | Building branch, later node |
| Stone generator | +X Stone per second | Building branch, later node |
| Wood generator | +X Wood per second | Building branch, later node |

- Gun turret and flame tower are **one turret class** with different attack data.
- Talent upgrades for turrets (damage, area, multishot, ricochet) are modifiers scoped by GameplayTag to a building type and apply to every building of that type.
- `UNDECIDED (phase 7):` are wall and spike trap free with Workshop, or separate talent nodes?
- All costs, health, damage, ranges: data.

**After v1 (do not build yet): power and darkness**

- Ruins become very dark; the player gets a small personal light.
- Generator: powers buildings within a radius up to a capacity. Lamp: lights an area, needs power.
- Turrets, towers, lamps (and possibly resource generators) only work when powered. Walls, traps and tables need none.
- HUD shows power used and available. Generators need no fuel.
- Keep v1 building code open to adding a power requirement later (for example an optional power cost field), but implement no power logic in v1.

## Enemies

Four enemy types on one base class: Melee, Ranged, Magic, Boss. They spawn from spawn point actors placed by the designer, attack the player, buildings and the Core, and drop Iron and Ammo.

| Type | Attack | Default spawn share (normal spawning) |
| --- | --- | --- |
| Melee | Close-range hit | 60% |
| Ranged | Physical projectile (arrow/bolt) | 25% |
| Magic | Same class as Ranged in v1; magic projectile set by data | 15% |
| Boss | Heavy melee; very high health and damage; can drop Mythical armor | Waves only, 1 per wave |

- The 4th slot is a "Joker" type; in v1 it is the Boss. Design so it can be swapped for other special enemies later.
- Magic gets unique behavior after v1. In v1 it must be a data variant of Ranged, not a separate class.
- Base stats (data, Default 1): health, damage, attack speed, attack range, move speed, armor, Iron drop, Ammo drop, Mythical drop chance.
- Health and damage are multiplied by Strength(t) at spawn (see Match flow).

**Targeting** (evaluated a few times per second, not every frame)

1. Player within aggro range (Default 15 m) and visible: attack the player.
2. Otherwise move toward the Core.
3. A building blocks the path, or is within short range: attack that building.

Wave enemies skip rule 1 and go for the Core.

**Wave enemies**

- Same 4 types, tagged with their wave number.
- Orange glow: an overlay material applied at spawn. The material is an asset made by the designer; code takes it as a data/config reference.

**Drops**

- Every enemy drops Iron and Ammo (amounts in data), auto-collected.
- Bosses also roll the Mythical armor chance.
- `UNDECIDED (phase 4):` do drop amounts scale with Strength?

**Performance**

- Up to about 150 alive at once. No expensive per-frame work per enemy.
- Simple AI in C++ with the navigation system. No Behavior Trees in v1.

## The Core

The Core is an actor placed once in the level by the designer; the player cannot build or move it. Core health 0 = match lost. It is the only source of meta points.

- Health and armor in data; uses the shared damage taken formula.
- No self-healing in v1.
- When wave n is cleared (its last enemy dies), the Core grants 1 meta point. Max 4 per match.
- Points are saved to disk immediately when granted.
- Default feedback: an effect on the Core and the message "Wave n cleared: +1 talent point".
- Normal (non-wave) enemies grant no points.
- `UNDECIDED (phase 6):` point pace. 4 points max per match and about 150 nodes at about 2 points each means about 75 winning matches to fill the tree; the Core may need more point sources.

## Talent tree (meta progression)

Permanent: points and unlocked nodes are saved forever and are only spent or changed in the main menu, between matches. v1 implements the full system plus only the first 4 nodes. The designer adds the remaining nodes (50+ per branch) later as data rows.

**Structure**

```
Workshop (root)
├── Magic           (locked, not buyable in v1)
├── Ranged: Pistol  → 50+ ranged nodes later (weapon-specific nodes branch from that weapon's unlock node)
└── Building: Gun turret → 50+ building nodes later (turret-specific nodes branch from that turret's unlock node)
```

**Rules**

- Buyable when all parent nodes are unlocked and the player has enough points.
- Typical cost 1 to 3 points; some cost more.
- `UNDECIDED (phase 6):` respec / refunds. Default: none.
- At match start, apply every unlocked node's effects to the player, weapons and buildings.

**The 4 v1 nodes**

| Node | Cost | Parent | Effect |
| --- | --- | --- | --- |
| Workshop | 1 | none | Unlock crafting table, wall, spike trap |
| Ranged: Pistol | 1 | Workshop | Unlock crafting the pistol and ammo |
| Building: Gun turret | 1 | Workshop | Unlock building the gun turret |
| Magic | not buyable | Workshop | Shown locked, "Coming later" |

**Node data row** (Data Table)

| Field | Example | Meaning |
| --- | --- | --- |
| Row name (ID) | Ranged\_PistolDamage1 | Unique |
| DisplayName | Steady Hands | UI text |
| Description | +10% pistol damage | UI text |
| Branch | Ranged | Root, Magic, Ranged, Building |
| Cost | 2 | Meta points |
| Parents | Ranged\_Pistol | One or more node IDs |
| Effects | StatModifier: Damage, +10%, Weapon.Pistol | List. Each is Unlock (GameplayTag of an item/building) or StatModifier (stat, flat/percent, value, optional GameplayTag scope) |
| UIPosition | (3, 5) | Reserved for a drawn tree UI later; unused by the v1 list UI |

**Saving:** one USaveGame with unspent points and unlocked node IDs. Save whenever points are earned or spent.

## UI screens

UMG. Logic in C++ base widget classes; the designer builds the WBP\_ layouts from a checklist (bound widget names and types). Functional placeholder look.

| Screen | When | Content |
| --- | --- | --- |
| Main menu | Launch, after a match | Play, Talent tree, Quit; unspent points |
| Talent tree | From main menu | v1: a simple list per branch (no drawn lines); locked / buyable / owned state; cost; buy on click |
| HUD | In match | Health, mana, armor; match timer; next wave countdown; Core health; Stone, Wood, Iron, Ammo; hotbar; crosshair; magazine ammo |
| Build menu | B | Unlocked buildings with costs; disabled if unaffordable |
| Crafting menu | E at a table | Next tier of each tool, armor, pistol, ammo |
| Pause menu | Esc | Resume, Quit to menu |
| End screen | Win or lose | Victory/Defeat, time survived, waves cleared, points earned, Continue |

HUD pop-up messages: "Wave n incoming", "Wave n cleared: +1 talent point", "Core under attack".

## Technical plan

C++ for all logic. 10 phases, implemented one at a time; plan and implement only the phase the designer asks for.

**Architecture rules**

- All gameplay logic in C++. Assets (Blueprint children, meshes, materials, input assets, WBP layouts, levels) are made by the designer: give exact checklists.
- No template code or assets (no First Person template).
- No stub or placeholder actors in levels. The designer does level design after programming; actors are placed only when a phase needs testing, from a checklist you give.
- Data-driven: items, weapons, enemies, buildings, talents are Data Table rows. New gun / enemy / talent = new row, not new code.
- GameplayTags for all identifiers and scopes (Weapon.Pistol, Building.GunTurret, Unlock.Building.CraftingTable, Enemy.Type.Boss). Declare native tags in C++.
- Custom stat system (UStatsComponent). Not GAS.
- Enemy AI: simple C++ logic + navigation system, ticked a few times per second. No Behavior Trees in v1.
- Single-player. No replication.

**Main classes**

| Class | Responsibility |
| --- | --- |
| APlayerCharacter | Movement, camera, hotbar, interact, death |
| UStatsComponent | Stats, modifiers, health, damage taken |
| UInventoryComponent | Resource counters, owned tiers |
| UBuildComponent | Build mode, grid preview, placement, removal |
| AResourceNode | Rocks, chests, shelves |
| AEnemyBase, AEnemyAIController | Enemy stats, attacks, targeting, drops |
| AEnemySpawnPoint | Spawn location, placed by designer |
| AMatchGameMode | Timer, normal spawning, waves, enemy cap, win/lose |
| ACore | Core health, wave clear tracking, meta point grant |
| ABuildingBase + children | Crafting table, wall, spike trap, turret (gun and flame via data), resource generator |
| UMetaProgressionSubsystem, USaveGame | Points, unlocked nodes, save/load, applying effects at match start |

**Phases** ("Done when" = what the designer tests)

1. **Setup.** Build.cs: EnhancedInput, AIModule, NavigationSystem, UMG, Slate, SlateCore, GameplayTags. Log category LogTest1. Native GameplayTags file. Class map and folder layout in CLAUDE.md. No actors, no level content. Done when: clean build.
2. **Player and combat.** APlayerCharacter, Enhanced Input, camera, movement, jump, stats, damage/crit/armor formulas, sword swing, death. Done when: player moves, jumps, swings and damages a test target.
3. **Resources.** Resource nodes, stick gathering, counters on HUD. Done when: hitting a rock raises Stone.
4. **Enemies.** 4 types, AI, projectiles, drops with auto-collect. Done when: enemies chase, attack, die and drop Iron.
5. **Match and Core.** Timer, spawn formulas, waves with overlay material, enemy cap, Core, win/lose, end screen. Done when: a full 20-minute run with the sword.
6. **Talent tree.** Save game, talent Data Table, 4 nodes, main menu and list UI, Core grants points. Done when: point earned, Workshop bought, still bought after restart.
7. **Building.** Grid, preview, placement, removal, wall, spike trap, crafting table. Done when: walls placed, enemies path around or attack them.
8. **Crafting.** Crafting menu, tool/sword/armor tiers, ammo recipe, Mythical drop. Done when: iron pickaxe crafted from dropped Iron.
9. **Turrets.** Turret class (gun turret, flame tower via data), resource generators. Done when: turrets attack enemies in range.
10. **Pistol and polish.** Pistol, reload, ammo use, no-ammo-consume chance stat, HUD pop-ups. Done when: full run using every system.

**Usage rules**

- Show only errors and warnings from builds, not full logs.
- Read engine source only when an API is unclear; never explore it broadly.
- At the end of each phase, list exactly what the designer must do in the editor for that phase.

## Decisions and undecided items

**Locked decisions** (do not re-ask)

- Engine 5.8.4, C++, single-player.
- No First Person template; own C++ character.
- No stub actors; level content only when a phase needs testing.
- GameplayTags for identifiers and modifier scopes.
- Custom stat system, not GAS.
- Magic enemy = data variant of Ranged in v1.
- Gun turret and flame tower = one turret class.
- Talent tree UI = list per branch in v1.
- Power and darkness after v1.
- Guns are hitscan; one shared ammo type; one armor slot.

**Undecided, by phase** (ask the designer at the start of that phase)

| Phase | Item |
| --- | --- |
| 2 | Sprint: keep it, and stamina? |
| 2 | Is the starting sword the wooden sword? |
| 2 | What mana does before magic exists |
| 4 | Do drops scale with enemy Strength? |
| 5 | Enemy cap (proposal 150) |
| 6 | Point pace (more point sources?) |
| 6 | Respec / refunds |
| 7 | Wall and spike trap free with Workshop, or separate nodes? |
| 8 | In-match pistol upgrades at the table? |
| after v1 | Harder difficulty levels after winning? |
