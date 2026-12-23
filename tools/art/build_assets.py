#!/usr/bin/env python3
"""Turns raw renders + procedural art into DS data. Usage: build_assets.py <rawdir> <outdir>
Emits <outdir>/assets.h, assets_data.s and *.bin. The art is generated from scratch; the recordings in assets/sfx are CC0."""
import sys,os,glob
import numpy as np
from PIL import Image,ImageDraw,ImageFont
raw,out=sys.argv[1:3];os.makedirs(out,exist_ok=True)
rng=np.random.default_rng(7);H=[];A=['.section .rodata','.balign 4']
def emit(name,b):
    open(f'{out}/{name}.bin','wb').write(bytes(b))
    H[:]=[h for h in H if f' {name}[' not in h]
    H.append(f'extern const unsigned char {name}[{len(b)}];')
    if f'.global {name}' not in A: A.extend([f'.global {name}','.balign 4',f'{name}: .incbin "{name}.bin"','.balign 4'])
def rgb15(p): p=(np.clip(np.asarray(p,float),0,255)*31/255+.5).astype(int);return (p[...,0]|p[...,1]<<5|p[...,2]<<10|0x8000).astype('<u2')
def load(n,ss=4):
    a=np.asarray(Image.open(f'{raw}/{n}.png').convert('RGBA')).astype(float)
    h,w=a.shape[0]//ss,a.shape[1]//ss;al=a[...,3:]/255
    c=(a[...,:3]*al).reshape(h,ss,w,ss,3).sum((1,3));k=al.reshape(h,ss,w,ss,1).sum((1,3))
    rgb=c/np.maximum(k,1e-6);u=np.pad(rgb,((1,1),(1,1),(0,0)),'edge')      # light unsharp keeps edges crisp at DS res
    bl=(u[:-2,1:-1]+u[2:,1:-1]+u[1:-1,:-2]+u[1:-1,2:]+4*rgb)/8
    return np.clip(rgb+.55*(rgb-bl)*(k>15.5),0,255),(k[...,0]/(ss*ss))>=.5
def quant(rgb,n,dither=False):
    im=Image.fromarray(np.clip(rgb,0,255).astype('uint8'));q=im.quantize(n,method=Image.Quantize.MEDIANCUT,dither=1 if dither else 0,kmeans=2)
    p=np.array(q.getpalette()[:n*3]+[0]*(n*3-len(q.getpalette()[:n*3]))).reshape(-1,3);return np.asarray(q),p
def tex(name,rgb,mask=None,n=255):
    """8bpp texture with own palette, index 0 transparent"""
    q,p=quant(rgb,n) if mask is None else quant(np.where(mask[...,None],rgb,rgb[mask].mean(0)),n)
    ix=(q+1).astype('uint8')
    if mask is not None: ix=np.where(mask,ix,0).astype('uint8')
    emit(name,ix.tobytes());emit(name+'_pal',np.concatenate([[0],rgb15(p)]).astype('<u2').tobytes())
for n in ['fp_g17','fp_g17b','fp_acar','fp_m4','fp_gold','fp_nana','fp_zap']: tex(n,*load(n))
for n in ['p_pistol','p_knife','p_onehand','p_phone','p_handsup','p_police','p_hidden','p_dino']: tex(n,*load(n),n=127)
r,m=load('fp_dash');tex('fp_dash',np.pad(r,((0,16),(0,0),(0,0)),'edge'),np.pad(m,((0,16),(0,0)),'edge'))
tex('t_tree',*load('t_tree'),n=63)
# ---- environment -------------------------------------------------------------
def noise(h,w,oct=5,seed=0):
    r=np.random.default_rng(seed);z=np.zeros((h,w));amp=1
    for o in range(oct):
        k=2**(o+1);g=r.random((k,k));y=np.arange(h)*k/h;x=np.arange(w)*k/w;yi,xi=y.astype(int),x.astype(int);fy=(y-yi)[:,None];fx=(x-xi)[None]
        fy=fy*fy*(3-2*fy);fx=fx*fx*(3-2*fx);a=lambda i,j:g[(yi+i)%k][:,(xi+j)%k]
        z+=amp*((a(0,0)*(1-fx)+a(0,1)*fx)*(1-fy)+(a(1,0)*(1-fx)+a(1,1)*fx)*fy);amp*=.6
    return (z-z.min())/(z.max()-z.min())
