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

def pipe(points,r,mat,sides=8,closed=False):
    path=[V(p) for p in points]
    pts=[]
    polys=[]
    for i,p in enumerate(path):
        nxt=path[(i+1)%len(path)] if closed else path[min(i+1,len(path)-1)]
        prev=path[i-1] if closed or i else p
        n=(nxt-prev).normalized()
        side=n.cross(V((1,0,0))).normalized()
        back=side.cross(n).normalized()
        pts.extend(p+r*(cos(j*2*pi/sides)*side+sin(j*2*pi/sides)*back) for j in range(sides))
        if i or closed:
            a=((i-1)%len(path))*sides
            b=i*sides
            polys.extend((a+j,a+(j+1)%sides,b+(j+1)%sides,b+j) for j in range(sides))
    if not closed:
        polys.extend([range(sides),range(len(pts)-sides,len(pts))])
    solid(pts,polys,mat)

def height(y):
    t=max(0,min(1,(abs(y)-111)/125))
    val=math.tan(math.radians(36))*(min(abs(y),111)+125*(t-t**3+.5*t**4))
    return val if y>=0 else -val

def chute_point(x,y,z):
    return (x,y,height(y)+z)

def sweep(profile,mat):
    ys=list(range(-240,241,6))
    n=len(profile)
    pts=[chute_point(x,y,z) for y in ys for x,z in profile]
    end=len(pts)-n
    faces=[list(range(n)),list(range(end,end+n))]
    for i in range(0,end,n):
        for j in range(n):
            k=(j+1)%n
            faces.append((i+j,i+k,i+n+k,i+n+j))
    solid(pts,faces,mat)

sweep([(-70,11),(-68,4),(-56,-4),(-33,-9),(0,-11),(33,-9),(56,-4),(68,4),(70,11),
       (65,13),(60,8),(50,3),(31,0),(0,-1),(-31,0),(-50,3),(-60,8),(-65,13)],'Ice')
for side in (-1,1):
    sweep([(side*x,z) for x,z in [(67,-5),(71,3),(72,25),(66,26),(62,8),(54,1)]],'Ice')
    sweep([(side*x,z) for x,z in [(71,2),(72,7),(72.6,11),(71.8,11)]],'Shade')
    pipe([chute_point(side*69,y,26) for y in range(-240,241,5)],3.0,'Steel',10)
    pipe([chute_point(side*72,y,18) for y in range(-240,241,5)],1.35,'Wet',8)
for t in range(21):
    x=random.uniform(-51,51)
    y=random.uniform(-230,160)
    z=-.7+max(0,abs(x)-25)*.156
    pipe([chute_point(x,s,z) for s in range(round(y),min(239,round(y+random.uniform(25,101))),5)],random.uniform(.18,.6),'Wet',5)
for y in [-237,-150,-52,52,176,237]:
    z=height(y)
    box(0,y,z-11,145,7,7,'Iron')
    for side in (-1,1):
        box(side*72,y,z+5,5,7,40,'Iron')
        bolt(side*74,y,z+16,2.6)
        bolt(side*74,y,z-6,2.6)
for y in [-224,224]:
    z=height(y)
    box(67,y,z-22,286,25,17,'Wood')
    box(-70,y,z-22,18,29,19,'Iron')
    bolt(-80,y,z-22,4.5)
    beam((-58,y,z-29),(194,y,z-152),17,14,'Wood')
    box(185,y,z-82,32,35,180,'Iron')
    box(90,y,z-83,12,17,111,'Rust')
for y in [-150,176]:
    z=height(y)
    box(68,y,z+10,14,19,46,'Iron')
    link((59,y,z+33),(77,y,z+33),10,'Brass')
    bolt(59,y,z+33,4)
finish('Flume',bevel=0)

def chain(x,y,low,high):
    n=round((high-low)/19)
    step=(high-low)/n
    for i in range(n):
        z=low+(i+.5)*step
        theta=math.radians(12 if i%2 else -78)
        ring=[]
        for j in range(20):
            t=2*pi*j/20
            ring.append((x+5.7*sin(theta)*cos(t),y+5.7*cos(theta)*cos(t),z+(step*.5+2.45)*sin(t)))
        pipe(ring,1.65,'Iron' if i%4 else 'Steel',7,True)
    box(x,y,high+17,46,30,30,'Iron')
    box(x-24,y,high+17,5,18,34,'Rust')
    for dz in [9,25]:bolt(x-27,y,high+dz,3.4)
    link((x-13,y,high),(x+13,y,high),6,'Brass')
    link((x-13,y,low),(x+13,y,low),6,'Brass')
    for dx in [-10,10]:
        box(x+dx,y,high+6,5,10,20,'Iron')
        box(x+dx,y,low-6,5,10,20,'Iron')

for y,top in [(-150,1433),(176,1493)]:
    chain(68,y,height(y)+44,top-780-18)
    box(42,y,top-780,83,41,18,'Iron')
    box(5,y,top-780,8,30,29,'Rust')
    for dy in [-8,8]:bolt(0,y+dy,top-780)
for y,z in [(665,1160),(800,1130),(930,1095)]:
    box(20,y-760,z-780,78,21,13,'Iron')
    box(41,y-760,z-780,8,28,37,'Rust')
beam((47,-162,395),(47,198,305),12,10,'Iron')
for y in [-150,176]:
    z=395-(y+162)*.25
    box(59,y,z,40,20,23,'Rust')
    bolt(38,y,z)
