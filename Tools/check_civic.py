"""Check the lower street kit, including kerb elevations at every joint."""
from pathlib import Path
import sys
from math import sin,cos,pi
sys.path[:0]=[str(Path(__file__).resolve().parent),str(Path(__file__).resolve().parent/'scenery')]
from kit import init,Kit
from check_civil import shape
from boulevard import ASSETS,RISE,LANE,MARGIN,NODE,CIRCLE

def run():
    init()
    args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    joints=total=count=0
    names={'CivicCircle':(15,CIRCLE),'CivicAvenue':(5,20.),'CivicParking':(5,20.),
           'CivicCorner':(3,NODE),'CivicCrossing':(15,NODE),'CivicFork':(7,NODE),
           'CivicThrough':(5,NODE),'CivicEnd':(1,NODE)}
    for name,(generate,levels) in ASSETS.items():
        if args and name not in args:continue
        def check(m):
            nonlocal joints
            generate(m)
            if name in ('CivicHatch','CivicWagon','CivicSaloon'):
                assert -.004<min(v.z for v in m.vertices)<.012,name
                # The estate has wide mirrors. Check the most oblique parked
                # orientation against the actual kerb, including both tips.
                assert max(abs(v.y)+.029*abs(v.x) for v in m.vertices)+4.522<5.79,name
                assert max(abs(v.y) for v in m.vertices if v.z<.145)<1.047,name
                assert max(abs(v.x) for v in m.vertices)<2.714,name
            if name not in names:return
            mask,reach=names[name]
            def present(points,x,y,z):
                return any(abs(p.x-x)<1.e-4 and abs(p.y-y)<1.e-4 and abs(p.z-z)<1.e-4
                           for p in points)
            for k in range(4):
                if not (mask&(1<<k)):continue
                u,v=cos(k*pi/2),sin(k*pi/2)
                ends=[p for p in m.vertices if abs(p.x*u+p.y*v-reach)<1.e-4]
                for s in (-1,1):
                    for y,z in ((LANE,0.),(MARGIN,RISE)):
                        assert present(ends,u*reach-v*y*s,v*reach+u*y*s,z),(name,k,s,y,z,m.lod)
                        joints+=1
        sizes=[shape('Civic',name,check,i) for i in range(levels)]
        assert sizes==sorted(sizes,reverse=True) and max(sizes)<110000,(name,sizes)
        total+=sum(sizes)
        count+=levels
    assert count and set(args)<=set(ASSETS)
    if not args: assert joints==240,joints
    print('RIVWAY CIVIC PASS',count,'meshes',total,'triangles',joints,'edge heights')

if __name__=='__main__': run()
