"""Builds the three patrol cars as smooth lofted bodies. Metres; +Y is the nose, +X the car's right, Z up."""
import bpy, math, os, numpy as np
from PIL import Image, ImageDraw, ImageFont, ImageFilter
from mathutils import Vector
FONT=next(p for p in('/usr/share/fonts/truetype/liberation/LiberationSans-Bold.ttf','/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf') if os.path.exists(p))
PX=420                                              # texture pixels per metre for the projected paint maps
TMP=os.environ.get('CARTMP','/tmp')
BLUE=(16,44,140);RED=(176,24,30);WHITE=(236,238,240)
def pch(pts):                                       # monotone cubic through (y, value) points
    p=np.array(sorted(pts),float);x,y=p[:,0],p[:,1];h=np.diff(x);d=np.diff(y)/h;m=np.zeros(len(x));m[0],m[-1]=d[0],d[-1]
    for i in range(1,len(x)-1):
        if d[i-1]*d[i]>0: w1=2*h[i]+h[i-1];w2=h[i]+2*h[i-1];m[i]=(w1+w2)/(w1/d[i-1]+w2/d[i])
    def f(q):
        q=np.clip(q,x[0],x[-1]);i=np.clip(np.searchsorted(x,q)-1,0,len(h)-1);t=(q-x[i])/h[i]
        return (2*t**3-3*t*t+1)*y[i]+(t**3-2*t*t+t)*h[i]*m[i]+(-2*t**3+3*t*t)*y[i+1]+(t**3-t*t)*h[i]*m[i+1]
    return f
CARS={
 '530d':dict(L=4.936,W=1.868,H=1.479,af=1.625,ar=-1.350,R=.345,rim=.262,ground=.0,suv=False,bmw=True,patrol=True,
  top=[(2.468,.70),(2.455,.785),(2.41,.845),(2.27,.893),(1.9,.945),(1.5,.982),(1.05,1.005),(.6,1.01),(-1.5,1.07),(-1.9,1.105),(-2.2,1.12),(-2.38,1.125),(-2.445,1.10),(-2.468,1.02)],
  bot=[(2.468,.33),(2.44,.24),(2.3,.185),(1.8,.17),(-1.8,.18),(-2.2,.22),(-2.42,.30),(-2.468,.38)],
  hw=[(2.468,.70),(2.460,.775),(2.43,.832),(2.36,.872),(2.20,.900),(1.9,.920),(1.5,.930),(.9,.924),(0,.928),(-1.0,.933),(-1.5,.936),(-1.95,.922),(-2.2,.900),(-2.36,.865),(-2.44,.81),(-2.468,.73)],
  roof=[(.98,.965),(.80,1.08),(.56,1.225),(.33,1.345),(.14,1.415),(-.12,1.460),(-.45,1.479),(-.85,1.468),(-1.18,1.425),(-1.48,1.335),(-1.78,1.215),(-2.04,1.115)],
  gw=[(.98,.775),(.65,.825),(.15,.852),(-.5,.858),(-1.2,.85),(-1.7,.80),(-2.04,.72)],belt=.97,tumble=.255,
  side_glass=[(.76,1.02),(.63,1.09),(.36,1.232),(.08,1.348),(-.22,1.392),(-.72,1.398),(-1.10,1.36),(-1.37,1.27),(-1.56,1.14),(-1.52,1.07),(-.6,1.045),(.4,1.02)],
  pillars=[(-.32,-.41)],qlight=[(-1.22,-1.26)],doors=[.86,-.365,-1.30],handles=[-.16,-1.13],bar=-.52),
 'x5':dict(L=4.922,W=2.004,H=1.745,af=1.595,ar=-1.380,R=.385,rim=.285,suv=True,bmw=True,patrol=True,
  top=[(2.461,.88),(2.448,.985),(2.40,1.055),(2.24,1.10),(1.9,1.145),(1.5,1.178),(1.0,1.20),(.6,1.205),(-1.8,1.22),(-2.2,1.215),(-2.38,1.19),(-2.44,1.13),(-2.461,1.02)],
  bot=[(2.461,.44),(2.43,.33),(2.3,.27),(1.8,.235),(-1.8,.24),(-2.2,.31),(-2.42,.41),(-2.461,.52)],
  hw=[(2.461,.76),(2.452,.845),(2.42,.905),(2.35,.945),(2.18,.972),(1.9,.988),(1.5,1.0),(.9,.985),(0,.99),(-1.0,.998),(-1.45,1.002),(-1.95,.99),(-2.22,.965),(-2.36,.93),(-2.435,.88),(-2.461,.81)],
  roof=[(1.00,1.15),(.80,1.29),(.58,1.445),(.37,1.575),(.20,1.655),(-.05,1.712),(-.45,1.745),(-1.0,1.745),(-1.5,1.733),(-1.9,1.708),(-2.10,1.680),(-2.19,1.625),(-2.32,1.41),(-2.43,1.17)],
  gw=[(1.00,.83),(.6,.89),(.15,.918),(-.5,.925),(-1.4,.918),(-2.0,.885),(-2.27,.83),(-2.44,.78)],belt=1.155,tumble=.215,
  side_glass=[(.74,1.205),(.60,1.29),(.36,1.445),(.13,1.572),(-.15,1.622),(-.6,1.640),(-1.10,1.630),(-1.50,1.590),(-1.76,1.49),(-1.82,1.39),(-1.62,1.262),(-1.4,1.238),(.3,1.205)],
  pillars=[(-.42,-.52),(-1.28,-1.37)],qlight=[],doors=[.83,-.47,-1.42],handles=[-.27,-1.24],bar=-.62),
 'sonata':dict(L=4.900,W=1.860,H=1.445,af=1.500,ar=-1.340,R=.335,rim=.25,suv=False,bmw=False,patrol=False,
  top=[(2.450,.56),(2.438,.65),(2.39,.72),(2.24,.79),(1.9,.875),(1.5,.93),(1.1,.968),(.6,.985),(-1.5,1.045),(-1.9,1.08),(-2.2,1.10),(-2.37,1.105),(-2.43,1.07),(-2.450,.96)],
  bot=[(2.450,.30),(2.42,.22),(2.3,.17),(1.8,.155),(-1.8,.17),(-2.2,.24),(-2.40,.34),(-2.450,.44)],
  hw=[(2.450,.60),(2.440,.70),(2.40,.79),(2.31,.848),(2.12,.888),(1.85,.910),(1.5,.922),(.9,.918),(0,.922),(-1.0,.928),(-1.5,.930),(-1.95,.914),(-2.2,.888),(-2.35,.848),(-2.425,.79),(-2.450,.70)],
  roof=[(1.18,.935),(.98,1.06),(.70,1.218),(.45,1.335),(.22,1.402),(-.05,1.437),(-.38,1.445),(-.72,1.430),(-1.08,1.378),(-1.42,1.288),(-1.76,1.178),(-2.04,1.085)],
  gw=[(1.18,.755),(.8,.81),(.3,.842),(-.4,.85),(-1.1,.838),(-1.6,.785),(-2.04,.69)],belt=.94,tumble=.26,
  side_glass=[(1.0,.985),(.80,1.09),(.45,1.245),(.14,1.335),(-.2,1.365),(-.62,1.352),(-1.02,1.29),(-1.38,1.18),(-1.66,1.075),(-1.55,1.045),(-.5,1.018),(.5,.99)],
  pillars=[(-.19,-.28)],qlight=[(-1.16,-1.20)],doors=[.98,-.235,-1.24],handles=[-.01,-1.03],bar=-.40),
}
# ---------------------------------------------------------------- paint maps: colour, surface (R rough, G metal, B glow), height
class Maps:
    def __init__(s,w,h,x0,z0,base):
        s.w,s.h,s.x0,s.z0=int(w*PX),int(h*PX),x0,z0
        s.c=Image.new('RGB',(s.w,s.h),base);s.s=Image.new('RGB',(s.w,s.h),(52,0,0));s.b=Image.new('L',(s.w,s.h),200)
        s.dc,s.ds,s.db=(ImageDraw.Draw(i) for i in(s.c,s.s,s.b))
    def P(s,pts): return [((x-s.x0)*PX,s.h-(z-s.z0)*PX) for x,z in pts]
    def poly(s,pts,col,surf=None,hgt=None):
        q=s.P(pts);s.dc.polygon(q,fill=col)
        if surf: s.ds.polygon(q,fill=surf)
        if hgt is not None: s.db.polygon(q,fill=hgt)
    def line(s,pts,wd=.007,col=(38,40,44),hgt=40): q=s.P(pts);s.dc.line(q,fill=col,width=max(2,int(wd*PX)),joint='curve');s.db.line(q,fill=hgt,width=max(2,int(wd*1.3*PX)),joint='curve')
    def ell(s,x,z,rx,rz,col,surf=None,hgt=None):
        a=s.P([(x-rx,z+rz),(x+rx,z-rz)]);b=[*a[0],*a[1]];s.dc.ellipse(b,fill=col)
        if surf: s.ds.ellipse(b,fill=surf)
        if hgt is not None: s.db.ellipse(b,fill=hgt)
    def text(s,t,x,z,h,col,flip=False,squeeze=1.,rot=0,surf=(70,0,0)):
        f=ImageFont.truetype(FONT,int(h*PX*1.38));l,t0,r,b=f.getbbox(t);im=Image.new('L',(r-l+4,b-t0+4),0);ImageDraw.Draw(im).text((2-l,2-t0),t,font=f,fill=255)
        im=im.resize((int(im.width*squeeze),im.height),Image.LANCZOS)
        if flip: im=im.transpose(Image.FLIP_LEFT_RIGHT)
        if rot: im=im.rotate(rot,expand=True)
        cx,cy=s.P([(x,z)])[0];o=(int(cx-im.width/2),int(cy-im.height/2));s.c.paste(Image.new('RGB',im.size,col),o,im)
    def check(s,xa,xb,za,zb,n=None,rows=2,col=BLUE,mask=None):
        hh=(zb-za)/rows;n=n or int(round((xb-xa)/hh));d=(xb-xa)/n
        for i in range(n):
            for r in range(rows):
                if (i+r)&1: s.poly([(xa+i*d,za+r*hh),(xa+i*d+d,za+r*hh),(xa+i*d+d,za+r*hh+hh),(xa+i*d,za+r*hh+hh)],col,(70,0,0))
    def save(s,n):
        s.b=s.b.filter(ImageFilter.GaussianBlur(1.2));o=[]
        for k,i in(('c',s.c),('s',s.s),('b',s.b)): p=f'{TMP}/{n}_{k}.png';i.save(p);o.append(p)
        return o
