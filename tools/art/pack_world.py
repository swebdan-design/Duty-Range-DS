#!/usr/bin/env python3
"""Packs Blender world renders and procedural ground/sky into DS textures. Usage: pack_world.py <renderdir> <outdir>"""
import sys
import numpy as np
from PIL import Image,ImageFilter
src,out=sys.argv[1:3];H=[];A=['.section .rodata','.balign 4'];rng=np.random.default_rng(5)
def emit(n,b): open(f'{out}/{n}.bin','wb').write(b);A.extend([f'.global {n}','.balign 4',f'{n}: .incbin "{n}.bin"','.balign 4']);H.append(f'extern const unsigned char {n}[{len(b)}];')
def rgb15(p): p=(np.clip(np.asarray(p,float),0,255)*31/255+.5).astype(int).reshape(-1,3);return (p[:,0]|p[:,1]<<5|p[:,2]<<10|0x8000).astype('<u2')
def tex(n,im,cut=False,dith=False):
    a=np.asarray(im.convert('RGBA')).astype(float);m=a[...,3]>110;c=a[...,:3]
    if cut: c=np.where(m[...,None],c,c[m].mean(0))
    q=Image.fromarray(c.clip(0,255).astype('uint8')).quantize(255,method=Image.MEDIANCUT,dither=0);p=np.array((q.getpalette()+[0]*768)[:765]).reshape(-1,3);ix=np.asarray(q)
    if dith: ix=np.asarray(Image.fromarray(c.clip(0,255).astype('uint8')).quantize(palette=q,dither=Image.FLOYDSTEINBERG)).clip(0,254)
    ix=(ix+1).astype('uint8')
    if cut: ix=np.where(m,ix,0).astype('uint8')
    emit(n,ix.tobytes());emit(n+'_pal',np.concatenate([[0],rgb15(p)]).astype('<u2').tobytes())
def small(im,w,h):                                                                        # premultiplied resize keeps edges clean
    a=np.asarray(im).astype(float);a[...,:3]*=a[...,3:]/255;ch=[np.asarray(Image.fromarray(a[...,i].astype('float32')).resize((w,h),Image.BOX if im.width%w==0 and im.height%h==0 else Image.LANCZOS)) for i in range(4)];o=np.stack(ch,-1);o[...,:3]/=np.maximum(o[...,3:]/255,1e-3);return Image.fromarray(o.clip(0,255).astype('uint8'),'RGBA')
for i in range(3):
    im=Image.open(f'{src}/tree{i}.png').convert('RGBA');im=small(im,128,128);a=np.asarray(im).astype(float);a[...,:3]=a[...,:3]*1.12+6;a[...,3]=np.where(a[...,3]>95,255,0);tex(f'w_tree{i}',Image.fromarray(a.clip(0,255).astype('uint8'),'RGBA'),True)
for i in range(4): tex(f'w_house{i}',small(Image.open(f'{src}/house{i}.png').convert('RGBA'),256,64),True)
im=np.asarray(small(Image.open(f'{src}/dash.png').convert('RGBA'),256,192)).astype(float);im[...,:3]=im[...,:3]*1.05+2;tex('w_dash',Image.fromarray(im[64:].clip(0,255).astype('uint8'),'RGBA'),True)
def noise(h,w,ks,seed):                                                                    # tileable
    r=np.random.default_rng(seed);z=np.zeros((h,w));a=1
    for k in ks:
        g=r.random((k,k));y=np.arange(h)*k/h;x=np.arange(w)*k/w;yi,xi=y.astype(int),x.astype(int);fy,fx=(y-yi)[:,None],(x-xi)[None];fy=fy*fy*(3-2*fy);fx=fx*fx*(3-2*fx);G=lambda i,j:g[(yi+i)%k][:,(xi+j)%k];z+=a*((G(0,0)*(1-fx)+G(0,1)*fx)*(1-fy)+(G(1,0)*(1-fx)+G(1,1)*fx)*fy);a*=.62
    return (z-z.min())/(z.max()-z.min())
mix=lambda z,a,b:np.asarray(a,float)+(np.asarray(b,float)-np.asarray(a,float))*z[...,None]
# asphalt: 128 across the 10 m road, 128 along 16 m. Worn wheel paths, a repair seam and coarse aggregate
z=noise(128,128,(4,8,16,64),1);r=mix(z,(78,79,82),(104,104,105))+rng.normal(0,7,(128,128,1));x=(np.arange(128)+.5)/128*10-5
for c in(-2.65,-1.15,1.15,2.65): r*=1-.17*np.exp(-((x-c)/.33)**2)[None,:,None]
r*=1-.10*np.exp(-((x-0.25)/.05)**2)[None,:,None];e=np.clip((np.abs(x)-4.55)/.4,0,1)[None,:,None];r=r*(1-e)+(mix(noise(128,128,(8,32,64),2),(122,108,88),(150,134,110))+rng.normal(0,9,(128,128,1)))*e;tex('w_road',Image.fromarray(r.clip(0,255).astype('uint8')))
y_=mix(noise(64,64,(4,8,32),21),(84,86,88),(108,108,108))+rng.normal(0,7,(64,64,1));tex('w_yard',Image.fromarray(y_.clip(0,255).astype('uint8')))
def grass(n,a,b,dry,s):
    z=noise(64,64,(4,8,16,32),s);d=noise(64,64,(4,8),s+9)[...,None];g=mix(z,a,b)*(1-d*.6)+np.asarray(dry,float)*d*.6+rng.normal(0,8,(64,64,1));return g
