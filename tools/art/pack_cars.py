#!/usr/bin/env python3
"""Packs Blender car renders into DS textures, display lists and turntable frames. Usage: pack_cars.py <renderdir> <outdir>"""
import sys,os,json,struct,ctypes,subprocess,tempfile,math
import numpy as np
from PIL import Image
src,out=sys.argv[1:3];H=[];A=['.section .rodata','.balign 4']
def emit(n,b):
    open(f'{out}/{n}.bin','wb').write(b);A.extend([f'.global {n}','.balign 4',f'{n}: .incbin "{n}.bin"','.balign 4']);H.append(f'extern const unsigned char {n}[{len(b)}];')
rgb15=lambda p:(lambda q:(q[:,0]|q[:,1]<<5|q[:,2]<<10|0x8000).astype('<u2').tobytes())((np.asarray(p,float)*31/255+.5).astype(int).reshape(-1,3))
C=r'''
#include <string.h>
int lz(const unsigned char*s,int n,unsigned char*d){static int head[65536],prev[1<<24];memset(head,-1,sizeof head);int o=4,i=0;d[0]=0x10;d[1]=n;d[2]=n>>8;d[3]=n>>16;
while(i<n){int f=o++;d[f]=0;for(int b=0;b<8&&i<n;b++){int bl=0,bp=0;if(i+3<=n){int h=(s[i]*2654435u^s[i+1]*40503u^s[i+2]*977u)&65535,c=head[h],t=0;while(c>=0&&i-c<=4096&&t++<256){if(i-c>1){int l=0;while(l<18&&i+l<n&&s[c+l]==s[i+l])l++;if(l>bl){bl=l;bp=c;}}c=prev[c];}}
int m=1;if(bl>=3){int q=i-bp-1;d[f]|=0x80>>b;d[o++]=(bl-3)<<4|q>>8;d[o++]=q;m=bl;}else d[o++]=s[i];while(m--){if(i+3<=n){int h=(s[i]*2654435u^s[i+1]*40503u^s[i+2]*977u)&65535;prev[i]=head[h];head[h]=i;}i++;}}}while(o&3)d[o++]=0;return o;}'''
T=tempfile.mkdtemp();open(T+'/lz.c','w').write(C);subprocess.check_call(['cc','-O2','-shared','-fPIC','-o',T+'/lz.so',T+'/lz.c']);LZ=ctypes.CDLL(T+'/lz.so')
def lz(b): d=ctypes.create_string_buffer(len(b)*9//8+64);n=LZ.lz(b,len(b),d);return d.raw[:n]
RC={'L':(0,0,256,72),'R':(0,72,256,72),'T':(0,144,176,112),'F':(180,144,76,56),'B':(180,200,76,56)}
def bleed(im):
    a=np.asarray(im).astype(float);m=a[...,3]>200;c=a[...,:3]*m[...,None]
    for _ in range(60):
        if m.all(): break
        s=np.zeros_like(c);n=np.zeros(m.shape)
        for dx,dy in((1,0),(-1,0),(0,1),(0,-1)): s+=np.roll(c,(dy,dx),(0,1));n+=np.roll(m,(dy,dx),(0,1))
        g=(~m)&(n>0);c[g]=s[g]/n[g][:,None];m=m|g
    c[~m]=20;return Image.fromarray(c.clip(0,255).astype('uint8'))
def tone(im,g=1.0): return im
def dl(quads,J,S,wheels):
    sx,sz,wx=J['sx'],J['sz'],J['wxm'];Hh=J['H']
    def uv(k,p):
        x,y,z=p;v=(Hh/2+sz/2-z)/sz
        u={'L':(sx/2-y)/sx,'R':(y+sx/2)/sx,'F':(wx/2-x)/wx,'B':(x+wx/2)/wx,'T':(sx/2-y)/sx}.get(k,0)
        if k=='T': v=(wx/2-x)/wx
        if k=='U': return 178*S,190*S
        X,Y,W,Hq=RC[k];return (X+min(max(u*W,.6),W-.6))*S,(Y+min(max(v*Hq,.6),Hq-.6))*S
    Q=[(k,[(p,uv(k,p)) for p in v]) for k,v,n in quads]
    for y,wx_ in((J['af'],J['wx']),(J['ar'],J['wr'])):
        for s in(-1,1):
            n=10 if wheels else 8;R=J['R'];X=s*(wx_+.012);k='R' if s>0 else 'L';ring=[(X,y+R*math.cos(2*math.pi*(i+.5)/n),R+R*math.sin(2*math.pi*(i+.5)/n)) for i in range(n)]
            f=[(ring[0],ring[i],ring[i+1],ring[min(i+2,n-1)]) for i in range(1,n-2,2)]
            for q in f: Q.append((k,[(p,uv(k,p)) for p in(q if s>0 else q[::-1])]))
            if wheels:
                for i in range(n):
                    a,b=ring[i],ring[(i+1)%n]
                    if (a[2]+b[2])/2>R*1.05: continue
                    xi=X-s*.24;q=[a,(xi,*a[1:]),(xi,*b[1:]),b];Q.append(('U',[(p,uv('U',p)) for p in(q if s>0 else q[::-1])]))
    cmds=[(0x40,[1])]
    for k,v in Q:
        for p,(u,w) in v:
            q=[int(round(c*1024)) for c in(p[0],p[2],-p[1])]      # DS space: x right, y up, nose towards -z
            cmds.append((0x22,[(int(u*16)&0xffff)|(int(w*16)&0xffff)<<16]));cmds.append((0x23,[(q[0]&0xffff)|(q[1]&0xffff)<<16,q[2]&0xffff]))
    cmds.append((0x41,[]))
    while len(cmds)%4: cmds.append((0,[]))
    w=[]
    for i in range(0,len(cmds),4): g=cmds[i:i+4];w.append(sum(c<<(8*j) for j,(c,_) in enumerate(g)));[w.extend(a) for _,a in g]
    return struct.pack(f'<{len(w)+1}I',len(w),*w),len(Q)
info=[]
for name,kind,size in(('530d','police',256),('x5','police',256),('sonata','police',256),('sonata','civ',256),('x5','civ',256)):
    J=json.load(open(f'{src}/{name}_{kind}.json'));S=size/256;at=Image.new('RGB',(256,256),(14,14,15))
    for k,(X,Y,W,Hq) in RC.items(): at.paste(bleed(Image.open(f'{src}/{name}_{kind}_{k}.png').convert('RGBA')).resize((W,Hq),Image.LANCZOS),(X,Y))
    if size!=256: at=at.resize((size,size),Image.LANCZOS)
    q=at.quantize(256,method=Image.MEDIANCUT,dither=Image.NONE);p=np.array(q.getpalette()[:768]+[0]*768)[:768];n='car_'+name+('' if kind=='police' else '_civ')
    emit(n,np.asarray(q).tobytes());emit(n+'_pal',rgb15(p));at.save(f'{src}/atlas_{n}.png')
    for l,w in(('hi',True),('lo',False)): b,c=dl(J[l],J,S,w);emit(f'{n}_{l}',b);print(n,l,c,'quads')
    info.append((n,J))
for name in('530d','x5','sonata'):
    fr=[f'{src}/{name}_t{i:02}.png' for i in range(32)]
    if not all(map(os.path.exists,fr)): print('no turntable for',name);continue
    im=np.concatenate([np.asarray(Image.open(f).convert('RGB').resize((256,128),Image.LANCZOS)) for f in fr]);pal=Image.fromarray(im[::2,::2]).quantize(256,method=Image.MEDIANCUT);q=np.asarray(Image.fromarray(im).quantize(palette=pal,dither=Image.NONE)).reshape(32,-1)
    b=[lz(f.tobytes()) for f in q];o=[0]
    for x in b: o.append(o[-1]+len(x))
    emit('turn_'+name,b''.join(b));H.append(f'static const int turn_{name}_at[32] = {{ {", ".join(map(str,o[:32]))} }};');emit(f'turn_{name}_pal',rgb15(np.array(pal.getpalette()[:768])));print(name,'turntable',o[-1])
open(f'{out}/cars.h','w').write('#pragma once\n// generated by tools/art/pack_cars.py\n'+'\n'.join(H)+'\nstatic const struct { short len, wid, hgt, bar, roof; } carDim[3] = { // 1/1024 m\n'+',\n'.join('    { %d, %d, %d, %d, %d }'%tuple(round(J[k]*1024) for k in('L','W','H','bar','roof')) for _,J in info[:3])+' };\n')
open(f'{out}/cars_data.s','w').write('\n'.join(A)+'\n')
