"""Install the fictional starting rifle in Awakening only."""
from pathlib import Path
import unreal

MAP='/Game/Awakening/Lvl_Awakening'
DEST='/Game/Awakening/RifleV0'
OUT=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'Automation'/'RifleV0'
LIB=unreal.EditorAssetLibrary
EDIT=unreal.MaterialEditingLibrary
TOOLS=unreal.AssetToolsHelpers.get_asset_tools()


def save(asset):
    if not LIB.save_loaded_asset(asset,only_if_is_dirty=False):
        raise RuntimeError('Save failed '+asset.get_path_name())


def material(name,color,rough,metallic,emissive=None):
    if LIB.does_asset_exist(DEST+'/'+name):
        return LIB.load_asset(DEST+'/'+name)
    mat=TOOLS.create_asset(name,DEST,unreal.Material,unreal.MaterialFactoryNew())
    if not mat: raise RuntimeError('Cannot create '+name)
    c=EDIT.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector,-400,0)
    c.set_editor_property('constant',unreal.LinearColor(*color,1.))
    MP=unreal.MaterialProperty
    if not EDIT.connect_material_property(c,'',MP.MP_BASE_COLOR): raise RuntimeError('Base color connection failed')
    for i,(value,prop) in enumerate(((rough,MP.MP_ROUGHNESS),(metallic,MP.MP_METALLIC))):
        n=EDIT.create_material_expression(mat,unreal.MaterialExpressionConstant,-400,180+120*i)
        n.set_editor_property('r',value)
        if not EDIT.connect_material_property(n,'',prop): raise RuntimeError('Scalar connection failed')
    if emissive is not None:
        mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
        strength=max(1.,max(emissive))
        glow=EDIT.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector,-400,420)
        glow.set_editor_property('constant',unreal.LinearColor(*(v/strength for v in emissive),1.))
        gain=EDIT.create_material_expression(mat,unreal.MaterialExpressionConstant,-400,550)
        gain.set_editor_property('r',strength)
        mul=EDIT.create_material_expression(mat,unreal.MaterialExpressionMultiply,-150,420)
        if not EDIT.connect_material_expressions(glow,'',mul,'A') or not EDIT.connect_material_expressions(gain,'',mul,'B'):
            raise RuntimeError('Emissive gain connection failed')
        if not EDIT.connect_material_property(mul,'',MP.MP_EMISSIVE_COLOR): raise RuntimeError('Emissive connection failed')
    EDIT.recompile_material(mat); save(mat)
    return mat


def mesh(name,mat,trace=False):
    path=DEST+'/'+name
    if LIB.does_asset_exist(path):
        obj=LIB.load_asset(path)
        if not isinstance(obj,unreal.StaticMesh): raise RuntimeError('Unexpected asset '+path)
    else:
        file=OUT/(name+'.fbx')
        if not file.is_file(): raise RuntimeError('Missing '+str(file))
        opt=unreal.FbxImportUI()
        for k,v in dict(import_mesh=True,import_as_skeletal=False,import_materials=False,import_textures=False,
                        automated_import_should_detect_type=False,mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH).items():
            opt.set_editor_property(k,v)
        data=opt.get_editor_property('static_mesh_import_data')
        for k,v in dict(combine_meshes=False,auto_generate_collision=False,convert_scene=True,convert_scene_unit=True,
                        generate_lightmap_u_vs=False).items(): data.set_editor_property(k,v)
        task=unreal.AssetImportTask()
        for k,v in dict(filename=str(file),destination_path=DEST,destination_name=name,automated=True,
                        replace_existing=False,save=False,options=opt).items(): task.set_editor_property(k,v)
        TOOLS.import_asset_tasks([task])
        found=[LIB.load_asset(str(p)) for p in task.get_editor_property('imported_object_paths')]
        matches=[a for a in found if isinstance(a,unreal.StaticMesh) and a.get_name()==name]
        if len(matches)!=1: raise RuntimeError('Unexpected FBX import '+name)
        obj=matches[0]
    obj.set_material(0,mat)
    if trace:
        body=obj.get_editor_property('body_setup')
        if body is None: raise RuntimeError('No BodySetup '+name)
        flag=unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
        body.set_editor_property('collision_trace_flag',flag)
        obj.set_editor_property('body_setup',body)
        if obj.get_editor_property('body_setup').get_editor_property('collision_trace_flag')!=flag:
            raise RuntimeError('Could not set trace collision '+name)
    save(obj)
    return obj