GLASS=(10,14,18);GS=(8,0,0);RUB=(16,16,17);RS=(190,0,0);CHR=(200,204,208);CS=(30,230,0)
FLUO=(255,92,24);LIME=(206,226,30);SILV=(196,200,206)
def emblem(m,x,z,R,flip=False):                       # a plain roundel in the place of the crest: ring, star, eagle-like wings. Not the real badge
    m.ell(x,z,R,R,BLUE,(70,0,0));m.ell(x,z,R*.965,R*.965,WHITE,(52,0,0));m.ell(x,z,R*.93,R*.93,BLUE,(70,0,0));m.ell(x,z,R*.70,R*.70,WHITE,(52,0,0));m.ell(x,z,R*.665,R*.665,BLUE,(70,0,0));m.ell(x,z,R*.63,R*.63,WHITE,(52,0,0))
    for k in range(28): a=k*math.pi*2/28;m.poly([(x+R*q*math.cos(a+d),z+R*q*math.sin(a+d)) for q,d in((.76,-.05),(.87,-.05),(.87,.05),(.76,.05))],WHITE,(52,0,0))
    for s_ in(-1,1): m.poly([(x+s_*R*a,z+R*b_) for a,b_ in((.04,.10),(.20,.30),(.40,.38),(.56,.26),(.47,.22),(.50,.08),(.40,.10),(.38,-.06),(.28,-.01),(.22,-.16),(.10,-.12),(.04,-.20))],BLUE,(70,0,0))
    m.poly([(x+R*a,z+R*b_) for a,b_ in((-.07,.12),(-.05,.26),(.03,.32),(.13,.26),(.06,.22),(.08,.10),(.07,-.22),(.17,-.44),(0,-.38),(-.17,-.44),(-.07,-.22))],BLUE,(70,0,0))
    m.poly([(x-R*.62,z-R*1.16),(x+R*.62,z-R*1.16),(x+R*.74,z-R*.98),(x+R*.50,z-R*.92),(x-R*.50,z-R*.92),(x-R*.74,z-R*.98)],BLUE,(70,0,0));m.poly([(x-R*.50,z-R*1.11),(x+R*.50,z-R*1.11),(x+R*.56,z-R*1.01),(x-R*.56,z-R*1.01)],WHITE)
    m.poly([(x-R*.22,z+R*.95),(x+R*.22,z+R*.95),(x+R*.27,z+R*1.22),(x+R*.12,z+R*1.12),(x,z+R*1.27),(x-R*.12,z+R*1.12),(x-R*.27,z+R*1.22)],BLUE,(70,0,0))
