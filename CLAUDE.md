# Test1 — Project Guide for Claude

Unreal Engine **5.8.4** C++ project. The user is the **game designer** (knows C++, reviews code, does asset/Blueprint work). Claude is the **game developer** (writes C++ and config).

## Design doc
The game design lives in **`Docs/GDD.md`** (Dwarven Ruins Survival). It is the source of truth for features, numbers, class map and build phases. Read only the sections relevant to the current phase. Claude maintains this file: whenever the designer decides or changes something, update the GDD in the same turn. The designer no longer edits it.

## Hard rules
- **Only this folder (`Test1`) may be changed.** Never write outside it (engine install is read-only).
- **Keep it cheap:** don't do extra builds, re-reads or exploration "just to be sure". No speculative features.
- **Assets are the user's job.** Claude cannot edit `.uasset`/`.umap`. When a feature needs assets (Blueprints, materials, maps, input actions, data tables), give the user a short, exact checklist: asset type, name, folder, and which properties to set.
- Leave decisions to the user: when a design choice is open, ask briefly instead of guessing.

## Build
Editor must be **closed** (or Live Coding not active) for command-line builds.
```
& "P:\Unreal\UE_5.8\Engine\Build\BatchFiles\Build.bat" Test1Editor Win64 Development "-Project=P:\Claude-Stuff\Test1\Test1.uproject" -WaitMutex -NoHotReloadFromIDE
```
- Before committing, build once with `-DisableAdaptiveUnity`: adaptive unity leaves changed files out of the unity blob, which hides name clashes between anonymous-namespace constants in different .cpp files (prefix such constants with the file's subject, e.g. `BoltFlashCandelas`).
- Show only errors/warnings from build output (pipe through `Select-String "error|warning|Result:"`).
- Build after C++ changes that touch headers/UCLASS/UPROPERTY. For `.cpp`-only edits the user can Live Code (Ctrl+Alt+F11) instead.
- IDE: JetBrains Rider (RiderLink installed in engine). Solution files are generated and not tracked.

## Git
- Repo root is this folder; Git LFS handles `.uasset`, `.umap` and media (see `.gitattributes`).
- **Commit after big, working milestones only** (a feature that builds), not small edits. Clear message: what + why.
- **Never push** unless the user says so. Never rewrite history.

## Code style
- Follow Unreal coding standard: `A`/`U`/`F`/`E`/`I`/`T` prefixes, `b` for bools, PascalCase.
- **Meaningful, self-explanatory names** (`DashCooldownSeconds`, not `Cd`).
- **Every `.h` file starts with a comment block explaining what the class/file is for** and how it fits the game.
- Comments: enough to explain intent and non-obvious logic; no narrating obvious code.
- Designer-tunable values are `UPROPERTY(EditDefaultsOnly/EditAnywhere, BlueprintReadOnly, Category="...")` with a `meta=(ClampMin=...)` and a tooltip comment, so the user can tune in the editor.
- Prefer composition (ActorComponents) and small focused classes. C++ owns logic; Blueprints/data assets own content and tuning.
- `TObjectPtr<>` for UPROPERTY object members, forward-declare in headers, include in `.cpp`.
- Null-check / `ensure` on things that can legitimately be missing (unassigned assets); `check` only for programmer errors.
- Identifiers and modifier scopes are **native GameplayTags** in `Common/Test1GameplayTags.h` (namespace `Test1Tags`). Unlock effects reference the thing's own tag (no `Unlock.*` tags). Guns are `Weapon.Gun.*` so `Weapon.Gun` scopes all guns. No GAS.
- Logging: `UE_LOG(LogTest1, ...)` (declared in `Test1.h`).
- Includes are module-relative: `#include "Stats/StatsComponent.h"`.

## Code layout and class map
`Source/Test1/<Folder>/`, header and .cpp side by side. A folder is created when its first class lands.

| Folder | Classes |
| --- | --- |
| `Common/` | Native GameplayTags, shared damage formulas/types, UFeedbackSubsystem (sounds/effects), AEffectBurst, navmesh helpers, editor-script helpers, debug cheats, player queries (Test1Players), UNetRelayComponent (server-to-client visuals) |
| `Player/` | APlayerCharacter (movement, sprint, camera, attack input, gun/spell select, interact, death/downed), UReviveComponent (co-op revive) |
| `Stats/` | UStatsComponent (stats, modifiers, health, damage taken) |
| `Combat/` | Melee/ranged attack logic, damage-over-time effects and debuffs, ATracer, AExplosiveProjectile (RPG rocket, Fireball), USpellCasterComponent + FSpellRow (DT_Spells), ALightningBolt |
| `Items/` | Melee form, armor form and gun data rows (no inventory) |
| `Resources/` | UResourcesComponent (resource numbers, ammo per gun, pickaxe level), AResourceNode, loose pickups, APickupOrb (health/mana orbs) |
| `Enemies/` | AEnemyBase, AEnemyAIController, projectiles |
| `Match/` | AMatchGameMode, AMatchGameState (shared match state: clock, waves, team pool), ACore, AEnemySpawnPoint, ALavaPool, ALightFixture |
| `Online/` | UCoopSessionSubsystem (online session: host, find, join, Steam invites, leave) |
| `Lobby/` | ALobbyGameMode, ALobbyGameState, ALobbyPlayerState, ALobbyPlayerController (co-op lobby on the main menu map; ULobbyWidget in UI/) |
| `Building/` | UBuildComponent, ABuildingBase + children, UPowerSubsystem, APowerGenerator, ALamp, power visuals |
| `Meta/` | UMetaProgressionSubsystem, USaveGame, talent rows, level rows (DT_Levels) |
| `UI/` | C++ base widgets (designer builds WBP_ layouts) |

## Packaging
`bash Scripts/package.sh [Development|Shipping]` runs BuildCookRun into `Packaged/Windows/Test1.exe` (gitignored; log Saved/Logs/Package.log; about 1 GB). Settings in Config/DefaultGame.ini > ProjectPackagingSettings: Development (Steam test app 480 needs it: Shipping forces a Steam relaunch with `UE_PROJECT_STEAMSHIPPINGID`, so Shipping waits for our own Steam app id), MapsToCook = L_MainMenu, L_Ruins, L_SunkenForge (never L_Sandbox or _GENERATED), and DirectoriesToAlwaysCook for every content folder code loads by path. A new level goes into MapsToCook; a new content folder loaded by path goes into DirectoriesToAlwaysCook. The packaged game keeps its own save (Packaged/Windows/Test1/Saved/SaveGames), so the editor save (with test purchases) never ships. Test the packaged exe like the editor one (`Test1.exe /Game/Levels/L_Ruins -nosteam ... -ExecCmds=... -abslog=...`); cheats exist in Development, not in Shipping.

## Performance target
80+ FPS on RX 6600 XT. Hardware ray tracing and Substrate are disabled; Lumen uses software tracing. Avoid Tick where timers/events work.

## Content layout (user-created assets)
Blueprints are grouped by feature, mirroring the Source folders: `/Game/Player`, `/Game/Match`, `/Game/Enemies`, `/Game/Combat`, `/Game/Items`, `/Game/Resources`, `/Game/Buildings`, `/Game/Meta` (create a feature folder when first needed). Shared folders: `/Game/Levels`, `/Game/Input`, `/Game/Data` (data tables), `/Game/Materials`, `/Game/UI`, `/Game/Art` (generated by `Scripts/build_art.py`: textures, materials, meshes; rerunning rebuilds it, so hand edits there get lost). Checklists must name these folders. Asset prefixes: `BP_`, `L_`, `M_`, `MI_`, `IA_`, `IMC_`, `DA_`, `DT_`, `WBP_`.

## Python
`PythonScriptPlugin` is enabled (editor only) for editor automation scripts if ever needed; keep scripts in `Scripts/`. `Scripts/build_L_Ruins.py` generated the L_Ruins grey-box once; it refuses to overwrite the existing map (the designer edits it by hand now). Commandlets have no navigation system, so navmesh cannot be baked headless.  The match game mode rebuilds the navmesh at the start of every match anyway, so a saved navmesh can never be stale. Development builds log "Nav check: n of m ruins/props have navmesh on top" at match start (should be 0). `Scripts/build_art.py` (Geometry Script plugin) makes the grey-box art. Sounds come from `Scripts/art_sounds.py` (generated WAVs, quiet on purpose). `Scripts/build_L_SunkenForge.py` built level 2 once (refuses to overwrite). `Scripts/build_power.py` makes the Phase 3 power art, BP_PowerGenerator/BP_Lamp and their data and talent rows (re-runnable; run it again after build_art.py). `Scripts/build_lighting.py` lights both match maps (re-runnable; it replaces its own "Lighting" folder, so hand-moved fixtures are lost if re-run). Frame time check: run the game with `-ExecCmds="t.MaxFPS 0,r.VSync 0,CsvProfile Frames=900"` and read Saved/Profiling/CSV. Screenshots for checking visuals: run the game with `-RenderOffscreen -ExecCmds="HighResShot 1600x900"` twice (the first run compiles shaders).

## Testing notes
In Play-In-Editor, Esc stops PIE (the `]` debug key was removed in Phase 10); test the pause menu in Standalone Game. `slomo 10` speeds up a match. Cheats (development builds): `Test1.Wood n`, `Test1.Stone n`, `Test1.Iron n`, `Test1.Resource n` (all three), `Test1.PauseTime` (freezes enemies, spawning and the match clock, not the player), `Test1.AddTalentPoints n`, `Test1.ResetSave` (talents and level progress), `Test1.DrawAttacks` (toggles placeholder lines/cones/burn markers, player shots included), `Test1.ShowDamageNumbers 1`, `Test1.GiveGuns [slot]` (every gun, 200 ammo each), `Test1.HoldFire` (toggle firing without a mouse), `Test1.DelayedShot [s] [ui]` (screenshot after a delay, for automated visual checks; HighResShot on the first frame misses the player view; `ui` takes a normal screenshot with the HUD), `Test1.PlayAsMage` (restarts the level as a Mage owning every Mage talent; the save is untouched; the `-PlayAsMage` command-line switch does it from the start), `Test1.SelectSpell n`, `Test1.PlaceBuilding Row [forward] [right]` (places a DT_Buildings row for free, meters from the player), `Test1.BuildMode` (toggles build mode, shows power rings), `-OwnBuilder` command-line switch (every Builder talent counts as owned; save untouched), `Test1.ShowTalents` (opens the talent screen in the main menu, for screenshots), `Test1.AutoAim` (turns toward the closest enemy every 0.1 s; with `Test1.HoldFire` it tests spells and guns headless). From Git Bash, launch the game with `MSYS_NO_PATHCONV=1` or `/Game/...` map paths get rewritten. When a Python script changes actors in a map, use `set_editor_property(...)`, not setter functions like `set_intensity()`: the setters do not mark the map as changed, so `save_current_level()` silently skips it. Run with `-LogCmds="LogTest1 Verbose"` to log every sound played (checks sounds headless). Data table values can be read with a Python commandlet (`UnrealEditor-Cmd -run=pythonscript`), even with the editor open.

## Multiplayer notes
Co-op up to 4 (GDD, Multiplayer). Gameplay code runs on the server: never assume one player; find players with `Common/PlayerQueries.h` (`Test1Players::GetLivingPlayerPawns`, `FindNearestLivingPlayer`, `GetResponsiblePlayer` for "whose building/shot is this"). Buildings are spawned with the placing player as Owner; player pawns with their controller as Owner (AMatchGameMode), so a pawn knows at BeginPlay whose save to use. Server-authoritative: UStatsComponent changes only on the server and replicates; player combat input goes through `APlayerCharacter::RunCombatAction` (server RPC); visuals that are not replicated actors (sounds/effects, tracers, bolts, rocket/fireball looks) reach clients through `UNetRelayComponent` (on the player controller), called from the visual's own static spawn function. New visuals follow that pattern. Economy (MP3): Wood/Stone/Iron live in `AMatchGameState` (team pool, Defense Workshop purchases); `UResourcesComponent` routes `Resource.*` there and keeps ammo per player; all resource, crafting and building changes are server-only (`RequestCraft`, `ServerPlaceBuilding`, `ServerInteract`; `IInteractable::IsUsedLocally` for menu-only things); HUD messages from the server go through `AMatchPlayerController` Client RPCs (`ClientShowMessage`, `ClientShowWorldGain`, `ClientShowOrbPopup`). Replicated state uses OnReps that fire the same delegates the server fires. Match flow (MP4): `AMatchGameMode` runs it on the server and writes clock, waves, state and points to `AMatchGameState`; UI reads and binds only the game state (never `GetAuthGameMode` in UI: clients don't have it). Per-player saves (points, level progress) are written in the game state's multicasts on each machine. Co-op death = downed (`UStatsComponent` dead, revived by `Revive()`/`OnRevived`); `AMatchGameState::IsCoop()` decides the rules. Menus don't pause in networked games. Host: `open /Game/Levels/L_Ruins?listen`, join: `open 127.0.0.1`; `-nosteam` uses plain IP instead of Steam. `Scripts/mp_test.sh [clients] [seconds] [map] [host ExecCmds]` runs a headless host plus clients (logs Saved/Logs/MP_*.log). Cheats: `Test1.NetStatus` (net mode and every player it knows), `Test1.Later s command` (runs a command after a delay, survives joining). `mp_test.sh` takes client ExecCmds and switches too (e.g. a `-PlayAsMage` client with `Test1.Later 10 Test1.AutoAim,Test1.Later 10 Test1.HoldFire`); clients log "Own hit on ..." for damage the server reports back. `Test1.Craft n` (Craft tab option n, like a click) and `Test1.PlaceAimed` (left click in build mode) drive crafting and building headless; `Test1.NetStatus` also logs the pool, pickaxe, armor and building count as that machine sees them. Resource cheats work on the host only (the pool is the server's); `Test1.GiveGuns` works from a client. `Test1.DownPlayer n` (host: player n to 0 health), `Test1.Revive` (toggles holding E on the nearest downed teammate), `Test1.NextWave` (host: next wave now); `slomo` does not work on a listen server, so use `Test1.NextWave` to reach waves. NetStatus also logs the match clock, wave and state each machine sees. Lobby (MP5): `UCoopSessionSubsystem` owns the session; hosting opens the main menu map as a listen server with `?game=/Script/Test1.LobbyGameMode?Level=<DT_Levels row>`; Start uses an absolute `ServerTravel` (a relative one carries `?game=` over to the level). The class picked in the lobby is written to each machine's Meta, so the match loadout follows. `Scripts/lobby_test.sh [clients] [seconds]` runs host + clients through search, join, class, Ready, Start (logs Saved/Logs/LB_*.log); cheats `Test1.HostLobby [LevelId]`, `Test1.JoinFirstLobby`, `Test1.LobbyClass Gunner|Mage`, `Test1.LobbyReady`, `Test1.LobbyStart`, `Test1.LobbyStatus`. On Steam you can't find your own lobby, so a Join test needs a second machine and account.