tex('w_grass',Image.fromarray(grass('g',(70,92,44),(104,124,62),(140,136,84),3).clip(0,255).astype('uint8')));tex('w_dry',Image.fromarray(grass('d',(134,124,72),(168,154,98),(120,122,66),4).clip(0,255).astype('uint8')))
def sky(n,top,mid,hor,cl,cov,hill,seed):
    h,w=64,512;y=np.arange(h)[:,None]/(h-1);t=np.clip(y/.86,0,1);c=np.where(t[...,None]<.55,mix((t/.55)*np.ones((1,w)),top,mid),mix(((t-.55)/.45).clip(0,1)*np.ones((1,w)),mid,hor))
    yy=(1/(1.06-np.clip(y,0,.9)));f=noise(256,512,(4,8,16,32,64),seed);iy=(yy*46).astype(int)%256;f=f[iy[:,0]];m=np.clip((f-cov)/.22,0,1)*np.clip((.88-y)/.25,0,1);sh=np.clip((np.roll(f,2,0)-cov)/.4,0,1);c=c*(1-m[...,None])+mix(sh*np.ones((h,w)),cl,np.asarray(cl)*.80)*m[...,None]
    k=noise(4,512,(4,),1)[0]*0+sum(a*np.sin(np.arange(w)*2*np.pi*q/w+p) for a,q,p in((2.2,3,.4),(1.5,7,1.9),(.8,17,.2),(.5,41,2.2)));hy=57-3.0-k*.9
    for off,col in((0,hill[0]),(3.4,hill[1])):
        q=hy+off+np.roll(k,150)*.35*(off>0)+(rng.normal(0,.35,w) if off else 0);a=np.clip(np.arange(h)[:,None]-q[None]+.5,0,1)[...,None];c=c*(1-a)+np.asarray(col,float)*a
    c[60:]=c[60:]*.5+np.asarray(hill[2],float)*.5;im=Image.fromarray(c.clip(0,255).astype('uint8'));tex(n,im,dith=True)
    if n=='w_sky': tex('w_skys',im.resize((256,64),Image.LANCZOS),dith=True)
sky('w_sky',(58,118,196),(118,172,222),(196,218,232),(250,251,252),.60,((150,172,190),(118,140,132),(160,172,160)),11)
sky('w_skyw',(92,102,114),(128,137,146),(160,168,174),(176,181,186),.34,((136,146,152),(108,120,120),(140,148,148)),12)
# shooting range surfaces, lit and photographed in Blender. Mild contrast stretch, then opposite edges are blended so the bays tile
def crop(f,b): im=Image.open(f'{src}/{f}.png').convert('RGB');return im.crop(tuple(int(q*im.width) for q in b))
def surf(n,f,w,h,gam=1.,wrap='',post=None,b=(0,0,1,1)):
    a=255*(np.asarray(crop(f,b).resize((w,h),Image.LANCZOS)).astype(float)/255)**gam
    for ax in(0,1):
        if 'yx'[ax] in wrap:
            k=6;a=np.moveaxis(a,ax,0);t=((np.arange(k)+.5)/k*.5)[:,None,None];e=(a[:k]+a[-k:][::-1])/2;a[:k]=e*(1-2*t)+a[:k]*2*t;a[-k:]=(e*(1-2*t)+a[-k:][::-1]*2*t)[::-1];a=np.moveaxis(a,0,ax)
    if post: a=post(a)
    tex(n,Image.fromarray(a.clip(0,255).astype('uint8')))
WB=(0,.131,1,.869)
def baffle(a): q=np.asarray(crop('r_wall',WB).resize((128,128),Image.LANCZOS)).astype(float)[20:48];a=np.maximum(a,(26,28,31));a[98:126]=(255*(q/255)**.62)*.8;a[96:98]*=.4;a[126:]*=.4;return a
surf('w_rfloor','r_floor',128,128,.72,'xy',b=(0,0,.96,1));surf('w_rwall','r_wall',128,128,.58,'x',b=WB);surf('w_rceil','r_ceil',128,128,.62,'x',baffle,(0,0,.97,1));surf('w_rback','r_back',128,128,.8,b=(0,.122,1,.878));surf('w_ply','r_ply',64,64,.85,'x');surf('w_corr','r_corr',64,64,.9,'x')
open(f'{out}/world.h','w').write('#pragma once\n// generated by tools/art/pack_world.py\n'+'\n'.join(H)+'\n');open(f'{out}/world_data.s','w').write('\n'.join(A)+'\n')
