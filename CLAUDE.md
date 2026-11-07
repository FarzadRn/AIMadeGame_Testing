# Test1 — Project Guide for Claude

Unreal Engine **5.8.4** C++ project. The user is the **game designer** (knows C++, reviews code, does asset/Blueprint work). Claude is the **game developer** (writes C++ and config).

## Hard rules
- **Only this folder (`Test1`) may be changed.** Never write outside it (engine install is read-only).
- **Keep it cheap:** don't do extra builds, re-reads or exploration "just to be sure". No speculative features.
- **Assets are the user's job.** Claude cannot edit `.uasset`/`.umap`. When a feature needs assets (Blueprints, materials, maps, GAS effects, input actions, data assets), give the user a short, exact checklist: asset type, name, folder, and which properties to set.
- Leave decisions to the user: when a design choice is open, ask briefly instead of guessing.

## Build
Editor must be **closed** (or Live Coding not active) for command-line builds.
```
& "P:\Unreal\UE_5.8\Engine\Build\BatchFiles\Build.bat" Test1Editor Win64 Development "-Project=P:\Claude-Stuff\Test1\Test1.uproject" -WaitMutex -NoHotReloadFromIDE
```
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
- Folder layout: `Source/Test1/<Feature>/` (e.g. `Player/`, `Abilities/`, `UI/`), Public headers and .cpp side by side per feature.

## Performance target
80+ FPS on RX 6600 XT. Hardware ray tracing and Substrate are disabled; Lumen uses software tracing. Avoid Tick where timers/events work.

## Content layout (user-created assets)
`/Game/Maps`, `/Game/Blueprints`, `/Game/Input`, `/Game/Materials`, `/Game/Data`, `/Game/UI`. Asset prefixes: `BP_`, `L_`, `M_`, `MI_`, `IA_`, `IMC_`, `DA_`, `WBP_`, `GE_`, `GA_`.

## Python
`PythonScriptPlugin` is enabled (editor only) for editor automation scripts if ever needed; keep scripts in `Scripts/`.
