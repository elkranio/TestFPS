"""Low-poly pine and chopped firewood, meters, common origin at ground."""
from pathlib import Path
import math
import random
import bpy
import bmesh

OUT = Path(__file__).resolve().parents[2] / 'Saved' / 'Automation' / 'TreeV0'
OUT.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.system = 'METRIC'
bpy.context.scene.unit_settings.scale_length = 1.0
rng=random.Random(404)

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


def solid(name,verts,faces):
    mesh=bpy.data.meshes.new(name); mesh.from_pydata(verts,[],faces); mesh.update()
    bm=bmesh.new(); bm.from_mesh(mesh); bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces)); bm.to_mesh(mesh); bm.free()
    obj=bpy.data.objects.new(name,mesh); bpy.context.collection.objects.link(obj)
    return obj


def rings(name,levels,sides,phase=0.,noise=.07):
    verts=[]; faces=[]
    factors=[rng.uniform(1-noise,1+noise) for _ in range(sides)]
    for z,r in levels:
        for i in range(sides):
            a=phase+2*math.pi*i/sides
            verts.append((r*factors[i]*math.cos(a),r*factors[i]*math.sin(a),z))
    faces.append(tuple(reversed(range(sides))))
    for j in range(len(levels)-1):
        for i in range(sides):
            n=(i+1)%sides
            faces.append((j*sides+i,j*sides+n,(j+1)*sides+n,(j+1)*sides+i))
    faces.append(tuple(range((len(levels)-1)*sides,len(levels)*sides)))
    return solid(name,verts,faces)

export([rings('Trunk',[(0,.25),(.45,.23),(2.6,.17),(5.1,.045)],10)],'SM_Pine_Trunk',(.23,.12,.06))
crown=[]
for i,(bottom,r,height) in enumerate([(1.85,1.45,1.85),(2.38,1.23,1.85),(3.20,.99,1.65),(4.0,.72,1.65)]):
    crown.append(rings('Bough'+str(i),[(bottom,r*.73),(bottom+.17,r),(bottom+.55,r*.69),(bottom+height,.025)],11,phase=i*.31,noise=.16))
export(crown,'SM_Pine_Crown',(.055,.20,.075))
export([rings('Stump',[(0,.27),(.18,.25),(.40,.23)],10)],'SM_Pine_Stump',(.33,.19,.085))
# Three split logs: irregular polygonal cross-sections, separate pale cut faces.
bark=[]; ends=[]
for i,(y,z,a) in enumerate([(-.093,0.,.10),(.092,0.,-.12),(0.,.112,.05)]):
    cross=[(-.079,0),(.079,0),(.070,.085),(.015,.13),(-.060,.089)]
    length=.39 if i==1 else .42
    def pt(x,dy,dz):
        return (x*math.cos(a)-dy*math.sin(a),y+x*math.sin(a)+dy*math.cos(a),z+dz)
    n=len(cross)
    verts=[pt(x,dy,dz) for x in (-length/2,length/2) for dy,dz in cross]
    faces=[tuple(reversed(range(n))),tuple(range(n,2*n))]+[(j,(j+1)%n,(j+1)%n+n,j+n) for j in range(n)]
    bark.append(solid('Log'+str(i),verts,faces))
    for sign in (-1,1):
        # Thin closed cap placed just outside log end to avoid z-fighting.
        vs=[pt(sign*(length/2+t),dy*.96,.065+(dz-.065)*.96) for t in (.001,.003) for dy,dz in cross]
        ends.append(solid('Cut'+str(i)+str(sign),vs,faces))
export(bark,'SM_Firewood_Bundle',(.29,.15,.065))
export(ends,'SM_Firewood_Ends',(.68,.45,.23))
(OUT/'blender.ok').write_text('TreeV0\n',encoding='utf-8')
print('TREE V0 OK')