def g(z,lo,hi): return np.asarray(lo,float)+(np.asarray(hi,float)-np.asarray(lo,float))*z[...,None]
N=128
f=g(noise(N,N,6,1),(58,64,66),(92,98,98))+rng.normal(0,4,(N,N,1));f[63:65]*=.72;tex('t_floor',f)
w=g(noise(N,N,6,2),(120,124,112),(160,162,148))+rng.normal(0,3,(N,N,1))
for x in range(0,N,16): w[:44,x:x+1]*=.55;w[:44,x+1:x+2]*=1.15
for y in range(4,44,8):
    for x in range(4,N,8): w[y:y+3,x:x+3]*=.6
w[44:47]=(44,46,46);w[84:]=g(noise(N,N,5,9),(62,70,62),(86,94,82))[84:];w[120:]*=.55;w[82:84]=(200,170,40);tex('t_wall',w)
c=g(noise(N,N,5,3),(86,92,96),(118,124,126))+rng.normal(0,4,(N,N,1));c[::32]*=.35;c[:,::64]*=.35;c[1::32]*=1.2;c[96:]*=.34
c[36:60,18:46]=(238,244,240);c[36:60,82:110]=(238,244,240);tex('t_ceil',c)
b=g(noise(N,N,6,4),(168,166,150),(206,204,188));
for i in range(70):
    x,y=rng.integers(4,124),rng.integers(40,112);b[y-1:y+2,x-1:x+2]*=.45
b[::32]*=.7;b[112:]*=.5;tex('t_back',b)
x=np.arange(64);m=(.55+.45*np.sin(x*np.pi/4))[None,:]*np.ones((64,1));m=m*(.75+.35*noise(64,64,5,5));rust=noise(64,64,4,6)>.72
m=g(np.clip(m,0,1),(26,26,36),(92,90,110));m[rust]=m[rust]*[1.25,.8,.65];m[:2]*=1.5;tex('t_corr',m)
yy=noise(64,64,3,8);gr=np.sin((np.arange(64)[:,None]*.5+yy*9))*.5+.5;b=g(.22*gr+.78*noise(64,64,6,12),(134,112,82),(170,146,112));b[:1]*=.6;b[:,:1]*=.6;b[1:2]*=1.1;b[4:6,4:6]*=.5;b[4:6,58:60]*=.5;tex('t_bench',b)
# paper target: 128x128 = 0.60m x 0.90m, SS 4. Original silhouette with 5 scoring zones, radii shared with game code.
T=512;im=Image.new('RGB',(T,T),(226,220,204));d=ImageDraw.Draw(im);X=lambda m:(m/.6+.5)*T;Y=lambda m:(.5-m/.9)*T
def el(cx,cy,rx,ry,**k): d.ellipse([X(cx-rx),Y(cy+ry),X(cx+rx),Y(cy-ry)],**k)
sil=(40,43,48);el(0,.285,.082,.115,fill=sil);d.rectangle([X(-.05),Y(.2),X(.05),Y(.12)],fill=sil)
d.rounded_rectangle([X(-.235),Y(.155),X(.235),Y(-.6)],radius=74,fill=sil);d.rectangle([X(-.235),Y(-.40),X(.235),Y(-.46)],fill=(226,220,204))
d.rectangle([0,Y(-.405),T,T],fill=(226,220,204));ln=(196,198,196)
for r in (1,.74,.48,.24): el(0,-.06,.195*r,.27*r,outline=ln,width=5)
el(0,-.06,.018,.018,fill=ln);el(0,.285,.045,.062,outline=ln,width=5)
d.rectangle([3,3,T-4,T-4],outline=(150,140,120),width=6)
fb=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',30)
for v,r in ((7,.87),(8,.61),(9,.36)):
    for s in (-1,1): d.text((X(0),Y(-.06+s*.27*r)),str(v),font=fb,fill=ln,anchor='mm')
