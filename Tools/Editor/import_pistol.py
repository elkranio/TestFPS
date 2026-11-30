"""Install the fictional starting pistol in Awakening only."""
from pathlib import Path
import unreal

MAP='/Game/Awakening/Lvl_Awakening'
DEST='/Game/Awakening/PistolV0'
OUT=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'Automation'/'PistolV0'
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
    existing=[a for a in current if a.get_actor_label()=='Starting_Pistol']
    if len(starts)!=1 or len(existing)>1 or (existing and existing[0].get_class()!=cls):
        raise RuntimeError('Starting pistol / player start conflict')
    if not LIB.does_directory_exist(DEST) and not LIB.make_directory(DEST): raise RuntimeError('Cannot create '+DEST)
    world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    unreal.SystemLibrary.execute_console_command(world,'Interchange.FeatureFlags.Import.FBX 0')
    frame=mesh('SM_Pistol_Frame',material('M_Pistol_Frame',(.095,.12,.145),.58,.35))
    slide=mesh('SM_Pistol_Slide',material('M_Pistol_Slide',(.23,.28,.33),.42,.65))
    hand=mesh('SM_Pistol_Hand',material('M_Pistol_Hand',(.08,.10,.105),.88,.0))
    flash=mesh('SM_Pistol_Flash',material('M_Pistol_Flash',(.9,.65,.22),.8,.0,(6.,2.8,.55)))
    impactmat=material('M_Pistol_Impact',(.014,.017,.019),.98,0.)
    sphere=LIB.load_asset('/Engine/BasicShapes/Sphere.Sphere')
    if not sphere: raise RuntimeError('Engine sphere missing')
    # Detect FBX cardinal front axis from the intentionally asymmetric frame.
    bounds=frame.get_bounding_box()
    dx=bounds.max.x-bounds.min.x; dy=bounds.max.y-bounds.min.y
    if not (22.<max(dx,dy)<35. and 11.<bounds.max.z-bounds.min.z<19.):
        raise RuntimeError('Unexpected pistol frame bounds '+str(bounds))
    if dx>dy:
        yaw=0. if bounds.max.x>-bounds.min.x else 180.
    else:
        yaw=-90. if bounds.max.y>-bounds.min.y else 90.
    start=starts[0].get_actor_location()
    pistol=existing[0] if existing else actors.spawn_actor_from_class(cls,unreal.Vector(start.x,start.y+90.,0.),unreal.Rotator())
    if not pistol: raise RuntimeError('Could not spawn starting pistol')
    pistol.set_actor_label('Starting_Pistol')
    pistol.set_editor_property('item_kind',unreal.ShardItem.PISTOL)
    for name,asset in [('main_mesh',frame),('detail_mesh',slide)]:
        comp=pistol.get_editor_property(name)
        comp.set_static_mesh(asset)
        comp.set_relative_rotation(unreal.Rotator(yaw=yaw),False,False)
    for prop,value in [('pistol_hand_mesh',hand),('pistol_flash_mesh',flash),('pistol_impact_mesh',sphere),('pistol_impact_material',impactmat)]:
        pistol.set_editor_property(prop,value)
    if not existing: pistol.set_editor_property('pistol_muzzle',unreal.Vector(24.,0.,16.1))
    if not level.save_current_level(): raise RuntimeError('Cannot save Awakening')
    (OUT/'unreal.ok').write_text(MAP+'\n',encoding='utf-8')
    unreal.log('[UE07A] PISTOL OK: '+MAP)

build()
