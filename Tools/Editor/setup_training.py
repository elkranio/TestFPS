"""Install native stationary targets on Awakening, without regenerating the map."""
from pathlib import Path
import unreal

MAP = '/Game/Awakening/Lvl_Awakening'
DEST = '/Game/Awakening/TrainingV0'
OUT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'Automation'/'TrainingV0'
LIB = unreal.EditorAssetLibrary
EDIT = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def material(name, rgb, glow=False):
    path = DEST+'/'+name
    if LIB.does_asset_exist(path):
        asset = LIB.load_asset(path)
        if not isinstance(asset, unreal.Material):
            raise RuntimeError('Unexpected asset '+path)
        return asset
    asset = TOOLS.create_asset(name, DEST, unreal.Material, unreal.MaterialFactoryNew())
    if not asset:
        raise RuntimeError('Cannot create '+path)
    if glow:
        asset.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    color = EDIT.create_material_expression(asset, unreal.MaterialExpressionConstant3Vector,-400,0)
    color.set_editor_property('constant', unreal.LinearColor(*rgb,1.))
    prop = unreal.MaterialProperty.MP_EMISSIVE_COLOR if glow else unreal.MaterialProperty.MP_BASE_COLOR
    if not EDIT.connect_material_property(color,'',prop):
        raise RuntimeError('Cannot connect '+path)
    if not glow:
        rough = EDIT.create_material_expression(asset,unreal.MaterialExpressionConstant,-400,180)
        rough.set_editor_property('r',.66)
        if not EDIT.connect_material_property(rough,'',unreal.MaterialProperty.MP_ROUGHNESS):
            raise RuntimeError('Cannot connect roughness '+path)
    EDIT.recompile_material(asset)
    if not LIB.save_loaded_asset(asset,only_if_is_dirty=False):
        raise RuntimeError('Cannot save '+path)
    return asset


def build():
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    cls = unreal.load_class(None,'/Script/TestFPS.NativeTrainingDummy')
    if not cls or not level.load_level(MAP):
        raise RuntimeError('Build NativeTrainingDummy and install Awakening first')
    if not LIB.does_directory_exist(DEST) and not LIB.make_directory(DEST):
        raise RuntimeError('Cannot create '+DEST)
    mats = {
        'armor_material':material('M_Dummy_Armor',(.53,.23,.055)),
        'joint_material':material('M_Dummy_Joints',(.055,.07,.085)),
        'visor_material':material('M_Dummy_Visor',(.08,.8,1.),True),
        'hit_material':material('M_Dummy_Hit',(1.,.045,.018),True),
    }
    existing = actors.get_all_level_actors()
    for label,position,yaw in [
        ('Training_Dummy_Near',(-750,-180,0),160),
        ('Training_Dummy_Mid',(0,0,0),180),
        ('Training_Dummy_Far',(950,300,0),188),
    ]:
        found = [a for a in existing if a.get_actor_label()==label]
        if len(found)>1 or (found and found[0].get_class()!=cls):
            raise RuntimeError('Unexpected actor '+label)
        actor = found[0] if found else actors.spawn_actor_from_class(cls,unreal.Vector(*position),unreal.Rotator(yaw=yaw))
        if not actor:
            raise RuntimeError('Cannot spawn '+label)
        actor.set_actor_label(label)
        for key,value in mats.items():
            actor.set_editor_property(key,value)
    if not level.save_current_level():
        raise RuntimeError('Cannot save '+MAP)
    OUT.mkdir(parents=True,exist_ok=True)
    (OUT/'unreal.ok').write_text(MAP+'\n',encoding='utf-8')
    unreal.log('[UE07B] TRAINING OK: '+MAP)


build()
