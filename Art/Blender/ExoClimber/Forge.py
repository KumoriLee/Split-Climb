import bpy, math
from math import sin, cos, pi
from mathutils import Vector as V, Matrix as M
from pathlib import Path
root=Path(__file__).resolve().parent
work=root.parents[2]/'SplitClimb/Saved/Exo'
bpy.ops.wm.read_factory_settings(use_empty=True)
sc=bpy.context.scene
sc.unit_settings.system='METRIC'
sc.unit_settings.scale_length=.01
bpy.context.preferences.filepaths.save_version=0
work.mkdir(parents=True,exist_ok=True)
if (root/'ExoClimber.blend').exists():
    with bpy.data.libraries.load(str(root/'ExoClimber.blend')) as (source,target):
        target.objects=['root']
    sc.collection.objects.link(target.objects[0])
else:
    bpy.ops.import_scene.fbx(filepath=str(work/'Body.fbx'),use_anim=False)
rig=next(o for o in sc.objects if o.type=='ARMATURE')
rig.parent=None
for obj in list(sc.objects):
    if obj!=rig:bpy.data.objects.remove(obj,do_unlink=True)
def joint(key):return rig.data.bones[key].head_local.copy()
X,Y,Z=V((1,0,0)),V((0,1,0)),V((0,0,1))
palette=dict(skin='D9946A',lip='AB5842',shade='B8694B',ink='2C1920',tooth='FFF2D7',iris='5F3825',
    rubber='191C25',carbon='343740',cloth='42444A',strap='453831',edge='785D48',bag='637080',
    iron='394450',plate='63717E',steel='ADBAC0',dark='222831',brass='CF8F43',red='EC7133',blue='2AD7E5',
    L='FFD000',R='FFD000')
def col(k):
    return tuple((int(palette[k][i:i+2],16)/255)**2.2 for i in (0,2,4))+(1,)
slots=['M_ExoSurface','M_ExoMetal','M_ExoBeacon_L','M_ExoBeacon_R']
mats=[]
for i,name in enumerate(slots):
    mat=bpy.data.materials.new(name)
    mat.use_nodes=True
    nt=mat.node_tree
    p=nt.nodes.get('Principled BSDF')
    p.inputs['Roughness'].default_value=[.51,.32,.22,.22][i]
    p.inputs['Metallic'].default_value=.72 if i==1 else 0
    v=nt.nodes.new('ShaderNodeVertexColor')
    v.layer_name='Paint'
    v.location=(-500,270)
    nt.links.new(v.outputs[0],p.inputs['Base Color'])
    if i>=2:
        p.inputs['Emission Color'].default_value=col('L')
        p.inputs['Emission Strength'].default_value=2.15
    mats.append(mat)
verts,faces,colors,smooth,weights=[],[],[],[],[]
bone='spine_05'
def use(b):
    global bone
    bone=b
def add(v,f,k,sm=True):
    n=len(verts)
    verts.extend(v)
    weights.extend([bone]*len(v))
    faces.extend(tuple(n+j for j in t) for t in f)
    colors.extend([k]*len(f))
    smooth.extend([sm]*len(f))
def power(x,a):return math.copysign(abs(x)**a,x)
def loft(rows,k,n=24,p=1,mat=None,at=(0,0,0),sm=True):
    pts=[]
    for x,y,z,rx,ry in rows:
        for j in range(n):
            a=j*pi*2/n
            t=V((x+rx*power(cos(a),p),y+ry*power(sin(a),p),z))
            pts.append(V(at)+(mat@t if mat else t))
    faces=[tuple(reversed(range(n))),tuple(range(len(pts)-n,len(pts)))]
    for i in range(len(rows)-1):
        for j in range(n):
            a=i*n+j;b=i*n+(j+1)%n
            faces.append((a,b,b+n,a+n))
    add(pts,faces,k,sm)
def frame(z,ref=Y):
    z=V(z).normalized()
    if abs(z.dot(ref))>.97:ref=X
    x=ref.cross(z).normalized()
    return M((x,z.cross(x),z)).transposed()
