"""Stove V0, meters. Shared mesh origin at finished floor, front toward -X."""
from pathlib import Path
import bpy

OUT = Path(__file__).resolve().parents[2] / 'Saved' / 'Automation' / 'StoveV0'
OUT.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.system = 'METRIC'
bpy.context.scene.unit_settings.scale_length = 1.0

# Individual bevelled masonry/iron parts; the firebox is actual negative space.
def box(parts, lo, hi, bevel=.012):
    center = tuple((a+b)/2 for a,b in zip(lo,hi))
    size = tuple(b-a for a,b in zip(lo,hi))
    assert min(size)>0
    bpy.ops.mesh.primitive_cube_add(size=1, location=center)
    obj=bpy.context.object
    obj.dimensions=size
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    if bevel:
        mod=obj.modifiers.new('Soft edges','BEVEL')
        mod.width=min(bevel,min(size)*.25); mod.segments=2
        bpy.ops.object.modifier_apply(modifier=mod.name)
    parts.append(obj)


def export(parts,name,color):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in parts: obj.select_set(True)
    bpy.context.view_layer.objects.active=parts[0]
    bpy.ops.object.join()
    obj=bpy.context.object; obj.name=name
    bpy.context.scene.cursor.location=(0,0,0)
    bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    mat=bpy.data.materials.new(name+'_Preview'); mat.diffuse_color=(*color,1)
    obj.data.materials.clear(); obj.data.materials.append(mat)
    bpy.ops.export_scene.fbx(filepath=str(OUT/(name+'.fbx')),use_selection=True,
        object_types={'MESH'},axis_forward='-Y',axis_up='Z',apply_unit_scale=True,
        apply_scale_options='FBX_SCALE_UNITS',add_leaf_bones=False,mesh_smooth_type='FACE')

body=[]
# Footing, lower solid masonry, and open firebox. X front plane = -.72;
# clear aperture Y [-.27,.27], Z [.54,1.08], depth to X=.43.
box(body,(-.76,-.73,0),(.76,.73,.10),.018)
box(body,(-.72,-.69,.10),(.72,.69,.54),.018)
box(body,(-.72,-.69,.54),(.72,-.27,1.08),.012)
box(body,(-.72,.27,.54),(.72,.69,1.08),.012)
box(body,(.43,-.27,.54),(.72,.27,1.08),.01)
box(body,(-.72,-.69,1.08),(.72,.69,1.46),.018)
box(body,(-.75,-.72,1.46),(.75,.72,1.56),.025)
# Smaller upper masonry mass and flue, aligned to the existing chimney above.
box(body,(-.35,-.36,1.56),(.35,.36,2.03),.022)
box(body,(-.32,-.30,2.03),(.32,.30,4.98),.012)
# Low-relief base trim, not across the opening.
box(body,(-.735,-.70,.12),(.735,.70,.19),.009)
export(body,'SM_Stove_Body',(.73,.68,.58))

liner=[]
# Soot-darkened refractory lining; the cavity remains open from the front.
box(liner,(-.705,-.267,.541),(.429,.267,.561),.002)
box(liner,(-.705,-.269,.561),(.429,-.251,1.079),.002)
box(liner,(-.705,.251,.561),(.429,.269,1.079),.002)
box(liner,(.412,-.251,.561),(.429,.251,1.079),.002)
box(liner,(-.705,-.251,1.058),(.412,.251,1.079),.002)
export(liner,'SM_Stove_Firebox',(.065,.048,.037))

frame=[]
# Cast-iron surround. Four bars preserve the opening; no plane across it.
for y in (-.295,.295): box(frame,(-.751,y-.027,.51),(-.714,y+.027,1.11),.007)
for z in (.515,1.105): box(frame,(-.751,-.32,z-.025),(-.714,.32,z+.025),.007)
# Hearth lip.
box(frame,(-.84,-.32,.506),(-.714,.32,.545),.008)
export(frame,'SM_Stove_Frame',(.065,.067,.07))

door=[]
# Closed panel. Its imported bounds determine the hinge in C++ (FBX axes may mirror).
box(door,(-.785,-.315,.508),(-.751,.315,1.112),.012)
box(door,(-.801,-.265,.558),(-.784,.265,1.062),.010)
for y in (-.23,.23):
    for z in (.59,1.03): box(door,(-.814,y-.013,z-.013),(-.801,y+.013,z+.013),.005)
# Centered horizontal handle avoids a handedness dependency across FBX conversions.
for y in (-.095,.095): box(door,(-.846,y-.016,.78),(-.801,y+.016,.82),.005)
box(door,(-.866,-.12,.78),(-.842,.12,.82),.008)
export(door,'SM_Stove_FireDoor',(.055,.058,.062))
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'StoveV0.blend'))
(OUT/'blender.ok').write_text('STOVE V0\n',encoding='utf-8')
print('STOVE BLENDER OK:',OUT)
