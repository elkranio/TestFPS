"""Install ritual visuals on the existing stove; create Awakening only once."""
from pathlib import Path
import unreal

SHARD = '/Game/Shard/Lvl_Shard'
WAKE = '/Game/Awakening/Lvl_Awakening'
DEST = '/Game/Shard/RitualV0'
LIB = unreal.EditorAssetLibrary
EDIT = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def material(name, color):
    path = DEST + '/' + name
    if LIB.does_asset_exist(path):
        result = LIB.load_asset(path)
        if not isinstance(result, unreal.Material):
            raise RuntimeError('Unexpected asset ' + path)
        return result
    result = TOOLS.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    if not result:
        raise RuntimeError('Could not create ' + name)
    result.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    node = EDIT.create_material_expression(result, unreal.MaterialExpressionConstant3Vector, -300, 0)
    strength = max(1., max(color))
    node.set_editor_property('constant', unreal.LinearColor(*(c/strength for c in color), 1.))
    gain = EDIT.create_material_expression(result, unreal.MaterialExpressionConstant, -300, 140)
    gain.set_editor_property('r', strength)
    multiply = EDIT.create_material_expression(result, unreal.MaterialExpressionMultiply, -80, 0)
    if not EDIT.connect_material_expressions(node, '', multiply, 'A') or not EDIT.connect_material_expressions(gain, '', multiply, 'B'):
        raise RuntimeError('Material multiply link failed ' + name)
    if not EDIT.connect_material_property(multiply, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError('Material link failed ' + name)
    EDIT.recompile_material(result)
    if not LIB.save_loaded_asset(result, only_if_is_dirty=False):
        raise RuntimeError('Material save failed ' + name)
    return result


def build():
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    sphere = LIB.load_asset('/Engine/BasicShapes/Sphere.Sphere')
    cube = LIB.load_asset('/Engine/BasicShapes/Cube.Cube')
    if not sphere or not cube:
        raise RuntimeError('Missing engine shapes')
    if not level.load_level(SHARD):
        raise RuntimeError('Cannot load Shard')
    stoves = [a for a in actors.get_all_level_actors()
              if a.get_class().get_path_name() == '/Script/TestFPS.NativeStove']
    if len(stoves) != 1:
        raise RuntimeError('Expected exactly one NativeStove')
    if not LIB.does_directory_exist(DEST) and not LIB.make_directory(DEST):
        raise RuntimeError('Cannot create ' + DEST)
    stove = stoves[0]
    for key, value in [('ritual_sphere', sphere),
                       ('ritual_energy', material('M_Ritual_Energy', (.8, 6., 24.))),
                       ('ritual_core', material('M_Ritual_Core', (18., 28., 40.))),
                       ('ritual_void', material('M_Ritual_Void', (.055, .018, .15)))]:
        stove.set_editor_property(key, value)
    if not level.save_current_level():
        raise RuntimeError('Could not save Shard')
    if not LIB.does_asset_exist(WAKE):
        if not LIB.does_directory_exist('/Game/Awakening') and not LIB.make_directory('/Game/Awakening'):
            raise RuntimeError('Cannot create Awakening directory')
        if not level.new_level(WAKE):
            raise RuntimeError('Cannot create Awakening level')

        def spawn(cls, label, pos, rot=(0, 0, 0)):
            actor = actors.spawn_actor_from_class(cls, unreal.Vector(*pos),
                unreal.Rotator(pitch=rot[0], yaw=rot[1], roll=rot[2]))
            if not actor:
                raise RuntimeError('Cannot spawn ' + label)
            actor.set_actor_label(label)
            return actor

        def box(label, pos, dimensions):
            actor = spawn(unreal.StaticMeshActor, label, pos)
            actor.get_editor_property('static_mesh_component').set_static_mesh(cube)
            actor.set_actor_scale3d(unreal.Vector(*(v/100. for v in dimensions)))
            return actor

        # Separate neutral daylight graybox, reserved for the next gunplay atom.
        box('Arena_Floor', (0,0,-25), (4000,4000,50))
        box('Arena_North', (1950,0,175), (100,4000,350))
        box('Arena_South', (-1950,0,175), (100,4000,350))
        box('Arena_East', (0,1950,175), (3800,100,350))
        box('Arena_West', (0,-1950,175), (3800,100,350))
        box('Cover_Left', (100,-650,80), (100,300,160))
        box('Cover_Right', (650,650,80), (100,300,160))
        spawn(unreal.PlayerStart, 'Awakening_Start', (-1250,0,110))
        spawn(unreal.DirectionalLight, 'Sun', (0,0,600), (-45,-35,0))
        spawn(unreal.SkyAtmosphere, 'Atmosphere', (0,0,0))
        spawn(unreal.SkyLight, 'SkyLight', (0,0,500))
        if not level.save_current_level():
            raise RuntimeError('Could not save Awakening')
    if not level.load_level(SHARD):
        raise RuntimeError('Cannot return to Shard')
    out = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / 'Automation' / 'RitualV0'
    out.mkdir(parents=True, exist_ok=True)
    (out/'unreal.ok').write_text(SHARD+'\n'+WAKE+'\n', encoding='utf-8')
    unreal.log('[UE06] RITUAL OK: '+WAKE)


build()
