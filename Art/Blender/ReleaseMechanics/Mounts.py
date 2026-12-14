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

def hoop(x,y,z,r,g,mat,n=48,ratio=1):
    pts=[(x,y+r*cos(2*pi*i/n),z+ratio*r*sin(2*pi*i/n)) for i in range(n)]
    for a,b in zip(pts,pts[1:]+pts[:1]): link(a,b,g,mat,7)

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


def block(x,depth,w,h,clip,mat):
    slab(x,depth,[(-w+clip,-h),(w-clip,-h),(w,-h+clip),(w,h-clip),(w-clip,h),(-w+clip,h),(-w,h-clip),(-w,-h+clip)],mat)

def plate(x,w,h):
    block(x,7,w,h,2.1,'Rust')
    block(x-3.6,1.1,7.6,7.6,1.25,'Brass')
    for y in [-w+3,w-3]:
        for z in [-h+3,h-3]:
            link((x-4.7,y,z),(x-3.2,y,z),1.35,'Steel',6)

block(50,100,5.9,5.9,.7,'Iron')
finish('GripBeam',bevel=.18)
plate(0,11,13.5)
block(7.5,10,6.6,6.6,.65,'Iron')
block(13,3,8,8,1,'Rust')
finish('GripSeat',bevel=.38)
block(0,6,8,8,1,'Iron')
block(3,2.4,7.9,7.9,.7,'Rust')
finish('GripFerrule',bevel=.28)

link((0,-34,0),(0,34,0),5.5,'Gold',12)
for i in (-1,1):
    link((0,i*29,0),(0,i*34,0),7,'Brass')
    link((3,i*29,0),(11,i*23,-18),2,'Iron')
box(10,0,-17,15,48,6,'Wood')
box(1,0,-17,3,47,3,'Rust')
block(12,18,4.6,4.6,.5,'Iron')
block(18,6,8,8,1.6,'Rust')
link((18,0,0),(29,0,0),5,'Steel',12)
for i in (-1,1):
    link((15,i*5.4,0),(13.6,i*5.4,0),1.4,'Brass',6)
finish('MountedGondola','Hold',bevel=.38)
(root/'Mounts.json').write_text(json.dumps(dict(meshes=catalog),indent=2))
bpy.ops.wm.save_as_mainfile(filepath=str(root/'Mounts.blend'))
print('MOUNTS_OK',len(catalog))
