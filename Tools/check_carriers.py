"""Sweep the fixed carrier through a full turn relative to each moving wheel.
Blender background validation of both sides (a symmetric reflection) including
the radial gap between the iron ring, barrel and backs of the spokes.
"""
from pathlib import Path
import sys
from math import tau,hypot
from mathutils import Matrix,Vector
from mathutils.bvhtree import BVHTree
sys.path.insert(0,str(Path(__file__).resolve().parent))
from fleet import models,FRAMES,wheel_id
from kit import Kit,init

init()
recipes=models()
targets=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
assert set(targets)<=set(FRAMES)
def shape(key,level):
    m=Kit(level)
    recipes[key][0](m)
    return m

carriers=[shape('Caliper',level) for level in range(2)]
tests=0
errors=0
for car in targets or FRAMES:
    key=wheel_id(car)
    for level in range(4):
        m=shape(key,level)
        outer=Vector(m.sockets['BrakeOuter'])*.01
        wheel=BVHTree.FromPolygons(m.vertices,m.faces)
        r=outer.x/.2
        seat=Matrix.Translation((0,outer.y,0)) @ Matrix.Diagonal((r,1.,r,1.))
        for j in range(2) if level<2 else (1,):
            carrier=carriers[j]
            n=32 if level==0 else 13
            for i in range(n):
                t=Matrix.Rotation(tau*i/n,4,'Y') @ seat
                pts=[t@v for v in carrier.vertices]
                clamp=BVHTree.FromPolygons(pts,carrier.faces)
                tests+=1
                hits=wheel.overlap(clamp)
                if hits:
                    a,b=hits[0]
                    def describe(v):
                        return round(hypot(v.x,v.z)*1000,2),round((v.y-outer.y)*1000,2)
                    print('Carrier overlap',car,level,j,i,len(hits),
                          [describe(m.vertices[k]) for k in m.faces[a]],
                          [describe(pts[k]) for k in carrier.faces[b]],flush=True)
                    errors+=1
                    break
    print('Rotor sweep',car,tests,flush=True)
assert not errors,errors
print('RIVWAY CARRIER SWEEP PASS',tests,'orientations')
