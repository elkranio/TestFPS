"""Import Hut V1 and place it at Guide_Hut_Origin in the existing Shard map."""
from pathlib import Path
import unreal

MAP = '/Game/Shard/Lvl_Shard'
DEST = '/Game/Shard/HutV1'
# Keep the accepted meshes for rollback; bind revised meshes to existing actors.
REV_DEST = DEST + '/LayoutR2'
REVISED = {'SM_Hut_Logs', 'SM_Hut_Floors', 'SM_Hut_Trim', 'SM_Hut_Ladder',
           'SM_Hut_Iron', 'SM_Hut_Chimney'}
OUT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / 'Automation' / 'HutV1'
LIB = unreal.EditorAssetLibrary
EDIT = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
GROUPS = {
    'SM_Hut_Logs': ('M_Hut_Logs', 1),
    'SM_Hut_Floors': ('M_Hut_Floors', 1),
    'SM_Hut_Trim': ('M_Hut_Trim', 1),
    'SM_Hut_Roof': ('M_Hut_Roof', 1),
    'SM_Hut_Ladder': ('M_Hut_Trim', 1),
    'SM_Hut_Door_Open': ('M_Hut_Trim', 1),
    'SM_Hut_Iron': ('M_Hut_Iron', 0),
    'SM_Hut_Chimney': ('M_Hut_Stone', 0),
}


def save(asset):
    if not LIB.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError(f'Could not save {asset.get_path_name()}')


def import_one(name, ext, cls, options=None, dest=DEST):
    package = dest+'/'+name
    existing = LIB.load_asset(package) if LIB.does_asset_exist(package) else None
    if existing is not None:
        if not isinstance(existing,cls): raise RuntimeError(f'Unexpected asset {package}')
        return existing
    file = OUT/(name+ext)
    if not file.is_file(): raise RuntimeError(f'Missing {file}')
    task = unreal.AssetImportTask()
    for key,value in dict(filename=str(file),destination_path=dest,destination_name=name,
                          automated=True,replace_existing=False,save=False).items():
        task.set_editor_property(key,value)
    if options is not None: task.set_editor_property('options',options)
    TOOLS.import_asset_tasks([task])
    imported = [LIB.load_asset(str(path)) for path in task.get_editor_property('imported_object_paths')]
    matches = [a for a in imported if isinstance(a,cls)]
    if len(matches)!=1 or matches[0].get_name()!=name:
        raise RuntimeError(f'Expected exactly {name}; import yielded {[a.get_name() for a in matches]}')
    return matches[0]


def texture(name, kind):
    t = import_one(name,'.png',unreal.Texture2D)
    if kind=='normal':
        t.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP)
        t.set_editor_property('srgb',False)
    elif kind=='rough':
        t.set_editor_property('srgb',False)
        t.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_MASKS)
    save(t)
    return t


def material(name, textures=None, tint=(1,1,1), rough=.8, metallic=0):
    package=DEST+'/'+name
    if LIB.does_asset_exist(package):
        existing=LIB.load_asset(package)
        if not isinstance(existing,unreal.Material): raise RuntimeError(f'Unexpected asset {package}')
        return existing
    mat=TOOLS.create_asset(name,DEST,unreal.Material,unreal.MaterialFactoryNew())
    if mat is None: raise RuntimeError(f'Could not create {name}')
    def node(cls,x,y): return EDIT.create_material_expression(mat,cls,x,y)
    def prop(expr,out,slot):
        if not EDIT.connect_material_property(expr,out,slot): raise RuntimeError(f'Cannot connect {name}: {slot}')
    def vec(rgb,x,y):
        expr=node(unreal.MaterialExpressionConstant3Vector,x,y)
        expr.set_editor_property('constant',unreal.LinearColor(*rgb,1)); return expr
    def scalar(value,x,y):
        expr=node(unreal.MaterialExpressionConstant,x,y); expr.set_editor_property('r',value); return expr
    MP=unreal.MaterialProperty
    if textures:
        color,roughmap,normal=textures
        samples=[]
        for i,(tex,typ) in enumerate(((color,unreal.MaterialSamplerType.SAMPLERTYPE_COLOR),
                                      (roughmap,unreal.MaterialSamplerType.SAMPLERTYPE_MASKS),
                                      (normal,unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL))):
            expr=node(unreal.MaterialExpressionTextureSample,-640,i*240)
            expr.set_editor_property('texture',tex); expr.set_editor_property('sampler_type',typ); samples.append(expr)
        mul=node(unreal.MaterialExpressionMultiply,-270,0)
        if not EDIT.connect_material_expressions(samples[0],'RGB',mul,'A') or not EDIT.connect_material_expressions(vec(tint,-640,-200),'',mul,'B'):
            raise RuntimeError('Could not wire wood tint')
        prop(mul,'',MP.MP_BASE_COLOR)
        prop(samples[1],'R',MP.MP_ROUGHNESS)
        prop(samples[2],'RGB',MP.MP_NORMAL)
    else:
        prop(vec(tint,-380,0),'',MP.MP_BASE_COLOR)
        prop(scalar(rough,-380,180),'',MP.MP_ROUGHNESS)
    prop(scalar(metallic,-380,420),'',MP.MP_METALLIC)
    EDIT.recompile_material(mat); save(mat)
    return mat


