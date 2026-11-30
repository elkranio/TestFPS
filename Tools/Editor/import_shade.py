"""Install Shade V1 on the existing Shard map. Idempotent placement; no hut changes."""
from pathlib import Path
import math
import unreal

MAP='/Game/Shard/Lvl_Shard'
DEST='/Game/Shard/ShadeV1'
OUT=Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))/'Automation'/'ShadeV0'
LIB=unreal.EditorAssetLibrary
EDIT=unreal.MaterialEditingLibrary
TOOLS=unreal.AssetToolsHelpers.get_asset_tools()


def save(asset):
    if not LIB.save_loaded_asset(asset,only_if_is_dirty=False): raise RuntimeError('Save failed '+asset.get_path_name())


def import_asset(name,ext,cls,options=None):
    path=DEST+'/'+name
    if LIB.does_asset_exist(path):
        asset=LIB.load_asset(path)
        if not isinstance(asset,cls): raise RuntimeError('Unexpected asset '+path)
        return asset
    source=OUT/(name+ext)
    if not source.is_file(): raise RuntimeError('Missing '+str(source))
    task=unreal.AssetImportTask()
    for k,v in dict(filename=str(source),destination_path=DEST,destination_name=name,automated=True,replace_existing=False,save=False).items():
        task.set_editor_property(k,v)
    if options is not None: task.set_editor_property('options',options)
    TOOLS.import_asset_tasks([task])
    found=[LIB.load_asset(str(p)) for p in task.get_editor_property('imported_object_paths')]
    matches=[a for a in found if isinstance(a,cls) and a.get_name()==name]
    if len(matches)!=1: raise RuntimeError('Unexpected import '+name)
    return matches[0]