def ell(c,r,k,axis=Z,p=1,n=18,m=12,rot=None):
    rows=[]
    for i in range(m+1):
        a=(i/m-.5)*2.99
        rows.append((0,0,r[2]*power(sin(a),p),r[0]*cos(a)**p,r[1]*cos(a)**p))
    loft(rows,k,n,p,rot if rot else frame(axis),c)
def barrel(a,b,profile,k,n=20,sm=True,ratio=1,ref=Y):
    d=V(b)-V(a)
    loft([(0,0,t*d.length,r,r*ratio) for t,r in profile],k,n,1,frame(d,ref),a,sm)
def rod(a,b,r,k,r2=None,n=14,bevel=.13):
    h=(V(a)-V(b)).length
    r2=r2 or r
    q=min(.32,r*bevel/max(h,.001))
    barrel(a,b,[(0,r*(1-bevel)),(q,r),(1-q,r2),(1,r2*(1-bevel))],k,n)
def path(points,r,k,n=10):
    for a,b in zip(points,points[1:]):rod(a,b,r,k,n=n,bevel=0)
    for a in points[1:-1]:ell(a,(r,r,r),k,n=n,m=6)
def box(c,d,k,rot=None,be=.18):
    x,y,z=[i/2 for i in d]
    b=min(x,y,z)*be
    pts=[];fs=[]
    for h,e in [(-z,b*.6),(-z+b,0),(z-b,0),(z,b*.6)]:
        for a,t in [(x-b,y-e),(-x+b,y-e),(-x+e,y-b),(-x+e,-y+b),(-x+b,-y+e),(x-b,-y+e),(x-e,-y+b),(x-e,y-b)]:
            v=V((a,t,h));pts.append(V(c)+(rot@v if rot else v))
    for i in range(3):
        for j in range(8):
            a=i*8+j;t=i*8+(j+1)%8
            fs.append((a,t,t+8,a+8))
    add(pts,fs+[tuple(range(7,-1,-1)),tuple(range(24,32))],k,False)
def band(a,b,w,h,k,ref=Y):
    d=V(b)-V(a)
    box((V(a)+V(b))/2,(w,h,d.length+.25),k,frame(d,ref))
def bolt(c,ax,r=.63):
    c=V(c);a=V(ax).normalized()
    rod(c-a*.3,c+a*.23,r,'dark',n=10)
    rod(c+a*.2,c+a*.48,r*.75,'steel',n=6)
def disc(c,ax,layers):
    c=V(c);ax=V(ax).normalized()
    for r,h,k in layers:
        rod(c-ax*.22,c+ax*h,r,k,n=28)
        c+=ax*h
    return c
def interp(z,arr):
    if z<=arr[0][0]:return {arr[0][1]:1}
    for (a,u),(b,v) in zip(arr,arr[1:]):
        if z<=b:
            f=(z-a)/(b-a)
            return {u:1-f,v:f}
    return {arr[-1][1]:1}
def spine(v):
    return interp(v.z,[(94,'pelvis'),(99,'spine_01'),(104,'spine_02'),(112,'spine_03'),(123,'spine_04'),(135,'spine_05'),(146,'spine_05'),(152,'neck_01'),(156,'neck_02'),(160,'head')])
use(spine)
loft([(0,y,z,w,d) for z,y,w,d in [(91,1,14,10),(99,1,15,10.7),(104,1,14,10),(111,1,14.7,10.7),(117,1,18,11.3),(125,2,22.5,13.5),(133,2.8,25,14.6),(138,3.6,23.5,13.8),(142,4,20,11.7),(145,4,14.2,10),(148,4,9,8),(154,3,7.8,7.8),(161,3,7,7)]],'skin',40,.88)
for s in [-1,1]:
    ell((s*10.35,-8.7,132),(10.6,5.7,7.9),'skin',(-.19*s,.18,1),.8,28)
    ell((s*12.2,9.2,130),(9.7,6.9,15.3),'skin',(s*.36,.12,1),.88)
    ell((s*9,5,143),(7.8,8.6,12),'skin',(s*.9,0,-.45))
    for z,w,y in [(120.4,6,-9.8),(113.8,5.3,-8.9),(107.6,4.6,-8.4)]:
        ell((s*(w-.12),y,z),(w,2.18,4.25),'skin',(s*.14,0,1),.8)
    ell((s*13.1,-14.16,129.9),(1.15,.22,.68),'shade')
    ell((s*12.7,-4.8,116.3),(3.4,3.4,9),'skin',(s*.36,0,1))
    ell((s*5.4,-2.6,148),(1.44,1.44,9),'skin',(s*.34,.17,1))
