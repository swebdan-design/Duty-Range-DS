#!/usr/bin/env python3
"""How quickly the gun answers the stylus. Usage: aim_latency.py <qual|yard> [check]"""
import sys,os
sys.argv=[sys.argv[0],*sys.argv[1:]];sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import importlib.util
from ds import *
mode,check=sys.argv[1],'check' in sys.argv;src=open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'play.py')).read().split("if what in('qual','reload'):")[0]
sys.argv=['play.py',mode,'0','/tmp/aim'] if not os.environ.get('SHOTS') else ['play.py',mode,'0',os.environ['SHOTS']]
g={'__name__':'bot','__file__':os.path.join(os.path.dirname(os.path.abspath(__file__)),'play.py')};exec(compile(src,'play.py','exec'),g);d=g['d']
def settle(): d.up();d.run(90);d.touch(128,96);d.run(60)
def frames(var,px,step):
    """flick px sideways at step px a frame; frames after the stylus stops until 90 % of the final movement"""
    settle();a=d.f(var);x=128
    while x<128+px: x+=step;d.touch(x,96);d.run(1)
    log=[d.f(var)]
    for _ in range(40): d.run(1);log.append(d.f(var))
    end=log[-1]-a;n=next(i for i,v in enumerate(log) if abs(v-a)>=.9*abs(end));d.touch(128,96);d.run(40);return n,end
out={}
out['aim lag, flick (frames)'],far=frames('aimX',60,20);out['camera lag, flick (frames)'],_=frames('camX',60,20);_,slow=frames('aimX',60,2)
out['flick reaches x further than a slow drag']=round(far/slow,2)
def shot(lift,press=0):
    """frames from putting the stylus down to a shot, trigger pressed as fast as possible, stylus lifted for `lift` frames before"""
    g['service']() if not g['ok']() else None;settle();d.up();d.run(lift);n=d.i('shots');d.touch(128,96)
    for f in range(60):
        if f%4==0: d.e.input.keypad_add_key(keymask(g['FIRE']))
        if f%4==2: d.e.input.keypad_rm_key(keymask(g['FIRE']))
        d.run(1)
        if d.i('shots')>n: d.e.input.keypad_rm_key(keymask(g['FIRE']));return f+1
    return 99
def once(lift):
    """a single early trigger press right after the stylus lands: does it fire?"""
    g['service']() if not g['ok']() else None;settle();d.up();d.run(lift);n=d.i('shots');d.touch(128,96);d.run(2);d.key(g['FIRE'],3);d.run(25);return d.i('shots')-n
out['touch to shot, gun down (frames)']=shot(90);out['touch to shot, between strokes (frames)']=shot(8);out['one early press still fires']=once(90)
for k,v in out.items(): print(f'{k:44} {v}')
if check: assert out['aim lag, flick (frames)']<=3 and out['camera lag, flick (frames)']<=5 and out['flick reaches x further than a slow drag']>=1.5 and out['touch to shot, gun down (frames)']<=9 and out['touch to shot, between strokes (frames)']<=5 and out['one early press still fires']==1;print('PASS latency',mode)