def build():
    if not (OUT/'blender.ok').is_file(): raise RuntimeError('Run Blender first')
    level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level.load_level(MAP): raise RuntimeError('Cannot load '+MAP)
    cls=unreal.load_class(None,'/Script/TestFPS.NativePickup')
    if not cls: raise RuntimeError('Build NativePickup first')
    current=actors.get_all_level_actors()
    starts=[a for a in current if a.get_actor_label()=='Awakening_Start']
    existing=[a for a in current if a.get_actor_label()=='Starting_Rifle']
    pistols=[a for a in current if a.get_actor_label()=='Starting_Pistol']
    if len(starts)!=1 or len(pistols)!=1 or len(existing)>1 or (existing and existing[0].get_class()!=cls) or pistols[0].get_class()!=cls:
        raise RuntimeError('Expected Awakening_Start and Starting_Pistol, at most one Starting_Rifle')
    if not LIB.does_directory_exist(DEST) and not LIB.make_directory(DEST): raise RuntimeError('Cannot create '+DEST)
    world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    unreal.SystemLibrary.execute_console_command(world,'Interchange.FeatureFlags.Import.FBX 0')
    frame=mesh('SM_Rifle_Frame',material('M_Rifle_Frame',(.15,.18,.19),.62,.35))
    slide=mesh('SM_Rifle_Slide',material('M_Rifle_Slide',(.29,.32,.34),.44,.65))
    hand=mesh('SM_Rifle_Hand',material('M_Rifle_Hand',(.08,.10,.105),.88,0.))
    bounds=frame.get_bounding_box()
    dx=bounds.max.x-bounds.min.x; dy=bounds.max.y-bounds.min.y
    if not (90.<max(dx,dy)<115. and 25.<bounds.max.z-bounds.min.z<40.):
        raise RuntimeError('Unexpected rifle frame bounds '+str(bounds))
    if dx>dy:
        yaw=0. if bounds.max.x>-bounds.min.x else 180.
    else:
        yaw=-90. if bounds.max.y>-bounds.min.y else 90.
    # Shared muzzle flash uses the same FBX axis convention and existing impact assets.
    fx={key:pistols[0].get_editor_property(key) for key in ('pistol_flash_mesh','pistol_impact_mesh','pistol_impact_material')}
    if not all(fx.values()): raise RuntimeError('Pistol FX assets missing')
    start=starts[0].get_actor_location()
    rifle=existing[0] if existing else actors.spawn_actor_from_class(cls,unreal.Vector(start.x,start.y-110.,5.),unreal.Rotator())
    if not rifle: raise RuntimeError('Could not spawn starting rifle')
    rifle.set_actor_label('Starting_Rifle')
    rifle.set_editor_property('item_kind',unreal.ShardItem.RIFLE)
    for name,asset in [('main_mesh',frame),('detail_mesh',slide)]:
        comp=rifle.get_editor_property(name)
        comp.set_static_mesh(asset)
        comp.set_relative_rotation(unreal.Rotator(yaw=yaw),False,False)
    for prop,value in dict(fx,pistol_hand_mesh=hand).items(): rifle.set_editor_property(prop,value)
    if not existing:
        for prop,value in dict(pistol_muzzle=unreal.Vector(66.5,0.,18.),automatic_fire=True,fire_interval=.10,
            base_spread_deg=.35,max_spread_deg=5.,spread_add_per_shot=.45,spread_recovery_per_sec=7.,
            spread_recovery_delay=.18,recoil_pitch=.32,recoil_yaw_jitter=.16,damage=15.).items():
            rifle.set_editor_property(prop,value)
    if not level.save_current_level(): raise RuntimeError('Cannot save Awakening')
    (OUT/'unreal.ok').write_text(MAP+'\n',encoding='utf-8')
    unreal.log('[UE08A2] RIFLE OK: '+MAP)

build()