ell((0,-10.6,106.7),(.55,.34,.9),'shade')
use('head')
loft([(0,y,z,w,d) for z,y,w,d in [(150.2,-4.5,3.9,4.2),(151,-3.7,6.25,6.2),(153,-2.1,7.65,7.6),(157,-.8,8.25,8.5),(160,.1,8.74,9.5),(163,.6,8.63,10),(166,1,9,10.65),(169.5,1.6,8.72,10.4),(172,1.7,7.65,9.3),(174,1.9,5.65,7.2),(175.3,1.9,3.38,4.45),(175.8,2,.85,1.2)]],'skin',40,.82)
ell((0,-8.3,153.4),(5.4,2.36,3.6),'skin',p=.7)
for s in [-1,1]:
    ell((s*8.63,.33,159.9),(1.67,2.02,3.25),'skin',(s*.16,0,1))
    ell((s*9.24,-1.05,160),(.83,.72,1.85),'shade')
    ell((s*4.75,-6.87,158.65),(3.33,2,2.64),'skin')
    ell((s*3.41,-9,161.95),(2.35,.66,1.32),'ink',(s*-.2,0,1),.86)
    ell((s*3.41,-9.21,161.86),(2.16,.64,1.06),'tooth',(s*-.2,0,1),.86)
    ell((s*3.03,-9.8,161.9),(.88,.29,.98),'iris')
    ell((s*3.02,-10.05,161.9),(.53,.16,.71),'ink')
    ell((s*2.8,-10.22,162.25),(.19,.075,.21),'tooth',n=10,m=6)
    path([(s*.63,-9.57,162.96),(s*2.23,-9.88,163.38),(s*5.15,-9.04,164.56),(s*7,-7.43,164.03)],.74,'ink')
    ell((s*1.28,-10,159.75),(.94,.85,.68),'shade')
    ell((s*1.02,-10.76,159.42),(.48,.29,.24),'ink')
ell((0,-9.45,161),(1.25,1.25,2.42),'skin',axis=(0,.32,1))
ell((0,-10.76,160.02),(1.63,1.44,1.07),'skin',p=.76)
def smile(z,w,h,y,k):
    pts=[]
    for i in range(17):
        t=i/8-1
        for a in [-1,1]:
            pts.append(V((w*t,y+1.69*t*t,z+1.02*t*t+.48*t+a*h*(1-t*t+.06))))
    add(pts,[(i,i+2,i+3,i+1) for i in range(0,32,2)],k)
smile(156.43,5.65,1.50,-10.86,'ink')
smile(156.63,5.13,.96,-10.96,'tooth')

use('pelvis')
loft([(0,1,z,w,d) for z,w,d in [(79,17,10),(84,19.2,13.6),(92,18.1,13.4),(99,16,11.4)]],'cloth',32,.79)
for z,h,w,d,k in [(98,6,17.2,12.8,'rubber'),(98,4.5,17.7,13,'strap'),(95.9,.55,17.78,13.1,'edge'),(100.1,.5,17.8,13.1,'edge')]:
    loft([(0,1,z+t*h,w,d) for t in [-.5,.5]],k,40,.84)
for t in range(12):
    a=t*pi/6
    box((17.35*cos(a),1+12.85*sin(a),98),(2,2.5,6.35),'rubber',M.Rotation(a,3,'Z'))
