"""Usage: world.py <item> <outdir>. Items: tree0 tree1 tree2 house0 house1 house2 house3 dash"""
import sys,os,math,random;sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from carmodel import *
item,out=sys.argv[1:3]
def daylight(s,e=3.2,rot=(.75,.25,.5),amb=1.0):
    bg=s.world.node_tree.nodes['Background'];bg.inputs[0].default_value=(.52,.70,1,1);bg.inputs[1].default_value=amb
    l=bpy.data.lights.new('s','SUN');l.energy=e;l.angle=.03;l.color=(1,.94,.84);o=bpy.data.objects.new('s',l);bpy.context.scene.collection.objects.link(o);o.rotation_euler=rot
def box(x0,x1,y0,y1,z0,z1,m,bv=0):
    bpy.ops.mesh.primitive_cube_add(size=1,location=((x0+x1)/2,(y0+y1)/2,(z0+z1)/2));o=bpy.context.object;o.scale=(x1-x0,y1-y0,z1-z0);bpy.ops.object.transform_apply(location=False,rotation=False);o.data.materials.append(m)
    if bv: md=o.modifiers.new('b','BEVEL');md.width=bv;md.segments=4;bpy.ops.object.shade_smooth();o.data.set_sharp_from_angle(angle=.9)
    return o
def brick(n,c1,c2,mortar,scale=4.2,kind='brick'):
    m=bpy.data.materials.new(n);N,L=nodes(m);p=N['Principled BSDF'];p.inputs['Roughness'].default_value=.85;t=N.new('ShaderNodeTexBrick');lin=lambda c:(*[(v/255)**2.2 for v in c],1)
    t.inputs['Color1'].default_value=lin(c1);t.inputs['Color2'].default_value=lin(c2);t.inputs['Mortar'].default_value=lin(mortar);t.inputs['Scale'].default_value=scale;t.inputs['Mortar Size'].default_value=.018;co=N.new('ShaderNodeTexCoord');sp=N.new('ShaderNodeSeparateXYZ');cb=N.new('ShaderNodeCombineXYZ');ge=N.new('ShaderNodeNewGeometry')
    L.new(ge.outputs['Position'],sp.inputs[0]);ad=N.new('ShaderNodeMath');L.new(sp.outputs[0],ad.inputs[0]);L.new(sp.outputs[1],ad.inputs[1]);L.new(ad.outputs[0],cb.inputs[0]);L.new(sp.outputs[2],cb.inputs[1]);L.new(cb.outputs[0],t.inputs[0]);L.new(t.outputs[0],p.inputs['Base Color']);b=N.new('ShaderNodeBump');b.inputs['Strength'].default_value=.4;b.inputs['Distance'].default_value=.02;b.invert=True;L.new(t.outputs[1],b.inputs['Height']);L.new(b.outputs[0],p.inputs['Normal']);return m
