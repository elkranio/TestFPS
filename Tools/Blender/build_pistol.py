"""Awakening fictional FPS sidearm: four visual FBX assets, no functional mechanism."""
from pathlib import Path
import math
import bpy
import bmesh
from mathutils import Vector

OUT = Path(__file__).resolve().parents[2] / 'Saved' / 'Automation' / 'PistolV0'
OUT.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.system = 'METRIC'
bpy.context.scene.unit_settings.scale_length = 1.0

# Visual-only dimensions in centimeters; convert to Blender meters.
def v(p): return Vector(p)*.01

def box(name, p, size, bevel=.4, angle=0.):
    bpy.ops.mesh.primitive_cube_add(size=1, location=v(p))
    obj=bpy.context.object; obj.name=name; obj.dimensions=v(size)
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    if bevel:
        mod=obj.modifiers.new('Edge chamfer','BEVEL'); mod.width=bevel*.01; mod.segments=2
        bpy.ops.object.modifier_apply(modifier=mod.name)
    obj.rotation_euler.y=math.radians(angle)
    return obj

def ellipsoid(name,p,size):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=12,ring_count=8,location=v(p))
    obj=bpy.context.object; obj.name=name; obj.scale=v(size)*.5
    return obj

def segment(name,a,b,width,depth):
    a,b=v(a),v(b); delta=b-a
    obj=ellipsoid(name,tuple((a+b)*50),(width,depth,delta.length*100+width*.45))
    obj.rotation_euler=delta.to_track_quat('Z','Y').to_euler()
    return obj

def tube(name,x0,x1,z,outer,inner):
    verts=[]; faces=[]; count=12
    for x,r in ((x0,outer),(x1,outer),(x1,inner),(x0,inner)):
        for i in range(count):
            a=math.tau*i/count; verts.append(tuple(v((x,math.cos(a)*r,z+math.sin(a)*r))))
    for k in range(4):
        for i in range(count):
            j=(i+1)%count; m=(k+1)%4
            faces.append((k*count+i,k*count+j,m*count+j,m*count+i))
    data=bpy.data.meshes.new(name); data.from_pydata(verts,[],faces); data.update()
    obj=bpy.data.objects.new(name,data); bpy.context.collection.objects.link(obj)
    return obj

def export(name,parts,color):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in parts: obj.select_set(True)
    bpy.context.view_layer.objects.active=parts[0]
    bpy.ops.object.join(); obj=bpy.context.object; obj.name=name
    bpy.context.scene.cursor.location=(0,0,0)
    bpy.ops.object.origin_set(type='ORIGIN_CURSOR')
    bpy.ops.object.transform_apply(location=False,rotation=True,scale=True)
    bm=bmesh.new(); bm.from_mesh(obj.data)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces)); bm.to_mesh(obj.data); bm.free()
    mat=bpy.data.materials.new(name+'_Preview'); mat.diffuse_color=(*color,1.)
    obj.data.materials.clear(); obj.data.materials.append(mat)
    for poly in obj.data.polygons: poly.material_index=0
    bpy.ops.export_scene.fbx(filepath=str(OUT/(name+'.fbx')),use_selection=True,object_types={'MESH'},
        axis_forward='-Y',axis_up='Z',apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',
        add_leaf_bones=False,mesh_smooth_type='FACE')
    obj.select_set(False)

# Fictional blocky frame, angled grip, open stylized trigger guard and texture ribs.
body=[box('Frame',(9,0,12),(25,4.9,4.8),.7),
      box('Grip',(0,0,5.6),(6.5,5.1,11.1),.8,angle=12),
      box('Grip heel',(-.8,0,.65),(7.5,5.6,1.3),.35),
      box('Guard front',(11.2,0,8.2),(1.4,3.3,6.7),.35,angle=-10),
      box('Guard bottom',(7.9,0,5.7),(7.7,3.3,1.2),.35),
      box('Trigger silhouette',(6.1,0,9.1),(1.4,1.5,3.6),.35,angle=-20),
      box('Dust cover',(17.5,0,10.7),(9.5,5.1,2),.35)]
for side in (-1,1):
    for i in range(4):
        body.append(box('Grip inset',(-.1,side*2.55,2.5+1.8*i),(5.2,.55,.65),.18,angle=12))
export('SM_Pistol_Frame',body,(.11,.14,.17))
# Separate moving upper shell. Raised silhouettes provide recognizable sights.
slide=[box('Upper shell',(9,0,16),(25,5.5,5.0),.85),
       box('Upper shoulder',(10,0,18),(20,4.3,1.7),.55),
       tube('Visual muzzle',20.8,24.0,16.1,1.75,.9),
       box('Front sight',(19.2,0,19.4),(2.3,.95,1.8),.18)]
for side in (-1,1):
    slide.append(box('Rear sight',(-1.4,side*1.35,19.2),(2,1.0,1.7),.2))
    for i in range(5):
        slide.append(box('Slide rib',(-1.8+i*1.4,side*2.72,16.1),(.65,.6,3.2),.12,angle=-12))
export('SM_Pistol_Slide',slide,(.23,.28,.33))

# Fixed right-hand grip pose; cuff and forearm taper into the bottom-right edge.
hand=[segment('Sleeve',(-31,10,-24),(-8,2,-2),10.5,10.8),
      segment('Cuff',(-11,3,-5),(-6,1,0),11.2,11.2),
      ellipsoid('Palm',(-3.0,1.7,5.2),(8.6,6.4,10.2)),
      ellipsoid('Knuckles',(3.2,2.8,5.4),(5.2,3.0,8.2))]
for z in (2.2,4.3,6.4):
    hand.extend([segment('Finger proximal',(3.0,2.8,z),(4.8,1.0,z),2.2,2.1),
                 segment('Finger distal',(4.8,1.0,z),(3.6,-2.4,z),2.0,1.9)])
hand.extend([segment('Index proximal',(0.8,3.5,9.0),(6.6,3.1,9.2),2.25,2.0),
             segment('Index distal',(6.6,3.1,9.2),(9.0,1.1,9.1),1.85,1.8),
             segment('Thumb base',(-3.1,-.6,7.8),(-.9,-3.4,9.6),2.6,2.5),
             segment('Thumb tip',(-.9,-3.4,9.6),(3.5,-3.2,10.7),2.1,2.0)])
export('SM_Pistol_Hand',hand,(.10,.12,.12))

# Stylized short-lived starburst, centered at the authored muzzle position in UE.
flash=[ellipsoid('Core',(2,0,0),(8,5,5))]
for end in [(11,0,0),(4,8,1),(4,-8,-1),(4,1,8),(4,-1,-8),(7,4,5),(7,-4,-5)]:
    flash.append(segment('Ray',(1,0,0),end,2.1,2.1))
export('SM_Pistol_Flash',flash,(1.,.63,.15))
(OUT/'blender.ok').write_text('PistolV0\n',encoding='utf-8')
print('PISTOL V0 OK')
