import bpy, bmesh, math, random, json
from mathutils import Vector as V
from math import sin, cos, pi
from pathlib import Path

root = Path(__file__).parent
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.system = 'METRIC'
bpy.context.scene.unit_settings.scale_length = .01
bpy.context.preferences.filepaths.save_version = 0
random.seed(123)
palette = dict(Slate='6E737A',Shade='404756',Ash='a19585',Granite='776655',Ocher='885036',Brick='b44b22',Crack='D97724',Iron='333840',Brass='bc8146',Steel='a0aaac',Wood='794628',Oak='ac7443',Cyan='00C2D1',Gold='F5C518',Ice='2683b0',Wet='79d4f7',Snow='ecf6ff',Pine='314d43',Pale='87a7ae',Glass='243943',Coach='d68c24',Rust='844425',Red='a33121',Rope='ccab7e',Light='ffdf95')
materials = {}
for k,v in palette.items():
    m=bpy.data.materials.new(k)
    m.diffuse_color=tuple((int(v[i:i+2],16)/255)**2.2 for i in (0,2,4))+(1,)
    materials[k]=m
verts,faces,slots,indices=[],[],[],[]
catalog={}
def solid(points, polys, mat):
    n=len(verts)
    if mat not in slots: slots.append(mat)
    verts.extend((x,-y,z) for x,y,z in points)
    for poly in polys:
        faces.append(tuple(n+i for i in poly))
        indices.append(slots.index(mat))

def link(a,b,r,mat,n=10,r2=None,phase=0):
    a,b=V(a),V(b)
    axis=(b-a).normalized()
    u=axis.orthogonal().normalized()
    v=axis.cross(u)
    ring=[u*cos(i*2*pi/n+phase)+v*sin(i*2*pi/n+phase) for i in range(n)]
    solid([a+d*r for d in ring]+[b+d*(r if r2 is None else r2) for d in ring],
          [range(n),range(n,2*n)]+[(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)], mat)

def slab(x,thick,yz,mat):
    n=len(yz)
    solid([(x+s*thick/2,y,z) for s in (-1,1) for y,z in yz],
          [range(n),range(n,2*n)]+[(i,(i+1)%n,n+(i+1)%n,n+i) for i in range(n)],mat)

def box(x,y,z,d,w,h,mat):
    slab(x,d,[(y+i*w/2,z+j*h/2) for i,j in [(-1,-1),(1,-1),(1,1),(-1,1)]],mat)

