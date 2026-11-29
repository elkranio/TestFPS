"""UE-00B: Create a separate graybox level. Never overwrite an existing map."""
from pathlib import Path

import unreal

MAP = "/Game/Sandbox/Lvl_Sandbox"


def build():
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if unreal.EditorAssetLibrary.does_asset_exist(MAP):
        raise RuntimeError(f"Refusing to overwrite existing level: {MAP}")
    cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
    if cube is None:
        raise RuntimeError("Engine cube mesh not found")
    if not unreal.EditorAssetLibrary.does_directory_exist("/Game/Sandbox"):
        if not unreal.EditorAssetLibrary.make_directory("/Game/Sandbox"):
            raise RuntimeError("Could not create sandbox content directory")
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

    # Unreal units: centimeters. The top of the floor is Z=0.
    box("Floor", (0, 0, -25), (3000, 3000, 50))
    box("Wall_N", (0, 1450, 150), (3000, 100, 300))
    box("Wall_S", (0, -1450, 150), (3000, 100, 300))
    box("Wall_E", (1450, 0, 150), (100, 2800, 300))
    box("Wall_W", (-1450, 0, 150), (100, 2800, 300))
    box("Obstacle_A", (500, 0, 100), (100, 500, 200))
    box("Obstacle_B", (850, 600, 50), (200, 200, 100))
    box("Step", (250, -550, 15), (200, 200, 30))
    spawn(unreal.PlayerStart, "PlayerStart", (-900, 0, 110))
    spawn(unreal.DirectionalLight, "Sun", (0, 0, 600), (-45, -35, 0))
    spawn(unreal.SkyAtmosphere, "Atmosphere", (0, 0, 0))
    spawn(unreal.SkyLight, "SkyLight", (0, 0, 500))

    if not level.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    marker = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "Automation" / "UE00B.ok"
    marker.parent.mkdir(parents=True, exist_ok=True)
    marker.write_text(MAP + "\n", encoding="utf-8")
    unreal.log(f"[UE00B] SANDBOX OK: {MAP}")


build()
