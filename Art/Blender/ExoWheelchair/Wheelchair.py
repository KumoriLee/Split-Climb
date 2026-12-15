from pathlib import Path
import hashlib
dest=Path(__file__).resolve().parent
template=dest.parent/'ExoClimber'/'Forge.py'
src=template.read_text(encoding='utf-8-sig')
assert hashlib.sha256(src.encode('utf-8')).hexdigest()=='94b25696e1521939cd0b792042307187cf34aacca8eea060ec56a43ab681f1dc'
assert (template.parent/'ExoClimber.blend').is_file()
upper=src[:src.index('    hip,knee,ankle=')]+src[src.index('    A,E,W='):src.index('mesh=bpy.data.meshes.new')]
exec(upper.replace('root=Path(__file__).resolve().parent','root=template.parent'))
root=dest
palette.update(hide='473931',sand='D2AC71',weave='977345',alloy='C1CED3',rim='8297A5',tread='323542',case='252834',boot='805237',padding='343643',tan='A56C42',coal='151722',safety='E98929')
use(spine)
disc((0,-16.5,136),-Y,[(3.1,.9,'dark'),(2.65,.8,'alloy'),(1.9,.35,'plate'),(1.2,.35,'steel')])
bpy.context.view_layer.objects.active=rig
rig.hide_set(False)
rig.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
for s,key in [(1,'Wheel_L'),(-1,'Wheel_R')]:
    b=rig.data.edit_bones.new(key)
    b.parent=rig.data.edit_bones['pelvis']
    b.head=V((s*28.5,6,36))
    b.tail=b.head+X*s*6
bpy.ops.object.mode_set(mode='OBJECT')
def hoop(c,r,width,depth,k,n=48,m=8):
    v=[];f=[]
    for i in range(n):
        t=i*2*pi/n
        for j in range(m):
            a=j*2*pi/m
            v.append(V(c)+X*(width*sin(a))+(Y*cos(t)+Z*sin(t))*(r+depth*cos(a)))
            u=i*m+j
            w=i*m+(j+1)%m
            f.append((u,(u+m)%(n*m),(w+m)%(n*m),w))
    add(v,f,k)
def tie(a,b,w,d,ref=Y):
    band(a,b,w,d,'hide',ref)
    band(a,b,w*.78,d*1.12,'sand',ref)
def tube(a,b,r=1.45):
    a,b=V(a),V(b)
    rod(a,b,r,'iron',n=12)
    for p,q in [(a,b),(b,a)]:
        rod(p,p.lerp(q,.13),r*1.2,'rim',n=12)
def tire(s):
    c=V((28.5*s,6,36))
    h=s*X
    hoop(c,31.85,3.36,2.98,'rubber',64,12)
    hoop(c,28.45,2,1.06,'rim',56)
    hoop(c,27.45,1.14,.64,'dark')
    hoop(c+h*2.87,30.82,.24,.37,'plate',56,6)
    hoop(c+h*4.83,26,.93,.93,'steel',56)
    hoop(c+h*4.83,25.22,.56,.48,'iron')
    for i in range(40):
        t=i*pi/20
        for side in [-1,1]:
            r=t+side*.016
            p=c+(Z*cos(r)-Y*sin(r))*34.54+X*side*1.49
            box(p,(3.12,3.5,1.83),'case' if i%2 else 'tread',M.Rotation(r,3,'X')@M.Rotation(side*.26,3,'Z'),.52)
    for i in range(24):
        t=i*pi/12
        v=Y*sin(t)+Z*cos(t)
        a=t+(-1 if i%2 else 1)*.44
        rod(c+X*(1.86*(-1)**i)+(Y*sin(a)+Z*cos(a))*3.72,c+v*27.71,.248,'rim' if i%2 else 'alloy',n=6,bevel=0)
        if not i%4:
            rod(c+v*28,c+h*4.84+v*26,.72,'plate',n=10)
            bolt(c+h*5.54+v*26,h,.62)
    rod(c-X*2.5,c+X*2.5,4.3,'iron')
    for d in [h,-h]:
        disc(c+d*1.91,d,[(5.1,1.16,'steel'),(4.42,.59,'dark'),(3.42,.6,'plate'),(2.66,.81,'alloy'),(1.46,.4,'brass')])
    for i in range(6):
        t=i*pi/3
        bolt(c+h*3.67+(Y*cos(t)+Z*sin(t))*3.8,h,.47)
