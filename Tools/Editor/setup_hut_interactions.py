"""Install native door and ladder on the accepted R2 hut, preserving the Shard map."""
from pathlib import Path
import unreal

MAP = '/Game/Shard/Lvl_Shard'
DEST = '/Game/Shard/HutV1/Interactions'
OUT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / 'Automation' / 'HutV1'
LIB = unreal.EditorAssetLibrary
EDIT = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def save(asset):
    if not LIB.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError('Could not save '+asset.get_path_name())


def import_mesh(name, material):
    package = DEST+'/'+name
    if LIB.does_asset_exist(package):
        mesh = LIB.load_asset(package)
        if not isinstance(mesh, unreal.StaticMesh): raise RuntimeError('Unexpected asset '+package)
    else:
        fbx=OUT/(name+'.fbx')
        if not fbx.is_file(): raise RuntimeError('Missing '+str(fbx))
        options=unreal.FbxImportUI()
        for k,v in dict(import_mesh=True,import_as_skeletal=False,import_materials=False,
                        import_textures=False,automated_import_should_detect_type=False,
                        mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH).items():
            options.set_editor_property(k,v)
        data=options.get_editor_property('static_mesh_import_data')
        for k,v in dict(combine_meshes=False,auto_generate_collision=False,convert_scene=True,
                        convert_scene_unit=True,generate_lightmap_u_vs=False).items():
            data.set_editor_property(k,v)
        task=unreal.AssetImportTask()
        for k,v in dict(filename=str(fbx),destination_path=DEST,destination_name=name,automated=True,
                        replace_existing=False,save=False,options=options).items():
            task.set_editor_property(k,v)
        TOOLS.import_asset_tasks([task])
        matches=[LIB.load_asset(str(p)) for p in task.get_editor_property('imported_object_paths')]
        meshes=[m for m in matches if isinstance(m,unreal.StaticMesh)]
        if len(meshes)!=1 or meshes[0].get_name()!=name: raise RuntimeError('Unexpected FBX import '+name)
        mesh=meshes[0]
    mesh.set_material(0,material)
    save(mesh)
    return mesh


def focus_material():
    name='M_InteractionFocus'
    if LIB.does_asset_exist(DEST+'/'+name): return LIB.load_asset(DEST+'/'+name)
    mat=TOOLS.create_asset(name,DEST,unreal.Material,unreal.MaterialFactoryNew())
    if mat is None: raise RuntimeError('Could not create focus material')
    mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    color=EDIT.create_material_expression(mat,unreal.MaterialExpressionConstant3Vector,-300,0)
    color.set_editor_property('constant',unreal.LinearColor(.42,.82,1.,1.))
    opacity=EDIT.create_material_expression(mat,unreal.MaterialExpressionConstant,-300,180)
    opacity.set_editor_property('r',.17)
    if not EDIT.connect_material_property(color,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR):
        raise RuntimeError('Could not wire focus color')
    if not EDIT.connect_material_property(opacity,'',unreal.MaterialProperty.MP_OPACITY):
        raise RuntimeError('Could not wire focus opacity')
    EDIT.recompile_material(mat); save(mat)
    return mat


