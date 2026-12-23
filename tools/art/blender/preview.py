import sys,os,math;sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from carmodel import *
name,out,*a=sys.argv[1:];liv='civ' not in a;s=reset(24,640,400);root,c=build(name,liv,base=WHITE)
sky(s,(.10,.13,.18),(.34,.40,.48),1)
bpy.ops.mesh.primitive_plane_add(size=60);bpy.context.object.data.materials.append(simple('floor',(70,72,76),.35))
studio()
for i,(p,l,ln) in enumerate((((4.6,5.6,1.9),(0,.15,.62),50),((8.5,0,1.0),(0,0,.68),50),((-4.6,-5.6,2.2),(0,-.1,.62),50),((0,7.6,1.3),(0,0,.66),62))): camera(p,l,ln);render(f'{out}_{i}.png')
