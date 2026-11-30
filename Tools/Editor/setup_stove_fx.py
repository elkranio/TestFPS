"""Install native stove FX on the existing map. No Blender, mesh replacement or level regeneration."""
from pathlib import Path
import math
import struct
import zlib
import unreal

MAP = '/Game/Shard/Lvl_Shard'
DEST = '/Game/Shard/StoveV0'
OUT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / 'Automation' / 'StoveFX'
LIB = unreal.EditorAssetLibrary
EDIT = unreal.MaterialEditingLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()


def save(asset):
    if not LIB.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError('Save failed: ' + asset.get_path_name())


def flame_mask(path):
    # Grayscale, soft tapered tongue; black is transparent. No external assets.
    w, h = 128, 128
    def chunk(name, data):
        return struct.pack('>I',len(data)) + name + data + struct.pack('>I', zlib.crc32(name+data)&0xffffffff)
    rows = []
    for y in range(h):
        t = 1. - (y+.5)/h
        width = .36 * (1.-t)**.64 * min(1., t*9.) + .014
        center = .5 + .085*math.sin(t*5.1)*t
        row = bytearray([0])
        for x in range(w):
            d = abs((x+.5)/w-center)/width
            a = max(0.,1.-d*d)**1.15 * min(1.,t*11.,(1.-t)*15.)
            v = round(255*a)
            row.extend((v,v,v))
        rows.append(bytes(row))
    path.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,2,0,0,0))
                     +chunk(b'IDAT',zlib.compress(b''.join(rows)))+chunk(b'IEND',b''))


def texture():
    name = 'T_Stove_Flame'
    asset = LIB.load_asset(DEST+'/'+name) if LIB.does_asset_exist(DEST+'/'+name) else None
    if asset is None:
        path = OUT/(name+'.png')
        flame_mask(path)
        task = unreal.AssetImportTask()
        for k,v in dict(filename=str(path),destination_path=DEST,destination_name=name,
                        automated=True,replace_existing=False,save=False).items():
            task.set_editor_property(k,v)
        TOOLS.import_asset_tasks([task])
        asset = LIB.load_asset(DEST+'/'+name)
    if not isinstance(asset,unreal.Texture2D): raise RuntimeError('Flame texture import failed')
    asset.set_editor_property('srgb',False)
    save(asset)
    return asset


def material(tex):
    name = 'M_Stove_Flame'
    if LIB.does_asset_exist(DEST+'/'+name):
        asset = LIB.load_asset(DEST+'/'+name)
        if not isinstance(asset,unreal.Material): raise RuntimeError('Invalid flame material')
        return asset
    mat = TOOLS.create_asset(name,DEST,unreal.Material,unreal.MaterialFactoryNew())
    if not mat: raise RuntimeError('Cannot create flame material')
    mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('two_sided',True)
    def node(cls,x,y): return EDIT.create_material_expression(mat,cls,x,y)
    def link(src,out,dst,slot):
        if not EDIT.connect_material_expressions(src,out,dst,slot): raise RuntimeError('Flame node link failed')
    def prop(src,out,p):
        if not EDIT.connect_material_property(src,out,p): raise RuntimeError('Flame property link failed')
    tint = node(unreal.MaterialExpressionVectorParameter,-400,0)
    tint.set_editor_property('parameter_name','Tint')
    tint.set_editor_property('default_value',unreal.LinearColor(4.,.65,.055,1.))
    mask = node(unreal.MaterialExpressionTextureSample,-400,200)
    mask.set_editor_property('texture',tex)
    mask.set_editor_property('sampler_type',unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    opacity = node(unreal.MaterialExpressionScalarParameter,-400,440)
    opacity.set_editor_property('parameter_name','Opacity')
    opacity.set_editor_property('default_value',1.)
    mul = node(unreal.MaterialExpressionMultiply,-120,260)
    link(mask,'R',mul,'A'); link(opacity,'',mul,'B')
    prop(tint,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    prop(mul,'',unreal.MaterialProperty.MP_OPACITY)
    EDIT.recompile_material(mat); save(mat)
    return mat


def build():
    OUT.mkdir(parents=True,exist_ok=True)
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not level.load_level(MAP): raise RuntimeError('Cannot load '+MAP)
    cls = unreal.load_class(None,'/Script/TestFPS.NativeStove')
    if not cls: raise RuntimeError('Build NativeStove first')
    all_actors = actors.get_all_level_actors()
    stoves = [a for a in all_actors if a.get_class()==cls]
    chimneys = [a for a in all_actors if a.get_actor_label()=='HutV1_Chimney']
    if len(stoves)!=1 or len(chimneys)!=1: raise RuntimeError('Expected one stove and chimney')
    stove = stoves[0]
    plane = LIB.load_asset('/Engine/BasicShapes/Plane.Plane')
    smoke = LIB.load_asset('/Game/Shard/ShadeV0/M_Shade_Smoke')
    if not plane or not smoke: raise RuntimeError('Required plane or Shade smoke missing')
    flame = material(texture())
    center, extent = chimneys[0].get_actor_bounds(False)
    # Stove placement was aligned to the existing chimney XY. Relative outlet
    # is measured from the actual roof chimney top, not the inner flue height.
    pos = stove.get_actor_location()
    if math.hypot(center.x-pos.x,center.y-pos.y)>5.: raise RuntimeError('Stove no longer aligned to chimney')
    outlet_z = center.z+extent.z-pos.z+3.
    if not 400.<outlet_z<900.: raise RuntimeError(f'Unexpected chimney height: {outlet_z}')
    for key,value in [('fx_plane',plane),('flame_material',flame),('chimney_smoke_material',smoke),
                      ('chimney_outlet',unreal.Vector(0.,0.,outlet_z))]:
        stove.set_editor_property(key,value)
    if not level.save_current_level(): raise RuntimeError('Could not save Shard level')
    (OUT/'unreal.ok').write_text(MAP+'\n',encoding='utf-8')
    unreal.log('[UE04C] STOVE FX OK: '+MAP)

build()
