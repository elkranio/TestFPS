# TestFPS / Shard Escape

Small disposable Unreal Engine training prototype. The goal is to learn the engine and an AI-assisted iteration pipeline, not to build the production game.

**Start here:** [Current state, workflow and next atom](Docs/STATUS.md). Read this file and the current repository HEAD before continuing in a new conversation.

## Local workflow

UE 5.8.4, Windows, Git Bash; branch `master`. Local example: `E:\UE\TestFPS`. C++ gameplay, Python editor automation, Blender Python for generated meshes. No gameplay Blueprint graphs; tuning via editable native Actors or text configuration. Public repository: only include assets we may redistribute.

```bash
bash Tools/ue.sh info
bash Tools/ue.sh build
bash Tools/ue.sh editor /Game/Shard/Lvl_Shard
bash Tools/ue.sh hut-interactions
bash Tools/ue.sh shade
bash Tools/ue.sh stove
bash Tools/ue.sh items
bash Tools/ue.sh tree
bash Tools/ue.sh stove-fx
bash Tools/ue.sh night
bash Tools/ue.sh safe
bash Tools/ue.sh ritual
bash Tools/ue.sh pistol
bash Tools/ue.sh rifle
bash Tools/ue.sh training
bash Tools/ue.sh combat
bash Tools/ue.sh editor /Game/Awakening/Lvl_Awakening
bash Tools/ue.sh package
```

Close Unreal before building or running asset automation. `hut-interactions` installs the native door and ladder on the accepted R2 map after a successful C++ build. `shade` generates/imports the procedural Shade NPC on the existing Shard after a successful C++ build. `stove` generates/imports Stove V0 and installs its native actor after a successful C++ build. `items` installs axe, matches and loft crate on the existing Shard after a successful build. `tree` generates/imports the choppable pine and firewood meshes and places the tree at the existing guide after a successful build. `stove-fx` installs flame and smoke references on the existing stove after a successful build (editor only; no Blender needed). `night` installs the Shard-only night lighting, sky and safe-site hint after a successful build (editor only). `safe` generates/imports the faceted crystal and places the native combination safe on the existing night plinth after a successful build. `ritual` installs the stove ritual materials and creates the separate Awakening graybox once (editor only; existing Awakening level is preserved). `pistol` generates/imports the fictional sidearm and fixed hand pose into Awakening after a successful build; subsequent gunplay tests open Awakening directly. Do not run legacy `hut` on an interaction-enabled map, or the one-time `shard` generator on an existing map. `BLENDER_EXE` and `UE_ROOT` override discovery if necessary. Generated intermediate files live under `Saved/`; commit source scripts and accepted UE assets/maps (Git LFS).

`training` installs three native humanoid targets and four materials on the existing Awakening map after a successful C++ build (editor only). Hold Left Ctrl to crouch in Awakening. `combat` expands the existing Awakening map and relocates its three robots (editor only, run after build). R reloads Awakening from a fresh session, including after death.

`rifle` generates/imports the second firearm in Awakening after a successful build and existing `pistol` installation.

## Packaged demo (Windows)

Close Unreal and any running packaged game. `bash Tools/ue.sh package` uses Unreal Automation Tool to build, cook and archive a real Win64 Development game with both Shard and Awakening. Launch the root `TestFPS.exe` at the path printed on success (normally `Saved/Builds/Win64-Development/TestFPS.exe`). It starts in Shard; the existing ritual loads Awakening. For resolution testing pass `-windowed -ResX=1920 -ResY=1080 -log` to the executable; repeat with other resolutions. Packaging uses `bUseZenStore=False` to avoid the observed Zen staging connection failure; DDC is unchanged. Distribute the entire `Win64-Development` folder, not only the EXE; do not commit `Saved/` output. The editor startup map is unchanged.

## Handoff rule

Every delivered implementation, fix, or material design decision must update `Docs/STATUS.md` (and this README if commands change) in the same patch/commit. Keep it current rather than appending endless logs. Record the last known green baseline, pending verification, precise next action and relevant files. A green is only confirmed after actual user testing. In a new chat inspect HEAD and this document, reconcile pending acceptance with the latest commit/user report, then continue from there. Keep private conversation content out of the repo.
