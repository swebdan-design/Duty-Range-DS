#!/usr/bin/env python3
"""Bots that play whole modes through the real controls. Usage: play.py <qual|house|judge|speed|reload|lane|abuse> <0 glock|1 acar> [shotdir]"""
import sys,os,math,collections
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from ds import *
what,wep=sys.argv[1],int(sys.argv[2]);d=DS(shots=(sys.argv[3] if len(sys.argv)>3 else 'shots')+f'/{what}{wep}')  # env PAUSE=n shifts the random seed (weather, traffic, road)
M=dict(qual=0,house=1,judge=2,speed=3,reload=4,lane=5,abuse=5,yard=5,drive=6,driveterm=6,drivekeys=6,driveeasy=6,drivehard=6,stunt=6)[what];PLAY=2;RESULT=3;D={}
FIRE=Keys.KEY_L
def figs():
    r=[]
    for i in range(10):
        o=i*36
        if d.b('fig',o): r.append(dict(i=i,threat=d.b('fig',o+1),done=d.b('fig',o+2),kind=d.i('fig',o+4),x=d.f('fig',o+12),z=d.f('fig',o+16),turn=d.f('fig',o+20),los=d.b('fig',o+33)))
    return r
def on_view(aim):
    if d.b('weaponView')!=(0 if aim else 1): d.up();d.run(3)
    if d.b('weaponView')!=(0 if aim else 1): d.tap(128,184);d.run(3)
def service():
    """whatever is wrong with the gun, fix it on the touch screen"""
    for _ in range(12):
        w=d.W()
        if w['chamber'] and w['magIn'] and w['cocked'] and not w['locked'] and not w['dud']: break
        on_view(False);w=d.W();g=d.pist()
        if w['chamber'] and (w['dud'] or not w['cocked']): d.tap(*((185,108) if g else (92,120)));d.rack()
        elif w['magIn'] and w['rounds']==0: d.drag((185,108) if g else (92,120),(185,150) if g else (92,165),6);d.up();d.run(20)
        elif not w['magIn']: d.insert(0 if w['spare'][0]>=0 else 1)
        else: d.rack()
    d.run(30);on_view(True)
def ok(): w=d.W();return w['chamber'] and w['cocked'] and not w['locked'] and not w['dud']
def fire(): d.key(FIRE,2);d.run(16)
def shoot(yaw,pit): d.aim_to(yaw,pit,40);d.run(4);fire()
def start():
    d.menu(M,wep);d.run(8);d.shot('00_load');service();print('loaded',d.W())
def result(): d.up();d.run(50);d.shot('99_result');print(what,wep,'state',d.i('state'),'score',d.i('score'),'shots',d.i('shots'),'hits',d.i('hits'),'pen',d.i('penalties'),'frames',d.u32('frames'))
if not what.startswith('drive') and what!='stunt': start()
if what in('qual','reload'):
    n=0;last=-1
    for _ in range(2500):
        if d.i('state')!=PLAY: break
        dist=d.f('targetDist');p=math.atan((1.32-1.62)/dist)
        if d.i('phase')==2 and d.f('targetTurn')<.3:
            if not ok(): d.run(2);d.up();service();continue
            if what=='qual' and d.i('stage')!=last: last=d.i('stage');n=0;d.aim_to(0,p);d.run(10);d.shot(f'stage{last}')
            if what=='reload' or n<[4,6,6,4,4,6][last]: shoot(0,p);n+=1
            else: d.run(10)
        else: d.aim_to(0,p,5);d.run(5)
    result();assert d.i('state')==RESULT and d.i('score' if what=='qual' else 'hits')>=(240 if what=='qual' else 6)