if item.startswith('tree'):
    k=int(item[-1]);random.seed(11+k*7);rng=np.random.default_rng(3+k);s=reset(96,512,512);s.render.film_transparent=True;daylight(s,3.6,(.7,.45,.3),.9)
    bark=simple('bark',((206,196,180),(150,132,112),(188,180,170))[k],.9);V=[];F=[];tips=[]
    def seg(a,b,r0,r1):
        d=(b-a).normalized();u=d.orthogonal().normalized();w=d.cross(u);i=len(V)
        for p,r in((a,r0),(b,r1)): V.extend([tuple(p+(u*math.cos(t)+w*math.sin(t))*r) for t in(j*math.pi/3 for j in range(6))])
        F.extend([(i+j,i+(j+1)%6,i+6+(j+1)%6,i+6+j) for j in range(6)])
    def grow(p,d,l,r,n):
        q=p
        for _ in range(3): d=(d+Vector((random.gauss(0,.12),random.gauss(0,.12),random.gauss(.05,.07)))).normalized();e=q+d*l/3;seg(q,e,r,r*.86);q,r=e,r*.86
        if n==0: tips.append(q);return
        if n<=2: tips.append(q)
        for _ in range(3 if n>1 else 2): a=random.uniform(0,6.28);t=random.uniform(.42,.85);u=d.orthogonal().normalized();w=d.cross(u);grow(q,(d*math.cos(t)+(u*math.cos(a)+w*math.sin(a))*math.sin(t)+Vector((0,0,.18))).normalized(),l*random.uniform(.62,.82),r*.66,n-1)
    grow(Vector((0,0,-.2)),Vector((random.uniform(-.1,.1),0,1)).normalized(),(3.3,2.7,3.9)[k],(.23,.26,.17)[k],4 if k!=2 else 3);mesh('b',V,F,[bark])
    v=[];f=[]
    for t in tips:
        for _ in range((70,85,110)[k]):
            c=t+Vector(rng.normal(0,(.52,.60,.42)[k],3));c.z+=.1;d=Vector((rng.normal(0,.5),rng.normal(0,.5),-1 if k!=1 else -.3)).normalized();u=d.cross(Vector(rng.normal(0,1,3))).normalized();L=rng.uniform(.20,.38);W=L*.24;i=len(v);v+=[c-u*W,c+d*L*.5+u*W*1.2,c+d*L,c+d*L*.4-u*W*1.4];f.append((i,i+1,i+2,i+3))
    ms=[simple(f'l{j}',c,.55) for j,c in enumerate((((98,118,72),(122,138,88),(84,102,70)),((74,100,50),(92,116,58),(64,84,48)),((128,140,92),(110,124,86),(146,152,104)))[k])]
    o=mesh('l',v,f,ms,False);o.data.polygons.foreach_set('material_index',rng.integers(0,3,len(f)));zs=[q[2] for q in v];xs=[q[0] for q in v];h=max(zs);cx=(max(xs)+min(xs))/2;wd=max(h,(max(xs)-min(xs)));print('size',h,max(xs)-min(xs))
    camera((cx,-40,wd/2),(cx,0,wd/2),ortho=wd*1.02);render(f'{out}/{item}.png')