def mesh(name, mat, needs_collision):
    opt=unreal.FbxImportUI()
    for key,value in dict(import_mesh=True,import_as_skeletal=False,import_materials=False,
                          import_textures=False,automated_import_should_detect_type=False,
                          mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH).items():
        opt.set_editor_property(key,value)
    data=opt.get_editor_property('static_mesh_import_data')
    for key,value in dict(combine_meshes=False,auto_generate_collision=False,one_convex_hull_per_ucx=True,
                          convert_scene=True,convert_scene_unit=True,generate_lightmap_u_vs=False).items():
        data.set_editor_property(key,value)
    obj=import_one(name,'.fbx',unreal.StaticMesh,opt,
                   dest=REV_DEST if name in REVISED else DEST)
    obj.set_material(0,mat)
    count=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).get_simple_collision_count(obj)
    if needs_collision and (name in REVISED or count < 1):
        # Static architecture only: use render triangles rather than a single
        # convex hull (which would seal the doorway and attic hatch).
        body = obj.get_editor_property('body_setup')
        if body is None:
            raise RuntimeError(f'{name}: no BodySetup for collision fallback')
        flag = unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE
        body.set_editor_property('collision_trace_flag', flag)
        obj.set_editor_property('body_setup', body)
        if obj.get_editor_property('body_setup').get_editor_property('collision_trace_flag') != flag:
            raise RuntimeError(f'{name}: complex collision fallback failed')
        unreal.log(f'[HutV1] {name}: using complex collision for static geometry')
    save(obj)
    unreal.log(f'[HutV1] {name}: {count} simple collision shapes')
    return obj


def build():
    if not (OUT/'blender.ok').is_file(): raise RuntimeError('Run Blender generator first')
    level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level.load_level(MAP): raise RuntimeError(f'Cannot load {MAP}')
    current=actors.get_all_level_actors()
    if any(a.get_actor_label() in ("Interaction_Door", "Interaction_Ladder") for a in current):
        raise RuntimeError("Hut interactions installed; use hut-interactions for setup, not legacy hut importer")
    guides=[a for a in current if a.get_actor_label()=='Guide_Hut_Origin']
    if len(guides)!=1: raise RuntimeError('Expected exactly one Guide_Hut_Origin')
    expected = {'HutV1_'+name.removeprefix('SM_Hut_') for name in GROUPS}
    existing = {}
    for actor in current:
        label = actor.get_actor_label()
        if not label.startswith('HutV1_'): continue
        if label not in expected or label in existing or not isinstance(actor,unreal.StaticMeshActor):
            raise RuntimeError(f'Unexpected or duplicate hut actor: {label}')
        existing[label] = actor
    if existing and set(existing) != expected:
        raise RuntimeError('Incomplete hut actor set; refusing to modify map')
    origin=guides[0].get_actor_location()
    if not LIB.does_directory_exist(DEST) and not LIB.make_directory(DEST): raise RuntimeError(f'Cannot create {DEST}')
    if not LIB.does_directory_exist(REV_DEST) and not LIB.make_directory(REV_DEST):
        raise RuntimeError(f'Cannot create {REV_DEST}')
    # Keep the legacy FBX path so the options and UCX naming are honored.
    world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    unreal.SystemLibrary.execute_console_command(world,'Interchange.FeatureFlags.Import.FBX 0')
    textures=tuple(texture('T_Hut_Wood_'+name,kind) for name,kind in (('Base','color'),('Rough','rough'),('Normal','normal')))
    mats={
        'M_Hut_Logs': material('M_Hut_Logs',textures,(.83,.87,.83)),
        'M_Hut_Floors': material('M_Hut_Floors',textures,(1.15,1.10,.99)),
        'M_Hut_Trim': material('M_Hut_Trim',textures,(.65,.65,.62)),
        'M_Hut_Roof': material('M_Hut_Roof',textures,(.46,.48,.46)),
        'M_Hut_Iron': material('M_Hut_Iron',tint=(.055,.05,.045),rough=.68,metallic=.75),
        'M_Hut_Stone': material('M_Hut_Stone',tint=(.24,.21,.18),rough=.86),
    }
    meshes={name:mesh(name,mats[mat],bool(coll)) for name,(mat,coll) in GROUPS.items()}
    # Reject a gross scale error before touching the map. Expected main wall bounds ~8 x 6m.
    bounds=meshes['SM_Hut_Logs'].get_bounding_box()
    size=bounds.max-bounds.min
    if not (550 < min(size.x,size.y) < 710 and 750 < max(size.x,size.y) < 920 and 500 < size.z < 660):
        raise RuntimeError(f'Unexpected imported shell dimensions (cm): {size}')
    spawned=[]
    rebound=[]
    try:
        for name,obj in meshes.items():
            label='HutV1_'+name.removeprefix('SM_Hut_')
            actor=existing.get(label)
            if actor is None:
                actor=actors.spawn_actor_from_class(unreal.StaticMeshActor,origin,unreal.Rotator())
                if actor is None: raise RuntimeError(f'Cannot spawn {name}')
                spawned.append(actor)
                actor.set_actor_label(label)
            elif name not in REVISED:
                continue
            comp=actor.get_editor_property('static_mesh_component')
            if label in existing:
                rebound.append((comp,comp.get_editor_property('static_mesh')))
            comp.set_static_mesh(obj)
            if comp.get_editor_property('static_mesh') != obj:
                raise RuntimeError(f'Could not assign {name}')
            if label not in existing:
                comp.set_collision_profile_name('BlockAll' if GROUPS[name][1] else 'NoCollision')
        if not level.save_current_level(): raise RuntimeError('Could not save Shard level')
    except Exception:
        for comp,previous in reversed(rebound): comp.set_static_mesh(previous)
        for actor in reversed(spawned): actors.destroy_actor(actor)
        raise
    (OUT/'unreal.ok').write_text(MAP+'\n',encoding='utf-8')
    unreal.log('[HutV1] HUT LAYOUT R2 OK: '+MAP)


build()
