# Current project state — Shard Escape

## Handoff

- Last user-confirmed working baseline: `031413e` (`master`), Hut V1 imported into Shard, walkable interior shown in game. Two defects reported: entry blocked visually by ladder, visible floor-to-wall light gaps.
- Current delivered atom: **UE-01D.2 — Hut layout R2**. Pending local `hut` run and visual/collision acceptance; do not call green before user confirms.
- Next after acceptance: UE-01F — interaction trace/prompt, open/close door, vertical ladder traversal via E (both directions). Then basic pickup/drop and the quest systems. No need to restart planning.

## Working setup

- UE 5.8.4, `elkranio/TestFPS`, `master`, Windows / Git Bash, `E:\UE\TestFPS`. Standard template retained for comparison. Sandbox `/Game/Sandbox/Lvl_Sandbox` is the configured startup map; main gameplay map `/Game/Shard/Lvl_Shard` opened explicitly.
- Native FPS pawn/controller/game mode/HUD in `Source/TestFPS/Native/`; Enhanced Input actions created in C++, WASD, mouse, hold Shift sprint, Space jump, center reticle. `FPS Player Settings` Actor in each test map overrides `.ini` at Play start; Details editing before Play, no compilation needed. Shard generator copied Sandbox tuning when created.
- `Tools/ue.sh` calls PowerShell (`Tools/ue.ps1`) for build, editor, game and editor automation. `Tools/Editor/build_sandbox.py` and `build_shard.py` create levels once; `Tools/Blender/build_hut.py` generates FBX and procedural PBR wood textures; `Tools/Editor/import_hut.py` imports and binds meshes. Blender intermediates in `Saved/Automation/HutV1/`; `hut` checks Blender/UE success markers.
- UE map 100 x 100 m, origin at hut guide; X forward/north, Y east in UE map convention. PlayerStart (-1600,0,110) cm. Layout guides: NPC, firewood, safe, combat, portal. Temporary flat floor/boundaries/daylight only. No level transition on entering house.

## Current house

- Mid-poly 8 x 6 m shell, log courses, roof shingles, door/windows/frames, timber floor, loft and vertical ladder; original procedural wood texture set. Door fixed open, ladder decorative, no stove/furniture yet. Chimney outside is a placeholder, not connected to a stove or actual flue.
- R2 moves the ladder/hatch deeper inside (+X, +Y in Blender model coordinates); actual opening X=.85..2.55 m, Y=-.05..1.55 m, ladder X=.96, Y=.75 m. Attic floor top 3.20 m. Split joists around hatch. Reserve stove space opposite ladder, chimney at X=1.8, Y=-1.1 m. Imported axis mapping should be checked in editor. Front entrance at X=-4 m. Continuous bottom sills and a floor overlap close previous gaps; doorway remains open.
- R2 meshes imported into `/Game/Shard/HutV1/LayoutR2`, existing HutV1 actors rebound rather than duplicated. Original six mesh assets remain for rollback; remove unreferenced originals only after acceptance. Static revised blocking meshes explicitly use complex collision as simple; original UCX import was missing for at least Logs. Door will need separate pivot and simple collision for motion. Roof and door geometry unchanged. Materials unchanged.
- Acceptance: `bash Tools/ue.sh hut` then `bash Tools/ue.sh editor /Game/Shard/Lvl_Shard`. Walk through entry, verify ladder is deeper and vertical, inspect hatch/joists (editor camera is fine), verify no light gaps along all wall/floor seams, check wall and floor collision. Verify stove zone free. Commit map, assets and docs after green.

## Scenario / scope (agreed)

One small otherworldly shard, central hut, spirit NPC, three nearby destinations. Goal: light the stove, burn a crystal and open exit portal. First-person continuous map. Disposable prototype, single-player, placeholders allowed, no large GDD or production framework.

1. Character control and feel: walk, sprint, mouse look, jump, ladder by E.
2. Weapons: one melee (axe) and one firearm; aiming/shooting, equip/holster/body storage.
3. World interaction: door, ladder up/down, item pickup/drop, tree/chop wood, 3-digit safe, stove shutter and fuel/ignition.
4. NPC dialogue: spirit gives quest, simple exchange of info.
5. Combat: one enemy type, player/enemy can die, guaranteed crystal drop.
6. Quest loop: NPC explains escape -> matches and axe in loft -> wood from tree, code clue and safe with gun -> enemy drops crystal -> return, open stove, insert wood, light with matches, add crystal -> smoke becomes energy, portal opens. Short finale camera optional after core loop works. Use one crystal; no elaborate puzzle or physical tree simulation.

## Work rules

Short atoms, test in actual game, green and push. Read current repo before patches, verify apply context against source, do not claim engine execution unless actually run. Native C++ gameplay; editable settings not Blueprint graphs. Avoid unnecessary assets and scope. This status file is the rolling handoff; update with every delivered result, including fixes and next action. No private discussion in shared project docs.
