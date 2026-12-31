"""Sweep the fixed carrier through a full turn relative to each moving wheel.
Blender background validation of both wheel orientations including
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
if targets==['RevueltoAM']:
    import revuelto
    recipes['WheelRevuelto']=(revuelto.wheel,4)
    targets=['Revuelto']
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
            # A left wheel turns 180 degrees about Z to preserve the raised
            # lettering. Only its caliper is reflected about Y. In the local
            # frame of the wheel that leaves an additional reflection in X.
            for i in range(2*n):
                side=-1 if i>=n else 1
                t=Matrix.Rotation(tau*(i%n)/n,4,'Y') @ seat @ Matrix.Diagonal((side,1.,1.,1.))
                pts=[t@v for v in carrier.vertices]
                clamp=BVHTree.FromPolygons(pts,carrier.faces)
                tests+=1
                hits=wheel.overlap(clamp)
                if hits:
                    a,b=hits[0]
                    def describe(v):
                        return round(hypot(v.x,v.z)*1000,2),round((v.y-outer.y)*1000,2)
                    print('Carrier overlap',car,level,j,side,i%n,len(hits),
                          [describe(m.vertices[k]) for k in m.faces[a]],
                          [describe(pts[k]) for k in carrier.faces[b]],flush=True)
                    errors+=1
                    break
    print('Rotor sweep',car,tests,flush=True)
assert not errors,errors
print('RIVWAY CARRIER SWEEP PASS',tests,'orientations')