def material(name,color,kind,texture=None):
    if LIB.does_asset_exist(DEST+'/'+name): return LIB.load_asset(DEST+'/'+name)
    mat=TOOLS.create_asset(name,DEST,unreal.Material,unreal.MaterialFactoryNew())
    if mat is None: raise RuntimeError('Material creation failed '+name)
    def node(cls,x,y): return EDIT.create_material_expression(mat,cls,x,y)
    def connect(src,out,prop):
        if not EDIT.connect_material_property(src,out,prop): raise RuntimeError('Material connection failed '+name)
    def link(src,out,dest,slot):
        if not EDIT.connect_material_expressions(src,out,dest,slot): raise RuntimeError('Material expression connection failed '+name)
    c=node(unreal.MaterialExpressionConstant3Vector,-420,0)
    c.set_editor_property('constant',unreal.LinearColor(*color,1.))
    MP=unreal.MaterialProperty
    if kind in ('eyes','smoke'):
        mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
        p=node(unreal.MaterialExpressionScalarParameter,-420,200)
        p.set_editor_property('parameter_name','Glow' if kind=='eyes' else 'Opacity')
        p.set_editor_property('default_value',3. if kind=='eyes' else .6)
        mul=node(unreal.MaterialExpressionMultiply,-180,140)
        if kind=='eyes':
            link(c,'',mul,'A'); link(p,'',mul,'B'); connect(mul,'',MP.MP_EMISSIVE_COLOR)
        else:
            mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
            mat.set_editor_property('two_sided',True)
            sample=node(unreal.MaterialExpressionTextureSample,-420,360)
            sample.set_editor_property('texture',texture)
            sample.set_editor_property('sampler_type',unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
            link(sample,'R',mul,'A'); link(p,'',mul,'B')
            connect(c,'',MP.MP_EMISSIVE_COLOR); connect(mul,'',MP.MP_OPACITY)
    elif kind=='void':
        mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
        connect(c,'',MP.MP_EMISSIVE_COLOR)
    else:
        connect(c,'',MP.MP_BASE_COLOR)
        # Low intensity blue edge light, independent of the night exposure.
        # Fresnel preserves a dark front while making the silhouette legible.
        fresnel=node(unreal.MaterialExpressionFresnel,-420,360)
        fresnel.set_editor_property('exponent',3.5)
        fresnel.set_editor_property('base_reflect_fraction',0.)
        rim=node(unreal.MaterialExpressionConstant3Vector,-420,500)
        rim.set_editor_property('constant',unreal.LinearColor(.035,.065,.115,1.))
        edge=node(unreal.MaterialExpressionMultiply,-180,400)
        link(fresnel,'',edge,'A'); link(rim,'',edge,'B')
        connect(edge,'',MP.MP_EMISSIVE_COLOR)
        rough=node(unreal.MaterialExpressionConstant,-420,200); rough.set_editor_property('r',.93)
        connect(rough,'',MP.MP_ROUGHNESS)
    EDIT.recompile_material(mat); save(mat)
    return mat


def mesh(name,mat):
    opt=unreal.FbxImportUI()
    for k,v in dict(import_mesh=True,import_as_skeletal=False,import_materials=False,import_textures=False,
                    automated_import_should_detect_type=False,mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH).items(): opt.set_editor_property(k,v)
    data=opt.get_editor_property('static_mesh_import_data')
    for k,v in dict(combine_meshes=False,auto_generate_collision=False,convert_scene=True,convert_scene_unit=True,
                    generate_lightmap_u_vs=False).items(): data.set_editor_property(k,v)
    obj=import_asset(name,'.fbx',unreal.StaticMesh,opt)
    obj.set_material(0,mat); save(obj)
    return obj


def build():
    if not (OUT/'blender.ok').is_file(): raise RuntimeError('Run Shade Blender generation first')
    level=unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level.load_level(MAP): raise RuntimeError('Cannot load '+MAP)
    cls=unreal.load_class(None,'/Script/TestFPS.NativeShade')
    if not cls: raise RuntimeError('Build NativeShade first')
    current=actors.get_all_level_actors()
    guides=[a for a in current if a.get_actor_label()=='Guide_NPC']
    existing=[a for a in current if a.get_actor_label()=='NPC_Shade' or a.get_class()==cls]
    if len(guides)!=1 or len(existing)>1: raise RuntimeError('Expected one NPC guide and at most one Shade')
    if existing and existing[0].get_class()!=cls: raise RuntimeError('NPC_Shade label occupied')
    if not LIB.does_directory_exist(DEST) and not LIB.make_directory(DEST): raise RuntimeError('Cannot create '+DEST)
    world=unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    unreal.SystemLibrary.execute_console_command(world,'Interchange.FeatureFlags.Import.FBX 0')
    tex=import_asset('T_Shade_Smoke','.png',unreal.Texture2D)
    tex.set_editor_property('srgb',False); save(tex)
    smoke=material('M_Shade_Smoke',(.009,.014,.018),'smoke',tex)
    plane=LIB.load_asset('/Engine/BasicShapes/Plane.Plane')
    if not plane: raise RuntimeError('Engine plane missing')
    robe=mesh('SM_Shade_Robe',material('M_Shade_Robe',(.065,.075,.10),'cloth'))
    face=mesh('SM_Shade_Face',material('M_Shade_Face',(.001,.002,.004),'void'))
    eyes=mesh('SM_Shade_Eyes',material('M_Shade_Eyes',(.20,.63,.78),'eyes'))
    bounds=robe.get_bounding_box(); size=bounds.max-bounds.min
    if not (155.<size.z<225. and 65.<max(size.x,size.y)<150.): raise RuntimeError(f'Unexpected Shade size (cm): {size}')
    origin=guides[0].get_actor_location()
    if existing:
        shade=existing[0] # Preserve placed actor transform and tuning on rerun.
    else:
        eye_bounds=eyes.get_bounding_box()
        front_x=(eye_bounds.min.x+eye_bounds.max.x)*.5
        front_y=(eye_bounds.min.y+eye_bounds.max.y)*.5
        desired=math.degrees(math.atan2(-origin.y,-1600.-origin.x))
        yaw=desired-math.degrees(math.atan2(front_y,front_x))
        shade=actors.spawn_actor_from_class(cls,origin,unreal.Rotator(pitch=0,yaw=yaw,roll=0))
        if not shade: raise RuntimeError('Could not spawn Shade')
        shade.set_actor_label('NPC_Shade')
    # Keep gameplay actor, placement and existing tuning on later reruns.
    upgrading=not existing or shade.get_editor_property('robe').get_editor_property('static_mesh')!=robe
    try:
        for name,obj in [('robe',robe),('face',face),('eyes',eyes)]:
            comp=shade.get_editor_property(name); comp.set_static_mesh(obj)
            comp.set_material(0,obj.get_material(0))
            if comp.get_editor_property('static_mesh')!=obj: raise RuntimeError('Mesh assignment failed '+name)
        shade.set_editor_property('smoke_mesh',plane)
        shade.set_editor_property('smoke_material',smoke)
        if upgrading:
            shade.set_editor_property('bob_amplitude',4.)
            shade.set_editor_property('bob_frequency',.28)
            shade.set_editor_property('eye_intensity',2.2)
            shade.set_editor_property('smoke_opacity',.48)
        if not level.save_current_level(): raise RuntimeError('Could not save Shard level')
    except Exception:
        if not existing: actors.destroy_actor(shade)
        raise
    (OUT/'unreal.ok').write_text(MAP+'\n',encoding='utf-8')
    unreal.log('[UE09D.1] SHADE V1 OK: '+MAP)

build()
