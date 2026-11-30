"""Install the night pass on the existing Shard; no map regeneration or Blender."""
from pathlib import Path
import math
import unreal

MAP = '/Game/Shard/Lvl_Shard'
DEST = '/Game/Shard/NightV0'
OUT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / 'Automation' / 'NightV0'
LIB = unreal.EditorAssetLibrary
EDIT = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def material(name, color, emissive=True, sky=False, star_strength=None):
    path = DEST+'/'+name
    if LIB.does_asset_exist(path):
        result = LIB.load_asset(path)
        if not isinstance(result, unreal.Material): raise RuntimeError('Unexpected asset '+path)
        if star_strength is None:
            return result
        # Rebuild only the two generated star materials, including on an existing map.
        EDIT.delete_all_material_expressions(result)
    else:
        result = TOOLS.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew())
        if not result: raise RuntimeError('Could not create '+name)
    if emissive:
        result.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    if sky:
        result.set_editor_property('two_sided', True)
        result.set_editor_property('is_sky', True)
    node = EDIT.create_material_expression(result, unreal.MaterialExpressionConstant3Vector, -300, 0)
    node.set_editor_property('constant', unreal.LinearColor(*color, 1.))
    prop = unreal.MaterialProperty.MP_EMISSIVE_COLOR if emissive else unreal.MaterialProperty.MP_BASE_COLOR
    output = node
    if star_strength is not None:
        # Explicit ISM shader permutation; no reliance on automatic usage detection
        # when the first instances are created at BeginPlay in a game world.
        usage = unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES
        if hasattr(EDIT, 'set_base_material_usage'):
            EDIT.set_base_material_usage(result, usage, True)
        else:
            EDIT.set_material_usage(result, usage)
        strength = EDIT.create_material_expression(result, unreal.MaterialExpressionConstant, -300, 160)
        strength.set_editor_property('r', star_strength)
        output = EDIT.create_material_expression(result, unreal.MaterialExpressionMultiply, -80, 0)
        if not EDIT.connect_material_expressions(node, '', output, 'A') or not EDIT.connect_material_expressions(strength, '', output, 'B'):
            raise RuntimeError('Star emissive multiply link failed '+name)
    if not EDIT.connect_material_property(output, '', prop): raise RuntimeError('Material link failed '+name)
    if not emissive:
        rough = EDIT.create_material_expression(result, unreal.MaterialExpressionConstant, -300, 160)
        rough.set_editor_property('r', .94)
        if not EDIT.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS): raise RuntimeError('Roughness link failed')
    EDIT.recompile_material(result)
    if not LIB.save_loaded_asset(result, only_if_is_dirty=False): raise RuntimeError('Save failed '+name)
    return result


def build():
    OUT.mkdir(parents=True,exist_ok=True)
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level.load_level(MAP): raise RuntimeError('Cannot load '+MAP)
    cls = unreal.load_class(None, '/Script/TestFPS.NativeShardNight')
    if not cls: raise RuntimeError('Build NativeShardNight first')
    current = actors.get_all_level_actors()
    def unique(label, required=True):
        matches = [a for a in current if a.get_actor_label()==label]
        if len(matches)>1 or (required and not matches): raise RuntimeError('Expected one '+label)
        return matches[0] if matches else None
    guide = unique('Guide_Safe')
    hut = unique('Guide_Hut_Origin')
    sun = unique('Sun')
    sky = unique('SkyLight')
    atmosphere = unique('Atmosphere')
    existing = unique('Environment_Night', False)
    exposure = unique('Night_Exposure', False)
    if existing and existing.get_class()!=cls: raise RuntimeError('Environment_Night label occupied')
    if exposure and not isinstance(exposure,unreal.PostProcessVolume): raise RuntimeError('Night_Exposure label occupied')
    if not isinstance(sun,unreal.DirectionalLight) or not isinstance(sky,unreal.SkyLight) or not isinstance(atmosphere,unreal.SkyAtmosphere):
        raise RuntimeError('Unexpected original lighting actors')
    sphere = LIB.load_asset('/Engine/BasicShapes/Sphere.Sphere')
    cube = LIB.load_asset('/Engine/BasicShapes/Cube.Cube')
    if not sphere or not cube: raise RuntimeError('Engine basic shapes missing')
    if not LIB.does_directory_exist(DEST) and not LIB.make_directory(DEST): raise RuntimeError('Cannot create '+DEST)
    dome = material('M_Night_Sky',(.025,.045,.095),sky=True)
    stars = material('M_Night_Star',(.72,.83,1.),star_strength=24.)
    code = material('M_Night_CodeStar',(.88,.95,1.),star_strength=42.)
    moon = material('M_Night_Moon',(1.6,1.85,2.25))
    plinth = material('M_Night_Plinth',(.12,.14,.17),False)
    origin = guide.get_actor_location()
    night = existing or actors.spawn_actor_from_class(cls,origin,unreal.Rotator())
    if not night: raise RuntimeError('Could not spawn night actor')
    night.set_actor_label('Environment_Night')
    if not existing:
        delta = origin-hut.get_actor_location()
        night.set_editor_property('hint_yaw',math.degrees(math.atan2(delta.y,delta.x)))
    for name,mesh,mat in [('sky_dome',sphere,dome),('moon',sphere,moon),('stars',sphere,stars),
                          ('code_stars',sphere,code),('safe_plinth',cube,plinth)]:
        comp = night.get_editor_property(name)
        comp.set_static_mesh(mesh)
        comp.set_material(0,mat)
        if comp.get_editor_property('static_mesh')!=mesh: raise RuntimeError('Mesh assignment failed '+name)
    # Retain the original actors: just change their lighting, do not touch map geometry.
    if not existing:
        sun.set_actor_rotation(unreal.Rotator(pitch=-40,yaw=45,roll=0),False)
        directional = sun.get_component_by_class(unreal.DirectionalLightComponent)
        directional.set_mobility(unreal.ComponentMobility.MOVABLE)
        directional.set_editor_property('atmosphere_sun_light',False)
        directional.set_editor_property('intensity',8.)
        directional.set_light_color(unreal.LinearColor(.53,.67,1.,1.))
        atmosphere.set_actor_hidden_in_game(True)
        atmosphere.get_component_by_class(unreal.SkyAtmosphereComponent).set_visibility(False)
        ambient = sky.get_component_by_class(unreal.SkyLightComponent)
        ambient.set_mobility(unreal.ComponentMobility.MOVABLE)
        ambient.set_editor_property('intensity',1.5)
        ambient.set_editor_property('real_time_capture',True)
    if not exposure:
        exposure = actors.spawn_actor_from_class(unreal.PostProcessVolume,unreal.Vector(),unreal.Rotator())
        if not exposure: raise RuntimeError('Could not spawn exposure volume')
        exposure.set_actor_label('Night_Exposure')
        exposure.set_editor_property('unbound',True)
        exposure.set_editor_property('priority',10.)
        settings = exposure.get_editor_property('settings')
        for name,value in [('override_auto_exposure_min_brightness',True),('override_auto_exposure_max_brightness',True),
                           ('auto_exposure_min_brightness',3.),('auto_exposure_max_brightness',3.),
                           ('override_auto_exposure_bias',True),('auto_exposure_bias',0.)]:
            settings.set_editor_property(name,value)
        exposure.set_editor_property('settings',settings)
    if not level.save_current_level(): raise RuntimeError('Could not save Shard level')
    (OUT/'unreal.ok').write_text(MAP+'\n',encoding='utf-8')
    unreal.log('[UE05A] NIGHT OK: '+MAP)

build()
