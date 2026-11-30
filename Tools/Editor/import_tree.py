"""Install the choppable pine at the existing firewood guide."""
from pathlib import Path
import math
import unreal

MAP='/Game/Shard/Lvl_Shard'
DEST='/Game/Shard/TreeV0'
OUT=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'Automation'/'TreeV0'
LIB=unreal.EditorAssetLibrary
EDIT=unreal.MaterialEditingLibrary
TOOLS=unreal.AssetToolsHelpers.get_asset_tools()


def save(asset):
    if not LIB.save_loaded_asset(asset,only_if_is_dirty=False):
        raise RuntimeError('Save failed '+asset.get_path_name())


def material(name,color,rough,metallic):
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
    cls=unreal.load_class(None,'/Script/TestFPS.NativeChoppableTree')
    if not cls: raise RuntimeError('Build NativeChoppableTree first')
    current=actors.get_all_level_actors()
    guides=[a for a in current if a.get_actor_label()=='Guide_Firewood']
    existing=[a for a in current if a.get_actor_label()=='Tree_Firewood' or a.get_class()==cls]
    if len(guides)!=1 or len(existing)>1: raise RuntimeError('Expected one firewood guide and at most one tree')
    if existing and existing[0].get_class()!=cls: raise RuntimeError('Tree label occupied')
    if not LIB.does_directory_exist(DEST) and not LIB.make_directory(DEST): raise RuntimeError('Cannot create '+DEST)
    world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    unreal.SystemLibrary.execute_console_command(world,'Interchange.FeatureFlags.Import.FBX 0')
    bark=material('M_Pine_Bark',(.23,.12,.06),.92,0.)
    needles=material('M_Pine_Needles',(.055,.20,.075),.95,0.)
    cut=material('M_Firewood_Cut',(.68,.45,.23),.88,0.)
    trunk=mesh('SM_Pine_Trunk',bark)
    crown=mesh('SM_Pine_Crown',needles)
    stump=mesh('SM_Pine_Stump',bark)
    wood=mesh('SM_Firewood_Bundle',bark)
    ends=mesh('SM_Firewood_Ends',cut)
    tb=trunk.get_bounding_box(); cb=crown.get_bounding_box(); wb=wood.get_bounding_box()
    if not (490.<tb.max.z-tb.min.z<530. and 550.<cb.max.z<580. and 40.<max(wb.max.x-wb.min.x,wb.max.y-wb.min.y)<47. and 20.<wb.max.z<27.):
        raise RuntimeError('Unexpected tree or firewood scale')
    focus=LIB.load_asset('/Game/Shard/HutV1/Interactions/M_InteractionFocus')
    tree=existing[0] if existing else actors.spawn_actor_from_class(cls,guides[0].get_actor_location(),unreal.Rotator())
    if not tree: raise RuntimeError('Cannot spawn tree')
    try:
        tree.set_actor_label('Tree_Firewood')
        for key,obj in [('trunk',trunk),('crown',crown),('stump',stump)]:
            tree.get_editor_property(key).set_static_mesh(obj)
        tree.set_editor_property('firewood_mesh',wood)
        tree.set_editor_property('firewood_ends_mesh',ends)
        if focus: tree.set_editor_property('pickup_focus_material',focus)
        if not level.save_current_level(): raise RuntimeError('Could not save Shard level')
    except Exception:
        if not existing: actors.destroy_actor(tree)
        raise
    (OUT/'unreal.ok').write_text(MAP+'\n',encoding='utf-8')
    unreal.log('[UE04A] TREE OK: '+MAP)

build()