box((0,-12.95,98),(8,2,5.2),'steel')
box((0,-14,98),(6,.65,3.6),'dark')
box((0,-14.5,98),(3.7,.6,2.1),'brass')
box((0,14.1,98),(10,3,6),'iron')
use(spine)
for s in [-1,1]:
    t=[(s*x,y,z) for x,y,z in [(18,14,124),(21,10,124),(23.7,3,124),(22,-6,124),(18.2,-11.9,125),(17.8,-13.7,134),(16,-11.5,140),(14,-6,145.6),(14,2,147),(14,10,146.5),(14,15,141),(14,17.4,130),(18,14,124)]]
    for i,(a,b) in enumerate(zip(t,t[1:])):
        ref=V((s,0,0)) if i<4 or i==11 else Y
        if 6<=i<=9:ref=Z
        band(a,b,4.8,1.8,'rubber',ref)
        band(a,b,3.64,2.1,'strap',ref)
    box((s*17.4,-14.28,136),(5.8,2.1,5.4),'steel')
    box((s*17.4,-15.39,136),(4.35,.58,3.95),'rubber')
    band((s*17,-14.55,136),(0,-14.82,136),2.8,1.36,'strap')
    band((s*16,16.2,125),(s*3,18.05,130),4.6,1.65,'strap')
    band((s*4,18.55,141),(s*25,14.4,141),3.1,2.2,'dark')
    rod((s*4,19.4,141),(s*25,15,141),1.14,'steel')
    for z,x,y in [(140,7,19.5),(126,7,18)]:
        band((s*2,19,z-2),(s*x,19,z),5.3,2.2,'plate')
        bolt((s*x,20.12,z),Y,.99)
box((0,-15.68,136),(6.2,1.82,3.45),'iron')
for s in [-1,1]:bolt((s*1.63,-16.55,136),-Y,.46)
rod((0,15.7,120),(0,14.2,99),1.84,'dark')
rod((0,17.2,121),(0,14.5,102),1.13,'steel')
for z,y,w,h in [(139,18.85,10,10),(130.4,18.42,8.6,7.2),(123.7,17,7.5,6),(118,15.2,5.7,4.7),(103,14.7,6.2,4)]:
    box((0,y-.9,z),(w+1.38,4,h+1),'dark',be=.45)
    box((0,y+1,z),(w,2.6,h),'plate',be=.44)
    for s in [-1,1]:bolt((s*(w/2-1.52),y+2.27,z),Y,.72)
    for j in [-1,0,1]:box((0,y+2.36,z+j*.95),(1.94,.4,.43),'dark')