def teal(y,a,b): t=min(1,max(0,(y-a)/(b-a)))**1.2;return tuple(int(p+(q-p)*t) for p,q in zip((28,40,132),(38,112,150)))   # the blue foil fades to teal towards the nose
def flank(m,c,fl):                                    # measured from a photo of a patrol car: tapering check block, fluoro band, title-case Police
    b=c['belt'];suv=c['suv'];ya,yb=c['ar']+c['R']+.01,c['af']-c['R']-.24;t0,t1,lo,ob=(b-.055,b-.345,b-.555,b-.785) if suv else (b-.075,b-.27,b-.445,b-.635);n=14;d=(yb-ya)/n;top=lambda y:t0+(t1-t0)*(y-ya)/(yb-ya);h=(t0-lo)/3.05
    m.poly([(ya,lo),(yb,lo),(yb,top(yb)+.012),(ya,top(ya)+.012)],(214,70,60),(70,0,0));m.poly([(ya,lo),(yb,lo),(yb,top(yb)),(ya,top(ya))],WHITE,(60,0,0))
    for i in range(n):
        for q in range(4):
            if (i+q)&1: continue
            y0,y1=ya+i*d,ya+(i+1)*d;z0=lo+q*h;f=lambda y,z:(y,min(z,top(y)))
            if z0<top(y0): m.poly([f(y0,z0),f(y1,z0),f(y1,z0+h),f(y0,z0+h)],teal((y0+y1)/2,-.35,yb),(70,0,0))
    if c['patrol']:
        for a,e in((ya,yb),(yb+.10,c['af']-c['R']-.02),(c['ar']-c['R']-.13,c['ar']-c['R']-.02)): m.poly([(a,ob),(e,ob),(e,lo),(a,lo)],FLUO,(80,0,16))
        m.text('HIGHWAY PATROL',(ya+yb)/2+.02,(ob+lo)/2,(lo-ob)*.44,SILV,fl,1.12)
    else: m.poly([(ya,ob+.05),(yb,ob+.05),(yb,lo),(ya,lo)],(28,40,132),(70,0,0));None
    m.text('Police',yb-.42 if suv else yb-.40,(top(yb-.4)+b)/2-.012,.135 if suv else .105,(38,36,110),fl)
def flank530(m,c,fl):                                 # measured from a side photo of a patrol 530d: orange sill to tail, checks running through the rear quarter
    b=c['belt'];L2=c['L']/2;NAVY=(28,40,132);yf=c['af']-c['R']-.05;ar,R=c['ar'],c['R'];wide=[(yf,b-.43),(-.72,b-.06),(ar,b-.015),(-L2-.1,b+.045)];top=pch(wide[::-1]) if 0 else (lambda y:float(np.interp(y,[q[0] for q in wide[::-1]],[q[1] for q in wide[::-1]])))
    low=lambda y:float(np.interp(y,[-L2-.1,ar,.30,.50,yf],[.555,.525,.455,.315,.300]));ys=np.linspace(-L2-.1,yf,60)
    m.poly([(y,low(y)) for y in ys]+[(y,top(y)+.012) for y in ys[::-1]],(214,70,60),(70,0,0));m.poly([(y,low(y)) for y in ys]+[(y,top(y)) for y in ys[::-1]],WHITE,(60,0,0))
    n=20;d=(yf+L2+.1)/n;h=.152;sl=.10                                                                # blocks lean back a little, as on the car
    for i in range(n+1):
        for q in range(8):
            if (i+q)&1: continue
            z0=.30+q*h;y0=-L2-.1+i*d;a=[]
            for y,z in((y0,z0),(y0+d,z0),(y0+d,z0+h),(y0,z0+h)): y=min(yf,max(-L2-.1,y-(z-.5)*sl));a.append((y,min(max(z,low(y)),top(y))))
            if max(z for _,z in a)-min(z for _,z in a)>.004: m.poly(a,teal(y0+d/2,-.25,yf),(70,0,0))
    m.poly([(y,.215) for y in ys]+[(y,low(y)) for y in ys[::-1]],FLUO,(80,0,16))
    m.text('HIGHWAY PATROL',-.24+(.006 if fl else -.006),.372,.098,(30,26,40),fl,1.08);m.text('HIGHWAY PATROL',-.24,.378,.098,(236,238,242),fl,1.08)
    m.text('Police',yf-.58,(top(yf-.58)+b)/2+.0,.150,(52,34,110),fl);m.text('HP214',c['af']-.42,b-.075,.075,(16,16,20),fl)
