"""Usage: export.py <car> <police|civ> <outdir> [turn A B]
turn: ray-traced turntable frames A..B. Otherwise: five orthographic paint renders and a low-poly hull (json) that wears them."""
import sys,os,math,json;sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from carmodel import *
from mathutils.bvhtree import BVHTree
name,kind,out,*rest=sys.argv[1:];pol=kind=='police';NT=32
if rest and rest[0]=='turn':
    s=reset(40,512,256);root,c=build(name,True);sky(s,(.05,.07,.11),(.03,.04,.06),1)
    bpy.ops.mesh.primitive_plane_add(size=80);fl=simple('floor',(26,29,35),.22);bpy.context.object.data.materials.append(fl)
    studio(.9);area((0,7,3),(0,0,.7),5,110).visible_glossy=False
    camera((0,8.6,2.15),(0,0,.56 if not c['suv'] else .70),49)
    for i in range(int(rest[1]),int(rest[2])): root.rotation_euler=(0,0,2*math.pi*i/NT);render(f'{out}/{name}_t{i:02}.png')
    sys.exit()
s=reset(64);root,c=build(name,pol,base=WHITE if pol else (214,214,214),bar=False);s.render.film_transparent=True;sky(s,(.55,.70,1.0),(1.0,1.0,.98),1.15)
sun=bpy.data.lights.new('s','SUN');sun.energy=2.0;sun.angle=.6;o=bpy.data.objects.new('s',sun);bpy.context.scene.collection.objects.link(o);o.rotation_euler=(.5,.35,0)
bpy.ops.mesh.primitive_plane_add(size=80);g=bpy.context.object;g.data.materials.append(simple('g',(96,96,94),.9));g.visible_camera=False
L2,W,H=c['L']/2,c['W'],c['H'];sx,sz,wx=c['L']+.1,H+.06,W+.1;K=88 # px per metre
def shot(k,loc,look,w,h):
    s.render.resolution_x,s.render.resolution_y=int(w*K),int(h*K);cam=camera(loc,look,ortho=max(w,h));cam.data.sensor_fit='HORIZONTAL' if w>=h else 'VERTICAL';render(f'{out}/{name}_{kind}_{k}.png');return cam
zc=H/2
if pol: root_mirrors=None
shot('L',(-9,0,zc),(0,0,zc),sx,sz);shot('R',(9,0,zc),(0,0,zc),sx,sz);shot('F',(0,9,zc),(0,0,zc),wx,sz);shot('B',(0,-9,zc),(0,0,zc),wx,sz)
for q in bpy.data.objects:                          # mirrors would smear over the doors when seen from above
    if q.name.startswith(('Sphere','Cube')): q.hide_render=True
cam=camera((0,0,9),(0,0,0),ortho=sx);cam.rotation_euler=(0,0,-math.pi/2);s.render.resolution_x,s.render.resolution_y=int(sx*K),int(wx*K);render(f'{out}/{name}_{kind}_T.png')   # nose to the right
# ---------------- hull: rays from outside towards the centre line of each station, against the uncut loft
top,bot,hw,G,R=(pch(c[k]) for k in('top','bot','hw','gw','roof'));b=c['belt']
def inside(x,y,z):
    if abs(y)>L2: return False
    zt,zb,w=top(y),bot(y),hw(y);z0=zb+(zt-zb)*.60;end=min(1,(L2-abs(y))/.30);h=(zt-z0) if z>z0 else (z0-zb);n=4.2+1.0*end if z>z0 else 6.5+2.5*end
    if (abs(x)/w)**n+(abs(z-z0)/h)**n<1: return True
    if c['roof'][-1][0]<=y<=c['roof'][0][0] and z>b-.1:
        zr=R(y);w=G(y)*(1-c['tumble']*min(1,max(0,(z-b)/(H-b)))**1.12);n=4.6 if not c['suv'] else 5.4
        return zr>b-.08 and (abs(x)/w)**n+((z-b+.1)/(zr-b+.1))**n<1
    return False
def hit(y,ax,az):
    zc=.74 if not c['suv'] else .86;lo,hi=0,2.0
    for _ in range(26):
        m=(lo+hi)/2
        if inside(ax*m,y,zc+az*m): lo=m
        else: hi=m
    return (ax*lo,y,zc+az*lo)
r0,r1=c['roof'][-1][0],c['roof'][0][0];zmax=[y for y in np.linspace(r0,r1,200) if R(y)>H-.075];rt,rf=min(zmax),max(zmax)
def hull(st,ang):
    P=[[hit(y,math.cos(math.radians(a)),math.sin(math.radians(a))) for a in ang] for y in st];n=len(ang);Q=[]
    for i in range(len(st)-1):
        for j in range(n-1): Q.append([P[i][j],P[i][j+1],P[i+1][j+1],P[i+1][j]])                        # right side; mirrored below
    F=[]
    for q in Q: F.append(q);F.append([(-x,y,z) for x,y,z in q][::-1])
    for i,s_ in((0,-1),(len(st)-1,1)):
        r=P[i]
        for j in range(n-1): q=[r[j],(-r[j][0],*r[j][1:]),(-r[j+1][0],*r[j+1][1:]),r[j+1]];F.append(q if s_<0 else q[::-1])
    o=[]
    for q in F:
        v=[Vector(p) for p in q];nn=(v[2]-v[0]).cross(v[3]-v[1])
        if nn.length<1e-5: continue
        nn.normalize();nn=-nn;cy=sum(p.y for p in v)/4;cz=sum(p.z for p in v)/4
        if nn.z<-.6: k='U'
        elif abs(nn.y)>.62 and abs(cy)>L2-.5 and cz<b+.12: k='F' if nn.y>0 else 'B'
        elif c['suv'] and nn.y<-.45 and cy<-1.9: k='B'
        elif nn.z>.60 or abs(nn.y)>.5: k='T'
        else: k='R' if nn.x>0 else 'L'
        o.append([k,[list(p) for p in v],list(nn)])
    return o
def st(n): return n
wa=c['side_glass'];hi=[-L2,-L2+.05,-L2+.22,-1.9 if not c['suv'] else -2.12,r0+.22,(r0+rt)/2+.05,rt,-.3,rf,(rf+r1)/2,r1-.06,1.55,2.05,L2-.16,L2-.03,L2];hi=sorted(set(round(v,3) for v in hi))
lo=sorted([-L2,-L2+.16,r0+.10,rt,rf,r1-.04,L2-.22,L2]);ah=[-90,-52,-36,-14,8,19,31,46,64,90] if not c['suv'] else [-90,-52,-34,-12,10,20,34,50,66,90];al=[-90,-44,-12,17,46,90]
json.dump(dict(hi=hull(hi,ah),lo=hull(lo,al),L=c['L'],W=W,H=H,af=c['af'],ar=c['ar'],R=c['R'],wx=float(hw(c['af'])),wr=float(hw(c['ar'])),bar=c['bar'],roof=float(R(c['bar'])),sx=sx,sz=sz,wxm=wx),open(f'{out}/{name}_{kind}.json','w'))