elif what in('judge','speed'):
    k=0;t0=d.u32('frames')
    while d.u32('frames')-t0<9000:
        if d.i('state')!=PLAY: break
        if not ok() and d.i('phase')==2: d.up();service()
        t=[f for f in figs() if f['threat'] and not f['done'] and f['turn']<.4]
        if t and d.i('phase')==2:
            f=t[0];r=math.atan2(f['x']-d.f('eyeX'),f['z']-d.f('eyeZ'));p=math.atan((1.26-1.62)/math.hypot(f['z'],f['x']))
            [(d.aim_to(r,p,25,.004),d.run(3)) for _ in range(2)];d.aim_to(r,p,10,.004);k+=1   # sights steady before the trigger
            if k in(2,6): d.shot(f'engage{k}')
            h=d.i('hits');q=d.i('shots');z=d.f('aimX'),d.f('aimY'),d.f('muzX'),d.f('muzY');fire()
            if d.i('hits')==h: print('   miss: wanted',round(r,3),round(p,3),'aim, muzzle',[round(v,3) for v in z],'fired',d.i('shots')-q,'pen',d.b('pen'),'at',(round(d.px),round(d.py)),'phase',d.i('phase'),'fig',f)
        else:
            if k==4 and figs(): d.shot('hold');k+=1
            d.aim_to(0,-.03,3);d.run(1)
    result();assert d.i('state')==RESULT and d.i('penalties')<=2 and d.i('score')>=(600 if what=='judge' else 8)
elif what=='lane':
    x0,z0=d.f('eyeX'),d.f('eyeZ');p=lambda:math.atan((1.32-1.62)/(d.f('targetDist')-d.f('eyeZ')))
    d.aim_to(0,p());m=keymask(Keys.KEY_UP);d.e.input.keypad_add_key(m);d.run(150);d.shot('walk');d.e.input.keypad_rm_key(m);d.run(40)
    print('walked to z',d.f('eyeZ'));assert 3<d.f('eyeZ')<5
    for _ in range(3): d.aim_to(0,p());d.run(8);fire()
    s=d.i('score');d.shot('closer');assert s>=27
    m=keymask(Keys.KEY_X);d.e.input.keypad_add_key(m);d.run(330);d.e.input.keypad_rm_key(m);d.run(20);d.shot('at_target');print('z',d.f('eyeZ'))
    d.aim_to(1.6,0,200);d.run(20);d.shot('turned');fire();print('unsafe arc penalties',d.i('penalties'));assert d.i('penalties')==1
    d.up();d.run(5);d.key(Keys.KEY_START);d.shot('pause');d.tap(128,125);d.run(5);assert d.i('state')==1
elif what=='abuse': # wrong handling must behave like a real gun
    on_view(False);w=d.W();g=d.pist()
    assert w['rounds']>0,'this check needs a gun with a magazine; the golden gun holds one round'
    d.rack();w2=d.W();assert w2['rounds']==w['rounds']-1 and w2['chamber'];print('racking a loaded gun ejects a round',w2)
    on_view(False);d.drag((185,108) if g else (92,120),(185,150) if g else (92,165),6);d.up();d.run(20);w3=d.W();assert not w3['magIn'] and w3['chamber'];d.shot('chambered_no_mag')
    on_view(True);d.touch(128,96);d.run(30);d.key(FIRE);d.run(20);w4=d.W();assert d.i('shots')==1 and not w4['chamber'] and not w4['locked'];print('last round fires with mag out, action closes',w4)
    d.key(FIRE);d.run(5);assert not d.W()['cocked'] and d.i('shots')==1;print('click');d.up();service();assert ok()
    n=d.i('shots');d.up();d.run(3);d.key(FIRE);assert d.i('shots')==n;print('no shot from low ready')