def paint(name,c,livery=True,base=WHITE):
    """returns {'L','R','F','B','T'} -> map files. L and R are seen from each side, so lettering reads the right way on both."""
    L2=c['L']/2;H=c['H'];b=c['belt'];suv=c['suv'];bmw=c['bmw'];out={};top=pch(c['top']);bt=pch(c['bot']);hw=pch(c['hw'])
    for side in'LR':                                 # horizontal axis is Y; mirrored text on the side whose U runs backwards
        m=Maps(c['L']+.2,H+.2,-L2-.1,-.05,base);flip=side=='R'  # looking at the right flank the nose is to the right, so +Y runs left to right; left flank is flipped when mapped
        fl=(side=='L')
        lo=.20 if not suv else .27
        m.poly([(-L2,0),(L2,0),(L2,lo+.055),(-L2,lo+.055)],(30,31,33),RS,150)              # sill
        if livery: (flank530 if name=='530d' else flank)(m,c,fl)
        for i,d in enumerate(c['doors']):                                                                  # shut lines
            z1=b+.05;pts=[(d,z1),(d-.005,b-.2),(d-.02,lo+.18),(d-.03,lo+.10)]
            if i==2: pts=[(d-.16,z1),(d-.14,b-.12),(d-.06,b-.28),(d+.02,lo+.30),(d+.10,lo+.10)]
            if i==0: pts=[(d+.02,z1),(d+.03,b-.2),(d+.01,lo+.2),(d-.03,lo+.10)]
            m.line(pts)
        m.line([(c['doors'][0]-.03,lo+.10),(c['doors'][2]+.10,lo+.10)])
        for h in c['handles']: m.poly([(h-.11,b-.075),(h+.11,b-.070),(h+.11,b-.043),(h-.11,b-.048)],base,(45,0,0),255);m.line([(h-.10,b-.080),(h+.10,b-.076)],.008)
        yb=c['af']-.36;m.poly([(yb-.16,b-.33),(yb-.13,b-.33),(yb-.10,b-.24),(yb-.13,b-.24)],CHR if bmw else (60,60,62),CS,120)
        # glass
        g=c['side_glass'];gx=[p[0] for p in g];cx=sum(gx)/len(gx);cz=sum(p[1] for p in g)/len(g)
        out_=[(cx+(x-cx)*1.022,cz+(z-cz)*1.10) for x,z in g];m.poly(out_,(14,15,16) if bmw else CHR,(60,0,0) if bmw else CS,215);m.poly(g,GLASS,GS,170)
        for a,d in c['pillars']+c['qlight']: m.poly([(a,b),(a-.02,H),(d-.02,H),(d,b)],(13,13,14),(60,0,0),200)
        if livery: emblem(m,c['ar']-.35 if suv else c['ar']-.02 if name=='530d' else c['ar']-.42,b+.03 if suv else b+.005 if name=='530d' else b-.115,.315 if suv else .245 if name=='530d' else .175)
        # clean everything above the glass back to paint
        # lamps wrapping round the corners
        if name=='530d':
            m.poly([(L2+.1,.655),(L2-.44,.735),(L2-.52,.785),(L2-.30,.800),(L2+.1,.79)],(205,214,222),(10,0,70),140);m.poly([(L2-.10,.68),(L2-.42,.745),(L2-.40,.770),(L2-.1,.755)],(30,34,40),(15,0,0),120)
            m.poly([(-L2-.1,.80),(-L2+.36,.86),(-L2+.42,.93),(-L2+.18,.965),(-L2-.1,.96)],(150,8,12),(14,0,60),150)
        elif name=='x5':
            m.poly([(L2+.1,.88),(L2-.36,.955),(L2-.46,1.005),(L2-.25,1.030),(L2+.1,1.025)],(205,214,222),(10,0,70),140);m.poly([(L2-.10,.90),(L2-.35,.965),(L2-.34,.99),(L2-.1,.98)],(30,34,40),(15,0,0),120)
            m.poly([(-L2-.1,.93),(-L2+.30,.985),(-L2+.36,1.06),(-L2+.15,1.105),(-L2-.1,1.10)],(150,8,12),(14,0,60),150)
        else:
            m.poly([(L2+.1,.52),(L2-.42,.64),(L2-.62,.735),(L2-.30,.715),(L2+.1,.63)],(205,214,222),(10,0,70),140);m.poly([(L2-.08,.56),(L2-.40,.66),(L2-.34,.675),(L2-.08,.61)],(30,34,40),(15,0,0),120)
            m.poly([(-L2-.1,.76),(-L2+.10,.77),(-L2+.36,.90),(-L2+.40,.965),(-L2-.1,.955)],(150,8,12),(14,0,60),150)
        out[side]=m.save(f'{name}_{side}')
    # front (+Y) : horizontal axis X
    W=c['W'];m=Maps(W+.2,H+.2,-W/2-.1,-.05,base)
    nose=.98 if suv else .80 if bmw else .70
    if bmw:
        gz0,gz1=(.715,1.03) if suv else (.60,.822);gw=.375 if suv else .37
        for s in(-1,1):
            q=[(s*.022,gz0+.015),(s*(gw-.045),gz0),(s*gw,gz0+.06),(s*(gw-.02),gz1-.02),(s*(gw-.07),gz1),(s*.03,gz1)];cx=s*gw/2;cz=(gz0+gz1)/2
            m.poly([(cx+(x-cx)*1.09,cz+(z-cz)*1.12) for x,z in q],CHR,CS,250);m.poly(q,(9,9,10),(110,0,0),60)
            for k in range(1,9): x=s*(.022+(gw-.03)*k/9);m.line([(x,gz0+.02),(x,gz1-.02)],.012,(66,68,72),150)
        lz=.675 if not suv else .905;lt=.805 if not suv else 1.035
        for s in(-1,1):
            lens=[(s*(gw+.012),lz+.030),(s*(W/2-.16),lz-.012),(s*(W/2+.1),lz+.022),(s*(W/2+.1),lt),(s*(W/2-.12),lt),(s*(gw+.012),lt-.022)];m.poly(lens,(24,27,32),(10,0,0),120);m.line(lens+lens[:1],.007,(150,155,160),200)
            for k in(0,1):
                x=s*(gw+.105+k*.165);w_=.062;zc_=(lz+lt)/2+.004;hh_=(lt-lz)*.33
                m.line([(x+s*w_,zc_+hh_*.9),(x-s*w_*.75,zc_+hh_*.75),(x-s*w_,zc_),(x-s*w_*.70,zc_-hh_),(x+s*w_*.7,zc_-hh_*1.05)],.0125,(246,249,255),200)
                a=m.P([(x+s*w_,zc_+hh_*.9),(x-s*w_*.75,zc_+hh_*.75),(x-s*w_,zc_),(x-s*w_*.70,zc_-hh_),(x+s*w_*.7,zc_-hh_*1.05)]);m.ds.line(a,fill=(5,0,170),width=5)
                m.ell(x+s*.012,zc_,.023,.023,(120,130,142),(5,80,0),230);m.ell(x+s*.012,zc_,.013,.013,(225,232,240),(4,0,30),230)
        z0=.24 if not suv else .33
        m.poly([(-.50,z0),(.50,z0),(.56,z0+.12),(-.56,z0+.12)],(12,12,13),(200,0,0),60)
        for s in(-1,1): m.poly([(s*.60,z0+.01),(s*(W/2-.12),z0+.04),(s*(W/2-.09),z0+.20),(s*.66,z0+.13)],(14,14,15),(200,0,0),80)
        for k in range(4): m.line([(-.5,z0+.02+k*.027),(.5,z0+.02+k*.027)],.006,(40,40,42),110)
    else:
        q=[(-.62,.42),(-.40,.25),(.40,.25),(.62,.42),(.50,.60),(.30,.645),(-.30,.645),(-.50,.60)];m.poly([(x*1.05,.45+(z-.45)*1.07) for x,z in q],CHR,CS,250);m.poly(q,(10,10,11),(110,0,0),60)
        for k in range(9): z=.275+k*.042;m.line([(-.62,z),(.62,z)],.013,(74,76,80),150)
        for s in(-1,1): m.poly([(s*.56,.60),(s*(W/2-.10),.545),(s*(W/2+.1),.58),(s*(W/2+.1),.70),(s*(W/2-.15),.695),(s*.58,.655)],(38,42,48),(12,0,0),140);[m.ell(s*(.66+k*.09),.617,.032,.026,(238,244,250),(5,0,210),170) for k in range(2)]
        for s in(-1,1): m.poly([(s*.70,.27),(s*(W/2-.12),.32),(s*(W/2-.10),.44),(s*.76,.40)],(14,14,15),(200,0,0),80)
    m.poly([(-.19,.385 if not suv else .50),(.19,.385 if not suv else .50),(.19,.49 if not suv else .605),(-.19,.49 if not suv else .605)],(238,240,242),(90,0,0),230);m.text('DRS 95',0,.437 if not suv else .553,.072,(20,30,90),True)
    out['F']=m.save(f'{name}_F')
    # back
    m=Maps(W+.2,H+.2,-W/2-.1,-.05,base);s2=suv
    zl=.80 if not suv else .93;zu=.965 if not suv else 1.105
    if not bmw: zl,zu=.76,.955
    for s in(-1,1):
        m.poly([(s*.42,zl+.05),(s*(W/2-.1),zl),(s*(W/2+.1),zl),(s*(W/2+.1),zu),(s*(W/2-.1),zu),(s*.44,zu-.02)],(150,8,12),(14,0,60),150)
        m.poly([(s*.47,zl+.075),(s*(W/2-.12),zl+.045),(s*(W/2-.12),zl+.075),(s*.47,zl+.10)],(255,70,60),(14,0,170),180)
        m.poly([(s*.47,zu-.055),(s*.70,zu-.05),(s*.70,zu-.03),(s*.47,zu-.035)],(235,235,235),(14,0,30),180)
    if not bmw: m.poly([(-.45,zu-.045),(.45,zu-.045),(.45,zu-.02),(-.45,zu-.02)],(190,14,18),(14,0,120),180)
    tb=.60 if not suv else .70
    m.line([(-.62,zu+.02),(-.60,tb+.02),(-.52,tb),(.52,tb),(.60,tb+.02),(.62,zu+.02)])
    zb=.34 if not suv else .44
    m.poly([(-W/2+.12,zb-.10),(W/2-.12,zb-.10),(W/2-.16,zb+.05),(-W/2+.16,zb+.05)],(26,27,28),RS,130)
    for s in(-1,1): m.poly([(s*.50,zb-.03),(s*.68,zb-.03),(s*.67,zb+.02),(s*.51,zb+.02)],CHR,CS,220);m.poly([(s*.52,zb-.02),(s*.66,zb-.02),(s*.65,zb+.012),(s*.53,zb+.012)],(8,8,8),RS,60)
    pz=(tb+zl)/2+.055 if not suv else .84
    m.poly([(-.19,pz-.05),(.19,pz-.05),(.19,pz+.055),(-.19,pz+.055)],(238,240,242),(90,0,0),230);m.text('DRS 95',0,pz+.002,.072,(20,30,90))
    if livery:
        m.poly([(-.60,zu-.005),(.60,zu-.005),(.60,zu+.055),(-.60,zu+.055)],LIME,(80,0,16));h=(zl-tb)/3;m.text('HIGHWAY PATROL' if c['patrol'] else 'POLICE',0,zu+.026,.036,(20,22,24),False,1.3)
        for s in(-1,1):
            for i in range(10 if name=='530d' else 3):
                for q in range(3):
                    if not (i+q)&1: x=s*(.235+i*.065);m.poly([(x,tb+q*h),(x+s*.065,tb+q*h),(x+s*.065,tb+q*h+h),(x,tb+q*h+h)],(28,40,132),(70,0,0))
        m.poly([(-W/2+.17,tb-.095),(W/2-.17,tb-.095),(W/2-.17,tb-.02),(-W/2+.17,tb-.02)] if name!='530d' else [(-W/2-.1,tb-.17),(W/2+.1,tb-.17),(W/2+.1,tb-.01),(-W/2-.1,tb-.01)],FLUO if c['patrol'] else (28,40,132),(80,0,16));m.text('HIGHWAY PATROL' if c['patrol'] else 'POLICE',0,tb-.057,.045,SILV if c['patrol'] else WHITE)
    if suv:                                                                                             # tailgate glass sits on the back of the cabin
        q=[(-.62,1.20),(.62,1.20),(.54,1.56),(-.54,1.56)];m.poly([(x*1.03,1.38+(z-1.38)*1.06) for x,z in q],(14,14,15),(60,0,0),215);m.poly(q,GLASS,GS,170)
    out['B']=m.save(f'{name}_B')
    # top: horizontal X, vertical Y
    m=Maps(W+.2,c['L']+.2,-W/2-.1,-L2-.1,base);rf=c['roof'];y0=rf[0][0]
    R=pch(rf);ys=np.linspace(rf[-1][0],y0,400);zs=R(ys);hi=ys[zs>H-.085];yt,yr=hi.max(),hi.min();G=pch(c['gw'])
    wb,wt=float(G(y0-.12))-.05,float(G(yt))*(1-c['tumble'])-.06
    m.poly([(-wb-.05,y0+.05),(wb+.05,y0+.05),(wb+.03,y0-.02),(-wb-.03,y0-.02)],(16,16,17),RS,120)                 # scuttle and wipers
    wid=lambda y:float(G(y))*(1-c['tumble']*max(0,min(1,(float(R(y))-b)/(H-b)))**1.12)
    def pane(a,z,k): q=np.linspace(a,z,24);m.poly([(-wid(y)*k,y) for y in q]+[(wid(y)*k,y) for y in q[::-1]],(12,13,14),RS,200);m.poly([(-wid(y)*(k-.03),y) for y in q[1:-1]]+[(wid(y)*(k-.03),y) for y in q[1:-1][::-1]],GLASS,GS,170)
    pane(y0-.02,yt+.02,.95)
    for s,x in((1,-.45),(1,.12)): m.line([(x,y0-.02),(x+.42,y0-.07)],.016,(10,10,10),230)
    ye=rf[-1][0]
    if not suv: pane(ye+.13,yr+.02,.93)
    else: m.poly([(-.62,ye+.05),(.62,ye+.05),(.56,ye+.34),(-.56,ye+.34)],GLASS,GS,170)
    yh=float(y0)+.07;m.line([(-.80,L2-.12),(-.74,yh+.5),(-.70,yh)],.008);m.line([(.80,L2-.12),(.74,yh+.5),(.70,yh)],.008);m.line([(-.70,yh),(.70,yh)],.008);m.line([(-.66,L2-.13),(.66,L2-.13)],.007)
    for s in(-1,1): m.line([(s*.40,L2-.2),(s*.56,yh+.1)],.02,tuple(int(v*.95) for v in base),225)                    # bonnet creases
    if not suv: m.line([(-.72,ye+.05),(.72,ye+.05)],.008);m.line([(-.74,-L2+.05),(-.72,ye+.05)],.007);m.line([(.74,-L2+.05),(.72,ye+.05)],.007)
    if livery:
        m.text('Police',0,(yh+L2)/2+.06,.26,(38,36,110),False,1.0,180);m.text('HP 214' if c['patrol'] else 'GD 37',0,yr+.22 if not suv else yr+.30,.24,(18,18,22))
    out['T']=m.save(f'{name}_T');return out