def build():
    if not (OUT/'blender.ok').is_file(): raise RuntimeError('Run Blender first')
    level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level.load_level(MAP): raise RuntimeError('Cannot load '+MAP)
    current={}
    for actor in actors.get_all_level_actors():
        label=actor.get_actor_label()
        if label in current and (label.startswith('HutV1_') or label.startswith('Interaction_')):
            raise RuntimeError('Duplicate actor '+label)
        current[label]=actor
    for label in ('Guide_Hut_Origin','HutV1_Door_Open','HutV1_Ladder','HutV1_Iron'):
        if label not in current: raise RuntimeError('Missing R2 actor '+label)
    new_labels=('Interaction_Door','Interaction_Ladder','Interaction_DoorHardware')
    existing=[x for x in new_labels if x in current]
    if existing:
        if len(existing)!=len(new_labels): raise RuntimeError('Partial saved interaction setup; inspect map')
        (OUT/'interactions.ok').write_text(MAP+'\n',encoding='utf-8')
        unreal.log('[UE01E] Already installed; keeping existing settings')
        return
    door_class=unreal.load_class(None,'/Script/TestFPS.NativeHutDoor')
    ladder_class=unreal.load_class(None,'/Script/TestFPS.NativeHutLadder')
    if not door_class or not ladder_class: raise RuntimeError('Build native C++ classes first')
    origin=current['Guide_Hut_Origin'].get_actor_location()
    leaf=current['HutV1_Door_Open']; ladder=current['HutV1_Ladder']; iron=current['HutV1_Iron']
    leaf_center, leaf_extent=leaf.get_actor_bounds(False)
    ladder_center, ladder_extent=ladder.get_actor_bounds(False)
    # FBX axis conversion is checked from actual world-space mesh bounds. No assumption about Y mirror.
    dx,dy=leaf_center.x-origin.x,leaf_center.y-origin.y
    if abs(dx)>abs(dy):
        ox,oy=(1. if dx>0 else -1.),0.
        length=leaf_extent.x*2.
        lateral=leaf_extent.y*2.
    else:
        ox,oy=0.,(1. if dy>0 else -1.)
        length=leaf_extent.y*2.
        lateral=leaf_extent.x*2.
    if not (80.<length<150. and lateral<30. and 400.<max(abs(dx),abs(dy))<550.):
        raise RuntimeError(f'Unexpected door bounds: {leaf_center}, {leaf_extent}')
    import math
    yaw=math.degrees(math.atan2(oy,ox))
    hinge=unreal.Vector(leaf_center.x-ox*length*.5,leaf_center.y-oy*length*.5,leaf_center.z)
    side_dot=(hinge.x-origin.x)*(-oy)+(hinge.y-origin.y)*ox
    if not 35.<abs(side_dot)<90.: raise RuntimeError('Unexpected door hinge position')
    ladder_along=(ladder_center.x-origin.x)*(-ox)+(ladder_center.y-origin.y)*(-oy)
    if not 70.<ladder_along<125.: raise RuntimeError('Expected R2 ladder; do not install over V1')
    ladder_base=unreal.Vector(ladder_center.x,ladder_center.y,origin.z)
    # The rail center is ~2.4cm behind the whole mesh bounds center. The offset is conservative.
    if not LIB.does_directory_exist(DEST) and not LIB.make_directory(DEST): raise RuntimeError('Cannot create interaction assets')
    world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    unreal.SystemLibrary.execute_console_command(world,'Interchange.FeatureFlags.Import.FBX 0')
    mat=LIB.load_asset('/Game/Shard/HutV1/M_Hut_Iron')
    if mat is None: raise RuntimeError('Missing iron material')
    hardware_mesh=import_mesh('SM_Hut_DoorHardware',mat)
    cap_mesh=import_mesh('SM_Hut_ChimneyCap',mat)
    focus=None
    try:
        focus=focus_material()
    except Exception as exc:
        unreal.log_warning('[UE01E] Focus tint unavailable; prompt still works: '+str(exc))
    iron_comp=iron.get_editor_property('static_mesh_component')
    old_iron=iron_comp.get_editor_property('static_mesh')
    spawned=[]
    def spawn(cls,label,pos,rot):
        actor=actors.spawn_actor_from_class(cls,pos,rot)
        if actor is None: raise RuntimeError('Cannot spawn '+label)
        spawned.append(actor); actor.set_actor_label(label); return actor
    try:
        hardware=spawn(unreal.StaticMeshActor,new_labels[2],leaf.get_actor_location(),leaf.get_actor_rotation())
        hw_comp=hardware.get_editor_property('static_mesh_component')
        hw_comp.set_static_mesh(hardware_mesh); hw_comp.set_collision_profile_name('NoCollision')
        iron_comp.set_static_mesh(cap_mesh)
        door=spawn(door_class,new_labels[0],hinge,unreal.Rotator(pitch=0,yaw=yaw,roll=0))
        door.set_editor_property('visual_actor',leaf)
        door.set_editor_property('hardware_actor',hardware)
        door.set_editor_property('hinge_side_sign',1. if side_dot>0 else -1.)
        climb=spawn(ladder_class,new_labels[1],ladder_base,unreal.Rotator(pitch=0,yaw=yaw+180.,roll=0))
        climb.set_editor_property('visual_actor',ladder)
        if focus is not None:
            door.set_editor_property('focus_material',focus); climb.set_editor_property('focus_material',focus)
        if not level.save_current_level(): raise RuntimeError('Cannot save Shard level')
    except Exception:
        iron_comp.set_static_mesh(old_iron)
        for actor in reversed(spawned): actors.destroy_actor(actor)
        raise
    (OUT/'interactions.ok').write_text(MAP+'\n',encoding='utf-8')
    unreal.log('[UE01E] HUT INTERACTIONS OK: '+MAP)


build()
