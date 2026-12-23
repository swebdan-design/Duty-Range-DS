"""Drives the ROM in DeSmuME with real touch / button input and reads game state from RAM via ELF symbols."""
import subprocess,struct,os
os.environ.setdefault('SDL_VIDEODRIVER','dummy');os.environ.setdefault('SDL_AUDIODRIVER','dummy')
from desmume.emulator import DeSmuME
from desmume.controls import keymask,Keys
ROOT=os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NM=os.environ.get('NM','arm-none-eabi-nm')
class DS:
    def __init__(s,rom=None,shots='shots'):
        s.sym={l.split()[2]:int(l.split()[0],16) for l in subprocess.check_output([NM,f'{ROOT}/build/DutyRange.elf'],text=True).splitlines() if len(l.split())==3}
        s.e=DeSmuME();s.e.open(rom or f'{ROOT}/DutyRange.nds');s.e.volume_set(0);s.shots=shots;os.makedirs(shots,exist_ok=True);s.run(90)
    def run(s,n=1):
        for _ in range(n): s.e.cycle(False)
    def u32(s,n,o=0): return s.e.memory.unsigned[s.sym[n]+o:s.sym[n]+o+4:4] if False else int.from_bytes(bytes(s.e.memory.unsigned[s.sym[n]+o+i] for i in range(4)),'little')
    def i(s,n,o=0): return struct.unpack('<i',struct.pack('<I',s.u32(n,o)))[0]
    def f(s,n,o=0): return struct.unpack('<f',struct.pack('<I',s.u32(n,o)))[0]
    def b(s,n,o=0): return s.e.memory.unsigned[s.sym[n]+o]
    def W(s): # Weapon struct
        return dict(type=s.i('W'),chamber=s.b('W',4),dud=s.b('W',5),cocked=s.b('W',6),locked=s.b('W',7),magIn=s.b('W',8),rounds=s.i('W',12),spare=(s.i('W',16),s.i('W',20)))
    def touch(s,x,y): s.e.input.touch_set_pos(int(x),int(y))
    def up(s): s.e.input.touch_release()
    def tap(s,x,y,n=5): s.touch(x,y);s.run(n);s.up();s.run(5)
    def drag(s,a,b,n=20):
        for i in range(n+1): s.touch(a[0]+(b[0]-a[0])*i/n,a[1]+(b[1]-a[1])*i/n);s.run()
        s.run(3)
    def key(s,k,n=3): m=keymask(k);s.e.input.keypad_add_key(m);s.run(n);s.e.input.keypad_rm_key(m);s.run(2)
    def shot(s,name): s.e.screenshot().save(f'{s.shots}/{name}.png')
    # player skills -----------------------------------------------------------
    def pist(s): return s.i('W') not in(1,2)
    def insert(s,which=0):
        if s.pist(): a=[(26,140),(72,140)][which];s.drag(a,(196,186),14);s.drag((196,186),(171,62),16)
        else: a=[(24,150),(230,150)][which];s.drag(a,(93,176),14);s.drag((93,176),(93,88),16)
        s.up();s.run(4)
    def rack(s):
        a=(150,20) if s.pist() else (200,45);s.drag(a,(a[0]+60 if a[0]<190 else 252,a[1]),12);s.up();s.run(6)
    def aim_to(s,yaw,pit,frames=60,tol=.0015):
        """closed loop stylus work, lifting and re-placing the pen at the pad edge like a player does"""
        if not s.b('pen'): s.px,s.py=128,96;s.touch(128,96);s.run(6)
        for _ in range(frames):
            dx=yaw-s.f('aimX');dy=pit-s.f('aimY')
            if abs(dx)<tol and abs(dy)<tol: return True
            g=.3/.0021;s.px+=max(-14,min(14,dx*g));s.py-=max(-14,min(14,dy*g))
            if not(12<s.px<244 and 12<s.py<170): s.up();s.run(2);s.px,s.py=128,96
            s.touch(s.px,s.py);s.run()
        return False
    def menu(s,mode,wep=0):
        s.tap(100,140)
        if wep>=3:
            for k in 'UP UP DOWN DOWN LEFT RIGHT LEFT RIGHT B A'.split(): s.key(getattr(Keys,'KEY_'+k))
            wep-=3
        elif mode==6: s.shot('00_menu');s.tap(120,86);return
        else: s.tap(120,32)
        for _ in range(wep): s.tap(232,18)
        s.shot('00_menu');s.tap(120,48+26*[2,5,4,3,1,0][mode])