elif item.startswith('house'):
    k=int(item[-1]);s=reset(96,1024,512);s.render.film_transparent=True;daylight(s,3.4,(.85,.3,-.5),.8);glass=simple('g',(30,42,54),.05);white=simple('w',(232,230,222),.6);dk=simple('d',(40,42,46),.6);cur=simple('cur',(196,188,172),.9)
    wall=[brick('b0',(150,84,62),(128,66,50),(178,166,150)),brick('b1',(196,170,132),(180,150,112),(206,196,176)),simple('rend',(222,216,202),.9),simple('shop',(206,204,198),.8)][k]
    roof=[brick('r0',(146,74,54),(122,58,44),(84,42,34),2.6),brick('r1',(74,78,84),(60,64,70),(40,42,46),2.6),simple('colorbond',(88,98,104),.45,.3),dk][k]
    def window(x,z,w,h): box(x-w/2-.07,x+w/2+.07,-.06,.02,z-.07,z+h+.07,white);box(x-w/2,x+w/2,-.075,-.03,z,z+h,glass);box(x-.025,x+.025,-.09,-.05,z,z+h,white);box(x-w/2,x-w/2+w*.16,-.078,-.06,z,z+h,cur);box(x+w/2-w*.16,x+w/2,-.078,-.06,z,z+h,cur);box(x-w/2-.1,x+w/2+.1,-.14,0,z-.13,z-.06,wall)
    if k<3:
        W=6;hw_=2.7;box(-W,W,0,7,0,hw_,wall)
        def gable(x0,x1,y0,y1,z,h,ov=.45,hip=1.6):
            a=[(x0-ov,y0-ov,z),(x1+ov,y0-ov,z),(x1+ov,y1,z),(x0-ov,y1,z)];ym=(y0+y1)/2;b=[(x0-ov+hip,ym,z+h),(x1+ov-hip,ym,z+h)];mesh('roof',a+b,[(0,1,5,4),(1,2,5),(2,3,4,5),(3,0,4)],[roof],False);box(x0-ov,x1+ov,y0-ov-.06,y0-ov,z-.16,z+.02,white)
        gable(-W,W,0,7,hw_,2.0,hip=2.6 if k!=1 else .1)
        if k==0: window(-4.1,.95,2.0,1.25);window(-.9,.95,1.5,1.25);box(.55,1.5,-.05,.02,.05,2.15,simple('door',(38,66,58),.5));box(2.5,5.3,-.05,.02,.05,2.2,simple('gar',(214,208,194),.6));[box(2.5,5.3,-.07,-.05,.05+j*.44,.09+j*.44,dk) for j in range(5)]
        if k==1:
            box(-W,-1.6,-1.8,0,0,hw_,wall);a=[(-W-.4,-2.2,hw_),(-1.2,-2.2,hw_),(-3.8,-2.2,hw_+1.7),(-W-.4,3,hw_),(-1.2,3,hw_),(-3.8,3,hw_+1.7)];mesh('g',a,[(0,1,2)],[white],False);mesh('gr',a,[(0,2,5,3),(1,4,5,2)],[roof],False);bpy.context.view_layer.update()
            o0=len(bpy.data.objects);window(-3.8,.95,2.3,1.3)
            for q in list(bpy.data.objects)[o0:]: q.location.y-=1.8
            for q in bpy.data.objects:
                if q.name.startswith('Cube') and abs(q.location.x+3.8)<1.6 and q.dimensions.y<.3 and -.2<q.location.y<=0: q.location.y-=1.8
            window(3.6,.95,2.2,1.25);box(-.6,.4,-.05,.02,.05,2.15,simple('door',(120,44,36),.5));box(-1.6,W+.2,-1.7,0,2.45,2.55,simple('ver',(150,154,156),.5));[box(x-.06,x+.06,-1.65,-1.53,0,2.5,white) for x in(1.2,3.6,5.9)]
        if k==2: [box(-W,W,-.025,0,.1+j*.2,.12+j*.2,simple('gap',(176,170,158),.9)) for j in range(13)];window(-4.2,.9,1.9,1.35);window(1.2,.9,1.3,1.35);window(4.2,.9,1.9,1.35);box(-1.7,-.75,-.05,.02,.05,2.15,simple('door',(52,78,104),.5));box(-3,.6,-1.5,0,2.4,2.5,roof);[box(x-.05,x+.05,-1.45,-1.35,0,2.45,white) for x in(-2.9,.5)]
        hh=5.0
    else:
        W=6;box(-W,W,0,8,0,4.6,wall);box(-W-.05,W+.05,-.12,.1,4.5,4.9,dk);cols=((172,48,40),(40,92,70),(34,64,120))
        for j in range(3): x=-4+j*4;box(x-1.8,x+1.8,-.05,.02,.45,2.55,glass);box(x+.7,x+1.6,-.07,.0,.05,2.4,dk);box(x+.78,x+1.52,-.08,-.03,.15,2.3,glass);box(x-1.95,x+1.95,-.16,.02,3.05,3.85,simple(f's{j}',cols[j],.5));mesh('aw',[(x-1.95,-.02,3.0),(x+1.95,-.02,3.0),(x+1.95,-1.5,2.65),(x-1.95,-1.5,2.65)],[(0,1,2,3)],[simple('aw',(196,196,190),.6)],False);box(x-1.99,x-1.93,-.12,.02,0,4.5,wall)
        for j,t in enumerate(('BAKERY','CHEMIST','CAFE')):
            cu=bpy.data.curves.new('t','FONT');cu.body=t;cu.size=.62;cu.align_x='CENTER';cu.align_y='CENTER';o=bpy.data.objects.new('t',cu);bpy.context.scene.collection.objects.link(o);o.location=(-4+j*4,-.18,3.45);o.rotation_euler=(math.pi/2,0,0);cu.materials.append(white)
        hh=5.0
    bpy.ops.mesh.primitive_plane_add(size=80);g=bpy.context.object;g.data.materials.append(simple('gr',(104,112,74),1));g.visible_camera=False
    s.render.resolution_x,s.render.resolution_y=1024,384;camera((0,-40,2.5),(0,0,2.5),ortho=13.33);render(f'{out}/{item}.png')
