"""Install the native safe and crystal on the existing night plinth."""
from pathlib import Path
import math
import unreal

MAP='/Game/Shard/Lvl_Shard'
DEST='/Game/Shard/SafeV0'
OUT=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'Automation'/'SafeV0'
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
        glow=EDIT.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector,-400,420)
        glow.set_editor_property('constant',unreal.LinearColor(*emissive,1.))
        if not EDIT.connect_material_property(glow,'',MP.MP_EMISSIVE_COLOR): raise RuntimeError('Emissive connection failed')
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
    cls=unreal.load_class(None,'/Script/TestFPS.NativeSafe')
    if not cls: raise RuntimeError('Build NativeSafe first')
    current=actors.get_all_level_actors()
    def unique(label):
        found=[a for a in current if a.get_actor_label()==label]
        if len(found)!=1: raise RuntimeError('Expected one '+label)
        return found[0]
    night=unique('Environment_Night')
    hut=unique('Guide_Hut_Origin')
    existing=[a for a in current if a.get_actor_label()=='Puzzle_Safe' or a.get_class()==cls]
    if len(existing)>1 or (existing and existing[0].get_class()!=cls): raise RuntimeError('Safe actor/label conflict')
    if not LIB.does_directory_exist(DEST) and not LIB.make_directory(DEST): raise RuntimeError('Cannot create '+DEST)
    world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    unreal.SystemLibrary.execute_console_command(world,'Interchange.FeatureFlags.Import.FBX 0')
    mats={
        'SafeSteel':material('M_Safe_Steel',(.105,.145,.17),.66,.55),
        'SafeDoor':material('M_Safe_Door',(.16,.22,.235),.55,.45),
        'SafeTrim':material('M_Safe_Trim',(.065,.08,.09),.72,.5),
        'SafeWheel':material('M_Safe_Wheel',(.045,.052,.06),.53,.3),
        'SafeBrass':material('M_Safe_Brass',(.48,.31,.12),.46,.6),
    }
    crystalmat=material('M_Safe_Crystal',(.11,.40,.72),.28,.1,(.18,.72,1.5))
    crystal=mesh('SM_Safe_Crystal',crystalmat)
    bounds=crystal.get_bounding_box()
    if not (26.<bounds.max.z-bounds.min.z<30. and abs(bounds.min.z)<2.): raise RuntimeError('Unexpected crystal scale')
    focus=LIB.load_asset('/Game/Shard/HutV1/Interactions/M_InteractionFocus')
    origin=night.get_actor_location()
    delta=hut.get_actor_location()-origin
    # Existing plinth top is Z +24 cm. The door faces the route from the hut.
    safe=existing[0] if existing else actors.spawn_actor_from_class(cls,origin+unreal.Vector(0,0,24),unreal.Rotator(yaw=math.degrees(math.atan2(delta.y,delta.x))))
    if not safe: raise RuntimeError('Could not spawn safe')
    try:
        safe.set_actor_label('Puzzle_Safe')
        for comp in safe.get_components_by_class(unreal.StaticMeshComponent):
            for tag in comp.get_editor_property('component_tags'):
                if str(tag) in mats: comp.set_material(0,mats[str(tag)])
        safe.set_editor_property('crystal_mesh',crystal)
        if focus:
            safe.set_editor_property('focus_material',focus)
            safe.set_editor_property('pickup_focus_material',focus)
        if not level.save_current_level(): raise RuntimeError('Could not save Shard level')
    except Exception:
        if not existing: actors.destroy_actor(safe)
        raise
    (OUT/'unreal.ok').write_text(MAP+'\n',encoding='utf-8')
    unreal.log('[UE05B] SAFE OK: '+MAP)

build()