use('pelvis')
box((0,4,75.6),(41,26,3.4),'iron',be=.62)
box((0,4.4,78.6),(41,26,4.8),'padding',be=.73)
box((0,15.4,87.2),(39,5.5,22.2),'rubber',be=.65)
box((0,18.1,87.7),(35,2.5,17.8),'cloth',be=.66)
for z in (81,94):
    box((0,19.4,z),(34.4,1,1.5),'case')
for y,z,r in [(20,96,1.65),(18,74,1.66),(6,36,2.06),(-19,20,1.21)]:
    tube((-21,y,z),(21,y,z),r)
box((0,-18,19.2),(35,22,2.05),'plate',be=.68)
box((0,-18,20.4),(34,21,.57),'rubber')
for i in range(9):
    box((0,-26+i*2,20.75),(33,.68,.48),'iron')
for s,key in [(1,'Wheel_L'),(-1,'Wheel_R')]:
    use('pelvis')
    h=s*X
    def p(x,y,z):return V((s*x,y,z))
    hip,knee,ankle=p(9,-1,89),p(11,-24,72),p(10,-12,26)
    d=(knee-hip).normalized()
    barrel(hip,knee,[(0,8.3),(.33,8.2),(.74,7.37),(.95,6.55),(1,5.4)],'skin',24)
    barrel(hip-d*3,knee,[(0,8.4),(.14,10.22),(.44,10.06),(.69,9.18),(.78,8.95),(.8,8.4)],'cloth',24,ratio=1.09)
    barrel(hip,knee,[(.66,9.18),(.71,9.57),(.75,9.33)],'rubber',24,ratio=1.1)
    barrel(hip,knee,[(.364,10.25),(.38,10.5),(.519,10.33),(.538,10.03)],'weave',24,ratio=1.1)
    barrel(hip,knee,[(.395,10.6),(.49,10.49)],'sand',24,ratio=1.1)
    buckle=hip.lerp(knee,.447)-frame(d).col[1]*11.55
    box(buckle,(6.8,1.7,5.26),'alloy',frame(d))
    box(buckle-frame(d).col[1],(4.9,.67,3.3),'weave',frame(d))
    box(buckle-frame(d).col[1]*1.5,(1,.6,3.3),'brass',frame(d))
    ell(knee,(6.83,6.7,6.99),'skin')
    ell(knee-Y*3.05,(4.7,4.17,5.61),'skin')
    barrel(knee,ankle,[(0,5.94),(.18,5.47),(.4,6.22),(.64,4.8),(.91,3.7),(1,3.85)],'skin')
    ell(knee.lerp(ankle,.41)+Y*2,(5,5,10),'skin',ankle-knee)
    barrel(knee,ankle,[(.68,5.32),(.72,5.83),(.84,5.52),(.88,4.66)],'hide')
    barrel(knee,ankle,[(.73,5.92),(.826,5.69)],'sand')
    box(p(10,-20.65,34.5),(5,1.3,4.21),'alloy')
    box(p(10,-21.5,34.5),(3.2,.56,2.45),'weave')
    ell(p(10,-17,25.78),(6.17,11.3,4.69),'boot',p=.76)
    ell(p(10,-12,28.1),(5.25,5.7,5.49),'hide')
    box(p(10,-17,22.45),(12.8,22.54,3.22),'rubber',be=.96)
    ell(p(10,-24.64,24.68),(6.12,4.14,2.88),'iron',p=.7)
    box(p(10,-19,27),(13.1,4.36,6.21),'weave',be=.8)
    box(p(10,-19,30.25),(12.2,3.1,.93),'sand')
    box(p(14.12,-19,30.93),(3.1,4.26,.88),'steel')

    tube(p(20,18,73),p(20,20,97),1.52)
    tube(p(20,18,73),p(20,-15,73),1.6)
    tube(p(20,-15,73),p(18,-17,20))
    tube(p(19,6,36),p(20,-13,72),1.63)
    tube(p(19,6,36),p(19,18,73),1.86)
    tube(p(18,6,36),p(-17,17,72),1.08)
    tube(p(21,6,36),p(27,6,36),2.78)
    tube(p(18,-17,20),p(20,6,36),1.54)
    tube(p(18,-17,20),p(18,-22,15),1.37)
    tube(p(19,-16,38),p(14,-15,36),1.12)
    for y,z in [(6,36),(18,73),(-16,71)]:
        disc(p(19.5,y,z),h,[(3.3,1.5,'plate'),(2.1,1.14,'alloy'),(1,.58,'brass')])
    a,b=p(16,7,37),p(16,18,71)
    tube(a,b,1.21)
    rod(a.lerp(b,.2),a.lerp(b,.6),2.38,'case')
    for f in range(5):
        rod(a.lerp(b,.22+f*.084),a.lerp(b,.26+f*.084),2.63,'brass')
    c=p(18,-21,7.7)
    hoop(c,5.45,1.98,1.76,'rubber',28)
    rod(c-h*1.25,c+h*1.25,4.06,'plate',n=20)
    for i in [-1,1]:
        tube(c+h*2.4*i,p(18+i*2.4,-22,15),.82)
    disc(c+2.7*h,h,[(2.21,.68,'steel'),(1.1,.77,'dark')])
    rod(p(15,-22,15),p(21,-22,15),1.25,'plate')
    tie(p(1,-14.9,97),p(20,-8,84),4.2,1.67)
    tie(p(19.5,-8,84),p(21,-7,74),3.88,1.71,X)
    path([p(x,y,z) for x,y,z in [(17,-5,94),(21,-4,94),(22,-3,91),(22,-3,82),(20,-3,80),(17,-4,81),(16,-4,85),(17,-5,94)]],.85,'alloy')
    rod(p(22,-3,84),p(22,-3,89),1.18,'brass')
    tie(p(11,20.3,96),p(18,20.4,78),3.51,1.56)
    box(p(14,21.5,89),(4.55,1.39,3.72),'steel')
    box(p(14,22.33,89),(2.94,.5,2.37),'weave')
    tube(p(2.8,17,106),p(6,21,96),2.12)
    box(p(5.98,20.4,96),(5.64,6.72,7.62),'plate',be=.8)
    disc(p(5.98,23.28,96),Y,[(2.79,1,'dark'),(2.14,.93,'alloy'),(1.15,.4,'brass')])
    tube(p(6,21,93),p(8.5,21,82),1.09)
    box(p(8.4,21,82),(3.47,3,4.38),'rim')
    bolt(p(8.4,22.64,82),Y,.99)
    use(key)
    tire(s)