elif what=='house':
    C=1.4;solid='#c';HOUSE=['###############','#####..S..#####','#####.....#####','#######D#######','#t....#.#....t#','#.cc..D.D..c..#','#....t#.#t....#','#######.#######','#t..c.#.#.....#','#.....D...t.c.#','#...t.#.#....t#','###D###D#######','#....#....c..t#','#.t..D........#','#..c.#..t..c..#','#t...#.......X#','###############']
    cell=lambda:(int(d.f('eyeZ')//C),int(math.floor(d.f('eyeX')/C+7.5)))
    def path(a,b):
        q=collections.deque([a]);pr={a:None}
        while q:
            u=q.popleft()
            if u==b: break
            for dr,dc in((0,1),(1,0),(0,-1),(-1,0)):
                v=(u[0]+dr,u[1]+dc)
                if v not in pr and HOUSE[v[0]][v[1]] not in solid: pr[v]=u;q.append(v)
        r=[];u=b
        while u: r.append(u);u=pr[u]
        return r[::-1]
    held=0
    def hold(k):
        global held
        if held!=k:
            if held: d.e.input.keypad_rm_key(keymask(held))
            if k: d.e.input.keypad_add_key(keymask(k))
            held=k
    while d.i('phase')!=2: d.aim_to(0,0,3);d.run(2)
    goals=[(5,3) and (5,5),(5,9),(9,5),(9,9),(13,3),(13,8),(15,13)];shotn=0;fr=0;miss=0
    for gi,go in enumerate(goals):
        if d.i('state')!=PLAY: break
        w=d.W()
        if d.pist() and w['magIn'] and w['rounds']<=6 and max(w['spare'])>0: hold(0);d.up();on_view(False);d.drag((185,108) if w['type'] in(3,) else (92,120),(185,150) if w['type'] in(3,) else (92,165),6);d.up();d.run(20);service() # top up between rooms
        for it in range(1500):
            if d.i('state')!=PLAY: break
            if not ok(): hold(0);d.up();service()
            t=[f for f in figs() if f['threat'] and not f['done'] and f['los']];hid=[f for f in figs() if f['kind']==6 and f['los'] and not f['done']]
            if t:
                hold(0);f=min(t,key=lambda f:math.hypot(f['x']-d.f('eyeX'),f['z']-d.f('eyeZ')));dx,dz=f['x']-d.f('eyeX'),f['z']-d.f('eyeZ');a=math.atan2(dx,dz);c=d.f('aimX');a=c+(a-c+math.pi)%(2*math.pi)-math.pi
                d.aim_to(a,math.atan(-.36/math.hypot(dx,dz)),16,.012);d.run(7 if d.pist() else 3);shotn+=1
                if shotn in(2,5,9): d.shot(f'engage{shotn}')
                h0=d.i('hits');fire();miss=0 if d.i('hits')>h0 else miss+1
                if miss>=2: d.e.input.keypad_add_key(keymask(Keys.KEY_UP));d.run(14);d.e.input.keypad_rm_key(keymask(Keys.KEY_UP));d.run(4);miss=0
                continue
            if hid:
                hold(0);f=hid[0];dx,dz=f['x']-d.f('eyeX'),f['z']-d.f('eyeZ');a=math.atan2(dx,dz);c=d.f('aimX');a=c+(a-c+math.pi)%(2*math.pi)-math.pi;d.aim_to(a,-.05,12,.02);d.key(Keys.KEY_SELECT)
                if gi<9: d.shot(f'challenge{gi}')
                d.run(6);continue
            p=path(cell(),go)
            if len(p)<2: break
            n=p[1];tx,tz=(n[1]-7)*C,(n[0]+.5)*C;a=math.atan2(tx-d.f('eyeX'),tz-d.f('eyeZ'));c=d.f('aimX');a=c+(a-c+math.pi)%(2*math.pi)-math.pi
            if abs(a-c)>.25: hold(0);d.aim_to(a,-.02,30,.08)
            else: hold(Keys.KEY_UP);d.aim_to(a,-.02,4,.01);d.run(2)
            fr+=1
            if fr in(6,40,90): d.shot(f'walk{fr}')
        hold(0)
        print('room',go,'cell',cell(),'taken',d.i('taken'),'figs',[(f['kind'],f['threat']) for f in figs()],'score',d.i('score'));d.shot(f'room{gi}')
    result();assert d.i('state')==RESULT and d.i('taken')<3 and d.i('score')>400
elif what=='yard': # out the back door, across the yard, into the car
    def walk(tx,tz):
        for _ in range(500):
            dx,dz=tx-d.f('eyeX'),tz-d.f('eyeZ')
            if math.hypot(dx,dz)<.35: return
            a=math.atan2(dx,dz);c=d.f('aimX');a=c+(a-c+math.pi)%(2*math.pi)-math.pi
            if abs(a-c)>.12: d.aim_to(a,-.02,40,.05)
            m=keymask(Keys.KEY_UP);d.e.input.keypad_add_key(m);d.run(4);d.e.input.keypad_rm_key(m)
        raise AssertionError('stuck at %.1f %.1f'%(d.f('eyeX'),d.f('eyeZ')))
    walk(0,-2.2);d.shot('door');walk(0,-5.6);d.shot('outside');walk(0,-9);d.aim_to(math.pi*3-.0,.02,200,.05) if False else None
    walk(-1,-14);d.shot('yard');walk(1.3,-13);d.run(5);d.shot('atcar');d.up();d.run(4);d.tap(128,144);d.run(10);d.shot('incar');assert d.u32('dPhase')==0 and d.f('pS')<20 and d.i('mode')==6;print('drove off from the yard')
elif what=='stunt':
    # arcade handling on purpose badly driven: stylus steering, drift, ramming traffic, the fence, backing out
    R,L,LT,RT=Keys.KEY_R,Keys.KEY_L,Keys.KEY_LEFT,Keys.KEY_RIGHT;on=set();base=d.sym['road'];hd=lambda i:struct.unpack('<f',bytes(d.e.memory.unsigned[base+i*40+24+j] for j in range(4)))[0]
    def ks(*w):
        for k in on-set(w): d.e.input.keypad_rm_key(keymask(k))
        for k in set(w)-on: d.e.input.keypad_add_key(keymask(k))
        on.clear();on.update(w)
    d.menu(6,0);d.run(5);d.tap(128,33+29*wep);d.run(5);assert d.i('carSel')==wep%3;d.run(60);d.shot('pick');d.tap(180,168);print('car',d.i('carSel'));d.run(60);v=lambda:d.f('car',16)
    lat=lambda:d.f('pLat')
    # 1. stylus: hold it right of the hub, then left, then centre the car
    ks(R);d.run(200);a=lat();d.touch(154,116);d.run(50);b=lat();d.shot('stylus');d.touch(94,116);[(d.run(10),print('  ',round(lat(),2),'steerIn',round(d.f('steerIn'),2),'yaw err',round(d.f('car',12)-hd(int(d.f('pS')//8)),3),'k',round(struct.unpack('<f',bytes(d.e.memory.unsigned[base+int(d.f('pS')//8)*40+28+j] for j in range(4)))[0],4))) for _ in range(6)];c=lat();d.up();print('stylus',round(a,1),round(b,1),round(c,1),'v',round(v()*3.6));assert b>a+.8 and c<b-.6
    # 2. drift: gas and brake together while turning
    d.run(40);best=0
    for t in range(3):
        ks(R,L,RT if lat()<0 else LT);sl=0
        for q in range(9): d.run(5);sl=abs(math.degrees(math.atan2(d.f('car',20),v())));best=max(best,sl)
        d.shot(f'drift{t}');ks(R);d.run(50)
    print('drift angle',round(best),'v',round(v()*3.6),'lat',round(lat(),1));assert best>8 and v()>8
    # 3. flat out in the wrong lane until something gives
    n=0
    while d.i('state')==PLAY and d.f('dmg')<1 and n<3000: ks(R,*([RT] if lat()<1.2 else [LT] if lat()>2.3 else []));d.run(4);n+=4
    d.run(6);d.shot('hit');print('hit after',n,'dmg',round(d.f('dmg')),'v',round(v()*3.6),'state',d.i('state'));assert d.i('state')==PLAY and 1<=d.f('dmg')<100;d.run(60)
    # 4. into the fence at speed: glance off and carry on
    n=0
    while abs(lat())<8.9 and n<900 and d.i('state')==PLAY: ks(R,LT);d.run(2);n+=2
    d.shot('fence');d.run(60);print('fence lat',round(lat(),1),'v',round(v()*3.6),'dmg',round(d.f('dmg')),'yaw err',round(d.f('car',12)-hd(int(d.f('pS')//8)),2));assert d.i('state')==PLAY and v()>1.5
    # 5. stop, keep holding the brake to back up, then drive off
    ks(L);d.run(260);print('reverse v',round(v(),1));assert v()<-3;d.shot('reverse');ks(R);d.run(120);print('forward v',round(v(),1));assert v()>3
elif what.startswith('drive'):
    NC=7;arrows=set();keep=set();d.menu(6,0);d.run(5);d.tap(128,33+29*wep);d.run(int(os.environ.get('PAUSE','0')));assert d.i('carSel')==wep%3;d.tap(116 if what=='driveeasy' else 196,118);d.run(30);d.shot('00_pick');d.run(60);d.shot('00_pick2');d.run(80);d.shot('00_pick3');d.tap(180,168);d.run(5);print('car',d.i('mode'),wep);d.shot('00_start');held=set();TR=lambda i,o:struct.unpack('<f',bytes(d.e.memory.unsigned[d.sym['tr_']+i*28+o+j] for j in range(4)))[0]
    def ks(want):
        for k in list(held):
            if k not in want: d.e.input.keypad_rm_key(keymask(k));held.discard(k)
        for k in want:
            if k not in held: d.e.input.keypad_add_key(keymask(k));held.add(k)
    wheel=[0.];down=False;hist=[];snap=set();oldp=-1;t0=d.u32('frames');cyc=0
    # road curvature and heading come straight from the node table (40 bytes per node)
    base=d.sym['road'];SZ=40
    def node(i,o): return struct.unpack('<f',bytes(d.e.memory.unsigned[base+i*SZ+o+j] for j in range(4)))[0]
    def steer(target):
        # turn the on-screen wheel with the stylus: tangential strokes round the rim
        global down
        w=d.f('car',32)
        if what=='drivekeys': arrows.clear();arrows.update({Keys.KEY_RIGHT} if target-w>.12 else {Keys.KEY_LEFT} if target-w<-.12 else ());return
        e=max(-.5,min(.5,target-w))
        if not down: steer.a=0.;d.touch(128,72);d.run(1);down=True;return
        steer.a+=e;d.touch(128+44*math.sin(steer.a),116-44*math.cos(steer.a))
    steer.a=0.
    def tapb(x,y):
        global down
        d.up();d.run(2);d.tap(x,y,3);down=False
    f=0
    while d.i('state')==PLAY and f<14000:
        ph=d.i('dPhase');vx=d.f('car',16);s=d.f('pS');lat=d.f('pLat');i=int(s//8);gap=d.f('bad_',4)-s if d.b('bad_') else 999;bv=d.f('bad_',12) if gap<999 else 0
        if ph!=oldp:
            oldp=ph;print('phase',ph,'t',round(f/60,1),'gap',round(gap),'v',round(vx*3.6));d.shot(f'phase{ph}')
            if ph==1: d.up();tapb(30,18);tapb(30,48)
            if ph==2: tapb(222,18)
            if ph==3: d.shot('order'); tapb(30,18) if d.b('lights') else None
        if ph==2 and d.f('askT')>0 and d.f('askT')<7: tapb(222,18)
        if what=='driveterm' and ph==2 and d.f('purT')>15: tapb(222,48)
        look=max(14,vx*.75);j=min(1140,int((s+look)//8));h=node(j,24);X=node(j,16);Z=node(j,20);tl=-1.75
        slow=999
        for n in range(NC):
            if d.b('tr_',n*28) and struct.unpack('b',bytes([d.b('tr_',n*28+24)]))[0]>0:
                g=TR(n,4)-s
                if 0<g<8+vx*1.5 and abs(TR(n,8)-lat)<2.1: slow=min(slow,TR(n,12)+(g-9)*.35) if ph<2 or abs(TR(n,8)-lat)<2 else slow
        if ph==4: tl=-3.0
        if ph==2:
            for n in range(NC):
                if d.b('tr_',n*28) and struct.unpack('b',bytes([d.b('tr_',n*28+24)]))[0]>0 and -8<TR(n,4)-s<60: tl=.3   # give pulled-over motorists room
        if what in('driveeasy','drivehard'):
            hist.append((lat,vx,gap,bv,ph,s));L_,V_,G_,B_,P_,S_=hist[max(0,len(hist)-8)];near=P_==2 and any(d.b('tr_',n*28) and struct.unpack('b',bytes([d.b('tr_',n*28+24)]))[0]>0 and -8<TR(n,4)-s<60 for n in range(NC));want=L_-(-3.0 if P_==4 else -.3 if near else -1.75)
            if len(hist)>8: want+=(L_-hist[max(0,len(hist)-14)][0])*1.5
            K_=set() if abs(want)<(1.0 if P_!=4 else .5) else {Keys.KEY_LEFT} if want>0 else {Keys.KEY_RIGHT}
            if f%8==0: keep=K_
            if abs(lat)>4.6 and f%16==0: print('   wide',round(f/60,1),'s',round(s),'lat',round(lat,1),'v',round(vx,1),'ph',ph,'k',round(node(i,28),4),'keys',sorted(keep),'in',round(d.f('steerIn'),1),'wheel',round(d.f('car',32),1),'yawerr',round(d.f('car',12)-node(i,24),2))
            zl={0:60,1:40,2:80,3:110}[d.b('road',i*SZ+36)]/3.6
            tv={0:zl*1.15,1:B_+(G_-28)*.3,2:max(1,min(B_+(G_-55)*.35,zl*1.5+5)),3:zl*.85,4:max(0,(G_-14)*.4)}[P_];tv=min(tv,slow)
            ks(keep|({Keys.KEY_R} if V_<tv else {Keys.KEY_L} if V_>tv+2.5 else set()));d.run(2);f+=2
            if ph==2 and f%480==0: print('   chase',round(f/60),'gap',round(gap),'v',round(vx*3.6),'bad',round(bv*3.6),'target',round(tv*3.6),'traffic',round(slow*3.6),'zone',round(zl*3.6),'risk',round(d.f('risk')),'dmg',round(d.f('dmg')))
            for t in(600,2400,4000):
                if f==t: d.shot(f't{t}')
            continue
        tx=X+math.cos(h)*tl;tz=Z-math.sin(h)*tl;cx,cz,yaw=d.f('car',4),d.f('car',8),d.f('car',12)
        a=math.atan2(tx-cx,tz-cz)-yaw;a=(a+math.pi)%(2*math.pi)-math.pi;L=math.hypot(tx-cx,tz-cz)
        delta=math.atan(2*2.97*math.sin(a)/L)*(1+.0024*vx*vx/2.97);steer(max(-6,min(6,delta*14.5)))
        k=max(abs(node(min(1140,i+q),28)) for q in range(0,9));lim=math.sqrt((4.2 if d.b('wet') else 6.4)/(k+.0006))
        zone={0:60,1:40,2:80,3:110}[d.b("road",i*SZ+36)]/3.6
        want=min(lim,{0:zone*1.1,1:bv+(gap-28)*.3,2:min(bv+(gap-50)*.35,zone*1.5+5),3:zone*.9,4:max(0,min(12,(gap-11)*.35))}[ph],slow)
        if ph==4 and f%60<2 or d.f('crashT')>0 or f%20<2 and abs(lat)>5: print('  ',round(f/60,1),'s',round(s),'lat',round(lat,1),'v',round(vx,1),'gap',round(gap),'want',round(want,1),[(n,round(TR(n,4)-s),round(TR(n,8),1),round(TR(n,12)*struct.unpack('b',bytes([d.b('tr_',n*28+24)]))[0],1)) for n in range(NC) if d.b('tr_',n*28) and abs(TR(n,4)-s)<50])
        ks(arrows|{Keys.KEY_R} if vx<want-.4 else arrows|{Keys.KEY_L} if vx>want+1.2 else arrows)
        d.run(2);f+=2
        for t in(600,1500,2400,3300): 
            if f==t or f==t+1: d.shot(f't{t}')
    ks(set());print('ran',f,'emulated frames, game drew',d.u32('frames')-t0);d.up();d.run(50);d.shot('99_result');print('outcome',d.i('dOutcome'),'score',d.i('score'),'offroad',round(d.f('offRoad') if 'offRoad' in d.sym else 0,1),'top',round(d.f('topKmh')))
    assert d.i('state')==RESULT and d.i('dOutcome') in((2,3) if what=='driveterm' else (1,2,3)) and d.i('score')>=300
print('PASS',what,wep)