for s,suffix in [(1,'_l'),(-1,'_r')]:
    q=X*s
    def j(k):return joint(k+suffix)
    hip,knee,ankle=j('thigh'),j('calf'),j('foot')
    use('thigh'+suffix)
    loft([(s*x,y,z,w,d) for x,y,z,w,d in [(11,2,48,5.25,6),(11,2,56,6.5,7.15),(10,1,68,7.53,8.3),(9.6,1,82,8.1,9.23)]],'skin')
    loft([(s*x,1,z,w,d) for x,z,w,d in [(10.5,62,8.4,9.54),(10.5,64,8.9,10),(10,72,9.3,10.84),(9.4,83,10,12.2),(9.3,90,9.3,11.6)]],'cloth',24,.8)
    for z,w,d,h,k in [(63,9.12,10.23,1.46,'carbon'),(79.5,10.21,12.54,4.6,'rubber'),(79.5,10.4,12.74,3.3,'strap')]:
        loft([(s*10,1,z+t*h,w,d) for t in [-.5,.5]],k,28,.8)
    for f in [-1,1]:
        band((s*4,1+f*13,96),(s*13,1+f*12,79),3.35,1.35,'rubber')
        band((s*4,1+f*13.4,96),(s*13,1+f*12.4,79),2.5,1.4,'strap')
        box((s*12,1+f*12.7,80),(5,2.13,4.3),'plate')
        box((s*12,1+f*13.9,80),(3,.6,2),'rubber')
    use('pelvis')
    for f in [-1,1]:
        path([(s*x,f*y+1,z) for x,y,z in [(14,10,97),(18.8,10,95),(20.9,10,87),(20.1,10,84),(17,10,84),(15.4,10,87),(17.3,10,94)]],.58,'steel')
        rod((s*20.45,f*10+1,89),(s*19.21,f*10+1,93),.98,'brass')
    if s==-1:
        loft([(-14,13,z,w,d) for z,w,d in [(79,3.3,3.1),(81,6,5),(87,6.63,5.35),(92,5.4,4.5)]],'bag')
        rod((-14,13,91),(-14,13,93),6.17,'carbon')
        rod((-14,13,93),(-14,13,93.2),4.69,'rubber')
        box((-14,18.45,86),(5,1,3),'rubber')
        box((-14,19,86),(3,.3,.79),'red')
    use('calf'+suffix)
    ell(knee-Y*3,(4.7,4.5,5.76),'skin')
    loft([(s*x,y,z,w,d) for x,y,z,w,d in [(13,4,6,3.4,3.8),(13,4,13,3.6,4.4),(12.8,4,23,4.4,5.1),(12.7,4.8,33,6.31,7.33),(12,4.4,38,6.52,7),(11,2,46,5,5.7),(11,2,51,5.53,6.12)]],'skin')
    use('foot'+suffix)
    for z,h,w,d,k in [(2,3,6.8,13.8,'rubber'),(3.9,1,6.92,13.9,'edge')]:
        loft([(s*14.5,-3.5,z+t*h,w,d) for t in [-.5,.5]],k,26,.76)
    ell((s*14.3,-3,5.4),(6.84,13.35,4.15),'edge',p=.79)
    ell((s*13,3.55,7.5),(5.98,6.63,5.42),'carbon',p=.78)
    ell((s*15.2,-12,4.3),(6.52,6.04,2.87),'rubber',p=.76)
    for y in [-6,-2]:
        box((s*14.2,y,9),(10.8,2.3,1.65),'rubber')
        box((s*18.4,y,9.8),(2,2.5,.92),'brass')
    A,E,W=j('upperarm'),j('lowerarm'),j('hand')
    up=(E-A).normalized();lo=(W-E).normalized()
    ext=(q-up*up.dot(q)).normalized()
    use('upperarm'+suffix)
    barrel(A-up*3,E+up*3,[(0,7),(.17,10.23),(.36,9.42),(.57,9.63),(.72,8.75),(.9,6.64),(1,5.2)],'skin',28)
    ell(A+up*3,(10.2,11.6,12.37),'skin',up)
    ell(A+up*16-Y*5.7,(6.9,5.85,10.4),'skin',up)
    ell(A+up*15+Y*5,(6.69,5.3,11.8),'skin',up)
    for d,w,r,k in [(13,5,11.73,'rubber'),(13,3.7,11.93,'strap')]:
        barrel(A+up*(d-w/2),A+up*(d+w/2),[(0,r*.94),(.1,r),(.9,r),(1,r*.94)],k,26,ratio=1.035)
    box(A+up*13-Y*12.18,(5.67,1.5,4.3),'plate',frame(up))
    box(A+up*13-Y*13,(3.8,.54,2.58),'strap',frame(up))
    cap=A+ext*8.1+up*2
    accent='red' if s==1 else 'blue'
    end=disc(cap,ext,[(10.28,2,'rubber'),(9.82,2.46,'plate'),(8.51,.65,'steel'),(7.74,.61,'iron'),(5.97,.54,'dark'),(5.61,.39,suffix[-1].upper()),(4.14,.32,'dark'),(3.7,.22,'plate')])
    for f in [-1,1]:
        bolt(cap+Y*f*9.28+ext*2,Y*f,1.45)
        for n in [-1,1]:bolt(end+up*4.52*f+Y*4.52*n-ext*.84,ext,.66)
    def mark(x,y):return end+Y*x+up*y+ext*.12
    if s==-1:
        path([mark(-1.2,2.2),mark(-1.2,-2.2),mark(.7,-2.2),mark(1.44,-1.6),mark(1.44,-.45),mark(.8,.1),mark(-1.1,.1)],.44,accent)
        rod(mark(.07,.1),mark(1.74,2.2),.5,accent)
    else:
        for t in [-1,1]:rod(mark(t-.55,1.9),mark(t+.55,-1.9),.59,accent)
    c=E+ext*7.88
    for f in [-1,1]:
        start=cap+ext*3.54+Y*f*5.6+up*6
        stop=c+Y*f*4.2
        rod(start,stop,1.32,'steel')
        rod(start.lerp(stop,.15),start.lerp(stop,.74),2.18,'iron')
        for t in [.15,.67]:rod(start.lerp(stop,t),start.lerp(stop,t+.074),2.31,'plate')
    ell(E,(6.9,7.49,7.38),'rubber')
    disc(c-ext*3.3,ext,[(6.54,3,'dark'),(6,1,'steel'),(5.34,1.6,'iron'),(3.56,.7,'plate'),(2.87,.6,'dark'),(1.87,.74,'steel')])
    for i in range(8):
        a=i*pi/4
        bolt(c+ext*2.2+4.43*(Y*sin(a)+up*cos(a)),ext,.53)
    use('lowerarm'+suffix)
    lamp=suffix[-1].upper()
    outward=(q-lo*q.dot(lo)).normalized()
    back=(Y-lo*lo.y).normalized()
    tube=(outward*.22+back).normalized()
    side=lo.cross(tube).normalized()
    def f(t):return E.lerp(W,t)
    barrel(f(.025),f(1.045),[(0,6.7),(.105,9.1),(.17,10.1),(.48,9.68),(.8,8.22),(1,7.18)],'iron',24)
    for a,b,r,k in [(.08,.2,10.42,'plate'),(.21,.26,10.25,'dark'),(.65,.71,9.77,'dark'),(.70,.79,11.41,'plate'),(.77,.82,11.82,'dark'),(.81,.986,11.59,lamp),(.98,1.036,11.8,'dark'),(1.03,1.095,11.19,'plate')]:
        rod(f(a),f(b),r,k,n=32,bevel=.055)
    for i in range(8):
        a=i*pi/4
        ax=tube*cos(a)+side*sin(a)
        if i:
            band(f(.15)+ax*9.8,f(.7)+ax*8.55,5.98,1.47,'plate' if i%2 else 'iron',ax)
            for t in [.23,.61]:bolt(f(t)+ax*(11.33-t*2.8),ax,.65)
    def rail(t):return f(t)+tube*(10.12-t*1.63)
    rod(rail(.17),rail(.69),3.8,'dark')
    rod(rail(.2),rail(.66),4.38,lamp,n=24)
    for t in [.16,.64]:rod(rail(t),rail(t+.065),5.06,'plate')
    for t in [.32,.51]:rod(rail(t),rail(t+.012),4.52,'iron',n=20)
    for a in [-1.05,1.05]:
        off=4.57*(tube*cos(a)+side*sin(a))
        rod(rail(.18)+off,rail(.68)+off,.55,'steel')
    for srad in [-1,1]:
        ax=side*srad
        def strip(t):return f(t)+ax*(10.67-t*2)
        rod(strip(.235),strip(.64),2.36,'dark')
        rod(strip(.28),strip(.595),2.58,lamp,n=16)
        for t in [.22,.585]:rod(strip(t),strip(t+.058),2.97,'plate')
        for sign in [-1,1]:
            off=2.47*tube*sign
            rod(strip(.25)+off,strip(.61)+off,.44,'steel')
    use('hand'+suffix)
    middle=j('middle_01');index=j('index_01');pinky=j('pinky_01')
    ds=(middle-W).normalized()
    normal=(index-pinky).cross(ds).normalized()*s
    if normal.dot(q)<0:normal=-normal
    center=W.lerp(middle,.71)
    palm=frame(ds,normal)
    ell(center,(6.65,4.38,7.72),'rubber',p=.66,rot=palm)
    box(center+normal*3.15,(12.52,4.22,12.05),'plate',palm,.52)
    disc(center+normal*5.1,normal,[(4.75,.61,'dark'),(4.04,.58,'steel'),(3.64,.56,'iron'),(3.13,.52,lamp)])
    for name in ['pinky','ring','middle','index','thumb']:
        for i in range(1,4):
            use(name+'_0'+str(i)+suffix)
            a=j(name+'_0'+str(i))
            b=j(name+'_0'+str(i+1)) if i<3 else a+(a-j(name+'_02')).normalized()*2.66
            a=W+(a-W)*1.22
            b=W+(b-W)*1.22
            r=1.89 if name=='thumb' else 1.47
            ell(a,(r,r,r),'dark',n=12,m=7)
            rod(a.lerp(b,.12),a.lerp(b,.96),r*1.03,'plate' if i!=3 else 'iron',r*.9,n=9)
            if i==3:ell(b,(r*.85,r*.85,r*.85),'rubber',n=10,m=6)

