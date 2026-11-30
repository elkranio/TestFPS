"""Procedural Shade V0 (meters). Blender background; no external assets."""
import math
import random
import struct
import zlib
from pathlib import Path
import bpy
import numpy as np

OUT = Path(__file__).resolve().parents[2] / 'Saved' / 'Automation' / 'ShadeV0'
OUT.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.system = 'METRIC'
bpy.context.scene.unit_settings.scale_length = 1.0
rng = random.Random(219)

class Mesh:
    def __init__(self, name):
        self.name = name
        self.vertices, self.faces = [], []

    def rings(self, rings, close_first=True, close_last=True):
        n = len(rings[0]); start = len(self.vertices)
        self.vertices.extend(v for ring in rings for v in ring)
        for i in range(len(rings)-1):
            for j in range(n):
                a = start+i*n+j; b = start+i*n+(j+1)%n
                self.faces.append((a,b,b+n,a+n))
        if close_first: self.faces.append(tuple(start+j for j in reversed(range(n))))
        if close_last: self.faces.append(tuple(start+(len(rings)-1)*n+j for j in range(n)))

    def elliptical(self, specs, n=32, hem=False):
        rings=[]
        for k,(x,y,z,rx,ry) in enumerate(specs):
            ring=[]
            for j in range(n):
                a=math.tau*j/n
                fold=1+.09*math.cos(5*a+k*.35)+.045*math.cos(9*a-k*.7)
                rag=(.18*(.5+.5*math.sin(7*a+1))+.09*rng.random()) if hem and k==0 else 0
                ring.append((x+rx*math.cos(a)*fold,y+ry*math.sin(a)*fold,z+rag))
            rings.append(ring)
        self.rings(rings)

    def export(self):
        mesh=bpy.data.meshes.new(self.name)
        mesh.from_pydata(self.vertices,[],self.faces); mesh.update()
        obj=bpy.data.objects.new(self.name,mesh); bpy.context.collection.objects.link(obj)
        bpy.ops.object.select_all(action='DESELECT'); obj.select_set(True); bpy.context.view_layer.objects.active=obj
        # Correct outward normals for all closed volumes, including hood lining.
        bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT'); bpy.ops.mesh.normals_make_consistent(inside=False); bpy.ops.object.mode_set(mode='OBJECT')
        for p in mesh.polygons: p.use_smooth=True
        bpy.ops.export_scene.fbx(filepath=str(OUT/(self.name+'.fbx')),use_selection=True,
            object_types={'MESH'},axis_forward='-Y',axis_up='Z',apply_unit_scale=True,
            apply_scale_options='FBX_SCALE_UNITS',add_leaf_bones=False,mesh_smooth_type='FACE')

robe=Mesh('SM_Shade_Robe')
# Front is -X. Narrow waist, draped shoulders and irregular floating hem.
robe.elliptical([(.10,0,.20,.20,.26),(.07,0,.45,.24,.35),(.03,0,.83,.22,.30),
                 (0,0,1.18,.20,.25),(.02,0,1.43,.23,.34),(.04,0,1.55,.20,.32),(.04,0,1.68,.13,.15)],hem=True)
for sign in (-1,1):
    robe.elliptical([(-.10,sign*.38,.73,.10,.095),(-.03,sign*.40,.91,.15,.14),
                     (.01,sign*.39,1.22,.16,.16),(.03,sign*.30,1.48,.18,.19)],n=24,hem=True)
# Hood: thick shell around an oval face opening, receding into a dark cavity.
hood=[]
for x,z,ry,rz in [(.23,1.79,.07,.12),(.18,1.80,.22,.29),(-.03,1.80,.26,.31),
                   (-.24,1.80,.205,.255),(-.255,1.80,.145,.19),(-.17,1.80,.145,.19),(.08,1.80,.05,.07)]:
    hood.append([(x-.035*math.sin(a),ry*math.cos(a),z+rz*math.sin(a)) for a in [math.tau*j/40 for j in range(40)]])
robe.rings(hood)
face=Mesh('SM_Shade_Face')
# Recessed oval mask; front faces outward from inside the hood.
face.rings([[(x,ry*math.cos(a),1.80+rz*math.sin(a)) for a in [math.tau*j/40 for j in range(40)]]
            for x,ry,rz in [(-.09,.04,.05),(-.18,.14,.18),(-.195,.13,.17),(-.205,.02,.03)]])
eyes=Mesh('SM_Shade_Eyes')
for sign in (-1,1):
    eyes.rings([[(x,sign*.063+ry*math.cos(a),1.82+rz*math.sin(a)+sign*.10*ry*math.cos(a))
                 for a in [math.tau*j/24 for j in range(24)]]
                for x,ry,rz in [(-.205,.027,.009),(-.22,.033,.011),(-.228,.020,.006)]])
for group in (robe,face,eyes): group.export()
# Soft grayscale smoke mask, generated (not a downloaded image).
n=256
x,y=np.meshgrid(np.linspace(-1,1,n),np.linspace(-1,1,n))
r=np.sqrt(x*x+y*y)
noise=(.60+.19*np.sin(8*x+3*np.sin(7*y))+.12*np.cos(13*y-4*x)+.09*np.sin(21*x+19*y))
mask=np.clip((1-r)**2*noise*2.1,0,1); mask[r>=1]=0
rgb=np.repeat((mask*255).astype(np.uint8)[:,:,None],3,axis=2)
def chunk(tag,data): return struct.pack('>I',len(data))+tag+data+struct.pack('>I',zlib.crc32(tag+data)&0xffffffff)
raw=b''.join(b'\0'+row.tobytes() for row in rgb)
(OUT/'T_Shade_Smoke.png').write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',n,n,8,2,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b''))
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'ShadeV0.blend'))
(OUT/'blender.ok').write_text('SHADE V0\n',encoding='utf-8')
print('SHADE BLENDER OK:',OUT)
