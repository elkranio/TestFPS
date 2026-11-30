"""Generate the faceted crystal reward; the safe itself is a native assembly."""
from pathlib import Path
import math
import bpy
import bmesh

OUT = Path(__file__).resolve().parents[2] / 'Saved' / 'Automation' / 'SafeV0'
OUT.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.system = 'METRIC'
bpy.context.scene.unit_settings.scale_length = 1.0
# Origin at its bottom, 20 cm wide and 28 cm tall. Flat facets, no smooth normals.
verts = [(0.,0.,0.)]
for z,r,phase in ((.065,.10,0.),(.19,.085,.20)):
    for i in range(6):
        a = phase + i*math.tau/6
        verts.append((r*math.cos(a),r*math.sin(a),z))
verts.append((.015,-.012,.28))
faces = []
for i in range(6):
    j = (i+1)%6
    faces.extend([(0,1+j,1+i),(1+i,1+j,7+j),(1+i,7+j,7+i),(7+i,7+j,13)])
mesh = bpy.data.meshes.new('Crystal'); mesh.from_pydata(verts,[],faces); mesh.update()
bm = bmesh.new(); bm.from_mesh(mesh); bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces)); bm.to_mesh(mesh); bm.free()
obj = bpy.data.objects.new('SM_Safe_Crystal',mesh); bpy.context.collection.objects.link(obj)
bpy.context.view_layer.objects.active = obj; obj.select_set(True)
mat = bpy.data.materials.new('Crystal_Preview'); mat.diffuse_color=(.12,.52,.85,1.); obj.data.materials.append(mat)
bpy.ops.export_scene.fbx(filepath=str(OUT/'SM_Safe_Crystal.fbx'),use_selection=True,
    object_types={'MESH'},axis_forward='-Y',axis_up='Z',apply_unit_scale=True,
    apply_scale_options='FBX_SCALE_UNITS',add_leaf_bones=False,mesh_smooth_type='FACE')
(OUT/'blender.ok').write_text('SafeV0\n',encoding='utf-8')
print('SAFE V0 CRYSTAL OK')