# ---------------------------------------------------------------- materials
def nodes(m): m.use_nodes=True;return m.node_tree.nodes,m.node_tree.links
def simple(n,col,rough=.5,metal=0,coat=0,emit=0,trans=0):
    m=bpy.data.materials.get(n) or bpy.data.materials.new(n);N,_=nodes(m);p=N['Principled BSDF'];p.inputs['Base Color'].default_value=(*[(v/255)**2.2 for v in col],1);p.inputs['Roughness'].default_value=rough;p.inputs['Metallic'].default_value=metal;p.inputs['Coat Weight'].default_value=coat
    if emit: p.inputs['Emission Color'].default_value=p.inputs['Base Color'].default_value;p.inputs['Emission Strength'].default_value=emit
    return m
def mapped(n,files):
    m=bpy.data.materials.new(n);N,L=nodes(m);p=N['Principled BSDF'];uv=N.new('ShaderNodeUVMap');uv.uv_map='p'
    def img(f,srgb): t=N.new('ShaderNodeTexImage');t.image=bpy.data.images.load(f);t.image.colorspace_settings.name='sRGB' if srgb else 'Non-Color';t.extension='EXTEND';L.new(uv.outputs[0],t.inputs[0]);return t
    c,s,b=img(files[0],True),img(files[1],False),img(files[2],False);L.new(c.outputs[0],p.inputs['Base Color']);sep=N.new('ShaderNodeSeparateColor');L.new(s.outputs[0],sep.inputs[0]);L.new(sep.outputs[0],p.inputs['Roughness']);L.new(sep.outputs[1],p.inputs['Metallic'])
    L.new(c.outputs[0],p.inputs['Emission Color']);mu=N.new('ShaderNodeMath');mu.operation='MULTIPLY';mu.inputs[1].default_value=2.2;L.new(sep.outputs[2],mu.inputs[0]);L.new(mu.outputs[0],p.inputs['Emission Strength'])
    bp=N.new('ShaderNodeBump');bp.inputs['Distance'].default_value=.012;bp.inputs['Strength'].default_value=.9;L.new(b.outputs[0],bp.inputs['Height']);L.new(bp.outputs[0],p.inputs['Normal'])
    p.inputs['Coat Weight'].default_value=.6;p.inputs['Coat Roughness'].default_value=.03;return m