tg=np.asarray(im.resize((128,128),Image.LANCZOS));tex('t_target',tg.astype(float))
# ---- fonts: 8x8-ish proportional 12px and a big one, 1 byte / pixel coverage -> index
def font(name,size,h,bold=True):
    ft=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',size);W=[];cells=np.zeros((96,h,16),'uint8')
    for i in range(96):
        ch=chr(32+i);wd=min(16,int(round(ft.getlength(ch))));I=Image.new('1',(16,h));ImageDraw.Draw(I).text((0,0),ch,font=ft,fill=1);cells[i]=np.asarray(I);W.append(max(wd,3))
    return cells,W
for nm,sz,h in(('fs',9,12),('fb',14,18)):
    cells,W=font(nm,sz,h);emit(nm+'_bits',np.packbits(cells,axis=-1,bitorder='little').tobytes());emit(nm+'_w',bytes(W));H.append(f'#define {nm.upper()}_H {h}')
# 3D HUD font atlas 256x64: 16 cols x 6 rows of 16x... small font, 4 = 32 cols x 3 rows
cells,W=font('fs',9,12);at=np.zeros((64,256),'uint8')
for i in range(96): cx,cy=i%16*16,i//16*10;at[cy:cy+10,cx:cx+16]=cells[i][1:11]
emit('t_font',at.tobytes())
# ---- bottom-screen sprites, shared palette: 0 clear, 1..31 UI, 32..255 art
sp=['g17_slide','g17_barrel','g17_frame','g17_mag','acar_body','acar_optic','acar_ch','acar_mag','round9','m4_body']+[f'{k}_{q}' for k in('gold','nana','zap') for q in('slide','barrel','frame','mag')]+['wheel'];L={n:load(n) for n in sp}
bench=g(.6*noise(192,256,6,21)+.4*(np.sin(np.arange(192)[:,None]*.5+noise(192,256,3,22)*9)*.5+.5),(36,40,44),(58,62,64))
tl=tg.astype(float)
pix=np.concatenate([np.repeat(L[n][0][L[n][1]],8 if n=='round9' else 1 if n[:4] in('gold','nana') or n[:3]=='zap' else 3,0) for n in sp]+[bench.reshape(-1,3)[::3],np.repeat(tl.reshape(-1,3),1,0)]).round()
side=int(np.ceil(len(pix)**.5));pp=np.resize(pix,(side*side,3)).reshape(side,side,3);_,pal=quant(pp,224)
def near(rgb): r=np.asarray(rgb).reshape(-1,3);o=np.concatenate([((c[:,None]-pal[None])**2).sum(-1).argmin(1) for c in np.array_split(r,32)]);return (o+32).astype('uint8').reshape(np.asarray(rgb).shape[:-1])
UI=[(0,0,0),(8,10,12),(244,244,236),(150,160,164),(70,80,86),(30,36,42),(255,196,60),(230,70,50),(70,200,110),(70,140,230),(20,34,66),(36,58,110),(120,30,26),(26,92,54),(200,206,208),(100,110,116),(255,240,170),(18,22,26)]
fullp=np.zeros((256,3));fullp[:len(UI)]=UI;fullp[32:]=pal;emit('sub_pal',rgb15(fullp).tobytes())
for n in sp:
    r,m=L[n];h_,w_=m.shape;emit('s_'+n,np.where(m,near(r),0).astype('uint8').tobytes());H+= [f'#define S_{n.upper()}_W {w_}',f'#define S_{n.upper()}_H {h_}']
emit('s_bench',near(bench).tobytes());emit('s_target',near(tl).tobytes())
# ---- sound: synthesised 16-bit 22050 Hz
R=22050;tt=lambda s:np.arange(int(R*s))/R
def lp(x,k):
    y=np.empty_like(x);a=0.
    for i,v in enumerate(x): a+=k*(v-a);y[i]=a
    return y
