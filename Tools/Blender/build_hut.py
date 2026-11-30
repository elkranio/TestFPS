"""Hut V1, meters. Run in Blender background. Outputs only under Saved/Automation/HutV1."""
import math
import random
import struct
import zlib
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector

OUT = Path(__file__).resolve().parents[2] / 'Saved' / 'Automation' / 'HutV1'
OUT.mkdir(parents=True, exist_ok=True)
random.seed(741)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.system = 'METRIC'
bpy.context.scene.unit_settings.scale_length = 1.0

# Tileable procedural wood. U follows grain, V crosses grain.
def png(path, data):
    h, w, channels = data.shape
    def chunk(tag, payload):
        return struct.pack('>I', len(payload)) + tag + payload + struct.pack('>I', zlib.crc32(tag + payload) & 0xffffffff)
    raw = b''.join(b'\0' + row.tobytes() for row in data)
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw)) + chunk(b'IEND', b''))


def wood_texture():
    n = 1024
    rng = np.random.default_rng(741)
    x, y = np.meshgrid(np.arange(n)/n, np.arange(n)/n)
    warp = .009*np.sin(2*np.pi*(x*2+y*3)) + .004*np.sin(2*np.pi*(x*5-y*7))
    grain = y+warp
    broad = np.sin(2*np.pi*(grain*17 + .15*np.sin(2*np.pi*x)))
    fine = np.sin(2*np.pi*grain*113) + .5*np.sin(2*np.pi*grain*247)
    cracks = np.maximum(0, np.sin(2*np.pi*grain*39 + .3*np.sin(2*np.pi*x)))**20
    cracks *= .25+.75*(.5+.5*np.sin(2*np.pi*(x*3+y*4)))
    noise = rng.normal(0, .016, (n,n))
    shade = .07*broad+.025*fine-.11*cracks+noise
    rgb = np.clip(np.array([.46,.32,.205])[None,None,:] + shade[:,:,None], 0, 1)
    png(OUT/'T_Hut_Wood_Base.png', (rgb*255).astype(np.uint8))
    rough = np.clip(.75 + shade*.5, .2, .98)
    png(OUT/'T_Hut_Wood_Rough.png', (np.repeat(rough[:,:,None],3,axis=2)*255).astype(np.uint8))
    height = .035*broad+.009*fine-.07*cracks
    dx = (np.roll(height,-1,1)-np.roll(height,1,1))*3
    dy = (np.roll(height,-1,0)-np.roll(height,1,0))*3
    normal = np.stack((-dx,-dy,np.ones_like(dx)),axis=2)
    normal /= np.linalg.norm(normal,axis=2,keepdims=True)
    png(OUT/'T_Hut_Wood_Normal.png', ((normal*.5+.5)*255).astype(np.uint8))

wood_texture()