if item=='dash':                                      # right-hand-drive cockpit from the driver's eye; everything above the dash and outside the pillars is cut out by the packer
    s=reset(64,512,384);s.render.film_transparent=True;daylight(s,3.0,(.75,.25,.4),1.0);area((-.5,-.6,.5),(0,.8,-.2),.8,9)
    soft=simple('soft',(62,65,70),.75);soft2=simple('soft2',(66,69,74),.7);trim=simple('trim',(120,124,130),.32,.8);scr=simple('scr',(5,7,11),.10);leather=simple('lea',(34,36,39),.5);white=simple('bon',(226,228,230),.25,0,.6);vent=simple('vent',(8,8,9),.6)
    # car space: x right, y forward, z up. Eye at the origin, seated on the right
    def slab(pts,y0,y1,m,bv=.03):                     # profile in x,z extruded along y
        n=len(pts);v=[(x,y0,z) for x,z in pts]+[(x,y1,z) for x,z in pts];o=mesh('s',v,[tuple(range(n)),tuple(range(2*n-1,n-1,-1))]+[(i,i+n,(i+1)%n+n,(i+1)%n) for i in range(n)],[m],False);md=o.modifiers.new('b','BEVEL');md.width=bv;md.segments=4;return o
    v=[];f=[];N=40;P=[(.60,-.50),(.58,-.27),(.64,-.185),(.78,-.150),(1.02,-.142),(1.22,-.165)]          # dash top rolled over from the windscreen base to the knee pad
    for i in range(N+1):
        x=-1.25+1.75*i/N;h=.045*math.exp(-((x)/.24)**4)
        for y,z in P: v.append((x,y-(.02*math.cos((x+.4)*2)),z+(h*.5 if .63<y<1.0 else 0)))
    f=[(i*6+j,i*6+j+1,i*6+7+j,i*6+6+j) for i in range(N) for j in range(5)];mesh('dash',v,f,[soft])
    box(-1.25,.5,.555,.585,-.262,-.254,trim,.003)                                       # trim line
    slab([(-.155,-.225),(.155,-.225),(.150,-.092),(-.150,-.092)],.575,.66,leather,.014);box(-.140,.140,.566,.578,-.214,-.106,scr,.003)                # instrument screen
    slab([(-.375,-.232),(-.170,-.232),(-.172,-.090),(-.373,-.090)],.555,.585,leather,.010);box(-.363,-.182,.546,.557,-.221,-.101,scr,.003)              # centre screen carries the mobile data terminal
    for x0,x1 in((-.36,-.20),(.19,.33)): box(x0,x1,.55,.60,-.330,-.272,vent,.006);[box(x0+.008,x1-.008,.543,.565,-.320+k*.014,-.317+k*.014,trim) for k in range(4)]
    # wheel rim, only its top shows
    bpy.ops.mesh.primitive_torus_add(major_radius=.185,minor_radius=.0165,location=(0,.40,-.365),rotation=(math.radians(68),0,0),major_segments=80,minor_segments=16);o=bpy.context.object;o.data.materials.append(leather);bpy.ops.object.shade_smooth();box(-.012,.012,.445,.475,-.215,-.185,trim,.004)
    # bonnet
    v=[];f=[]
    for i in range(31):
        x=-1.32+1.88*i/30;u=(x+.38)/.94
        for j in range(12): y=1.35+j*.115;t=j/11;v.append((x*(1-.07*t)-.0,y,-.172-.022*t-.045*t**4-.09*abs(u)**3.4+.010*math.exp(-((abs(u)-.55)/.10)**2)))
    f=[(i*12+j,i*12+12+j,i*12+13+j,i*12+j+1) for i in range(30) for j in range(11)];mesh('bon',v,f,[white])
    # pillars and header
    for a,b,w in(((.352,.55,-.22),(.215,.36,.24),.05),):
        a,b=Vector(a),Vector(b);d=(b-a);o=box(-w/2,w/2,-.03,.03,0,d.length,soft2,.02);o.location=a+d/2;o.rotation_euler=d.to_track_quat('Z','Y').to_euler()
    cam=camera((0,0,0),(0,1,-.045),36*.5/math.tan(math.radians(32.06)));cam.data.clip_start=.02;render(f'{out}/dash.png')
