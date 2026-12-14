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

slab(3,14,[(-27,-13),(-21,17),(-9,22),(21,20),(27,9),(25,-16),(8,-22),(-16,-20)],'Crack')
for y,z,w,h in [(-16,11,17,17),(7,10,26,16),(22,5,8,10),(-13,-8,23,17),(13,-10,22,16)]:
    slab(-4,random.uniform(11,16),[(y+i*w,z+j*h) for i,j in [(-.54,-.26),(-.47,.49),(.37,.55),(.5,.16),(.42,-.46),(-.28,-.52)]],random.choice(['Brick','Ocher','Rust']))
finish('Fault','Hold',1)
slab(9,18,[(-27,-13),(-23,13),(-12,21),(16,20),(27,9),(24,-16),(5,-22),(-20,-20)],'Slate')
finish('Knuckle','Hold',2.4)
for i in range(4):
    a=i*pi/2
    link((0,0,0),(0,145*cos(a),145*sin(a)),6,'Wood',8)
    for s in (-1,1):
        link((-2,14*cos(a),14*sin(a)),(-2,139*cos(a+s*.32),139*sin(a+s*.32)),1.7,'Brass')
for i in range(32):
    a=i*pi/16
    y,z=139*cos(a),139*sin(a)
    link((-5,0,0),(-5,y,z),.85,'Steel',6)
    link((-8,y,z),(7,y,z),3.3,'Brass',8)
for x,r,g,m in [(0,139,5,'Iron'),(-4,129,1.3,'Brass'),(0,22,4,'Brass'),(-8,138,1,'Oak')]: hoop(x,0,0,r,g,m)
link((-13,0,0),(16,0,0),17,'Iron',16)
link((-17,0,0),(-12,0,0),9,'Brass',8)
for i in (-1,1):
    slab(-12,2,[(i*y,i*z) for y,z in [(-19,32),(5,32),(5,26),(21,35),(5,44),(5,38),(-19,38)]],'Gold')
finish('HaulWheel',bevel=0)
link((0,0,0),(130,0,0),13,'Iron')
for i in (-1,1):
    link((33,0,0),(38,i*90,-156),10,'Wood',6)
    link((30,0,0),(33,i*89,-156),4,'Rust',6)
box(38,0,-159,37,200,10,'Iron')
finish('Headstock')
link((0,-34,0),(0,34,0),5.5,'Gold',12)
for i in (-1,1):
    link((0,i*29,0),(0,i*34,0),7,'Brass')
    link((3,i*29,0),(11,i*23,-18),2,'Iron')
box(10,0,-17,15,48,6,'Wood')
box(1,0,-17,3,47,3,'Rust')
finish('Gondola','Hold')
link((0,0,0),(24,0,0),9,'Steel',6)
link((-5,0,0),(1,0,0),5,'Brass')
hoop(-9,0,-8,13,3.5,'Cyan',22)
slab(-7,1,[(-10,-18),(-13,-26),(-36,-36),(-32,-28),(-41,-26)],'Cyan')
finish('Eye',bevel=0)
for i in range(11):
    a,b=i*pi/11+.007,(i+1)*pi/11-.007
    slab(0,74,[(r*cos(t),125+r*sin(t)) for r,t in [(87,a),(126,a),(126,b),(87,b)]],['Granite','Ash','Slate'][i%3])
for s in (-1,1):
    for i in range(4): box(0,s*106,15+i*31,79,40,30,['Ash','Granite'][i%2])
    box(0,s*106,125,87,54,10,'Ash')
finish('Keystone',bevel=2)
for y in range(-200,200,20):
    box(0,y+10,-3,154,19.6,6,random.choice(['Wood','Oak','Granite']))
    for x in (-66,66): link((x,y+10,0),(x,y+10,.6),1.4,'Iron',6)
for x in (-61,61): box(x,0,-12,12,400,16,'Wood')
for y in (-170,0,170):
    box(0,y,-18,150,13,14,'Iron')
    link((-60,y,-18),(71,y,-100),8,'Wood',6)