def snd(n,x,v=.95): x=x/np.abs(x).max()*v;x[-60:]*=np.linspace(1,0,60);x=np.resize(x,len(x)//2*2);emit('snd_'+n,(x*32767).astype('<i2').tobytes())
def shot(dur,low,body,tail,seed):
    r=np.random.default_rng(seed);t=tt(dur);n=r.normal(0,1,len(t));x=n*np.exp(-t*220)*1.6+lp(n,.35)*np.exp(-t*body)*2+np.sin(2*np.pi*low*t*np.exp(-t*3))*np.exp(-t*18)*1.1+lp(n,.09)*np.exp(-t*tail)*2.2
    for dl,a in((.031,.4),(.057,.3),(.093,.22),(.14,.15)): k=int(dl*R);x[k:]+=a*lp(x,.3)[:-k]      # indoor slapback
    return np.tanh(x*1.6)
snd('g17',shot(.75,95,42,7,1));snd('acar',shot(.9,70,55,5.5,2),1)
def clk(parts,dur,seed=3):
    t=tt(dur);x=np.zeros(len(t));r=np.random.default_rng(seed)
    for at_,f,dec,a,nz in parts:
        k=int(at_*R);u=t[:len(t)-k];x[k:]+=a*(sum(np.sin(2*np.pi*f*m*u+m)/m for m in(1,1.51,2.27,3.1))*np.exp(-u*dec)+nz*r.normal(0,1,len(u))*np.exp(-u*dec*1.4))
    return x
snd('dry',clk([(0,2600,190,1,.8)],.07),.55);snd('magout',clk([(0,1500,150,.7,.8),(.05,700,60,.5,1.1)],.18),.6)
snd('magin',clk([(0,900,70,.6,1),(.045,480,55,1,1.1),(.05,2300,140,.5,.4)],.2),.8);snd('rackb',clk([(0,1300,45,.5,1.4),(.05,2100,110,.7,.8)],.14),.6)
snd('rackf',clk([(0,1900,90,.8,1.2),(.022,820,60,1,1)],.18),.85);snd('drop',clk([(0,420,45,1,1.2),(.11,520,60,.4,.8),(.17,480,70,.2,.6)],.3),.5)
snd('case',clk([(0,5200,38,.8,.05),(.12,5600,42,.5,.05),(.2,5350,50,.3,.05)],.35),.22)
t=tt(.45);snd('beep',np.tanh(2*np.sin(2*np.pi*2400*t))*np.minimum(1,(.45-t)*40),.55);t=tt(.12);snd('tick',np.sin(2*np.pi*900*t)*np.exp(-t*30),.4)
# locker guns, and loops for the patrol car (loop lengths hold whole cycles so they repeat cleanly)
t=tt(.45);snd('zap',np.tanh(3*np.sin(2*np.pi*(200*t+1500*(1-np.exp(-t*9))/9)))*np.exp(-t*7),.8);snd('nana',np.sin(2*np.pi*(330*t+60*np.sin(2*np.pi*11*t)/11))*np.exp(-t*6)+.8*lp(rng.normal(0,1,len(t)),.2)*np.exp(-t*30),.8)
def loop(n,x,v): x=x/np.abs(x).max()*v;x=x[:len(x)//2*2];emit('snd_'+n,(x*32767).astype('<i2').tobytes())
k=4410;t=np.arange(k)/k;kn=sum(np.exp(-((t*12-i-.5)*9)**2)*(1+.25*((i*7)%5-2)/2) for i in range(12));e=sum(a_*np.sin(2*np.pi*h*t+p_) for h,a_,p_ in((6,.5,0),(12,1,.4),(24,.55,1.1),(36,.3,2),(18,.2,.7),(60,.12,.3)))
nz=np.random.default_rng(5).normal(0,1,k);nz=np.real(np.fft.ifft(np.fft.fft(nz)*np.exp(-np.abs(np.fft.fftfreq(k)*k)/300)));loop('engine',np.tanh(1.1*e+.9*kn*nz/nz.std()*.5),.75)
k=R*2;t=np.arange(k)/R;f=680+470*np.sin(2*np.pi*.5*t-np.pi/2);ph=2*np.pi*np.cumsum(f)/R;ph*=round(ph[-1]/2/np.pi)*2*np.pi/ph[-1];loop('siren',np.tanh(2.4*np.sin(ph))+.3*np.sin(2*ph),.5)
k=8820;nz=np.random.default_rng(6).normal(0,1,k);F=np.abs(np.fft.fftfreq(k,1/R));loop('skid',np.real(np.fft.ifft(np.fft.fft(nz)*(np.exp(-((F-950)/120)**2)+.5*np.exp(-((F-1900)/200)**2)+.12*np.exp(-F/500)))),.6);loop('road',np.real(np.fft.ifft(np.fft.fft(nz)*np.exp(-F/260))),.6)
t=tt(.5);snd('crash',shot(.5,60,20,8,9)[:len(t)],.95);t=tt(.18);snd('radio',lp(rng.normal(0,1,len(t)),.5)*np.minimum(1,t*200)*.5+np.sin(2*np.pi*1500*t)*(t>.1),.35)
t=tt(.3);snd('bad',np.tanh(3*np.sin(2*np.pi*170*t))*np.exp(-t*5),.5);t=tt(.16);snd('hit',(np.sin(2*np.pi*1150*t)+.5*np.sin(2*np.pi*2930*t))*np.exp(-t*28),.45)
t=tt(.11);snd('step',lp(rng.normal(0,1,len(t)),.12)*np.exp(-t*45)*np.minimum(1,t*300),.5)
t=tt(.35);snd('turn',lp(rng.normal(0,1,len(t)),.25)*np.exp(-t*12)+.7*np.sin(2*np.pi*140*t)*np.exp(-t*16),.45)
# ---- recordings (CC0, see assets/sfx/CREDITS.md) replace the synthesised versions of the same name
import wave
def rec(n):
    w=wave.open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'../../assets/sfx',n+'.wav'));return np.frombuffer(w.readframes(w.getnframes()),'<i2')/32768.