mesh=bpy.data.meshes.new('SK_ExoClimber')
mesh.from_pydata(verts,[],faces)
mesh.update()
obj=bpy.data.objects.new(mesh.name,mesh)
sc.collection.objects.link(obj)
for m in mats:mesh.materials.append(m)
paint=mesh.color_attributes.new(name='Paint',type='BYTE_COLOR',domain='CORNER')
for poly,k,sm in zip(mesh.polygons,colors,smooth):
    poly.use_smooth=sm
    poly.material_index=2 if k=='L' else 3 if k=='R' else int(k in ['iron','plate','steel','dark','brass'])
    c=col(k)
    for idx in poly.loop_indices:paint.data[idx].color=c
mesh.uv_layers.new(name='UVMap')
for poly in mesh.polygons:
    basis=frame(poly.normal).transposed()
    for index in poly.loop_indices:
        t=basis@verts[mesh.loops[index].vertex_index]
        mesh.uv_layers.active.data[index].uv=(.5+t.x/400,.5+t.y/400)
groups={}
for i,(v,b) in enumerate(zip(verts,weights)):
    wg=b(v) if callable(b) else {b:1}
    for key,w in wg.items():
        if key not in groups:
            assert key in rig.data.bones,key
            groups[key]=obj.vertex_groups.new(name=key)
        if w>.00001:groups[key].add([i],w,'REPLACE')
