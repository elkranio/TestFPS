"""UE-01B: Shard layout v0. Create once; never overwrite a level."""
from pathlib import Path

import unreal

MAP = "/Game/Shard/Lvl_Shard"
SANDBOX = "/Game/Sandbox/Lvl_Sandbox"
SETTINGS = "/Script/TestFPS.NativeFPSPlayerSettings"
SETTINGS_FIELDS = (
    "walk_speed", "sprint_speed", "jump_speed", "eye_height",
    "field_of_view", "mouse_sensitivity", "invert_mouse_y",
)


def build():
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if unreal.EditorAssetLibrary.does_asset_exist(MAP):
        raise RuntimeError(f"Refusing to overwrite existing level: {MAP}")
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    settings_class = unreal.load_class(None, SETTINGS)
    if cube is None or settings_class is None:
        raise RuntimeError("Missing Engine cube or native player settings class; build first")

    # Preserve tuning from the accepted Sandbox, not just class defaults.
    values = {}
    if unreal.EditorAssetLibrary.does_asset_exist(SANDBOX):
        if not level.load_level(SANDBOX):
            raise RuntimeError(f"Could not load {SANDBOX} for player settings")
        sources = [a for a in actors.get_all_level_actors()
                   if a.get_class().get_path_name() == SETTINGS]
        if len(sources) > 1:
            raise RuntimeError("Sandbox has multiple FPS Player Settings actors")
        if sources:
            values = {key: sources[0].get_editor_property(key) for key in SETTINGS_FIELDS}
        else:
            unreal.log_warning("No Sandbox settings actor; using native defaults")

    if not unreal.EditorAssetLibrary.does_directory_exist("/Game/Shard"):
        if not unreal.EditorAssetLibrary.make_directory("/Game/Shard"):
            raise RuntimeError("Could not create shard content directory")
    if not level.new_level(MAP):
        raise RuntimeError(f"Could not create {MAP}")

    def spawn(cls, label, location, rotation=(0, 0, 0)):
        pitch, yaw, roll = rotation
        actor = actors.spawn_actor_from_class(
            cls, unreal.Vector(*location),
            unreal.Rotator(pitch=pitch, yaw=yaw, roll=roll))
        if actor is None:
            raise RuntimeError(f"Could not spawn {label}")
        actor.set_actor_label(label)
        return actor

    def box(label, center, dimensions):
        actor = spawn(unreal.StaticMeshActor, label, center)
        component = actor.get_editor_property("static_mesh_component")
        component.set_static_mesh(cube)
        actor.set_actor_scale3d(unreal.Vector(*(v / 100.0 for v in dimensions)))
        return actor

    # Centimeters. X is north/forward, Y is east. Surface is Z=0.
    # Temporary solid boundaries prevent walking off the graybox.
    box("Ground_100m", (0, 0, -25), (10000, 10000, 50))
    box("Temp_Boundary_N", (4950, 0, 150), (100, 10000, 300))
    box("Temp_Boundary_S", (-4950, 0, 150), (100, 10000, 300))
    box("Temp_Boundary_E", (0, 4950, 150), (9800, 100, 300))
    box("Temp_Boundary_W", (0, -4950, 150), (9800, 100, 300))
    spawn(unreal.PlayerStart, "PlayerStart", (-1600, 0, 110))
    spawn(unreal.DirectionalLight, "Sun", (0, 0, 600), (-45, -35, 0))
    spawn(unreal.SkyAtmosphere, "Atmosphere", (0, 0, 0))
    spawn(unreal.SkyLight, "SkyLight", (0, 0, 500))
    settings = spawn(settings_class, "FPS Player Settings", (-1600, -350, 0))
    for key, value in values.items():
        settings.set_editor_property(key, value)

    # Editor-only visual guides (TargetPoints have no blocking geometry).
    for label, location in (
        ("Guide_Hut_Origin", (0, 0, 0)),
        ("Guide_NPC", (-650, 250, 0)),
        ("Guide_Firewood", (1200, -2700, 0)),
        ("Guide_Safe", (1800, 2700, 0)),
        ("Guide_Combat", (-2200, 3000, 0)),
        ("Guide_Portal", (3200, 0, 0)),
    ):
        spawn(unreal.TargetPoint, label, location)

    if not level.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    marker = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "Automation" / "UE01B.ok"
    marker.parent.mkdir(parents=True, exist_ok=True)
    marker.write_text(MAP + "\n", encoding="utf-8")
    unreal.log(f"[UE01B] SHARD OK: {MAP}")


build()