# All mesh objects use a common zero origin for the initial placement pass.
class Mesh:
    def __init__(self, name):
        self.name = name
        self.verts, self.faces, self.uvs, self.smooth = [], [], [], []
        self.colliders = []

    def face(self, indices, uv, smooth=False):
        self.faces.append(indices); self.uvs.append(uv); self.smooth.append(smooth)

    def prism(self, a, b, section, round_log=False):
        a,b = Vector(a),Vector(b)
        axis=(b-a).normalized(); length=(b-a).length
        ref=Vector((0,0,1)) if abs(axis.z)<.95 else Vector((0,1,0))
        u=ref.cross(axis).normalized(); v=axis.cross(u).normalized()
        n=len(section); start=len(self.verts)
        ts=(0,.025,.23,.49,.74,.975,1) if round_log else (0,1)
        offset=random.random()*3
        perimeter=sum(math.dist(section[i],section[(i+1)%n]) for i in range(n))
        distances=[0]
        for i in range(n): distances.append(distances[-1]+math.dist(section[i],section[(i+1)%n]))
        for t in ts:
            for j,(p,q) in enumerate(section):
                variation=1+random.uniform(-.035,.035) if round_log else 1
                if round_log and t in (0,1): variation*=.97
                self.verts.append(tuple(a+(b-a)*t+u*p*variation+v*q*variation))
        for k in range(len(ts)-1):
            for i in range(n):
                j=(i+1)%n
                us=offset+ts[k]*length/1.8; ue=offset+ts[k+1]*length/1.8
                vs=distances[i]/.75; ve=distances[i+1]/.75
                self.face([start+k*n+i,start+k*n+j,start+(k+1)*n+j,start+(k+1)*n+i],[(us,vs),(us,ve),(ue,ve),(ue,vs)],round_log)
        for k,order in [(0,list(reversed(range(n)))),(len(ts)-1,list(range(n)))]:
            self.face([start+k*n+i for i in order],[(section[i][0]*2+.5,section[i][1]*2+.5) for i in order])

    def beam(self,a,b,w,h,chamfer=.008):
        w,h=w/2,h/2; c=min(chamfer,w*.45,h*.45)
        self.prism(a,b,[(-w+c,-h),(w-c,-h),(w,-h+c),(w,h-c),(w-c,h),(-w+c,h),(-w,h-c),(-w,-h+c)])

    def log(self,a,b,r):
        self.prism(a,b,[(r*math.cos(i*math.tau/20),r*math.sin(i*math.tau/20)) for i in range(20)],True)

    def box(self, center, size, axis=0, chamfer=.008):
        x,y,z=center; sx,sy,sz=size
        if axis==0: self.beam((x-sx/2,y,z),(x+sx/2,y,z),sy,sz,chamfer)
        elif axis==1: self.beam((x,y-sy/2,z),(x,y+sy/2,z),sx,sz,chamfer)
        else: self.beam((x,y,z-sz/2),(x,y,z+sz/2),sx,sy,chamfer)

    def collision(self,center,size,rot=(0,0,0)): self.colliders.append((center,size,rot))

    def make(self, pivot=(0,0,0)):
        p=Vector(pivot)
        mesh=bpy.data.meshes.new(self.name)
        mesh.from_pydata([tuple(Vector(v)-p) for v in self.verts],[],self.faces)
        mesh.update()
        uv=mesh.uv_layers.new(name='UVMap')
        for poly,coords,smooth in zip(mesh.polygons,self.uvs,self.smooth):
            poly.use_smooth=smooth
            for i,coord in zip(poly.loop_indices,coords): uv.data[i].uv=coord
        obj=bpy.data.objects.new(self.name,mesh); bpy.context.collection.objects.link(obj)
        return obj

    def export(self):
        # A single render mesh plus named convex boxes in each FBX.
        obj=self.make(); mat=bpy.data.materials.new(self.name+'_Preview')
        mat.diffuse_color=(.32,.18,.09,1); obj.data.materials.append(mat)
        bpy.ops.object.select_all(action='DESELECT'); obj.select_set(True)
        bpy.context.view_layer.objects.active=obj
        collision_objects=[]
        for i,(center,size,rot) in enumerate(self.colliders):
            bpy.ops.mesh.primitive_cube_add(size=1,location=center)
            hull=bpy.context.object; hull.name=f'UCX_{self.name}_{i:02d}'
            hull.dimensions=size
            hull.rotation_euler=rot
            bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
            collision_objects.append(hull)
        bpy.ops.object.select_all(action='DESELECT'); obj.select_set(True)
        for hull in collision_objects: hull.select_set(True)
        bpy.context.view_layer.objects.active=obj
        bpy.ops.export_scene.fbx(filepath=str(OUT/(self.name+'.fbx')),use_selection=True,
            object_types={'MESH'},axis_forward='-Y',axis_up='Z',apply_unit_scale=True,
            apply_scale_options='FBX_SCALE_UNITS',add_leaf_bones=False,mesh_smooth_type='FACE')
        for hull in collision_objects: bpy.data.objects.remove(hull,do_unlink=True)
        return obj

# Exterior 8 x 6 m, floor at 0.18, attic deck top at 3.20, ridge ~6.2.
# Front is -X. Layout R2: ladder at +X/+Y, clear entry and stove zone at +X/-Y.
# Hatch bounds are shared by deck, joists and ladder (meters).
HX0, HX1 = .85, 2.55
HY0, HY1 = -.05, 1.55
LX, LY = HX0+.11, (HY0+HY1)/2
STOVE_X, STOVE_Y = 1.8, -1.1
logs=Mesh('SM_Hut_Logs')
for i in range(13):
    z=.31+i*.225; r=.137+random.uniform(-.004,.004)
    # Front: 1.2m door. Side walls: one window each.
    for x in (-4,4):
        segments=[(-3.18,3.18)]
        if x==-4 and i<9: segments=[(-3.18,-.60),(.60,3.18)]
        for a,b in segments: logs.log((x,a,z),(x,b,z),r)
    for y in (-3,3):
        segments=[(-4.18,4.18)] if not 4<=i<=8 else [(-4.18,.65),(1.85,4.18)]
        for a,b in segments: logs.log((a,y,z+.055),(b,y,z+.055),r)
