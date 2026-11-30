"""Awakening fictional FPS rifle: three visual FBX assets, no functional mechanism."""
from pathlib import Path
import math
import bpy
import bmesh
from mathutils import Vector

OUT = Path(__file__).resolve().parents[2] / 'Saved' / 'Automation' / 'RifleV0'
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

# Stylized game mesh only; solid simplified shapes, no working mechanism.
body=[box('Receiver',(5,0,15),(34,6.8,9),.9),
      box('Upper silhouette',(8,0,20),(36,6.2,4.5),.6),
      box('Fore end',(35,0,17),(29,7.8,7.6),1.1),
      box('Front silhouette',(55,0,18),(17,3.8,3.8),.65),
      box('Muzzle cap',(64,0,18),(5,5.5,5.5),.7),
      box('Stock beam',(-22,0,16),(24,4.4,5.0),.6),
      box('Stock cheek',(-25,0,19),(16,6.4,4.4),.8),
      box('Stock end',(-34,0,14),(5,7.0,16),.8),
      box('Grip',(0,0,6),(6.8,5.3,12),.65,angle=13),
      box('Guard silhouette',(7,0,9),(9,3.6,2.1),.45),
      box('Magazine silhouette',(16,0,5),(8,5.8,15),.8,angle=-12),
      box('Magazine heel',(17.5,0,-2),(8.8,6.3,2.1),.45),
      box('Top strip',(11,0,23),(35,4.4,1.8),.3),
      box('Rear sight block',(-5,0,25),(4,4,3),.4),
      box('Front sight block',(44,0,23),(3,3.2,4.2),.4)]
for side in (-1,1):
    for i in range(5):
        body.append(box('Decorative fore-end rib',(24+i*4,side*3.8,17),(1.5,.7,4.2),.2))
    for i in range(4):
        body.append(box('Magazine rib',(15.5,side*2.9,0+i*3),(5.8,.55,.7),.15,angle=-12))
export('SM_Rifle_Frame',body,(.15,.18,.19))
# Small animated exterior panel, separate from the main visual mesh.
export('SM_Rifle_Slide',[box('Accent panel',(8,3.5,17),(11,.9,3.6),.35),box('Accent tab',(3,4.1,18),(3.2,1.7,1.6),.25)],(.29,.32,.34))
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
# Support hand wraps around the underside of the fore-end; all visual only.
hand.extend([segment('Support sleeve',(-22,-22,-23),(24,-8,8),10.8,10.8),
             segment('Support cuff',(21,-9,6),(28,-4,10),10.9,10.9),
             ellipsoid('Support palm',(31,-1,11),(10,7,6))])
for x in (27.5,30,32.5,35):
    hand.extend([segment('Support finger',(x,1,10),(x,4.8,13),2.3,2.2),
                 segment('Support finger tip',(x,4.8,13),(x,3.9,17),2.0,2.0)])
hand.append(segment('Support thumb',(27,-4,12),(34,-4,17),2.6,2.3))
export('SM_Rifle_Hand',hand,(.10,.12,.12))


(OUT/'blender.ok').write_text('RifleV0\n',encoding='utf-8')
print('RIFLE V0 OK')
