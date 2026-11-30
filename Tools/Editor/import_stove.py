"""Install Stove V0 under the existing chimney; do not recreate the map."""
from pathlib import Path
import math
import unreal

MAP='/Game/Shard/Lvl_Shard'
DEST='/Game/Shard/StoveV0'
OUT=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'Automation'/'StoveV0'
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
    cls=unreal.load_class(None,'/Script/TestFPS.NativeStove')
    if not cls: raise RuntimeError('Build NativeStove first')
    current=actors.get_all_level_actors()
    def one(label):
        matches=[a for a in current if a.get_actor_label()==label]
        if len(matches)!=1: raise RuntimeError('Expected one '+label)
        return matches[0]
    origin=one('Guide_Hut_Origin').get_actor_location()
    chimney,_=one('HutV1_Chimney').get_actor_bounds(False)
    door=one('Interaction_Door').get_actor_location()
    existing=[a for a in current if a.get_class()==cls or a.get_actor_label()=='Interaction_Stove']
    if len(existing)>1 or (existing and existing[0].get_class()!=cls): raise RuntimeError('Duplicate or invalid stove actor')
    if not LIB.does_directory_exist(DEST) and not LIB.make_directory(DEST): raise RuntimeError('Cannot create '+DEST)
    world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    unreal.SystemLibrary.execute_console_command(world,'Interchange.FeatureFlags.Import.FBX 0')
    plaster=material('M_Stove_Plaster',(.68,.63,.53),.91,0.)
    soot=material('M_Stove_Firebox',(.055,.042,.032),.95,0.)
    iron=material('M_Stove_Iron',(.055,.058,.062),.65,.72)
    meshes={
        'body':mesh('SM_Stove_Body',plaster,True),
        'firebox':mesh('SM_Stove_Firebox',soot),
        'frame':mesh('SM_Stove_Frame',iron),
        'fire_door':mesh('SM_Stove_FireDoor',iron,True),
    }
    bounds=meshes['body'].get_bounding_box(); size=bounds.max-bounds.min
    if not (480.<size.z<515. and 140.<size.x<165. and 140.<size.y<165.):
        raise RuntimeError(f'Unexpected stove bounds (cm): {size}')
    leaf=meshes['fire_door'].get_bounding_box()
    fx=(leaf.min.x+leaf.max.x)*.5; fy=(leaf.min.y+leaf.max.y)*.5
    if not 70.<max(abs(fx),abs(fy))<90.: raise RuntimeError('Unexpected leaf origin')
    # Point the firebox toward the entrance along the actual imported hut axis.
    dx=door.x-origin.x; dy=door.y-origin.y
    if abs(dx)>abs(dy): dx,dy=math.copysign(1.,dx),0.
    else: dx,dy=0.,math.copysign(1.,dy)
    yaw=math.degrees(math.atan2(dy,dx)-math.atan2(fy,fx))
    pos=unreal.Vector(chimney.x,chimney.y,origin.z+18.)
    stove=existing[0] if existing else actors.spawn_actor_from_class(cls,pos,unreal.Rotator(pitch=0,yaw=yaw,roll=0))
    if not stove: raise RuntimeError('Cannot spawn stove')
    stove.set_actor_label('Interaction_Stove')
    try:
        for name,obj in meshes.items():
            comp=stove.get_editor_property(name); comp.set_static_mesh(obj)
            if comp.get_editor_property('static_mesh')!=obj: raise RuntimeError('Mesh assignment failed '+name)
        focus=LIB.load_asset('/Game/Shard/HutV1/Interactions/M_InteractionFocus')
        if focus: stove.set_editor_property('focus_material',focus)
        if not level.save_current_level(): raise RuntimeError('Could not save Shard level')
    except Exception:
        if not existing: actors.destroy_actor(stove)
        raise
    (OUT/'unreal.ok').write_text(MAP+'\n',encoding='utf-8')
    unreal.log('[UE03A] STOVE OK: '+MAP)

build()
