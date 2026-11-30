# Current project state — Shard Escape

## Handoff

- Latest pushed baseline: `14cd0e0` (`master`), UE-01E.2 builds after the `SetCastShadows` spelling fix; user confirms F flashlight works. Ladder ascent reaches top then releases player who falls back through hatch; full round trip not accepted. Last previously reported working traversal baseline was `cd555a1` (E.1, off-center camera).
- Current delivered atom: **UE-01E.3 — Supported ladder exit**. Full capsule preflight except initial grounded lift; validate five support samples at intended floor elevation, add deeper side/forward landing candidates, restore walking only with floor support. On blocked traversal reverse reached waypoints; emergency release if return is also blocked. Flashlight and door unchanged. Pending build and local acceptance.
- Next: test climb from both sides, stand still on loft for several seconds, walk on loft, descend, repeat. If blocked, collect `grep -F '[HutLadder]' Saved/Logs/TestFPS.log | tail -30`. After confirmed green add pickup/drop (matches and axe in loft), then stove, quest/dialogue and weapon/combat loop. No map or mesh regeneration for E.3.

## Working setup

- UE 5.8.4, `elkranio/TestFPS`, `master`, Windows / Git Bash, `E:\UE\TestFPS`. Standard template retained for comparison. Sandbox `/Game/Sandbox/Lvl_Sandbox` is the configured startup map; main gameplay map `/Game/Shard/Lvl_Shard` opened explicitly.
- Native FPS pawn/controller/game mode/HUD in `Source/TestFPS/Native/`; Enhanced Input actions created in C++, WASD, mouse, hold Shift sprint, Space jump, F flashlight, center reticle. `FPS Player Settings` Actor in each test map overrides `.ini` at Play start; Details editing before Play, no compilation needed. Shard generator copied Sandbox tuning when created.
- `Tools/ue.sh` calls PowerShell (`Tools/ue.ps1`) for build, editor, game and editor automation. `Tools/Editor/build_sandbox.py` and `build_shard.py` create levels once; `Tools/Blender/build_hut.py` generates FBX and procedural PBR wood textures; `Tools/Editor/import_hut.py` imports and binds meshes. Blender intermediates in `Saved/Automation/HutV1/`; `hut` checks Blender/UE success markers.
- UE map 100 x 100 m, origin at hut guide; X forward/north, Y east in UE map convention. PlayerStart (-1600,0,110) cm. Layout guides: NPC, firewood, safe, combat, portal. Temporary flat floor/boundaries/daylight only. No level transition on entering house.

## Current house

- Mid-poly 8 x 6 m shell, log courses, roof shingles, door/windows/frames, timber floor, loft and vertical ladder; original procedural wood texture set. Door and ladder were static in R2; UE-01E adds their native interaction actors. No stove/furniture yet. Chimney outside is a placeholder, not connected to a stove or actual flue.
- R2 moves the ladder/hatch deeper inside (+X, +Y in Blender model coordinates); actual opening X=.85..2.55 m, Y=-.05..1.55 m, ladder X=.96, Y=.75 m. Attic floor top 3.20 m. Split joists around hatch. Reserve stove space opposite ladder, chimney at X=1.8, Y=-1.1 m. Imported axis mapping should be checked in editor. Front entrance at X=-4 m. Continuous bottom sills and a floor overlap close previous gaps; doorway remains open.
- R2 meshes imported into `/Game/Shard/HutV1/LayoutR2`, existing HutV1 actors rebound rather than duplicated. Original six mesh assets remain for rollback; remove unreferenced originals only after acceptance. Static revised blocking meshes explicitly use complex collision as simple; original UCX import was missing for at least Logs. UE-01E gives the door a native hinge and box collision; original render mesh remains. Roof and door geometry unchanged. Materials unchanged apart from a focus overlay.
- Do not run legacy `hut` after installing interactions; it now refuses to rebind a map with the interaction actors. `hut-interactions` generates and imports only the new hardware/cap assets into `/Game/Shard/HutV1/Interactions` and installs the native actors, keeping the R2 map and other meshes. Rerun on a complete installed map is a no-op for placement.

## Hut interaction implementation and acceptance

- `Source/TestFPS/Native/NativeHutInteraction.*`: abstract native interactable base, `NativeHutDoor`, `NativeHutLadder`. Controller performs camera visibility trace (250 cm), E action and focus; HUD displays prompt. Focus uses a translucent cyan overlay (not a silhouette post-process); cyan reticle/prompt remain if material creation fails. No Blueprint gameplay.
- `Interaction_Door`: open outward only, default 100 degrees / 0.4 s, starts open. Runtime pivot derived from actual imported bounds and attached leaf + split hardware. E.1 scales the 110 cm imported leaf and hardware about the hinge to 122 cm, lowers it 2.5 cm, and sizes the simple box collision to match. Fit parameters editable; E.1 green pushed; no further door issue reported. Per-step capsule clearance, swept push toward closest safe side, pause if obstruction prevents safe movement. No guaranteed push through other geometry. Test inside/outside opening, closing in doorway on both sides, walk into closing leaf, and repeat E.
- `Interaction_Ladder`: vertical automatic climb and descend from aimed activation, ground-only start, direct or either-side bypass via capsule-checked waypoints. Defaults climb 150 cm/s, align 250 cm/s, top floor 320 cm, bottom 18 cm. Locks movement/look during travel, restores after exit or blocked path. Test from both sides on ground, at top rails, repeatedly up/down, and confirm control returns. No climb animation/IK. E.1 adds a full-width visibility-only FocusBox across the rungs (no pawn collision). Path preflight uses a 2 cm shorter capsule height to avoid floor contact false positives, retains full radius, and checks alternate lateral climb lines and side exits under the pitched roof. Runtime sweeps use the unchanged pawn capsule. Path offsets editable in Details. E.1 traversal was reported working; E.2 prioritizes center before offset routes and aims toward rail center during vertical movement. E.2 user reports falling back through hatch at handoff. E.3 requires supported endpoints on both storeys and checks full capsule after initial lift; alternate exit distances and swept rollback on blockage. Exact runtime blocker not confirmed. Failure logs identify actor/component and segment; success logs explicitly report landing on upper/lower floor.
- For initial installation use `bash Tools/ue.sh build && bash Tools/ue.sh hut-interactions`. For E.1/E.2/E.3 with the actors already installed, close editor and run only `bash Tools/ue.sh build`; then `bash Tools/ue.sh editor /Game/Shard/Lvl_Shard`. Confirm the two native Actors and hardware in Outliner, prompt/tint, collision and full round trip. Save/push assets, map, source and docs after green. E.2 flashlight accepted; E.3 local UE build and play test pending. Assistant verified patch context against current Git blobs, not engine execution.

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