if item.startswith('r_'):                             # range surfaces: a repeating bay is lit once and each face is photographed square on
    k=item[2:];s=reset(72,512,512);bg=s.world.node_tree.nodes['Background'];bg.inputs[0].default_value=(.75,.85,1,1);bg.inputs[1].default_value=.10
    def rough(n,c1,c2,sc,ro=.6,bump=.3,det=8):
        m=bpy.data.materials.new(n);N,L=nodes(m);p=N['Principled BSDF'];p.inputs['Roughness'].default_value=ro;t=N.new('ShaderNodeTexNoise');t.inputs['Scale'].default_value=sc;t.inputs['Detail'].default_value=det;t.inputs['Roughness'].default_value=.68;r=N.new('ShaderNodeValToRGB');e=r.color_ramp.elements;e[0].position=.32;e[1].position=.70;e[0].color=(*[(v/255)**2.2 for v in c1],1);e[1].color=(*[(v/255)**2.2 for v in c2],1)
        g=N.new('ShaderNodeNewGeometry');L.new(g.outputs['Position'],t.inputs[0]);L.new(t.outputs[0],r.inputs[0]);L.new(r.outputs[0],p.inputs['Base Color']);b=N.new('ShaderNodeBump');b.inputs['Strength'].default_value=bump;b.inputs['Distance'].default_value=.02;L.new(t.outputs[0],b.inputs['Height']);L.new(b.outputs[0],p.inputs['Normal']);return m
    W,H,Z=3.9,2.95,4.;glow=bpy.data.materials.new('glow');N,_=nodes(glow);p=N['Principled BSDF'];p.inputs['Emission Color'].default_value=(1,.97,.90,1);p.inputs['Emission Strength'].default_value=7;p.inputs['Base Color'].default_value=(1,1,1,1)
    foam=simple('foam',(74,80,88),.95);steel=rough('steel',(96,100,106),(140,144,150),5,.38,.12);dark=simple('dk',(36,38,42),.8)
    if k in('floor','wall','ceil'):
        fl=rough('conc',(104,108,110),(146,148,146),1.7,.24,.05,12);paint=rough('pt',(176,180,176),(196,198,192),2.5,.6,.1);dado=rough('dado',(44,60,84),(58,76,102),3,.45,.1)
        for b in range(-1,2):
            y=b*Z
            for sx in(-1,0,1):
                if sx: box(sx*W-(.0 if sx>0 else .1),sx*W+(.1 if sx>0 else .0),y-Z/2,y+Z/2,0,H,paint)
            box(-W,W,y-Z/2+.006,y+Z/2-.006,-.1,0,fl);box(-W,W,y-Z/2-.006,y-Z/2+.006,-.1,-.008,dark)
            box(-W,W,y-Z/2,y+Z/2,H,H+.1,dark)
            for sx in(-1,1):
                box(sx*(W-.012)-.012,sx*(W-.012)+.012,y-Z/2,y+Z/2,.12,1.05,dado);box(sx*(W-.02)-.02,sx*(W-.02)+.02,y-Z/2,y+Z/2,0,.12,dark);box(sx*(W-.02)-.02,sx*(W-.02)+.02,y-Z/2,y+Z/2,1.05,1.10,simple('yl',(222,176,40),.5))
                v=[];f=[]                               # pyramid foam above the rail
                for i in range(20):
                    for j in range(8):
                        y0,z0,d=y-Z/2+i*.2,1.22+j*.2,.2;n=len(v);X=sx*(W-.01);v+=[(X,y0+.006,z0+.006),(X,y0+d-.006,z0+.006),(X,y0+d-.006,z0+d-.006),(X,y0+.006,z0+d-.006),(X-sx*.085,y0+d/2,z0+d/2)];f+=[(n,n+1,n+4),(n+1,n+2,n+4),(n+2,n+3,n+4),(n+3,n,n+4)]
                mesh('foam',v,f,[foam],False)
                for x in(.98,2.92): box(sx*x-.42,sx*x+.42,y-.95,y-.17,H-.03,H,glow);[box(sx*x-.45,sx*x+.45,y+q-.02,y+q+.02,H-.06,H,steel) for q in(-.97,-.56,-.15)]
                [box(sx*x-.015,sx*x+.015,y-Z/2,y+Z/2,H-.05,H,steel) for x in(.02,1.95,3.88)]
            box(-W,W,y+Z/2-.9,y+Z/2-.84,H-.32,H,foam)
        cam={'floor':((W/2,0,2.5),(W/2,0,0),W,Z,0),'wall':((W-2.6,0,H/2),(W,0,H/2),Z,H,1),'ceil':((W/2,0,.4),(W/2,0,H),W,Z,2)}[k];s.render.resolution_x,s.render.resolution_y=512,512
        c=camera(cam[0],cam[1],ortho=cam[2] if k=='wall' else Z);c.data.clip_start=.05
        c.rotation_euler={'floor':(0,0,0),'wall':(math.pi/2,0,-math.pi/2),'ceil':(math.pi,0,0)}[k];s.render.pixel_aspect_x=1;render(f'{out}/{item}.png')
    elif k=='back':                                   # rubber block trap in a steel frame
        rb=rough('rub',(120,118,110),(170,166,154),3,.9,.4);random.seed(4)
        for i in range(8):
            for j in range(7): d=random.uniform(0,.03);box(-1.95+i*.4875+.006,-1.95+(i+1)*.4875-.006,-.1-d,0,j*.4214+.006,(j+1)*.4214-.006,rb,.02)
        for _ in range(150): x,z=random.gauss(0,.75),random.gauss(1.45,.42);r_=random.uniform(.01,.03);bpy.ops.mesh.primitive_uv_sphere_add(radius=r_,location=(x,-.115,z),segments=8,ring_count=6);bpy.context.object.data.materials.append(dark)
        box(-2,2,-.2,0,-.02,.12,steel);area((0,-2.2,3.2),(0,0,1.2),2.5,140);camera((0,-9,H/2),(0,0,H/2),ortho=3.9);render(f'{out}/{item}.png')
    elif k=='ply':
        for i in range(2):
            m=rough('ply%d'%i,(168,128,82),(206,168,120),2.2,.6,.12);N,L=nodes(m);t=[q for q in N if q.type=='TEX_NOISE'][0];g=[q for q in N if q.type=='NEW_GEOMETRY'][0];mp=N.new('ShaderNodeMapping');mp.inputs['Scale'].default_value=(5,1,.35);mp.inputs['Location'].default_value=(i*7,0,0);L.new(g.outputs[0],mp.inputs[0]);L.new(mp.outputs[0],t.inputs[0]);box(-1+i,i-.004,-.02,0,0,2,m,.003)
        for x in(-.95,-.05,.05,.95): [bpy.ops.mesh.primitive_uv_sphere_add(radius=.012,location=(x,-.02,z)) or bpy.context.object.data.materials.append(dark) for z in(.08,.7,1.3,1.92)]
        area((-1.5,-2,2.6),(0,0,1),1.5,95);area((1.5,-3,1),(0,0,1),2,40);camera((0,-6,1),(0,0,1),ortho=2);render(f'{out}/{item}.png')
    elif k=='corr':
        m=rough('cont',(44,72,104),(62,94,128),1.6,.5,.15);v=[];f=[];P=[(0,0),(.07,0),(.105,.036),(.215,.036),(.25,0)]
        for i in range(-1,9):
            for x,d in P[:4]: n=len(v);v+=[(-1+i*.25+x,-d,-.1),(-1+i*.25+x,-d,2.1)]
        f=[(i*2,i*2+2,i*2+3,i*2+1) for i in range(len(v)//2-1)];mesh('c',v,f,[m],False);ru=rough('rust',(112,62,38),(146,86,52),9,.9,.3);random.seed(3)
        box(-1.2,1.2,-.07,.03,1.93,2.1,m,.01);box(-1.2,1.2,-.07,.03,-.1,.07,m,.01)
        area((-2,-2.5,2.6),(0,0,1),1.2,130);area((2,-3,1),(0,0,1),2,45);camera((0,-6,1),(0,0,1),ortho=2);render(f'{out}/{item}.png')