obj.parent=rig
obj.modifiers.new('Bind','ARMATURE').object=rig
rig.hide_render=True
rig.data.display_type='STICK'
bpy.ops.object.select_all(action='DESELECT')
obj.select_set(True)
rig.select_set(True)
bpy.context.view_layer.objects.active=obj
print('EXO_MESH',len(verts),len(mesh.loop_triangles),len(groups),obj.dimensions,flush=True)
bpy.ops.export_scene.fbx(filepath=str(root/'SK_ExoClimber.fbx'),use_selection=True,axis_forward='-Y',axis_up='Z',apply_unit_scale=True,apply_scale_options='FBX_SCALE_UNITS',use_mesh_modifiers=False,add_leaf_bones=False,bake_anim=False,mesh_smooth_type='FACE',colors_type='SRGB')
bpy.ops.object.select_all(action='DESELECT')
rig.hide_set(True)
def look(obj,target):
    obj.rotation_euler=(V(target)-obj.location).to_track_quat('-Z','Y').to_euler()
def area(pos,power,size,color):
    light=bpy.data.lights.new('Softbox','AREA')
    light.energy=power
    light.shape='DISK'
    light.size=size
    light.color=color
    o=bpy.data.objects.new('Softbox',light)
    sc.collection.objects.link(o)
    o.location=pos
    look(o,(0,0,109))
area((-145,-188,275),950000,149,(1,.83,.68))
area((153,-110,172),580000,120,(.68,.81,1))
area((90,145,234),1180000,105,(1,.92,.8))
area((-144,120,156),500000,137,(.6,.78,1))
sc.world=bpy.data.worlds.new('Slate')
sc.world.use_nodes=True
sc.world.node_tree.nodes.get('Background').inputs[0].default_value=(.22,.27,.34,1)
cam=bpy.data.objects.new('Turntable',bpy.data.cameras.new('Orthographic'))
sc.collection.objects.link(cam)
cam.data.type='ORTHO'
cam.data.ortho_scale=199
cam.data.clip_end=2000
sc.camera=cam
cam.location=(110,-494,146)
look(cam,(0,0,91))
sc.render.engine='CYCLES'
sc.cycles.samples=5
sc.cycles.use_denoising=True
sc.render.resolution_x=800
sc.render.resolution_y=960
sc.view_settings.view_transform='AgX'
sc.view_settings.look='AgX - Medium High Contrast'
for a in bpy.context.screen.areas:
    if a.type=='VIEW_3D':
        a.spaces.active.region_3d.view_perspective='CAMERA'
        a.spaces.active.overlay.show_overlays=False
        a.spaces.active.shading.color_type='VERTEX'
bpy.ops.wm.save_as_mainfile(filepath=str(root/'ExoClimber.blend'))
for key,loc in [('Front',(64,-500,131)),('Back',(-85,500,136))]:
    cam.location=loc
    look(cam,(0,0,89))
    sc.render.filepath=str(work/(key+'.png'))
    bpy.ops.render.render(write_still=True)