finish('SuspensionRig',bevel=0)

for i in range(32):
    y=(i-15.5)*23
    box(0,y,0,244,22.3,10,random.choice(['Wood','Oak','Granite']))
    for x in [-104,104]:
        link((x,y,4),(x,y,6),2.4,'Iron',7)
for x in [-97,97]:
    box(x,0,-15,23,741,26,'Iron')
    box(x,0,-5,31,741,4,'Steel')
    box(x,0,-28,31,741,4,'Rust')
    for i in range(-4,5):
        y=i*82
        box(x-11,y,-16,8,19,23,'Rust')
        for z in [-21,-11]:bolt(x-16,y,z,3)
for y in [-249,248]:
    box(0,y,-37,266,24,16,'Wood')
    box(-123,y,-37,12,33,22,'Iron')
    bolt(-130,y,-37,5)
for i in range(5):
    y=-310+i*155
    box(103,y,43,12,12,99,'Rust')
    box(103,y,8,18,18,19,'Iron')
    if i<4:
        box(103,y+77.5,86,12,155,8,'Iron')
        box(103,y+77.5,48,9,155,6,'Steel')
finish('TrestleRoad',bevel=.55)
for y in [-243,243]:
    chain(0,y,16,365)
    box(0,y,8,46,24,25,'Iron')
    bolt(-24,y,8,5)
    box(0,y,380,46,24,22,'Iron')
for y in [-335,335]:
    beam((0,y,0),(0,y*.59,-88),18,15,'Wood')
    box(0,y,0,46,32,29,'Rust')
    bolt(-25,y,0,5)
    box(0,y*.59,-88,25,23,19,'Iron')
    bolt(-14,y*.59,-88,4)
box(0,0,-88,18,408,14,'Iron')
for i in [-1,1]:
    beam((0,i*194,-88),(0,i*77,0),14,12,'Rust')
    box(0,i*77,0,28,24,26,'Iron')
    bolt(-15,i*77,0,4)
finish('Cradle',bevel=0)
box(16,0,0,55,14,18,'Iron')
box(39,0,10,10,14,27,'Rust')
box(39,0,23,18,16,9,'Iron')
bolt(-11,0,0,4)
link((-20,0,-7),(-14,0,-7),19,'Iron',24)
link((-22,0,-7),(-19,0,-7),14,'Brass',24)
link((-23,0,-7),(-22,0,-7),10,'Shade',24)
bolt(-23,0,-7,5)
for side in [-1,1]:
    beam((1,side*6,0),(21,side*14,26+side*10),6,7,'Steel')
finish('Latch',bevel=.3)
for x in [33,51]:
    path=[(x,y,z+21) for y,z in [(-106,-80),(0,0),(110,65),(240,125),(380,180),(530,225),(674,267),(764,297)]]
    pipe(path,2.6,'Iron',10)
    for _,y,z in path[1:-1]:
        link((x,y,z),(x,y,z-22),3,'Rust',8)
        link((8,y,z-20),(x,y,z-20),5,'Steel',8)
for y,z in [(0,0),(110,65),(240,125),(380,180),(530,225)]:
    box(39,y,z+20,31,11,10,'Rust')
    bolt(23,y,z+20,3)
for y,z in [(-106,-59),(764,318)]:
    box(90,y,z,132,26,19,'Wood')
    box(31,y,z,22,30,21,'Iron')
    bolt(19,y,z,5)
finish('Carrier',bevel=0)
for j in range(9):
    x=-253+57*j
    y=0
    while y<1599:
        length=min(random.uniform(59,115),1600-y)
        if 0<1600-y-length<42:length=1600-y
        h=random.uniform(4.2,5.6)
        box(x,y+length/2,-h/2+random.uniform(-.4,.35),55.8,length-1.3,h,random.choice(['Granite','Slate','Granite','Ash']))
        y+=length
finish('Apron',bevel=1.3)
for i in range(21):
    y=-200+i*20
    front=17 if 60<y<130 else -161
    back=59
    box((front+back)/2,y,-2,back-front,19.5,6,['Oak','Wood','Granite','Wood'][i%4])
    for x in [front+7,back-7]:link((x,y,1),(x,y,2),1.7,'Iron',8)
for x in [38,50]:
    box(x,0,-13,12,420,15,'Wood')
for y,width in [(-70,280),(170,80)]:
    box(-139,y,-14,16,width,16,'Wood')
    box(-139,y,-9,17,width,3,'Iron')
for y in [-182,-58,55,162,197]:
    box(-36,y,-13,247,14,15,'Iron')
    bolt(-160,y,-13,4)
    beam((-126,y,-17),(100,y,-85),14,13,'Wood')
for y,z in [(90,-20),(180,-75),(280,-140)]:
    end=18 if y<140 else 71 if y<250 else 105
    box(51,y,z+end*.5,12,13,end,'Iron')
    box(52,y,z+6,26,22,23,'Rust')
    link((10,y,z),(52,y,z),6,'Steel')
    bolt(38,y,z+9)
beam((55,168,-40),(55,278,-118),11,12,'Wood')
finish('SummitLanding',bevel=.5)
(root/'Rigging.json').write_text(json.dumps(dict(meshes=catalog),indent=2))
bpy.ops.wm.save_as_mainfile(filepath=str(root/'Rigging.blend'))
print('RIGGING_OK',len(catalog))