def mesh(n,v,f,mats,smooth=True):
    me=bpy.data.meshes.new(n);me.from_pydata([tuple(map(float,q)) for q in v],[],f);me.update();o=bpy.data.objects.new(n,me);bpy.context.scene.collection.objects.link(o)
    for m in mats: me.materials.append(m)
    me.polygons.foreach_set('use_smooth',[smooth]*len(me.polygons));return o
def project(o,c):                                     # choose a paint map per face from the way it points
    me=o.data;uv=me.uv_layers.new(name='p');L2=c['L']/2;W=c['W'];H=c['H'];su,sv,wu=c['L']+.2,H+.2,W+.2;suv=c['suv']
    for p in me.polygons:
        n=p.normal;x,y,z=p.center;cab=o.name=='cabin'
        if cab: k='T' if n.z>.62 or (abs(n.y)>.35 and abs(n.x)<.62 and not(suv and y<-1.9)) else 'B' if suv and y<-1.9 and n.y<-.4 and abs(n.x)<.62 else 'S'
        else: k='F' if n.y>.55 and abs(n.x)<.80 else 'B' if n.y<-.55 and abs(n.x)<.80 else 'T' if n.z>.72 else 'S'
        if k=='S': k='R' if x>0 else 'L'
        p.material_index='LRFBT'.index(k)
        for li in p.loop_indices:
            a,b,q=me.vertices[me.loops[li].vertex_index].co
            uv.data[li].uv={'L':((b+L2+.1)/su,(q+.05)/sv),'R':((b+L2+.1)/su,(q+.05)/sv),'F':((a+W/2+.1)/wu,(q+.05)/sv),'B':((a+W/2+.1)/wu,(q+.05)/sv),'T':((a+W/2+.1)/wu,(b+L2+.1)/su)}[k]
def loft(name,rows,mats):                              # rows: list of rings (same length), capped at both ends
    n=len(rows[0]);v=[p for r in rows for p in r];f=[]
    for i in range(len(rows)-1):
        for j in range(n): a,b=i*n+j,i*n+(j+1)%n;f.append((a,b,b+n,a+n))
    f.append(tuple(range(n-1,-1,-1)));f.append(tuple((len(rows)-1)*n+j for j in range(n)));o=mesh(name,v,f,mats)
    bpy.context.view_layer.objects.active=o;o.select_set(True);bpy.ops.object.mode_set(mode='EDIT');bpy.ops.mesh.select_all(action='SELECT');bpy.ops.mesh.normals_make_consistent(inside=False);bpy.ops.object.mode_set(mode='OBJECT');o.select_set(False);return o
