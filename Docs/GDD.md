| Health regen | 0.5 per second | Stat.HealthRegen (talents may raise it later) |
# Dwarven Ruins Survival — Game Design Doc

## Overview

Single-player, first-person survival roguelite in giant underground dwarven ruins. A match lasts 10 minutes: gather, craft, build defenses and protect the Core while enemies scale every second. Clearing waves earns meta points, spent on a permanent talent tree between matches.

**Project facts**

- Project: Test1. Unreal Engine 5.8.4. C++. IDE: Rider.
- Single-player only. No networking code.
- Performance target: 80+ fps on an AMD RX 6600 XT. Hardware ray tracing and Substrate are off. Keep code cheap per frame.
- v1 scope: systems and functionality only. Placeholder visuals. Magic arrived in Phase 2: the Mage class is unlocked by its talent node.
- All numeric values are placeholders, default 1 unless this spec gives a value. The designer tunes them.

**Spec conventions**

- `Default:` = implement this unless the designer changes it.
- `UNDECIDED (phase N):` = ask the designer before implementing that part, during phase N.

## Match flow

A match is 10 minutes of rising pressure, then a final clean-up fight. Win: every enemy dead after the minute-10 wave. Lose: player health 0 or Core health 0.

**Timeline**

1. 0:00: player spawns at a PlayerStart near the Core with bare fists. Normal spawning starts.
2. 2:30: wave 1 spawns 10 wave enemies (half the step, a gentler start).
3. 5:00: wave 2 spawns 40.
4. 7:30: wave 3 spawns 60.
5. 10:00: wave 4 (final) spawns 80. Normal spawning stops permanently.
6. After 10:00: HUD shows "Clear all enemies". When no enemies remain (normal and wave), the player wins.

**Formulas** (t = seconds since match start; all constants in data)

```
WaveEnemies(n)       = 20 * n, wave 1: half    // n = 1..4, wave n spawns at n * 150 s
SpawnsPerMinute(t)   = BaseRate * 1.2^(t / 60) // normal spawning, continuous; Default BaseRate = 2.75
Strength(t)          = 1.1^(t / 60)            // multiplies enemy health and damage
```