def hp(x,k=.03): return x-lp(x,k)
def gun(n,dur,near,mid,drive):
    k=int(dur*R);x=np.zeros(k);a=rec(n+'_near')[:k];b=rec(n+'_mid')[:k];x[:len(a)]+=near*a;x[:len(b)]+=mid*b;x=hp(x)
    for dl,a in((.031,.35),(.057,.26),(.093,.18),(.14,.12)): q=int(dl*R);x[q:]+=a*lp(x,.35)[:-q]      # indoor bay reflections
    return np.tanh(x*drive)*np.minimum(1,(k-np.arange(k))/(.25*R))                                    # limiter: the DS speakers need body, not peaks
snd('g17',gun('ppq',.75,1,.9,6));snd('acar',gun('ar15',.9,1.2,1.2,8),1)
for n,f,v in(('dry','dry',.6),('magout','magout',.7),('magin','magin',.85),('rackb','rack_back',.75),('rackf','rack_fwd',.9),('drop','drop',.5),('step','step',.45),('door','door',.85),('start','start',.7)): snd(n,np.tanh(1.6*hp(rec(f))),v)
a,b=rec('crash'),rec('panel');x=np.zeros(max(len(a),len(b)));x[:len(a)]+=a;x[:len(b)]+=.8*b;snd('crash',np.tanh(2*x),.95)
a=rec('squelch');t=np.arange(len(a))/R;snd('radio',.6*a*(t<.13)+.8*np.sin(2*np.pi*1500*t)*(t>.13),.35)
x=hp(rec('engine'),.025);n=int(.3*R);f=np.linspace(0,1,n);x[:n]=x[:n]*np.sqrt(f)+x[-n:]*np.sqrt(1-f);loop('engine',np.tanh(1.5*x[:-n]),.8)   # crossfaded so it repeats without a click
open(f'{out}/assets.h','w').write('#pragma once\n// generated by tools/art/build_assets.py\n'+'\n'.join(H)+'\n');open(f'{out}/assets_data.s','w').write('\n'.join(A)+'\n')
print('bytes',sum(os.path.getsize(p) for p in glob.glob(out+'/*.bin')))