# Continuous bottom sill overlaps the floor and the raised side log courses.
# Do not bridge the open doorway. The sill top is .27m, floor top .18m.
for y in (-3,3):
    logs.box((0,y,.13),(8.36,.28,.28),0,.006)
    logs.collision((0,y,.13),(8.36,.28,.28))
logs.box((4,0,.13),(.28,6.36,.28),1,.006)
logs.collision((4,0,.13),(.28,6.36,.28))
for y in (-1.89,1.89):
    logs.box((-4,y,.13),(.28,2.58,.28),1,.006)
    logs.collision((-4,y,.13),(.28,2.58,.28))
# Gables, cut to roof slope; roof runs along X.
for i in range(13):
    z=3.23+i*.22; half=3.0*(1-(z-3.12)/3.12)
    if half>.12:
        for x in (-4,4):
            logs.log((x,-half,z),(x,half,z),.125)
            logs.collision((x,0,z),(.25,2*half,.22))
# Non-convex shell is represented by several simple convex hulls; door/windows remain open.
logs.collision((4,0,1.66),(.26,6.3,2.96))
for y in (-1.80,1.80): logs.collision((-4,y,1.66),(.26,2.4,2.96))
logs.collision((-4,0,2.68),(.26,1.2,.94))
for y in (-3,3):
    logs.collision((-.1-1.575,y,1.66),(4.65,.26,2.96)) # x=-4..0.65
    logs.collision((2.925,y,1.66),(2.15,.26,2.96))
    logs.collision((1.25,y,.67),(1.2,.26,.98))
    logs.collision((1.25,y,2.68),(1.2,.26,.94))
# Gables have stepped collision matching the log courses.

floor=Mesh('SM_Hut_Floors')
# Planks along X with seams and small bevels.
def deck(x0,x1,y0,y1,z,step=.235):
    count=math.ceil((y1-y0)/step); w=(y1-y0)/count
    for i in range(count): floor.box(((x0+x1)/2,y0+(i+.5)*w,z),(x1-x0,w-.003,.14),0,.004)
    floor.collision(((x0+x1)/2,(y0+y1)/2,z),(x1-x0,y1-y0,.14))
# Overlap the outer wall centerlines slightly; no visible perimeter gap.
deck(-4.04,4.04,-3.04,3.04,.11)
# Four independent strips leave the actual hatch free.
deck(-3.94,3.94,-2.94,HY0,3.13)
deck(-3.94,3.94,HY1,2.94,3.13)
deck(-3.94,HX0,HY0,HY1,3.13)
deck(HX1,3.94,HY0,HY1,3.13)

trim=Mesh('SM_Hut_Trim')
for x in (-4.16,-3.84):
    for y in (-.64,.64): trim.box((x,y,1.26),(.12,.16,2.16),2)
    trim.box((x,0,2.38),(.12,1.44,.17),1)
for y in (-3.14,-2.86,2.86,3.14):
    for x in (.60,1.90): trim.box((x,y,1.78),(.12,.12,1.25),2)
    for z in (1.17,2.37): trim.box((1.25,y,z),(1.44,.12,.13),0)
# Ceiling joists under loft; do not obstruct ladder hatch.
for x in (-3.65,-2.8,-1.7,-.6,.5,1.4,2.5,3.6):
    # Split any joist crossing the new hatch, not just its centerline.
    spans = [(-2.9,HY0),(HY1,2.9)] if x+.08>HX0 and x-.08<HX1 else [(-2.9,2.9)]
    for a,b in spans:
        trim.box((x,(a+b)/2,2.98),(.16,b-a,.19),1)
# Header along each side of the opening, outside the clear hatch footprint.
for x in (HX0-.08,HX1+.08):
    trim.box((x,(HY0+HY1)/2,2.98),(.16,HY1-HY0,.19),1)