- Normal spawning is continuous (spawn timer recomputed from the current rate), not in batches.
- Strength is evaluated once, at the enemy's spawn time. The enemy keeps it for life. Applies to normal and wave enemies.
- Reference numbers: about 10 normal spawns in minutes 0 to 3, about 54 in minutes 12 to 14, about 560 normal spawns total plus 200 wave enemies.
- Cap on enemies alive at once: 150 (data); spawns wait while the cap is full. Queued wave enemies spawn before normal ones.
- Each wave also gets one extra Boss (on top of 20 × n), chosen per wave from data (DA_MatchSettings > BossPerWave; later waves reuse the last entry). Each entry has a health multiplier: currently all waves use the Boss_Wave1 row (300 health), wave 1 at ×0.5 (150), wave 2 at ×0.7 (210), waves 3 and 4 at ×1. The melee goblin has 25 health.
- Waves and normal spawning use the same enemy mix by weight (Melee 60, Ranged 25, Magic 15).
- All match numbers live in a Data Asset (DA_MatchSettings), one per difficulty or test setup.
- Spawn locations: no placed spawn points. At match start the code samples the walkable area and keeps its outer band (farthest from the map's center); enemies spawn there, at least 20 m from the player and out of the player's view when possible.

**Waves**

- Each wave enemy stores its wave number. Waves can overlap; each wave is tracked separately.
- When the last living enemy of wave n dies, that wave is cleared (see The Core).

**End of match**

- Win and lose both show the end screen: result, time survived, waves cleared, points earned.
- Meta points earned during the match are kept on a loss (they are saved the moment they are earned).
- After the end screen: return to the main menu. All in-match items, tiers, buildings, buffs and resources are discarded.
- Leaving a match early (pause menu: Restart or Main menu) first asks "Leave match?": the match's progress is lost and cannot be resumed; talent points already earned are kept.

## Player

Own C++ character (APlayerCharacter, derived from ACharacter). Do **not** use the First Person template or any template code or assets. Input uses Enhanced Input.

**Starting stats**

| Stat | Start value | Notes |
| --- | --- | --- |
| Health | 100 | 0 = death = match lost |
| Mana | 5 | Regenerates (Default 0.5/s). Nothing uses it until magic exists |
| Armor | 0 | See damage taken formula |
| Crit chance | 1% | Applies to all player damage (melee, guns) |
| Crit damage | 2x | Multiplier on a crit |
| Walk speed | 600 cm/s | Default |
| Sprint speed | Default 900 cm/s | No stamina. Sprint is unlimited |

**Movement:** walk, sprint (hold, no stamina), jump. No dash, no dodge.

**No inventory.** The player has no item inventory, hotbar or slots. Everything the player owns is a number or a current form that changes automatically (see Resources and Crafting).

**Controls**

| Input | Action |
| --- | --- |
| W A S D | Move |
| Mouse | Look (first-person camera) |
| Space | Jump |
| Left Shift | Sprint (hold) |
| Left mouse | Melee attack; also harvests breakable objects |
| Right mouse | Ranged attack: Gunner shoots the selected gun, Mage casts the selected spell |
| 1 to 5 | Gunner: select gun. Mage: select spell (5 equipped spells) |
| Mouse wheel | Gunner: cycle owned guns. In build mode: pick the building |
| R | Reload selected gun. In build mode: rotate 90 degrees |
| B | Build mode |
| X | Remove the building under the crosshair |
| E | Interact: pick up loose objects, use crafting table |
| Esc | Pause |

**Class:** before each match the player picks Gunner or Mage. Gunner is always available; Mage once the Mage talent node is owned (the button says "Mage (unlock in Talents)" until then).

**Melee:** a swing hits one enemy until the Melee branch unlock node (Swing area) is bought; after that a swing hits every enemy in an arc. Melee must be viable against hundreds of enemies (arc size, swing speed, damage and effects all scale through talents).

Input assets (`IA_*`, `IMC_*`) are made by the designer in the editor. Give an exact checklist of the assets and their settings when the phase needs them.

**Damage formulas** (shared by player, enemies, buildings, Core)

```
Damage      = BaseDamage * (1 + DamageBonus) * (IsCrit ? CritMultiplier : 1)
DamageTaken = IncomingDamage * 100 / (100 + Armor)
```

**Stat system:** every stat = base value + list of modifiers. A modifier is flat or percent, with an optional GameplayTag scope (Weapon.Gun.Pistol, Building.GunTurret). Talents, armor, tiers and buffs all go through this one system.

**Teams:** every damageable actor has a team: Player (player, buildings, Core), Enemy, or Neutral (breakable objects, test targets). The player damages Enemy and Neutral; enemies damage Player. No friendly fire.

**Damage-over-time effects (v1):** one generic effect system. An effect has damage per second, duration, tick interval and stacking rule. Bleed, poison and fire are data rows. Melee talents, the spike trap and the flame tower all apply effects through this system.

**Death:** health 0 ends the match immediately. No respawn.

## Resources and gathering

Resources are plain numbers on the player. No items, no slots, no carry limits.

| Resource | Type | Source |
| --- | --- | --- |
| Stone | float | Loose pebbles (pick up by hand); stone nodes (break with pickaxe) |
| Wood | float | Loose planks (pick up by hand); shelves and chests (break with pickaxe) |
| Iron | float | Enemy drops only |
| Ammo | integer, per ammo type (Ammo.\* tag, e.g. Ammo.9mm for the pistol) | Enemy drops; crafted at the crafting table |

The UI for these numbers comes later (designer). v1 code only stores them and exposes them for UI.

**Loose objects (by hand, E)**

- Loose planks and pebbles spawn at match start at random points on the navmesh, so only on walkable ground, never on walls. Count and minimum spacing: data (BP_MatchGameMode; 40 planks, 35 pebbles).
- Picking up a plank while the melee weapon is Fist: the melee weapon becomes Plank.
- Picking up a plank while the melee weapon is Plank or better: adds Wood.
- Picking up a pebble: adds Stone.

**Breakable objects (left click)**

- Shelves, chests and stone nodes have health. They are harvested by melee swings (left click).
- Pickaxe level is a hidden stat, not an item. It is upgraded at the crafting table and sets harvest speed and yield.
- Harvesting uses the same key as melee but is a separate tool: a hit on a breakable object deals the pickaxe's harvest damage (Stat.HarvestDamage) and ignores the melee weapon. Only melee swings harvest (not turrets, enemies or damage over time). Yield on break = object amount × Stat.HarvestYield. Both stats get their base from the pickaxe level row, so talents can raise them.
- Loose pickups ignore pickaxe level and melee form: they always give their full amount.
- Loose pickups spread over the whole navmesh (spawn list on the match game mode).
- Pickaxe level 0: can only pick up loose planks and pebbles; cannot damage breakable objects. Level 1 and above can.
- Breaking grants resources automatically (added straight to the numbers; nothing to pick up).
- Map resources are finite per match. They do not respawn.

**Enemy drops**

- On enemy death, drops are added to the numbers instantly, at any distance. Nothing is left on the ground.
- Each enemy type has its own drop list (data): what (a resource or an ammo type), chance, and amount range. Ammo drops name the ammo type directly.
- Default feedback: a small effect from the enemy toward the player and a "+3 Iron" style popup. Effects are assets made by the designer; code exposes the hook.

## Crafting, weapons and armor

Upgrades change the player's current form automatically; there is nothing to equip or carry. The crafting table requires the Workshop talent, so a player with no talents fights with fists or a found plank.

**Crafting table**

- A building placed in build mode. Cost: Wood.
- E at the table opens the crafting menu. Multiple tables allowed.
- While the menu is open, time runs at 0.2x (the general menu, Esc, pauses completely). The player can't move, look or attack.
- E or Esc closes it. It also closes when the player takes damage or the table is destroyed.
- The menu has two tabs: Craft (next melee form, next armor, next pickaxe level, guns, ammo) and Upgrades (gun upgrades).
- Each click crafts one. The next upgrade is the next craftable form above the current one, so a found plank isn't required to craft a Wooden sword.

**Melee weapon** (one melee weapon; each upgrade replaces the current form)

```
Fist → Plank → Wooden sword → Stone sword → Iron sword
```

- Fist: starting form.
- Plank: obtained by picking up a loose plank (see Resources). Has a swing attack.
- Wooden, Stone, Iron sword: crafted at the table.
- Stats per form: damage, swing speed, range.

**Armor** (one armor; each upgrade replaces the current form)

```
None → Wood → Stone → Iron        Mythical: drop only
```

- Each form adds armor points.
- Mythical: not craftable. Dropped by Bosses with a random chance per boss row (Boss_Wave1, used by every wave now: 55%; Boss_Wave2: 70%). Best armor: it always replaces the current armor, and nothing upgrades it. Lasts only for the match.

**Pickaxe**

- A hidden level, not an item (see Resources). Levels: 0 (start) → 1 Wooden → 2 Stone → 3 Iron, crafted at the table. Each level raises harvest speed and yield.

**Guns**

- Gunner only. Right click shoots the selected gun; 1 to 5 or the mouse wheel select it.
- v1: Pistol only. Unlocked by the Gunner branch talent, then crafted at the table.
- Hitscan (line trace). Stats: damage, fire rate, magazine size, reload time, range.
- Pistol: 15 damage per shot, magazine 16.
- Each gun uses one ammo type (Ammo.\* tag in its data row; pistol: Ammo.9mm). Reload draws from that ammo type's number. Ammo is crafted at the table (Stone + Iron) per gun, and dropped by enemies.
- One ammo craft makes one magazine of that gun (pistol: 16 x 9mm per click), unless the gun sets its own batch (AmmoPerCraft: RPG 5 rockets per click). Ammo held per type stops at 999,999; anything over that is lost.
- Stat to support: chance to not consume ammo per shot (added later by talents).
- Later: bullets may pierce and hit 2, 3, 4 or more enemies, from talents or crafting table upgrades. Keep the hitscan code (phase 10) open to this.
- A new gun must be a new data row, not new code.
- Phase 10 decisions:
  - Hold right mouse to keep shooting at the gun's fire rate. Shots trace from the crosshair, each in a random direction inside the gun's spread cone (Spread Degrees on the gun row, full angle; pistol 1.5). A Spread stat lets talents or upgrades tighten it. No bloom for now (could be added later as two gun row fields); the crosshair doesn't change.
  - Each gun keeps its own loaded magazine; reload (R, outside build mode) fills it from the ammo held. Firing the last round starts the reload right away (if ammo is held).
  - A newly crafted gun comes with one loaded magazine.
  - Switching guns or a melee attack cancels a reload; sprinting doesn't.
  - Bullets damage enemies and neutral targets (test dummy), never harvest resources. Walls and buildings stop them. No shooting in build mode.
  - 1 to 5 select a gun by its Slot (pistol = 1); the mouse wheel cycles owned guns (in build mode it picks the building).
  - Stats: Ammo save chance (chance a shot uses no ammo) and Pierce (extra enemies a bullet passes through), both 0 until talents add them.
  - HUD gun slot: "Pistol 12 / 16" with the ammo held ("9mm 48"), a reload bar while reloading, and "No ammo left" in red (still showing "9mm 0") when both are empty.
  - Real effects (muzzle flash, tracers) come after Phase 10; until then `Test1.DrawAttacks` draws player shots too.
- Guns are upgraded in the crafting table's Upgrades tab, as data rows (stat modifiers scoped to the gun). These upgrades last only for the match. Talents can also improve guns, permanently.

**Current values** (designer's tuning; the data tables are the source, this is a copy for reference)

| Melee form | Damage | Swings/s | Range (cm) | Arc | Cost |
| --- | --- | --- | --- | --- | --- |
| Fist | 10 | 1 | 150 | 45 | not craftable |
| Plank | 15 | 1 | 200 | 60 | not craftable |
| Wooden sword | 20 | 0.9 | 210 | 90 | 10 Wood |
| Stone sword | 30 | 0.8 | 210 | 95 | 5 Wood, 10 Stone |
| Iron sword | 45 | 0.7 | 210 | 100 | 5 Wood, 5 Stone, 10 Iron |

| Pickaxe level | Harvest damage | Yield | Cost |
| --- | --- | --- | --- |
| 0 (none) | 0 | 0 | start |
| 1 Wooden | 2 | 1 | 5 Wood |
| 2 Stone | 3 | 2 | 10 Wood, 5 Stone |
| 3 Iron | 5 | 4 | 5 Wood, 5 Stone, 10 Iron |

| Armor | Points | Cost |
| --- | --- | --- |
| Wood | 10 | 10 Wood |
| Stone | 25 | 5 Wood, 15 Stone |
| Iron | 50 | 5 Wood, 15 Iron |
| Mythical | 100 | boss drop only |

| Gun | Slot | Damage | Shots/s | Magazine | Reload (s) | Range (cm) | Spread | Cost | Magazine cost |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Pistol | 1 | 15 | 2 | 16 | 1.5 | 4000 | 1.5 degrees | 5 Wood | 4 Stone |
| Uzi (hitscan) | 2 | 6 | 12 | 40 | 1.8 | 2500 | 5 degrees | 10 Wood, 8 Iron, 5 Stone | 5 Stone, 1 Iron (shares 9mm) |
| Flamethrower (cone 35 degrees, sets burning) | 3 | 3 per tick | 10 | 100 fuel | 2.5 | 700 | - | 15 Iron, 10 Stone | 4 Wood, 1 Iron |
| RPG (rocket, 3.5 m blast, 40% at the edge) | 4 | 60 | 0.8 | 1 | 1.33 | 4000 | 1 degree | 20 Iron, 10 Stone, 10 Wood | 2 Stone, 2 Iron for 5 rockets |

| Gun upgrade | Effect | Cost | Max per match |
| --- | --- | --- | --- |
| Metalic shell (pistol) | +20% pistol damage | 5 Iron | 3 |
| Drum magazine (Uzi) | +50% magazine | 6 Iron, 4 Stone | 2 |
| Pressurized tank (flamethrower) | +20% range | 8 Iron | 3 |
| Bigger warhead (RPG) | +20% blast radius | 10 Iron, 5 Stone | 3 |

Gun upgrades are bought in the Defense Workshop (Guns tab). Building upgrades there (Buildables tab): gun turret and flame tower damage (+10% each buy, unlimited) and range (+10% each buy, up to 5).

## Building

Buildings snap to a floor grid, cost resources, have health, and can be attacked and destroyed by enemies. A destroyed building has no other penalty.

**Placement**

- B enters build mode: the build window appears and a translucent preview follows the crosshair. The game keeps running. B, right click or Esc leaves build mode.
- Mouse wheel picks the building (see Build window). Unaffordable buildings can still be selected; their preview is red.
- Preview valid/invalid state (Default green/red): invalid when overlapping, on a steep slope (max 30 degrees), on the Core, or resources are insufficient. Build range: 8 m from the camera.
- Left click places, a tap of R rotates 90 degrees.
- The preview moves in grid steps, never freely. Grid cell: 100 cm (one value in data). Footprints are whole cells per building, in data; a footprint's edges sit on grid lines, and rotating a 2x1 makes it 1x2. A 2x1's long side follows the mesh's long side, whichever axis the mesh was modeled along.
- Remove: X while aiming at a building, in or out of build mode; refund 50% of cost, rounded down.
- Navigation updates when buildings are placed or destroyed (dynamic navmesh obstacles).
- No repair in v1. A building shows a small camera-facing health bar only while damaged.

**Build window** (right-middle of the screen, hugging the right edge so it never hides enemies or buildings; only in build mode)

- Three stacked squares, each showing a building's icon. The middle square is the selected building; the top square is the previous building and the bottom square is the next one. The list wraps around.
- Mouse wheel up selects the previous building (the top one moves to the middle). Mouse wheel down selects the next one (the bottom one moves to the middle).
- Top and bottom squares and their text are 0.8x the scale of the middle square.
- Selected building: four lines of text to the right of its square (name, Wood cost, Stone cost, Iron cost) and its description to the left of the square. Previous and next buildings show only their name.
- Icon: generated automatically from the building's 3D mesh at match start (flat colors). A building row can set its own icon texture instead.

**Buildings in v1**

| Building | Behavior | Unlocked by |
| --- | --- | --- |
| Crafting table | Opens crafting menu. 2x2, 5 Wood, 200 health | Workshop talent |
| Wall | Blocks enemies; high health. 2x1, 5 Stone, 500 health | Workshop talent |
| Spike trap | 10 damage per second to enemies standing on it; enemies walk over it and do not target it. 1x1, 5 Wood + 3 Stone, 150 health | Workshop talent |
| Gun turret | Shoots nearest enemy in range | Builder branch unlock |
| Flame tower | Fire cone, damage over time | Builder branch, later node |
| Stone generator | +X Stone per second | Builder branch, later node |
| Wood generator | +X Wood per second | Builder branch, later node |
| Defense workshop | Sells match upgrades for defensive structures | Builder: Gun turret talent |

Phase 9 talent rows: Builder_FlameTower, Builder_StoneGenerator, Builder_WoodGenerator (cost 2 each, parent Builder_GunTurret, grid (0,-2), (-1,-2), (1,-2)).
Placeholder numbers: gun turret 1x1, 10 Stone + 5 Iron, 200 health, 8 damage, 2 shots/s, 15 m range. Flame tower 1x1, 10 Stone + 10 Iron, 200 health, 45 degree cone, 6 m range, 5 damage/s plus Fire (3 damage/s for 3 s). Stone generator 2x2, 20 Wood + 10 Stone, 300 health. Wood generator 2x2, 20 Stone + 5 Iron, 300 health.

- Gun turret and flame tower are **one turret class** with different attack data.
- Turrets target the nearest living enemy in range and in line of sight. More targeting options come later.
- Line of sight is blocked by walls and other buildings, including the player's own. A later upgrade may let towers be built taller (on a column) to shoot over walls.
- The flame tower hits every enemy in its cone and applies Fire (refreshing its duration).
- No cap on how many of each building can be built; costs are the limit.
- Generators add their resource every second.
- Each generator is upgraded on its own (only that one generator, however many of the type exist): aiming at one shows a prompt like "[E] Upgrade: 10 Wood, +2 Stone/s"; E buys the next level if affordable. Levels and costs are data per generator type (3 levels: +1, +2, +4 per second. Stone generator upgrades cost 10 Wood, then 20 Wood + 10 Stone; Wood generator upgrades cost 10 Stone, then 20 Stone + 10 Wood).
- Each generator shows its own "+n" floating text every second, above the generator in the world (not next to the crosshair). It is only visible while that generator is on screen and not hidden behind a wall or other building.
- Turret shots, flame cones and burning have no real effects yet; `Test1.DrawAttacks` toggles placeholder debug visuals for testing. Real effects (Niagara slots) come in Phase 10 or after.
- Removing a building refunds 50% of everything spent on it, upgrades included.
- **Defense workshop:** a building (2x2, Default 15 Wood + 10 Stone) unlocked by the Builder: Gun turret talent. E opens a menu like the crafting table's with upgrades only, for the match. It sells mechanics for defensive structures (for example taller towers that shoot over walls, ricochet shots), each one available only once its talent is owned. Permanent stat upgrades come from talents; the workshop also sells repeatable match-only damage upgrades. Buildings themselves are unlocked only by talents, never by the workshop. Upgrades are data rows (DT_DefenseUpgrades): cost, max purchases (0 = unlimited), cost growth per purchase, required talent tag, effects (unlock tags, stat modifiers).
  - **Gun turret damage** and **Flame tower damage** (each listed once that building's talent is owned): unlimited purchases, each multiplies that building's damage by 1.1 (+10% of the current damage, compounding; 100 becomes 110, 1000 becomes 1100). The price grows by 25% of the current price each purchase. Placeholder base prices: gun turret 10 Stone + 5 Iron, flame tower 10 Stone + 10 Iron. The flame tower upgrade raises its cone damage, not the Fire burn.
- Turret visuals: the code turns an optional Head part toward the target and fires a Blueprint event on each attack; effects and sounds are assets.
- Talent upgrades for turrets (damage, area, multishot, ricochet) are modifiers scoped by GameplayTag to a building type and apply to every building of that type.
- Wall and spike trap come free with the Workshop talent; they are not separate talent nodes.
- All costs, health, damage, ranges: data.

**After v1 (do not build yet): power and darkness**

- Ruins become very dark; the player gets a small personal light.
- Generator: powers buildings within a radius up to a capacity. Lamp: lights an area, needs power.
- Turrets, towers, lamps (and possibly resource generators) only work when powered. Walls, traps and tables need none.
- HUD shows power used and available. Generators need no fuel.
- (Superseded by Phase 3 Power: power makes buildings stronger instead of gating them.)

## Enemies

- Self-glow in the dark: wave enemies glow softly; every other enemy glows 1/15 as much, just enough that it is never completely invisible.

Four enemy types on one base class: Melee, Ranged, Magic, Boss. They spawn around the edges of the map (see Match flow), attack the player, buildings and the Core, and drop Iron and Ammo.

| Type | Attack | Default spawn share (normal spawning) |
| --- | --- | --- |
| Melee | Close-range hit | 60% |
| Ranged | Physical projectile (arrow/bolt) | 25% |
| Magic | Same class as Ranged in v1; magic projectile set by data | 15% |
| Boss | Heavy melee; very high health and damage; can drop Mythical armor | Waves only, 1 per wave |

- The 4th slot is a "Joker" type; in v1 it is the Boss. Design so it can be swapped for other special enemies later.
- Magic gets unique behavior after v1. In v1 it must be a data variant of Ranged, not a separate class.
- Every variant is one Data Table row on the one enemy class: size, health, damage, attack speed, attack range, move speed, armor, aggro range, attack kind (melee or projectile), windup, on-hit effects, drop list, Mythical drop chance. Any number of Boss rows (e.g. wave 1 boss, wave 2 boss, a fast low-health boss).
- No Core in the level, or none reachable: enemies with no player in aggro range stand still.
- Health and damage are multiplied by Strength(t) at spawn (see Match flow).

**Targeting** (evaluated a few times per second, not every frame)

1. Player within aggro range (Default 15 m) and visible: attack the player.
2. Otherwise move toward the Core.
3. A building blocks the path, or is within short range: attack that building.

Wave enemies use the same targeting as normal enemies (they do not skip the player). Code change lands in phase 5.

**Wave enemies**

- Same 4 types, tagged with their wave number.
- Orange glow: an overlay material applied at spawn. The material is an asset made by the designer; code takes it as a data/config reference.

**Drops**

- Drops are per enemy type (data), auto-collected. Plan: melee enemies drop Iron and Health (later), rarely ammo or mana; gunners drop ammo; mages (later) drop mana.
- Bosses also roll the Mythical armor chance.
- Drop amounts do not scale with Strength. They scale with the player's Stat.DropAmount (talents, in-match upgrades), which can be scoped to a drop type or an enemy type.
- Health drops: health orbs (see Phase 0 in Build phases). Mana drops come with the Mage.

**Death:** a dead enemy shrinks to half size in about 0.15 s (staying on the floor), then vanishes after its type's corpse time (data, Default 2 s).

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

Permanent: points and unlocked nodes are saved forever and are only spent or changed in the main menu, between matches. v1 implements the full system plus only the first 5 nodes. The designer adds the remaining nodes (50+ per branch) later as data rows.

**Structure**

```
Workshop (root)
├── Mage: Chain Lightning, Deep Mana   (applies to Mage class only)
├── Gunner: Pistol      → 50+ nodes later (applies to Gunner class only)
├── Melee: Swing area   → 50+ nodes later (applies to both classes)
└── Builder: Gun turret → 50+ nodes later (applies to both classes)
```

Weapon- or building-specific nodes branch from that weapon's or building's unlock node. Melee nodes later add swing area, swing speed, damage, and effects (bleed, poison, fire).

**Rules**

- Buyable when all parent nodes are unlocked and the player has enough points.
- Typical cost 1 to 3 points; some cost more.
- No respec or refunds in v1.
- The class is chosen on the class screen every time Play is pressed (no remembered pick).
- Talent screen layout: Workshop in the center, Mage to the left, Gunner to the right, Builder up, Melee down; each node placed by its UIPosition, with lines to its parents. Owned: dull green outline. Buyable: gold outline and a Buy button. Parents owned but not enough points: red outline. Locked (a parent not owned) and Coming soon nodes: grey with a yellow X across the card. Nodes with several ranks show "Rank n/5"; each rank is bought separately. Drag the background to move the tree, so nodes outside the window can be reached. Card texts are 2-3 short lines (e.g. Deep Mana: "+20 max mana / +10% mana/s").
- At match start, apply the effects of every unlocked node in Root, Melee, Builder and the chosen class's branch (Gunner or Mage).

**The 5 v1 nodes**

| Node | Cost | Parent | Effect |
| --- | --- | --- | --- |
| Workshop | 1 | none | Unlock crafting table, wall, spike trap |
| Gunner: Pistol | 1 | Workshop | Unlock crafting the pistol and its ammo |
| Melee: Swing area | 1 | Workshop | Swings hit every enemy in an arc |
| Builder: Gun turret | 1 | Workshop | Unlock building the gun turret |
| Mage | 2 | Workshop | Unlocks the Mage class and Fireball; Mage mana 30, 2 per second (Gunner: 20, 0.5 per second); +5% mana orb chance, bosses drop 5 mana orbs |
| Mage: Chain Lightning | 1 | Mage | Unlocks Chain Lightning |
| Mage: Deep Mana | 1 per rank, 5 ranks | Mage | Each rank: +20 max mana, +10% mana regen (compounding), hidden +2% mana orb chance |

**Node data row** (Data Table)

| Field | Example | Meaning |
| --- | --- | --- |
| Row name (ID) | Gunner\_PistolDamage1 | Unique |
| DisplayName | Steady Hands | UI text |
| Description | +10% pistol damage | UI text |
| Branch | Gunner | Root, Mage, Gunner, Melee, Builder |
| Cost | 2 | Meta points (per rank) |
| MaxRanks | 5 | How many times it can be bought; stat effects stack per rank, unlocks apply once |
| Parents | Gunner\_Pistol | One or more node IDs |
| Effects | StatModifier: Damage, +10%, Weapon.Gun.Pistol | List. Each is Unlock (GameplayTag of an item/building/mechanic) or StatModifier (stat, flat/percent, value, optional GameplayTag scope) |
| UIPosition | (3, 5) | Reserved for a drawn tree UI later; unused by the v1 list UI |

**Saving:** one USaveGame with unspent points and the owned rank of each node (older saves with a plain list of unlocked nodes load as rank 1). Save whenever points are earned or spent.

## UI screens

UMG, built entirely in C++ (layouts created in code; no WBP\_ assets needed). Functional placeholder look. A Blueprint child can restyle a widget later.

**HUD layout (phase 5)**

- Top left: health bar (green), mana bar (light blue) under it, armor as very small text under that. No other stat numbers.
- Top center: the timer, a brown wave progress bar with a marker per wave (Plants vs Zombies style), and a plain Core health bar under it (no text).
- Top right: "Wood: n", "Stone: n", "Iron: n" (room for 6 digits).
- Bottom center: melee form name on the left; ranged weapon (gun or spell) on the right, with the gun's ammo next to its name (spells show none: mana is their ammo).
- Center: hollow "+" crosshair (hidden in menus), "[E] Pick up Plank" style prompt, pop-ups ("Wave n incoming", "Wave n cleared: +1 talent point", "Core under attack").
- Floating text that rises and fades: resource gains "+n" (wood brown, stone grey, iron silver, ammo yellow, Mythical armor purple) and damage the player deals (red, bare number).
- Bosses: a health bar above them that always faces the camera. Normal enemies: a tiny thin bar above the head once they have taken damage.
- Red pulsing screen edges below 25% health.

| Screen | When | Content |
| --- | --- | --- |
| Main menu | Launch, after a match | Play solo (choose Gunner or Mage; Mage needs its talent node, then a level), Host co-op (choose a level, then the lobby), Join co-op (list of games: host, level, players, Friend tag, Join or Full; Refresh, Back), Talent tree, Quit; unspent points |
| Co-op lobby | Host co-op, joining a game, a Steam invite | "Lobby · level", up to 4 rows (name, you/host, class, Ready); your row: Gunner/Mage buttons (locked while ready) and a Ready toggle; Invite friends (Steam), Start match (host only, when everyone is ready), Leave |
| Level select | After choosing a class | One card per level: preview image, name, best progress; locked cards show their unlock rule and progress; Back returns to class choice |
| Talent tree | From main menu | v1: a simple list per branch (no drawn lines); locked / buyable / owned state; cost; buy on click |
| HUD | In match | Health, mana, armor; match timer; next wave countdown; Core health; Stone, Wood, Iron, ammo per gun (UI later); crosshair; selected gun and its magazine ammo |
| Build window | B | Previous, selected and next unlocked building, picked with the mouse wheel (see Building) |
| Crafting menu | E at a table | Craft tab: next form of melee weapon, armor; next pickaxe level; guns; ammo per gun. Upgrades tab: gun upgrades for this match. Card outline: gold if affordable, red if not, dull green if maxed |
| Pause menu | Esc | Resume, Restart, Main menu (both ask "Leave match?" first) |
| End screen | Win or lose | Victory/Defeat, time survived, waves cleared, points earned, Continue |

HUD pop-up messages: "Wave n incoming", "Wave n cleared: +1 talent point", "Core under attack".

## Levels

- Levels are rows in a data table `DT_Levels`: map, display name, preview image, order, hidden flag. The match loads the level picked in level select.
- Level 1 is **Dwarven Escape** (map `L_Ruins`; Unreal names can't contain spaces). Always unlocked. Layout: `Docs/LevelDesign_Ruins.txt`. Grey-box built once by a script in `Scripts/`, then edited by hand only.
- Unlock rule: reaching the 5:00 mark (wave 2 spawns) in a level unlocks the next level. Saved forever.
- `L_Sandbox` is a hidden test level: not shown in level select.
- Breakables in Dwarven Escape: shelves and stone nodes only (no chests).
- No building on top of anything but the floor: ruins, rubble, ledges, shelves and stone nodes block placement. Loose planks and pebbles don't. Level pieces carry the actor tag `NoBuild`.
- Dwarven Escape grey-box (regenerated 2026-12-01, seed 1201, first version was too crowded): 250 rubble, 38 broken walls, 20 pillars (17% of the ruins floor), 12 ledges (9 resource, 3 vantage), 30 shelves and 30 stone nodes (2 of each in the ring). Navmesh is built at runtime (dynamic); loose pickups wait for it and only use navmesh reachable from the Core.

### Level 2: The Sunken Forge (built 2026-12-01, map L_SunkenForge)

- Designed by Claude. 120 m dwarven hall: a raised round forge platform with the Core in the middle, a chasm ring with glowing lava around it crossed by 4 stone bridges, an outer ring with giant pillars, 4 dwarf king statues, furnaces in the walls, mine-cart tracks and raised galleries.
- Heights: lava -6 m (knee deep), two sunken forge pits -2 m (stairs down), floor 0, corner statue terraces +2 m (stairs), forge dais +4 m with the Core (4 sloped bridges up from the floor), east/west galleries and the north walkway +7 m (stairs at y -25, pillars underneath). 8 giant pillars around the chasm, 5 furnaces in the walls, a mine-cart track, ceiling beams.
- Built once by `Scripts/build_L_SunkenForge.py` (refuses to overwrite the map).
- Lava: 0.6 m walls line the chasm and bridges (the player can jump them, enemies can't step over them). In the lava the player takes 20 damage/s (ALavaPool). 4 climb-out stairs between the bridges (first step 0.6 m, railing on the lava side). The lava floor isn't connected to the navmesh, so enemies never path into it.
- Harder than L_Ruins: enemies 25% stronger and 20% more frequent. Rewards: 2 talent points per cleared wave (instead of 1). Resource yields stay the same. Set per level in DT_Levels.
- Clean, not cluttered: 20 shelves (walls, furnaces, dais) and 20 stone nodes (ore along walls, corners, pits, galleries, dais), placed by hand.
- Unlocked by reaching wave 2 in L_Ruins.

## Audio and feedback (built 2026-12-01)

- Code: UFeedbackSubsystem (sounds by name from /Game/Art/Audio/S_*, effects, reacts to every damage event), AEffectBurst (code-driven particles), master volume in the save.
- Sounds (generated, all quiet; the wave horn very quiet): gun shot, gun turret shot, reload, player hurt, enemy hit, building hit, wave horn, flame tower whoosh, melee swing, enemy death, building placed, pickup. One master volume slider in the pause and main menu (saved).
- Effects (code-driven, no Niagara yet): enemy hit sparks, death puff, flames on burning enemies, building hit dust, pistol muzzle flash, and a spark when a resource hit succeeds (so the player knows they can harvest it).
- Crosshair: four lines whose gap shows the current spread; a hit marker on enemy hits; spare ammo of every owned gun on the HUD.
- Bloom: each shot adds about 0.4 degrees of spread, capped at double the gun's base spread; it recovers within about half a second, so slow guns (like the 1 shot/s pistol) never build it up, and holding fire never makes it grow past the cap.

## Lighting (built 2026-12-01)

- Mood: underground, dark and warm but always readable. No sun or sky; fixed exposure (no eye adaptation); a cheap light haze (no volumetric fog, to keep the frame budget for many enemies and buildings). Target 80+ FPS on an RX 6600 XT: few shadow-casting lights (about 8 per map), limited light radii.
- Fixtures: wall torches, braziers, hanging lanterns (ALightFixture: mesh, animated flame, warm light with a tiny flicker). Placed by a script, then hand-movable.
- Emissive lava, furnaces and the Core crystal also light their surroundings; the Core has a cool blue light as a landmark.
- Player: a barely visible glow around them (0.27 cd, 6 m). The ruins are meant to be dark.
- All level lights are at 10% of the first pass (build_lighting.py BRIGHTNESS = 0.1, fill 45 cd), after three play-test rounds.
- Braziers are hot: standing on one burns the player for 15 fire damage per second (ALightFixture BurnDamagePerSecond).
- Enemies are lit by the scene (they can hide in shadows). Wave enemies keep a very soft glow so a stuck one can still be found.
- No ceiling cracks or light shafts in L_Ruins.
- Built by `Scripts/build_lighting.py` (re-runnable for tuning; replaces what it placed in the "Lighting" folder). Fixed exposure EV100 -2, dim warm fill lights, haze. L_Ruins: 4 shadowed braziers around the Core, 28 wall torches, braziers on the 9 resource ledges and 8 out in the ruins. Sunken Forge: 4 shadowed braziers on the dais, braziers at every bridge entrance, terrace stairs and forge pits, 8 lava glows, furnace glows, torches above the galleries, 14 lanterns, shadowed spotlights on the statues.
- Measured at 1080p, development build: Sunken Forge 116 FPS, L_Ruins 105 FPS (before enemies and buildings).

## Art (grey-box pass, 2026-12-01)

- Basic shapes with decent procedural textures, all generated by `Scripts/build_art.py` (textures from `Scripts/art_textures.py`). Everything lives in `/Game/Art` (Textures, Materials, Meshes). Re-runnable; it rebuilds `/Game/Art` and reassigns.
- Materials: `M_WorldAligned` (triplanar by world position, for scaled level pieces), `M_Surface` (UV props, optional glow), `M_Fire` (additive panning flame), `M_EnemySprite` (unlit translucent, cut out by color, `Glow` for wave enemies).
- Sprites stand on the floor and are SpriteHeightScale (1.1) times the character capsule height.
- Enemies are camera-facing 2D sprites (melee goblin with club, hooded archer, robed mage with staff, horned brute boss). Hits use a capsule 2% bigger than the sprite (SpriteHitboxScale) (it faces the camera, so the capsule matches it from every side); the Blueprint mesh parts are hidden and have no collision. Wave enemies glow red instead of the overlay material.
- Turrets have a base and a separate head that turns to the target. Each attack shows a flash at the muzzle: a muzzle flash on the gun turret, a flame cone stretched to range and angle on the flame tower.
- The pistol has a first-person model (DT_Guns `ViewMesh`), shown while it is selected.
- Projectiles: arrow (points along its flight), glowing magic orb.
- Hitscan shots (player guns, gun turret) show a tracer: a glowing streak flying from the muzzle to where the shot ended (150 m/s, Project Settings > Test1 > Effects). Damage stays instant.
- Navmesh: ruins, props, the Core and buildings are cut out of the navmesh completely (nothing walkable on top); ledges and ramps stay walkable. Enemy spawn spots and loose pickups only use navmesh connected to the Core, picked once the navmesh has finished building.
- L_Ruins: tiled floor, brick hall walls and ruined walls, carved pillars, rock rubble, wooden ramps. The ceiling no longer blocks indirect light.
- Later: Niagara effects, real models, sounds.

## Technical plan

C++ for all logic. 10 phases, implemented one at a time; plan and implement only the phase the designer asks for.

**Architecture rules**

- All gameplay logic in C++. Assets (Blueprint children, meshes, materials, input assets, WBP layouts, levels) are made by the designer: give exact checklists.
- No template code or assets (no First Person template).
- No stub or placeholder actors in levels. The designer does level design after programming; actors are placed when the designer needs them, from a checklist you give.
- Data-driven: items, weapons, enemies, buildings, talents are Data Table rows. New gun / enemy / talent = new row, not new code.
- GameplayTags for all identifiers and scopes (Weapon.Gun.Pistol, Building.GunTurret, Building.CraftingTable, Mechanic.Melee.SwingArea, Enemy.Type.Boss). Declare native tags in C++.
- Custom stat system (UStatsComponent). Not GAS.
- Enemy AI: simple C++ logic + navigation system, ticked a few times per second. No Behavior Trees in v1.
- Single-player. No replication.

**Main classes**

| Class | Responsibility |
| --- | --- |
| APlayerCharacter | Movement, sprint, camera, melee and ranged attacks, gun/spell selection, interact, death |
| UStatsComponent | Stats, modifiers, health, mana, damage taken, team, active damage-over-time effects |
| UMeleeAttackComponent | Current melee form (Fist → Iron sword), swings, single/arc targeting, on-hit effects |
| UResourcesComponent | Resource numbers, ammo per ammo type, current armor form, pickaxe level. No item inventory |
| UBuildComponent | Build mode, grid preview, placement, removal |
| AResourceNode | Rocks, chests, shelves |
| AEnemyBase, AEnemyAIController | Enemy stats, attacks, targeting, drops |
| UEnemySpawnerComponent, UMatchSettings | Edge spawn spots, normal spawning, wave queue, cap, wave clear tracking; all match numbers |
| AMatchGameMode | Timer, normal spawning, waves, enemy cap, win/lose |
| ACore | Core health, wave clear tracking, meta point grant |
| ABuildingBase + children | Crafting table, wall, spike trap, turret (gun and flame via data), resource generator |
| UMetaProgressionSubsystem, USaveGame | Points, unlocked nodes, save/load, applying effects at match start |

**Phases**

1. **Setup.** Build.cs: EnhancedInput, AIModule, NavigationSystem, UMG, Slate, SlateCore, GameplayTags. Log category LogTest1. Native GameplayTags file. Class map and folder layout in CLAUDE.md. No actors, no level content.
2. **Player and combat.** APlayerCharacter, Enhanced Input, camera, movement, sprint, jump, stats, damage/crit/armor formulas, left click melee (single target; arc after Swing area), right click input bound only (ranged logic is phase 10), damage-over-time effect system, death.
3. **Resources.** Loose planks and pebbles (random points on the navmesh at match start, pick up with E), plank becomes the melee weapon, breakable objects harvested by left click and gated by pickaxe level.
4. **Enemies.** 4 types, AI, projectiles, drops with auto-collect.
5. **Match and Core.** Timer, spawn formulas, waves with overlay material, enemy cap, Core, win/lose, end screen.
6. **Talent tree.** Save game, talent Data Table, 5 nodes, class choice (Gunner; Mage locked), main menu and list UI, Core grants points.
7. **Building.** Grid, preview, placement, removal, wall, spike trap, crafting table.
8. **Crafting.** Crafting menu, melee and armor forms, pickaxe levels, per-gun ammo recipes, Mythical drop.
9. **Turrets.** Turret class (gun turret, flame tower via data), resource generators.
10. **Pistol and polish.** Ranged attack logic (hitscan, gun data rows), gun selection (1 to 5, mouse wheel), pistol, reload, ammo use, no-ammo-consume chance stat, remove the "]" debug pause key (keep Esc). HUD pop-ups were done in phase 5.

After v1 (done 2026-12-01): level select and L_Ruins, grey-box art, Level 2 (The Sunken Forge), sounds and effects, lighting.

Next phases (decided 2026-12-01, each needs the designer's go):

- **Phase 0. Health drop (built 2026-12-01).** Health orbs on the ground where an enemy died (chance per enemy type: Melee 20%, Ranged 15%, Magic 8%, Boss always 3 orbs). Each heals 10% of max health (Stat.DropAmount scoped to Pickup.Health can raise it later). Within about 2.5 m the orb becomes a tiny green ball with a fading tail that flies to the player like a slow homing missile and heals on arrival (popup, soft chime, green sparkle). Orbs wait on the ground at full health and fade after 30 s (blinking the last 5 s). The player regenerates 0.5 health per second by default (talents may raise it later).
- **Phase 1. More guns (built 2026-12-01):** Uzi (slot 2, fast hitscan, shares 9mm with the pistol), flamethrower (slot 3, cone that sets enemies burning, fuel ammo), RPG (slot 4, rocket that explodes, rocket ammo). Each is unlocked by a Gunner talent node, then crafted at the crafting table. Pistol costs no Iron any more; the Uzi also costs 5 Stone. Enemies randomly drop ammo only for guns the player has crafted in this match. New gun upgrades: Uzi bigger magazine, flamethrower range, RPG blast radius; new building upgrades: gun turret range and flame tower range. All upgrades move to the Defense Workshop, which gets two tabs: Guns and Buildables; the crafting table only crafts. No friendly fire (the RPG never hurts the player, buildings or the Core). No gun harvests resources: only the pickaxe does.
- **Phase 2. Mage class:** unlocked by the Mage talent node (2 points), which also gives Fireball; Chain Lightning is a 1-point node after it. Spells are data rows (DT_Spells), cast with right mouse, picked with 1-5, paid with mana (no crafting, no reload). Fireball: projectile, 12.5 damage, 2 m blast, sets burning, 8 mana, 1.5 casts/s, 30 m. Chain Lightning: instant bolt, 18 damage then 20% less per jump, 3 jumps within 3 m, 25 m reach, 12 mana, 1.2 casts/s, makes enemies Electrocuted (they take more damage from all sources for a while). Mage mana: 30 max, 2 per second. Gunner mana: 20 max, 0.5 per second. First-person staff whose tip glows in the spell's color. HUD spell slot. Mana orbs work like health orbs and drop for both classes; the Mage gets better mana orb drops (+5% chance, 5 orbs from bosses). Defense Workshop "Guns" tab becomes "Spells" for the Mage (Fireball blast radius, Chain Lightning +1 jump). Mana talent node after Mage: 5 ranks, 1 point each; each rank +20 max mana and +10% mana regen (compounding: 2, 2.2, 2.42...) and a hidden +2% mana orb chance. Mage mana orb chances: +5% on every enemy type (Magic 25% becomes 30%, others 8% becomes 13%, future enemies too), bosses drop 5 mana orbs instead of 3. Electrocuted: +25% damage taken from all sources for 4 s, refreshed by hits, not stacking. Enemies show a visual for each debuff (on fire, electrocuted, or both); electrocuted is sparks around the whole enemy plus a blue glow; the fire sprite is 1.5x its first size. Mana orbs restore 10% of max mana. Spells and debuffs are dim to fit the dark ruins: Fireball light (flight and blast flash) is 1/20 of the rocket's, the chain lightning flash 25 cd, the bolt and fireball sprites, staff glow and staff light at 1/5, debuff sprites (burning, electrocuted) and the electrocuted glow at 1/5. The rocket boom is 1.4x louder (ImpactVolume) and plays on every impact. (Play-test tuning: Fireball damage, mana, regen, mana orbs and chain jump range were halved or lowered.) Spell visuals and sounds are part of this phase. Later: every spell adds a debuff, and spells react to existing debuffs (more damage, new debuffs). Built: talent screen positions Mage (-1,0), Chain Lightning (-2,0), Deep Mana (-1,1). Spell upgrades live in DT_GunUpgrades (WeaponTag is a gun or spell tag): Wider blast (+20% fireball blast radius, 10 Iron + 5 Stone, 3 times), Forked bolt (+1 chain jump, 10 Iron + 10 Stone, 2 times). Fireball flies at 22 m/s and deals 60% at the blast edge. The bolt picks the closest unhit enemy in sight for each jump. Enemy orb drops (DT_EnemyTypes OrbDrops): health Melee 20%, Ranged 15%, Magic 8%, bosses 3; mana Melee 8%, Ranged 8%, Magic 25%, bosses 3. Orb types are DT_OrbTypes rows (health restores 10% of max, mana 20%).
- **Phase 3. Power (built 2026-12-02):** power never gates buildings; it makes them stronger.
  - **Power generator** (building, 2x2, placeholder 15 Stone + 10 Iron, 300 health): everything inside its 8 m radius is powered. No capacity; overlapping generators do not stack. Needs no fuel. Gives off a soft blue light of its own.
  - **Lamp** (building, 1x1, placeholder 3 Wood + 2 Iron, 100 health): light only, about 8 m. Can only be placed inside a generator's radius (red preview with "Needs power" otherwise). Goes dark if its power is lost, lights again when power returns.
  - In build mode every generator's radius shows as a faint ring on the floor; the generator preview shows its own ring. Powered buildings show a small blue spark so the player can tell.
  - Destroying or removing a generator takes the buffs away from buildings no other generator covers.
  - **Talents (Builder branch):** "Power" node (parent: Gun turret) unlocks the generator and the lamp. Each powered buff is its own node after it:
    - Powered gun turret: +25% fire rate, and each shot arcs lightning to 1 nearby enemy (3 m, 50% damage); a second rank arcs to 2.
    - Powered flame tower: +30% range.
    - Powered wall: shocks enemies within 1.5 m for 4 damage per second.
    - Powered spike trap: stuns an enemy for 0.75 s when it steps on (each enemy at most once every 3 s).
    - Powered resource generators: +15% production.
    - Crafting table and defense workshop: no powered buff.
  - Talent rows: Builder_Power (2 points, grid (2,-1), right of Gun turret), Power_GunTurret (2,-2), Power_TurretArc (2,-3, after Powered turret), Power_FlameTower (1,-3), Power_Wall (3,-1), Power_SpikeTrap (3,-2), Power_Generators (4,-2); 1 point each. Costs and positions are placeholders.
  - Built details: the lamp is 6 cd with an 8 m reach; the generator crystal is a dim copy of the Core crystal; the build window lists the generator and lamp (the lamp's description says it needs power). A stunned enemy stops moving and attacking and gives off small sparks. The "+n" over a powered generator shows whole numbers, so +15% shows up over time, not in the popup.
  - How it is built: a world subsystem (UPowerSubsystem) knows every generator and tells buildings when their power changes. A powered building adds the tag Building.Powered to its stat context, and the buff talents are ordinary stat modifiers scoped to the building type plus Building.Powered, so every number stays in data. The turret arc reuses the chain lightning code; the wall shock is a small aura component; the trap stun adds a Stun to enemies (stops moving and attacking).
- **Multiplayer (planned 2026-12-02; MP1 and MP2 built 2026-12-02, MP3 and MP4 2026-12-03): co-op for up to 4 players.** Solo play stays exactly as it is.
  - **Connection:** Steam from the start (Online Subsystem Steam, test app id 480 until the game has its own; Steam must be running). The host runs a listen server; friends join through Steam invites or the lobby list. No joining a match already running: players join in the lobby. Automated tests run without Steam (LAN, -nosteam) so two or more headless clients can be started on one machine.
  - **Lobby:** Host or Join from the main menu; the lobby shows up to 4 players, each picks Gunner or Mage (any mix) and marks Ready; the host starts when everyone is ready. UI previews come before these screens are built.
  - **Resources:** Wood, Stone and Iron are one shared team pool; anyone gathers into it and anyone spends from it. Ammo, guns, spells and mana stay per player.
  - **Talents and meta points:** each player uses their own save and talents. Buildings remember who placed them and use that player's Builder talents (powered buffs included). Every player earns the Core's meta points into their own save.
  - **Match upgrades:** Defense Workshop upgrades are bought from the team pool and count for the whole team (gun upgrades stay with the player who bought them).
  - **Death (co-op):** at 0 health a player is downed (cannot move or act, enemies ignore them). A teammate holding E next to them for 3 s revives them at 30% health. Downed players do not bleed out. If every player is downed at the same time, or the Core falls, the match is lost. Solo keeps the current rule (health 0 = match lost).
  - **Scaling:** +50% enemies per extra player (2 players 1.5x, 4 players 2.5x); bosses +50% health per extra player. Both numbers are data.
  - **Pickups and drops:** health orbs heal whoever picks them up; mana orb chances and ammo drops use the stats of the player who landed the kill.
  - **Enemies:** target the nearest player who is not downed, building or the Core, as now.
  - **Pause menu:** in multiplayer it opens a menu but does not pause the game.
  - **Build order (each step needs the designer's go):**
    - MP1 Foundation: Steam and LAN setup, listen server, spawning up to 4 players at the Core, a headless multi-client test harness, replace every "the one player" assumption in code (22 places) with "the player it belongs to".
    - MP2 Combat: replicated health, mana, armor and debuffs; guns and spells fire on the client and are confirmed by the server; rockets, fireballs, tracers and bolts show for everyone; enemy sprites, status visuals, stun and health bars; sounds and effects for everyone.
    - MP3 Economy and building: shared resource pool, per-player ammo, harvesting, pickups and orbs, crafting table and Defense Workshop through the server, building placement checked by the server, power, generator upgrades.
    - MP4 Co-op rules: downed and revive, lose condition, enemy scaling, end screen and meta points per player, non-pausing pause menu.
    - MP5 Steam lobby: Host/Join screens, friend invites, lobby with class pick and Ready.
  - **MP1 as built:** Steam (app 480) with a listen server, falling back to plain IP when Steam is off or with -nosteam; at most 4 players. Players 2-4 spawn 1.5 m right, left and behind the PlayerStart. Everything that looked for "the player" now looks for the right one: buildings use their placer's talents and give generator output to the placer (until the shared pool in MP3); enemies chase the nearest living player they can see; drops and orb chances use the killer (a building's kill counts for its placer; kills by nobody go to the nearest player); spawns avoid every player's position and view; lava and burning braziers hurt every player; an orb flies to the nearest player in reach who needs it. Tested headless with a host and 3 clients: all 4 spawn and see each other. Until MP2 clients don't see enemies take damage or shots fly, and every player uses the host's save and talents.
  - **MP2 as built:** the server runs all combat. A client's attack, reload and gun/spell choice are sent to the server, which fires with that player's aim; shots, rockets, fireballs, lightning, sounds and effects then show on every game (the shooter sees their own shot about one round trip later; no client-side prediction yet). Each player now uses their own save: their client sends its class and talents to the server at match start, so a Mage and a Gunner can play together. Health, mana, armor, death and debuffs (burning, electrocuted) replicate, so health bars, the HUD and status visuals work for everyone; the shooter's HUD gets damage numbers, muzzle flash, staff flare, magazine and reload state from the server. Enemies (type, wave glow, movement, death shrink) and enemy projectiles show on every game. Teammates see each other as a simple iron body; first-person guns and the staff are only visible to their owner. A player's own sounds (shots, reloads, pain) are 2D for them and come from their position for the others. Tested headless: host Gunner plus 3 Mage clients, all casting and shooting, kills and damage numbers on the clients, no errors. Solo play is unchanged.
  - **MP3 as built:** Wood, Stone and Iron are one team pool, kept by the match (game state): every player's HUD shows the same numbers, anyone can spend them, and whoever gathered gets the "+n" popup. Ammo, melee form, armor, pickaxe level, guns and gun upgrades stay per player. Crafting runs on the server: a client's click names the card and the server checks price and limits with its own list. Defense Workshop upgrades are bought once for the team from the pool, and their effects apply to every player (a player joining later gets them too). Pressing E on loose pickups and resource generators is sent to the server and checked for reach; the crafting table and Defense Workshop open their menu locally. Placing and removing buildings goes to the server, which checks unlock, range, floor, slope, power, price and free space again before paying from the pool and spawning the building; refunds go to the pool. Buildings replicate (health bars, power sparks, generator levels); turrets aim and fire on the server and every player sees the head turn and the flash. Resource generators produce into the pool and every player sees the "+n" above them. Resource nodes, loose pickups and orbs replicate: orbs fly to their chosen player on every screen and heal on the server. Tested headless: host plus two clients crafting (sword, armor, pickaxe), a client placing a crafting table, guns from a client, pool numbers identical on all three; solo unchanged.
  - **MP4 as built:** at 0 health a co-op player is downed: they can't move or act, their body lies down for the others, and enemies, orbs and spawn checks ignore them. A teammate within 2 m sees "Hold to revive"; holding E for 3 s (the prompt counts up) brings them back at 30% health; letting go, walking away or being downed stops it. The server keeps the count. The match is lost when every player is down at once or the Core falls; solo keeps "health 0 = match lost". Players who leave are counted out. Enemy scaling: wave size, normal spawn rate and the alive cap are multiplied by 1 + 0.5 per extra player, and wave bosses get +50% health per extra player (both numbers in DA_MatchSettings, Co-op section). The match clock, waves, enemies left, points and the Core now live in the shared match state, so every player's HUD shows them and every player gets the end screen. Wave-clear talent points and level progress are saved into each player's own save. In co-op, menus (pause menu, crafting) never pause or slow the game; the pause menu is titled MENU; only the host has Restart, which brings everyone into the new match. Tested headless: a client revives the downed host; everyone down ends the match on host and client; with 3 players wave 1 has 40 enemies (20 solo); enemies downed two players while the host played on; clients' clocks match the host's; solo unchanged.
  - **MP5 as built:** Host co-op creates a Steam lobby (LAN with -nosteam) for 4 players and opens the lobby screen; Join co-op lists games of this game (filtered from the shared test app id) with the host's name, level, player count and a Friend tag; Steam invites (Invite friends button, accepted in the Steam overlay) join directly. In the lobby each player picks Gunner or Mage (Mage only if their own save has it; any mix) and gets ready; the host's Start match takes everyone to the level, and each player plays the class they picked with their own talents. Once the match starts the game is no longer listed or joinable. Leaving the lobby, or the host leaving, sends players back to the main menu; the online session ends whenever a player is back on their own. Tested headless over LAN with a host and 2 clients (search, join, class pick, Ready, Start, all 3 in the level with the right classes) and once on Steam (lobby created under the Steam name).
  - **Left for later steps:** Not yet tested with two real Steam accounts on two machines: the Join list over Steam, the Friend tag, invites, and the lobby buttons on screen. Starting the game from a Steam invite while it is closed is not handled yet (the game must be running). Not yet tested in a real game: the revive prompt on screen, the downed body, and wave-clear points on a client (headless tests never cleared a wave). Enemy attack Blueprint events (OnAttackStarted), turret OnAttack, resource node OnHarvestHit/OnHarvested and building OnDestroyedByEnemy Blueprint events run on the server only (sounds and effects inside them reach clients only if they go through the feedback system). Gun upgrade stat bonuses live on the server; a client's menu shows bought counts correctly.
  - From MP1 on, every new feature is built network-ready (about 20-30% more work per feature).
- Talent tree expansion waits until the designer has planned the nodes.

**Usage rules**

- Show only errors and warnings from builds, not full logs.
- Read engine source only when an API is unclear; never explore it broadly.
- At the end of each phase, list exactly what the designer must do in the editor for that phase.