finish('Trestle','Platform')
box(0,0,0,165,400,16,'Ice')
for x in (-77,77):
    box(x,0,10,8,400,14,'Ice')
    box(x,0,18,8,400,2,'Wet')
for i in range(12): box(random.uniform(-65,65),random.uniform(-90,90),8.2,random.uniform(.7,3),random.uniform(60,188),.25,'Wet')
for y in range(-195,200,65): box(-82,y,2,3,6,27,'Steel')
finish('Spillway','Wall',.12)
for i in range(9):
    hoop(0,0,-i*26,8,2.1,'Iron' if i%2 else 'Brass',14,2)
    link((0,0,-i*26-18),(0,0,-i*26-8),2,'Iron')
finish('Chain',bevel=0)
for k in ['Cyan','Gold']:
    link((0,0,0),(0,0,169),2,'Steel')
    link((0,0,166),(0,0,172),4,'Brass')
    for j in range(9):
        def flag(i,t):return (sin(i*.9)*6,2+i*8,160+4*sin(i*.8)-i*.8-37*t)
        solid([flag(j,0),flag(j+1,0),flag(j+1,1),flag(j,1)],[(0,1,2,3)],k)
    finish(k+'Pennant',bevel=0)
for i in (-1,1):
    link((0,i*105,0),(0,i*76,418),11,'Rust',6)
    for j in range(3):
        z=60+j*138
        if (j+i)%2:
            box(0,i*49,z,88,91,116,'Oak')
            for d in (-1,1):
                box(-46,i*49+d*42,z,8,8,118,'Wood')
                box(-46,i*49,z+d*53,8,86,8,'Wood')
            link((-48,i*49-40,z-51),(-48,i*49+40,z+51),6,'Wood',4)
        else:
            link((0,i*46,z-54),(0,i*46,z+54),40,'Pale' if j else 'Red',18)
            for h in (-50,-26,26,50): link((0,i*46,z+h),(0,i*46,z+h+5),42,'Steel')
            link((0,i*46,z-15),(0,i*46,z+15),41,'Ash',18)
    for z in (0,131,269,408):box(0,0,z,116,202,9,'Iron')
finish('Scrapyard',bevel=1)
box(0,0,80,178,490,116,'Coach')
box(0,53,147,179,382,58,'Coach')
box(0,53,179,188,389,14,'Snow')
for i in range(8): box(-91,-105+i*46,147,5,39,45,'Glass')
for z in (65,82,110):box(-91,12,z,5,457,7,'Iron')
for y in (-155,157):
    link((-100,y,39),(99,y,39),40,'Iron',20)
    link((-104,y,39),(-99,y,39),23,'Steel',16)
    link((-106,y,39),(-104,y,39),11,'Brass',8)
box(0,-246,63,135,9,52,'Iron')
for z in range(48,88,8):box(0,-252,z,105,4,3,'Steel')
for x in (-70,70):link((x,-253,85),(x,-243,85),12,'Light')
box(0,-248,31,192,16,12,'Steel')
finish('LastBus',bevel=1.4)
for i in range(7):
    z=i*37
    link((0,0,z),(0,0,z+120),95-i*11,'Pine' if i%2 else 'Glass',9,2,i)
link((0,0,-94),(0,0,180),11,'Wood',8,5)
finish('Fir',bevel=0)
for s in (1,-1):
    for i in range(4):
        box(0,s*32,7+i*13,45,62,12,'Brick')
link((0,0,54),(0,0,143),12,'Iron')
link((0,0,136),(0,0,199),28,'Light',12)
for i in range(6):
    a=i*pi/3
    link((26*cos(a),26*sin(a),136),(26*cos(a),26*sin(a),199),3,'Brass')
link((0,0,199),(0,0,236),45,'Rust',8,3)
finish('Beacon')
(root/'Manifest.json').write_text(json.dumps(dict(palette=palette,meshes=catalog),indent=2))
bpy.ops.wm.save_as_mainfile(filepath=str(root/'Foundry.blend'))
print('FOUNDRY_OK',len(catalog))
