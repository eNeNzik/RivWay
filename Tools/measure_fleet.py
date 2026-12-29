"""Measure the moving collision envelope directly on assembled LOD 0 models.

Run in Blender after changing bodywork, wheels, push bars or their sockets.
Writes Saved/Scenery/BodyContour.inl, in millimetres. Use -- verify to
compare the measured values to the file shipped with the C++ simulation.
"""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from math import ceil,cos,sin,pi
import numpy as np
from fleet import FRAMES,body,wheel,police_guard
from kit import Kit,ROOT,OUT

def vertices(m):
    return np.array([tuple(v) for v in m.vertices],dtype=np.float64)

def measure(name,spec,bar):
    m=Kit()
    m.mirror_ranges={}
    body(m,name)
    hub=np.array(m.sockets['Axle1'])*.01
    guard=bar+np.array(m.sockets['Pushbar'])*.01
    tyre=Kit()
    wheel(tyre,name)
    rolling=vertices(tyre)*(hub[2]/.34)
    # The left assembly is rotated about Z to keep the sidewall readable.
    # Its tread blocks and spoke backs need not be symmetric about X.
    wheels=[rolling*(1,1,1)+hub,
            rolling*(-1,-1,1)+np.array(m.sockets['Axle0'])*.01,
            rolling*(-1,-1,1)+np.array(m.sockets['Axle2'])*.01,
            rolling+np.array(m.sockets['Axle3'])*.01]
    all_points=np.concatenate([vertices(m),*wheels])
    # Measure the lower edge of each actual housing. Inboard mirror
    # vertices on a short stalk must not silently increase the door width.
    fixed=np.ones(len(all_points),dtype=bool)
    mirrors=[]
    for start,housing,stop in m.mirror_ranges.values():
        fixed[start:stop]=False
        mirrors.append(np.min(all_points[housing:stop,2]))
    assert len(mirrors)==2 and abs(mirrors[0]-mirrors[1])<.001
    mirror_height=round(1000*min(mirrors))
    assert 530<=mirror_height<=1420,(name,mirror_height)
    sill=all_points[fixed & (all_points[:,2]<=.372)]
    waist=all_points[fixed & (all_points[:,2]<mirror_height*.001-.008)]
    def project(points):
        x=points[:,0]
        y=np.abs(points[:,1])
        values=[ceil(1000*np.max(x*cos(i*pi/8)+y*sin(i*pi/8))) for i in range(9)]
        # Cross-check every half-plane against the source mesh.
        for i,k in enumerate(values):
            v=x*cos(i*pi/8)+y*sin(i*pi/8)
            assert np.all(v<=k*.001+1e-7) and max(v)>=k*.001-.0011
        return values
    skirt,doors,shell,push=[project(part) for part in (sill,waist,all_points,guard)]
    # Compare sill and tyre envelope to each body, including the narrow
    # ZAZ. Localised fender lips can stand proud of the nominal width.
    assert abs(skirt[4]*.001-spec.width)<.082,(name,skirt[4],spec.width)
    # Mirror the clearance window used by BoundaryTests for the sill,
    # doors and full car, including the police pushbar.
    length=round(spec.half*1000)
    for layer,outline in (('sill',skirt),('doors',doors),('full',shell)):
        for end in (0,8):
            for value in (outline[end],max(outline[end],push[end])):
                assert -75<value-length<126,(name,layer,end,value-length)
    assert all(a<=b for a,b in zip(doors,shell))
    assert doors[0]<push[0]<=doors[0]+146
    print(name,'length',doors[0]+doors[-1],'width',2*doors[4],'incl. mirrors',2*shell[4],
          'bar',push[0]-doors[0],flush=True)
    def row(data):
        return '{'+','.join(map(str,data))+'}'
    return '    // '+name+'\n    {'+str(mirror_height)+', '+',\n        '.join(map(row,(skirt,doors,shell,push)))+'},\n'

if __name__=='__main__':
    guard=Kit()
    police_guard(guard)
    data=['// Support distances in mm from Tools/measure_fleet.py. +X to -X in 22.5 degree steps.\n']
    for car,frame in FRAMES.items():
        data.append(measure(car,frame,vertices(guard)))
    source=''.join(data)
    (OUT/'BodyContour.inl').write_text(source,encoding='utf-8')
    if '--' in sys.argv and 'verify' in sys.argv[sys.argv.index('--')+1:]:
        expect=(ROOT/'Source/RivWay/BodyContour.inl').read_text(encoding='utf-8')
        assert source.rstrip()==expect.rstrip(),'Car body changed. Refresh BodyContour.inl'
    print('RIVWAY BODY CONTOURS PASS',len(FRAMES))
