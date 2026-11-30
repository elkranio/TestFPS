"""Pickup V0, meters, common origin at base."""
from pathlib import Path
import bpy

OUT = Path(__file__).resolve().parents[2] / 'Saved' / 'Automation' / 'ItemsV0'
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


# A slightly curved oval wooden handle, with a flared grip and steel head.
import math
handle=[]
verts=[]; faces=[]; sides=12
rings=[(0.,0.,.019,.013),(.06,-.008,.023,.016),(.22,-.014,.019,.014),(.46,.005,.016,.012),(.68,.025,.019,.014),(.755,.025,.018,.014)]
for z,x,rx,ry in rings:
    for i in range(sides):
        a=2*math.pi*i/sides; verts.append((x+rx*math.cos(a),ry*math.sin(a),z))
faces.append(tuple(reversed(range(sides))))
for j in range(len(rings)-1):
    for i in range(sides):
        n=(i+1)%sides; faces.append((j*sides+i,j*sides+n,(j+1)*sides+n,(j+1)*sides+i))
faces.append(tuple(range((len(rings)-1)*sides,len(rings)*sides)))
def custom(name,verts,faces,bevel=0):
    mesh=bpy.data.meshes.new(name); mesh.from_pydata(verts,[],faces); mesh.update()
    obj=bpy.data.objects.new(name,mesh); bpy.context.collection.objects.link(obj)
    bpy.ops.object.select_all(action='DESELECT'); obj.select_set(True); bpy.context.view_layer.objects.active=obj
    if bevel:
        mod=obj.modifiers.new('Edge bevel','BEVEL'); mod.width=bevel; mod.segments=2
        bpy.ops.object.modifier_apply(modifier=mod.name)
    return obj
handle.append(custom('Handle',verts,faces,.002))
export(handle,'SM_Axe_Handle',(.34,.17,.065))
# Counter-clockwise X/Z profile, two thin cheeks and closed edges.
profile=[(-.14,.62),(-.105,.635),(-.035,.67),(.07,.675),(.07,.748),(-.025,.755),(-.13,.79),(-.15,.755)]
n=len(profile)
verts=[(x,y,z) for y in (-.018,.018) for x,z in profile]
faces=[tuple(range(n)),tuple(reversed(range(n,2*n)))]+[(i,i+n,(i+1)%n+n,(i+1)%n) for i in range(n)]
export([custom('Head',verts,faces,.003)],'SM_Axe_Head',(.20,.23,.25))

main=[]
box(main,(-.032,-.022,0),(.032,.022,.018),.0015)
export(main,'SM_Matches_Box',(.68,.49,.24))
label=[]
box(label,(-.03,-.020,.018),(.03,.020,.019),.0004)
box(label,(-.028,-.023,.003),(.028,-.022,.015),.0003)
box(label,(-.028,.022,.003),(.028,.023,.015),.0003)
export(label,'SM_Matches_Label',(.46,.075,.035))

crate=[]
# Small plank crate, closed top with a real flat supporting surface.
box(crate,(-.22,-.18,0),(.22,.18,.34),.006)
for x in (-.17,.17):
    box(crate,(x-.027,-.19,.015),(x+.027,.19,.35),.004)
for i in range(4):
    y=-.18+i*.09
    box(crate,(-.22,y,.35),(.22,y+.087,.38),.003)
export(crate,'SM_Items_Crate',(.30,.16,.07))
(OUT/'blender.ok').write_text('ItemsV0\n',encoding='utf-8')
print('ITEMS V0 OK')