def finish(key,kind='Decoration',bevel=.6):
    name='SM_'+key
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(verts,[],faces)
    for k in slots: mesh.materials.append(materials[k])
    for poly,i in zip(mesh.polygons,indices): poly.material_index=i
    bm=bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm,faces=list(bm.faces))
    if bevel:
        bmesh.ops.bevel(bm,geom=list(bm.edges),offset=bevel,segments=2,affect='EDGES',clamp_overlap=True)
    bmesh.ops.triangulate(bm,faces=list(bm.faces))
    bm.to_mesh(mesh)
    bm.free()
    mesh.update()
    uv=mesh.uv_layers.new(name='UVMap')
    for poly in mesh.polygons:
        i=max(range(3),key=lambda k:abs(poly.normal[k]))
        for j in poly.loop_indices:
            co=mesh.vertices[mesh.loops[j].vertex_index].co
            uv.data[j].uv=(co[(i+1)%3]/100,co[(i+2)%3]/100)
    o=bpy.data.objects.new(name,mesh)
    bpy.context.collection.objects.link(o)
    bpy.context.view_layer.objects.active=o
    o.select_set(True)
    catalog[name]=dict(kind=kind,slots=slots.copy(),size=list(o.dimensions))
    bpy.ops.export_scene.fbx(filepath=str(root/(name+'.fbx')),use_selection=True,axis_forward='-Y',axis_up='Z',apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',bake_anim=False,add_leaf_bones=False,mesh_smooth_type='FACE')
    o.select_set(False)
    o.location=(0,(len(catalog)%5)*700,(len(catalog)//5)*570)
    verts.clear(); faces.clear(); slots.clear(); indices.clear()


def beam(a,b,w,h,mat):
    p,q=V(a),V(b)
    n=(q-p).normalized()
    t=V((1,0,0))
    e=n.cross(t).normalized()*h/2
    side=e.cross(n).normalized()*w/2
    solid([r+i*e+j*side for r in [p,q] for i,j in [(1,1),(1,-1),(-1,-1),(-1,1)]],
          [(0,1,2,3),(4,5,6,7)]+[(i,(i+1)%4,4+(i+1)%4,4+i) for i in range(4)],mat)

def bolt(x,y,z,size=3):
    link((x-2,y,z),(x+1,y,z),size,'Steel',6)


for y,material in [(-12.5,'Wood'),(12.5,'Oak')]:
    box(0,y,0,144,24.1,7.6,material)
    for x in (-62,62):
        link((x,y,3.6),(x,y,4.1),1.35,'Iron',8)
for x in (-70,70):
    box(x,0,-.2,6,46,8,'Iron')
    box(x,0,3.8,6,13,.65,'Brass')
    link((x-4,-25,0),(x+4,-25,0),3.5,'Rust',12)
    bolt(x-4,-25,0,2.15)
for y in (-14,14):
    box(-73,y,0,1.5,6,7,'Rust')
finish('HatchLeaf',bevel=.32)

for i in range(16):
    y=(i-7.5)*25
    box(42,y,-4,40,24.4,8,'Wood')
box(39,0,-12,13,400,9,'Iron')
box(27,0,-8,12,400,4,'Brass')
for y in (-124,124):
    box(21,y,-5,32,16,10,'Rust')
def outrigger(y):
    box(-32,y,-15,257,12,16,'Iron')
    box(-151,y,-8,17,17,17,'Rust')
    bolt(-160,y,-7,5)
    box(-119,y,-7,32,13,4,'Brass')
    beam((-129,y,-19),(103,y,-79),13,12,'Wood')
    box(99,y,-73,22,20,25,'Rust')
    box(97,y,-50,15,14,70,'Iron')
    link((-160,y,-4),(3,y,-4),3.7,'Steel')
for y in (-145,0,145):
    box(81,y,-16,113,15,14,'Iron')
    box(43,y,-16,12,19,21,'Rust')
    bolt(35,y,-16,4)
outrigger(196)
rail=(verts.copy(),faces.copy(),slots.copy(),indices.copy())
outrigger(-196)
finish('HatchFrame',bevel=.5)
verts,faces,slots,indices=rail
box(66,-196,-15,108,12,16,'Iron')
box(22,-196,-8,17,17,17,'Rust')
bolt(13,-196,-7,5)
finish('HatchSideFrame',bevel=.5)

for y,z in [(90,-20),(180,-75),(280,-140)]:
    end=18 if y<140 else 71 if y<250 else 105
    box(51,y,z+end*.5,12,13,end,'Iron')
    box(52,y,z+6,26,22,23,'Rust')
    link((10,y,z),(52,y,z),6,'Steel')
    bolt(38,y,z+9)
beam((55,168,-40),(55,278,-118),11,12,'Wood')
finish('HatchSummitBrace',bevel=.5)
(root/'Hatches.json').write_text(json.dumps(dict(meshes=catalog),indent=2))
bpy.ops.wm.save_as_mainfile(filepath=str(root/'Hatches.blend'))

import wave, struct
rate=48000
samples=[0.]*(rate//2)
for delay,amp,ratio in [(0,.85,1),(.032,.55,1.14),(.093,.22,.93)]:
    start=round(delay*rate)
    for i in range(start,len(samples)):
        t=(i-start)/rate
        body=sum(a*sin(2*pi*hz*t*ratio)*math.exp(-t*damp) for hz,a,damp in
                 [(132,.6,32),(245,.41,37),(478,.23,53),(1491,.1,18),(2312,.08,29)])
        attack=random.uniform(-.6,.6)*math.exp(-t*220)
        samples[i]+=amp*min(1,t*2900)*(body+attack)
peak=max(abs(v) for v in samples)
with wave.open(str(root/'SW_HatchLatch.wav'),'wb') as f:
    f.setparams((1,2,rate,0,'NONE','NONE'))
    f.writeframes(b''.join(struct.pack('<h',round(s*26700/peak)) for s in samples))
print('HATCHES_OK',len(catalog))