def spow(a,p): return np.sign(a)*np.abs(a)**p
def build(name,livery=True,base=WHITE,bar=True):
    c=CARS[name];L2=c['L']/2;files=paint(name+('' if livery else 'c'),c,livery,base) if name in CARS else 0
    pm=[mapped(name+k,files[k]) for k in'LRFBT'];top,bot,hw,G,R=(pch(c[k]) for k in('top','bot','hw','gw','roof'));parts=[]
    # lower body: superellipse sections with a shoulder line and tucked sills
    t=np.linspace(0,1,150);ys=-L2*np.cos(np.pi*(.5*t+.5*(t+np.sin(2*np.pi*t)*.06)));ys[0],ys[-1]=-L2,L2;ys=np.sort(ys);th=np.linspace(0,2*np.pi,128,endpoint=False);rows=[]
    b=c['belt']
    for y in ys:
        zt,zb,w=top(y),bot(y),hw(y);z0=zb+(zt-zb)*.60;end=min(1,(L2-abs(y))/.30);nu=4.2+1.0*end;nl=6.5+2.5*end
        ct,st=np.cos(th),np.sin(th);n=np.where(st>0,nu,nl);x=w*spow(ct,2/n);z=z0+np.where(st>0,(zt-z0),(z0-zb))*spow(st,2/n)
        q=(z-z0)/(zt-z0);x=x*(1-.045*np.clip(-(z-z0)/(z0-zb),0,1)**1.5);x=x+np.sign(x)*.012*end*np.exp(-((z-(b-.115))/.028)**2)*(abs(x)>w*.7)-np.sign(x)*.016*end*np.exp(-((z-(b-.32))/.10)**2)*(abs(x)>w*.7)
        z=z+np.where(st>.5,.012*end*np.exp(-((abs(x)-w*.60)/.07)**2)*(1 if y>.9 else .3),0)
        rows.append([(a,y,h) for a,h in zip(x,z)])
    body=loft('body',rows,pm)
    # cabin
    yg=np.linspace(c['roof'][-1][0],c['roof'][0][0],110);rows=[];z1=b-.10
    for y in yg:
        zr=max(R(y),z1+.02);w=G(y);ct,st=np.cos(th),np.sin(th);n=np.where(st>0,4.6 if not c['suv'] else 5.4,8);x=w*spow(ct,2/n);z=z1+.0+np.where(st>0,(zr-z1),.05)*spow(st,2/n);x=x*(1-c['tumble']*np.clip((z-b)/(c['H']-b),0,1)**1.12);rows.append([(a,y,h) for a,h in zip(x,z)])
    cab=loft('cabin',rows,pm)
    # wheel openings
    blk=simple('liner',(9,9,10),.95)
    for y in(c['af'],c['ar']):
        bpy.ops.mesh.primitive_cylinder_add(vertices=72,radius=c['R']+.058,depth=4,location=(0,y,c['R']+.012),rotation=(0,math.pi/2,0));cut=bpy.context.object;cut.data.materials.append(blk)
        bpy.context.view_layer.objects.active=body;md=body.modifiers.new('a','BOOLEAN');md.object=cut;md.operation='DIFFERENCE';md.solver='EXACT';bpy.ops.object.modifier_apply(modifier='a');bpy.data.objects.remove(cut)
        bpy.ops.mesh.primitive_cylinder_add(vertices=48,radius=c['R']+.075,depth=c['W']-.42,location=(0,y,c['R']+.012),rotation=(0,math.pi/2,0));bpy.context.object.data.materials.append(blk);parts.append(bpy.context.object)
    project(body,c);project(cab,c)
    for o in(body,cab): o.data.set_sharp_from_angle(angle=math.radians(50));parts.append(o)
    # wheels
    tyre=simple('tyre',(20,20,21),.85);rim=simple('rim',(150,153,158),.28,.9);disc=simple('disc',(96,97,99),.35,.9);dark=simple('dark',(14,14,15),.6)
    for y in(c['af'],c['ar']):
        for s in(-1,1):
            X=s*(hw(y)-.118 if not c['suv'] else hw(y)-.125);Rr=c['R'];ri=c['rim'];wd=.118
            prof=[(-wd,ri-.01),(-wd,Rr-.045),(-wd*.86,Rr-.012),(-wd*.6,Rr),(wd*.6,Rr),(wd*.86,Rr-.012),(wd,Rr-.045),(wd*.97,ri+.02),(wd*.86,ri-.004)];nn=64;v=[(X+s*a,y+r*math.cos(q),c['R']+r*math.sin(q)) for q in np.linspace(0,2*math.pi,nn,endpoint=False) for a,r in prof];k=len(prof)
            parts.append(mesh('tyre',v,[(i*k+j,i*k+j+1,((i+1)%nn)*k+j+1,((i+1)%nn)*k+j) for i in range(nn) for j in range(k-1)],[tyre]))
            prof=[(wd*.86,ri),(wd*.95,ri-.006),(wd*.86,ri-.022),(-.02,ri-.035)];k=4;v=[(X+s*a,y+r*math.cos(q),c['R']+r*math.sin(q)) for q in np.linspace(0,2*math.pi,nn,endpoint=False) for a,r in prof]
            parts.append(mesh('lip',v,[(i*k+j,i*k+j+1,((i+1)%nn)*k+j+1,((i+1)%nn)*k+j) for i in range(nn) for j in range(3)],[rim]))
            for r,d,m,xx in((.155,.03,disc,.0),(ri-.03,.01,dark,-.035)): bpy.ops.mesh.primitive_cylinder_add(vertices=48,radius=r,depth=d,location=(X+s*xx,y,c['R']),rotation=(0,math.pi/2,0));bpy.context.object.data.materials.append(m);parts.append(bpy.context.object)
            ns=10
            for i in range(ns):
                for off in(-.075,.075):
                    a=2*math.pi*i/ns+math.pi/2;v=[]
                    for r,ww,dx,aa in((.045,.015,wd*.66,a+off*.4),(ri*.55,.0095,wd*.64,a+off*.7),(ri-.012,.0115,wd*.84,a+off)):
                        cy,cz=r*math.cos(aa),r*math.sin(aa);tx,tz=-math.sin(aa)*ww,math.cos(aa)*ww
                        v+=[(X+s*dx,y+cy-tx,c['R']+cz-tz),(X+s*dx,y+cy+tx,c['R']+cz+tz),(X+s*(dx-.035),y+cy+tx*1.2,c['R']+cz+tz*1.2),(X+s*(dx-.035),y+cy-tx*1.2,c['R']+cz-tz*1.2)]
                    o=mesh('spoke',v,[(q*4+j,q*4+(j+1)%4,q*4+4+(j+1)%4,q*4+4+j) for q in(0,1) for j in range(4)],[rim],False);md=o.modifiers.new('b','BEVEL');md.width=.004;parts.append(o)
            bpy.ops.mesh.primitive_uv_sphere_add(radius=.062,location=(X+s*wd*.55,y,c['R']),segments=24,ring_count=12);o=bpy.context.object;o.scale=(.35,1,1);o.data.materials.append(rim);parts.append(o);bpy.ops.object.shade_smooth()
    # mirrors
    pc=simple('paint'+name+str(livery),base,.22,0,.6)
    for s in(-1,1):
        yb=c['side_glass'][0][0]-.12;zb=b+.075;xw=float(G(yb))
        for (sx_,sy_,sz_),dy,mt,bv in(((.205,.105,.135),0,pc,.040),((.175,.02,.105),-.050,simple('mglass',(70,80,92),.03,1),.008)):
            bpy.ops.mesh.primitive_cube_add(size=1,location=(s*(xw+.150),yb+dy,zb+.045));o=bpy.context.object;o.scale=(sx_,sy_,sz_);bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);md=o.modifiers.new('b','BEVEL');md.width=bv;md.segments=5;o.data.materials.append(mt);bpy.ops.object.shade_smooth();parts.append(o)
        bpy.ops.mesh.primitive_cube_add(size=1,location=(s*(xw+.04),yb,zb-.01));o=bpy.context.object;o.scale=(.12,.04,.03);o.data.materials.append(dark);parts.append(o)
    if bar and livery:                                 # roof light bar
        zb=float(R(c['bar']))-.004;rd=simple('red',(150,6,8),.10,0,.6,.35);bl=simple('blue',(6,24,150),.10,0,.6,.45);wh=simple('alley',(20,22,26),.15,0,.5)
        def box(x,y,z,sx,sy,sz,m,bv=.015): bpy.ops.mesh.primitive_cube_add(size=1,location=(x,y,z));o=bpy.context.object;o.scale=(sx,sy,sz);bpy.ops.object.transform_apply(location=False,rotation=False,scale=True);md=o.modifiers.new('b','BEVEL');md.width=bv;md.segments=3;o.data.materials.append(m);bpy.ops.object.shade_smooth();parts.append(o)
        y=c['bar'];box(0,y,zb+.012,1.16,.26,.025,dark)
        for s,m in((-1,rd),(1,bl)):
            for k in range(3): box(s*(.21+k*.155),y,zb+.042,.150,.25,.042,m,.014)
        box(0,y,zb+.041,.255,.25,.042,wh,.014)
        for s in(-1,1): box(s*.52,y,zb-.008,.05,.10,.03,dark,.006)
        bpy.ops.mesh.primitive_cylinder_add(vertices=8,radius=.004,depth=.42,location=(.28,c['bar']-.55,float(R(c['bar']-.55))+.2));bpy.context.object.data.materials.append(dark);parts.append(bpy.context.object)
    root=bpy.data.objects.new('car',None);bpy.context.scene.collection.objects.link(root)
    for o in parts: o.parent=root
    return root,c
