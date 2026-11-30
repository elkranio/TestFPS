"""UE-08C: extend the existing Awakening arena; preserve weapons and all Shard content."""
from pathlib import Path
import unreal

MAP = '/Game/Awakening/Lvl_Awakening'
OUT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / 'Automation' / 'CombatArena'


def build():
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level.load_level(MAP):
        raise RuntimeError('Cannot load ' + MAP)
    cube = unreal.load_asset('/Engine/BasicShapes/Cube.Cube')
    dummy = unreal.load_class(None, '/Script/TestFPS.NativeTrainingDummy')
    if not cube or not dummy:
        raise RuntimeError('Build native code first; missing cube or dummy class')
    current = actors.get_all_level_actors()

    def find(label, required=True):
        matches = [a for a in current if a.get_actor_label() == label]
        if len(matches) > 1 or (required and not matches):
            raise RuntimeError('Expected one actor: ' + label)
        return matches[0] if matches else None

    # Preflight all existing actors before changing their transforms.
    bounds = [
        ('Arena_Floor', (1500,0,-25), (7000,4000,50)),
        ('Arena_North', (4950,0,175), (100,4000,350)),
        ('Arena_South', (-1950,0,175), (100,4000,350)),
        ('Arena_East', (1500,1950,175), (6800,100,350)),
        ('Arena_West', (1500,-1950,175), (6800,100,350)),
    ]
    cover = [
        ('Cover_Deep_Left', (1800,-850,90), (130,450,180)),
        ('Cover_Deep_Right', (2450,700,100), (160,420,200)),
        ('Cover_Deep_Center', (3400,-100,75), (180,350,150)),
    ]
    spawns = [
        ('Training_Dummy_Near', (3000,-1250,0)),
        ('Training_Dummy_Mid', (3900,800,0)),
        ('Training_Dummy_Far', (4500,-500,0)),
    ]
    for name, _, _ in bounds + cover:
        actor = find(name, name.startswith('Arena_'))
        if actor and not isinstance(actor, unreal.StaticMeshActor):
            raise RuntimeError('Wrong actor class: ' + name)
    for name, _ in spawns:
        if find(name).get_class() != dummy:
            raise RuntimeError('Wrong dummy class: ' + name)
    find('Awakening_Start')
    find('Starting_Pistol')
    find('Starting_Rifle')

    for name, position, dimensions in bounds + cover:
        actor = find(name, name.startswith('Arena_'))
        if not actor:
            actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*position), unreal.Rotator())
            if not actor:
                raise RuntimeError('Cannot spawn ' + name)
            actor.set_actor_label(name)
            actor.get_editor_property('static_mesh_component').set_static_mesh(cube)
        actor.set_actor_location(unreal.Vector(*position), False, True)
        actor.set_actor_scale3d(unreal.Vector(*(v/100. for v in dimensions)))
    for name, position in spawns:
        actor = find(name)
        actor.set_actor_location(unreal.Vector(*position), False, True)
        actor.set_actor_rotation(unreal.Rotator(yaw=180), False)
        actor.set_editor_property('detection_range', 6500.)
        actor.set_editor_property('stop_distance', 800.)
        actor.set_editor_property('start_alerted', True)
        actor.set_editor_property('enable_ai', True)
        actor.set_editor_property('enable_attack', True)
        actor.set_editor_property('respawn', True)
    if not level.save_current_level():
        raise RuntimeError('Cannot save ' + MAP)
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT/'unreal.ok').write_text(MAP+'\n', encoding='utf-8')
    unreal.log('[UE08C] COMBAT ARENA OK: '+MAP)


build()
