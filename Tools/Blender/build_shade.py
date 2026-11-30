"""Procedural Shade V1 (meters). Blender background; no external assets."""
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

    def drape(self, specs, n=64, hem=0., phase=0., folds=.10):
        # Coherent vertical folds rather than independent noisy cross-sections.
        rings=[]
        for k,(x,y,z,rx,ry) in enumerate(specs):
            ring=[]
            t=k/max(1,len(specs)-1)
            for j in range(n):
                a=math.tau*j/n
                fold=1+folds*(.65*math.cos(7*a+phase+.55*t)+.35*math.cos(13*a-phase-.4*t))
                rag=hem*(1-t)**4*(.46+.34*math.cos(5*a+phase)+.20*math.sin(11*a-phase))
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
# Front remains -X. All meshes share the original ground-level pivot.
# Long, layered cloth: broad lower silhouette, natural waist and rounded shoulders.
robe.drape([(.12,0,.12,.29,.41),(.11,0,.22,.30,.43),(.08,0,.39,.28,.40),
            (.055,0,.60,.25,.34),(.03,0,.83,.215,.285),(.015,0,1.04,.20,.255),
            (.01,0,1.23,.22,.29),(.025,0,1.39,.255,.355),(.045,0,1.49,.235,.345),
            (.06,0,1.56,.19,.27),(.065,0,1.63,.13,.16)],hem=.23,phase=.7,folds=.15)
# A shoulder mantle overlaps the upper robe and ends in a scalloped edge.
robe.drape([(.035,0,1.16,.255,.36),(.04,0,1.29,.28,.39),(.045,0,1.41,.275,.375),
            (.055,0,1.51,.235,.315),(.06,0,1.61,.145,.17)],hem=.18,phase=2.2,folds=.10)
for sign in (-1,1):
    # Sleeves hang from the shoulder, tapering and curling inward below the elbow.
    # The slight asymmetry keeps the character from looking manufactured.
    shift=.035 if sign==1 else 0.
    robe.drape([(-.105,sign*.365,.49+shift,.09,.095),(-.10,sign*.40,.63+shift,.135,.13),
                (-.055,sign*.425,.80+shift,.165,.15),(.005,sign*.43,1.02,.17,.155),
                (.025,sign*.405,1.20,.175,.165),(.04,sign*.345,1.38,.175,.18),
                (.055,sign*.27,1.49,.15,.16)],n=48,hem=.20,phase=sign*1.3,folds=.13)
# A continuous pointed hood shell, with the outer cloth flowing back from the brow.
# The return path forms a recessed lining, not a separate toroidal lip.
hood=[]
for x,z,ry,rz,point,brow in [
    (.31,1.78,.035,.07,.02,.0),(.25,1.82,.13,.21,.07,.01),
    (.15,1.83,.205,.27,.095,.035),(.035,1.81,.245,.28,.095,.065),
    (-.10,1.79,.235,.275,.085,.10),(-.205,1.78,.205,.245,.068,.115),
    (-.222,1.78,.185,.225,.062,.105),(-.185,1.78,.172,.205,.055,.07),
    (-.095,1.79,.155,.19,.035,.035),(.045,1.80,.085,.10,.01,.0),
    (.12,1.80,.025,.035,0.,0.)]:
    ring=[]
    for j in range(64):
        a=math.tau*j/64
        c,v=math.cos(a),math.sin(a)
        top=max(0.,v)
        # Narrow the crown to a pointed gothic arch; project a brow over the void.
        y=ry*c*(1-.24*top**2)*(1+.025*math.cos(7*a))
        ring.append((x-brow*top**2+.025*min(0.,v),y,z+rz*v+point*top**5))
    hood.append(ring)
robe.rings(hood)
face=Mesh('SM_Shade_Face')
# Shadow volume hidden well inside the opening; no visible skin or nose.
face.rings([[(x,ry*math.cos(a),1.79+rz*math.sin(a)) for a in [math.tau*j/48 for j in range(48)]]
            for x,ry,rz in [(.045,.035,.055),(-.065,.155,.193),(-.105,.151,.18),(-.135,.09,.12),(-.145,.015,.025)]])
eyes=Mesh('SM_Shade_Eyes')
for sign in (-1,1):
    # Narrow tapered luminous slits with slightly raised outer corners.
    rings=[]
    for x,ry,rz in [(-.128,.024,.006),(-.153,.034,.009),(-.164,.022,.005)]:
        ring=[]
        for j in range(32):
            a=math.tau*j/32; c,v=math.cos(a),math.sin(a)
            ring.append((x,sign*.063+ry*c,1.83+rz*v*(.55+.45*abs(v))+sign*.18*ry*c))
        rings.append(ring)
    eyes.rings(rings)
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
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'ShadeV1.blend'))
(OUT/'blender.ok').write_text('SHADE V1\n',encoding='utf-8')
print('SHADE BLENDER OK:',OUT)