use('pelvis')
tube((-9,21,82),(9,21,82),1.24)
rod((-5,17,105),(5,17,105),2.65,'iron')
for s in (-1,1):
    rod((s*3.29,17,105),(s*5.69,17,105),3.01,'rim')
    bolt((s*3.6,19.9,105),Y,.83)
box((0,-16.3,97),(6.1,2.42,4.6),'plate')
box((0,-17.7,97),(4.3,.67,2.85),'alloy')
for k in ('Wheel_L','Wheel_R'):
    pts=[v for v,w in zip(verts,weights) if w==k]
    print('CHAIR',k,min(v.z for v in pts),max(v.z for v in pts),max(abs(v.x) for v in pts))
print('CHAIR bounds',min(v.z for v in verts),max(v.z for v in verts),min(v.y for v in verts if v.z<93))
assert abs(max(v.z for v in verts)-min(v.z for v in verts)-175.3)<.22
finish=src[src.index('mesh=bpy.data.meshes.new'):].replace('SK_ExoClimber','SK_ExoWheelchairClimber').replace('ExoClimber.blend','ExoWheelchair.blend')
finish=finish.replace('110,-494,146','258,-465,157').replace("('Front',(64,-500,131)),('Back',(-85,500,136))","('ChairFront',(198,-495,145)),('ChairBack',(-142,500,130)),('ChairSide',(500,-3,90))")
exec(finish)