def reset(samples=48,w=512,h=384):
    bpy.ops.wm.read_factory_settings(use_empty=True);s=bpy.context.scene;s.render.engine='CYCLES';s.cycles.samples=samples;s.cycles.use_denoising=True;s.cycles.denoiser='OPENIMAGEDENOISE';s.cycles.device='CPU';s.render.resolution_x=w;s.render.resolution_y=h;s.render.image_settings.file_format='PNG';s.view_settings.view_transform='AgX';s.view_settings.look='AgX - Medium High Contrast';s.cycles.max_bounces=5
    s.world=bpy.data.worlds.new('w');s.world.use_nodes=True;return s
def camera(loc,look,lens=50,ortho=0):
    cd=bpy.data.cameras.new('c');cd.lens=lens
    if ortho: cd.type='ORTHO';cd.ortho_scale=ortho
    o=bpy.data.objects.new('c',cd);bpy.context.scene.collection.objects.link(o);o.location=loc;o.rotation_euler=(Vector(look)-Vector(loc)).to_track_quat('-Z','Y').to_euler();bpy.context.scene.camera=o;return o
def area(loc,look,size,power,col=(1,1,1),sy=None):
    l=bpy.data.lights.new('a','AREA');l.size=size;l.energy=power;l.color=col
    if sy: l.shape='RECTANGLE';l.size_y=sy
    o=bpy.data.objects.new('a',l);bpy.context.scene.collection.objects.link(o);o.location=loc;o.rotation_euler=(Vector(look)-Vector(loc)).to_track_quat('-Z','Y').to_euler();return o
def studio(k=1.0):                                    # lights that do not mirror in the glass; reflections come from the soft gradient sky alone
    for a in((((0,0,6),(0,0,0),5,800*k,(1,1,1)),8),(((5.5,4.5,3),(0,0,.6),3.4,430*k,(1,.97,.93)),None),(((-5.5,-3.5,3),(0,0,.6),3.4,320*k,(.8,.9,1)),None)): area(*a[0],sy=a[1]).visible_glossy=False
def sky(s,top,hor,st):                                # soft gradient world so the paint has something to reflect
    N=s.world.node_tree.nodes;L=s.world.node_tree.links;bg=N['Background'];bg.inputs[1].default_value=st;g=N.new('ShaderNodeTexCoord');sp=N.new('ShaderNodeSeparateXYZ');q=N.new('ShaderNodeValToRGB');L.new(g.outputs['Generated'],sp.inputs[0]);L.new(sp.outputs[2],q.inputs[0]);L.new(q.outputs[0],bg.inputs[0])
    e=q.color_ramp.elements;e[0].position=.0;e[0].color=(.10,.10,.10,1);e[1].position=1;e[1].color=(*top,1);k=e.new(.02);k.color=(*hor,1)
def render(p): bpy.context.scene.render.filepath=p;bpy.ops.render.render(write_still=True)
