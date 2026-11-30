"""Install two pickup actors and a loft crate on existing Shard."""
from pathlib import Path
import math
import unreal

MAP='/Game/Shard/Lvl_Shard'
DEST='/Game/Shard/ItemsV0'
OUT=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'Automation'/'ItemsV0'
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
    cls=unreal.load_class(None,'/Script/TestFPS.NativePickup')
    if not cls: raise RuntimeError('Build NativePickup first')
    current=actors.get_all_level_actors()
    def find(label, required=True):
        a=[a for a in current if a.get_actor_label()==label]
        if len(a)>1 or (required and len(a)!=1): raise RuntimeError('Expected one '+label)
        return a[0] if a else None
    origin=find('Guide_Hut_Origin').get_actor_location()
    door=find('Interaction_Door').get_actor_location()
    stove=find('Interaction_Stove').get_actor_location()
    ladder=find('Interaction_Ladder').get_actor_location()
    # Actual front axis after FBX conversion. Side chosen away from the ladder.
    dx,dy=door.x-origin.x,door.y-origin.y
    if abs(dx)>abs(dy): ox,oy=math.copysign(1.,dx),0.
    else: ox,oy=0.,math.copysign(1.,dy)
    sx,sy=-oy,ox
    if (stove.x-ladder.x)*sx+(stove.y-ladder.y)*sy<0: sx,sy=-sx,-sy
    axe_pos=unreal.Vector(stove.x+ox*105+sx*45,stove.y+oy*105+sy*45,origin.z+18.)
    # Front half of loft, away from rear hatch and chimney, near ridge.
    crate_pos=unreal.Vector(origin.x+ox*165,origin.y+oy*165,origin.z+320.)
    rot=unreal.Rotator(pitch=0,yaw=math.degrees(math.atan2(oy,ox)),roll=0)
    if not LIB.does_directory_exist(DEST) and not LIB.make_directory(DEST): raise RuntimeError('Cannot create '+DEST)
    world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    unreal.SystemLibrary.execute_console_command(world,'Interchange.FeatureFlags.Import.FBX 0')
    handle=mesh('SM_Axe_Handle',material('M_Axe_Wood',(.30,.13,.045),.85,0.))
    head=mesh('SM_Axe_Head',material('M_Axe_Steel',(.20,.23,.25),.48,.8))
    box=mesh('SM_Matches_Box',material('M_Matches_Card',(.65,.46,.23),.9,0.))
    label=mesh('SM_Matches_Label',material('M_Matches_Red',(.46,.07,.035),.85,0.))
    crate_mesh=mesh('SM_Items_Crate',material('M_Items_Crate',(.29,.14,.06),.92,0.),True)
    h=handle.get_bounding_box(); b=box.get_bounding_box(); c=crate_mesh.get_bounding_box()
    if not (72.<h.max.z-h.min.z<80. and 5.<max(b.max.x-b.min.x,b.max.y-b.min.y)<8. and 36.<c.max.z-c.min.z<40.):
        raise RuntimeError('Unexpected item scale')
    focus=LIB.load_asset('/Game/Shard/HutV1/Interactions/M_InteractionFocus')
    created=[]
    try:
        crate=find('Prop_MatchesCrate',False)
        if crate is None:
            crate=actors.spawn_actor_from_class(unreal.StaticMeshActor,crate_pos,rot)
            if not crate: raise RuntimeError('Cannot spawn crate')
            created.append(crate); crate.set_actor_label('Prop_MatchesCrate')
        if not isinstance(crate,unreal.StaticMeshActor): raise RuntimeError('Crate label occupied')
        comp=crate.get_editor_property('static_mesh_component'); comp.set_static_mesh(crate_mesh)
        comp.set_collision_profile_name('BlockAll')
        center,extent=crate.get_actor_bounds(False)
        matches_pos=unreal.Vector(center.x,center.y,center.z+extent.z+.5)
        for name,kind,main,detail,pos in [
            ('Pickup_Axe',unreal.ShardItem.AXE,handle,head,axe_pos),
            ('Pickup_Matches',unreal.ShardItem.MATCHES,box,label,matches_pos)]:
            item=find(name,False)
            if item is None:
                item=actors.spawn_actor_from_class(cls,pos,rot)
                if not item: raise RuntimeError('Cannot spawn '+name)
                created.append(item); item.set_actor_label(name)
            if item.get_class()!=cls: raise RuntimeError('Pickup label occupied '+name)
            item.set_editor_property('item_kind',kind)
            item.get_editor_property('main_mesh').set_static_mesh(main)
            item.get_editor_property('detail_mesh').set_static_mesh(detail)
            if focus: item.set_editor_property('focus_material',focus)
        if not level.save_current_level(): raise RuntimeError('Could not save Shard level')
    except Exception:
        for a in reversed(created): actors.destroy_actor(a)
        raise
    (OUT/'unreal.ok').write_text(MAP+'\n',encoding='utf-8')
    unreal.log('[UE03B] ITEMS OK: '+MAP)

build()