# Small entry stoop (only 18 cm rise to floor).
for i in range(6): trim.box((-4.48,-.72+i*.288,.07),(.86,.28,.14),0)
trim.collision((-4.48,0,.07),(.86,1.72,.14))
# Rafter pairs visible from attic.
for x in (-3.9,-2.6,-1.3,0,1.3,2.6,3.9):
    for side in (-1,1): trim.beam((x,0,6.04),(x,side*3.18,2.94),.14,.18)
trim.beam((-4.4,0,6.08),(4.4,0,6.08),.19,.20)

roof=Mesh('SM_Hut_Roof')
# Individual longitudinal boards under the pitched roof, actual thickness.
for side in (-1,1):
    for i in range(39):
        x=-4.55+(i+.5)*9.10/39
        roof.beam((x,0,6.25),(x,side*3.48,2.87),9.10/39-.002,.10,.004)
    # rows of overlapping shingles, broken joints along X
    for row in range(15):
        t=row/15; t2=min(1,t+.10)
        for col in range(24):
            x=-4.55+(col+.5)*9.10/24
            zz=.055+random.uniform(-.007,.007)
            roof.beam((x,side*3.48*t,6.25-3.38*t+zz),(x,side*3.48*t2,6.25-3.38*t2+zz),9.10/24-.008,.045,.004)
roof.beam((-4.65,0,6.34),(4.65,0,6.34),.23,.11)
for side in (-1,1):
    roof.collision((0,side*1.74,4.56),(9.1,math.hypot(3.48,3.38),.15),(-side*math.atan2(3.38,3.48),0,0))

ladder=Mesh('SM_Hut_Ladder')
# Strictly vertical: X constant, rails run Z, rungs run Y.
for y in (LY-.43,LY+.43): ladder.box((LX,y,1.97),(.10,.11,3.58),2)
for i in range(11): ladder.box((LX+.05,LY,.39+i*.29),(.095,.86,.065),1)
# rails as collision only, no invisible blocker across the hatch.
for y in (LY-.43,LY+.43): ladder.collision((LX,y,1.97),(.10,.11,3.58))

# Door held open for V1; separate static mesh, pivot at common origin until interaction pass.
door=Mesh('SM_Hut_Door_Open')
for i in range(6): door.box((-4.16-(i+.5)*1.10/6,.65,1.27),(1.10/6-.003,.075,2.12),2,.004)
for z in (.63,1.84): door.box((-4.71,.60,z),(1.10,.06,.15),0)
door.collision((-4.71,.65,1.27),(1.10,.10,2.12))

metal=Mesh('SM_Hut_DoorHardware')
for z in (.65,1.86): metal.box((-4.53,.55,z),(.65,.035,.065),0,.004)
metal.box((-5.07,.55,1.26),(.09,.07,.15),2)
metal.beam((-5.07,.49,1.18),(-5.07,.49,1.34),.035,.035)

cap=Mesh('SM_Hut_ChimneyCap')
stone=Mesh('SM_Hut_Chimney')
# Relocate chimney to the opposite half, above the future stove footprint.
for i in range(6): stone.box((STOVE_X,STOVE_Y,5.05+i*.22),(.68,.60,.215),0,.006)
stone.box((STOVE_X,STOVE_Y,6.38),(.78,.70,.12),0)
# Small dark top opening modeled as a separate material mesh.
cap.box((STOVE_X,STOVE_Y,6.445),(.46,.39,.008),0,.001)

# Retain the legacy combined iron export for pre-interaction maps.
legacy=Mesh('SM_Hut_Iron')
for group in (metal,cap):
    offset=len(legacy.verts)
    legacy.verts.extend(group.verts)
    for face,uv,smooth in zip(group.faces,group.uvs,group.smooth):
        legacy.face([i+offset for i in face],uv,smooth)
for group in (logs,floor,trim,roof,ladder,door,stone,metal,cap): group.export()
legacy_obj=legacy.export()
bpy.data.objects.remove(legacy_obj,do_unlink=True)
# Native Blender file for later manual inspection; no collision helpers in preview.
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'HutV1.blend'))
(OUT/'blender.ok').write_text('HUT V1\n',encoding='utf-8')
print('HUT BLENDER OK:', OUT)
