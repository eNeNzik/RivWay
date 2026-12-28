"""Audit the actual source geometry and the manifests of the island rocks.

Run in Blender after exporting geology.py, roadframes.py and harbour.py. Set optional
names after -- to check just those prefabs. Units are metres.
"""
from pathlib import Path
from math import isfinite
import json
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent/'scenery'))
from kit import Kit,OUT,init
from geology import MODELS,LITTER
from roadframes import ASSETS
from quarry import FORMATIONS
from tidal import ROCKS
from kit import V,Y,Z
from mathutils.bvhtree import BVHTree

init()
selected=set(sys.argv[sys.argv.index('--')+1:]) if '--' in sys.argv else set()

def shells(key,points,faces,data):
    # Each solid owns its vertices. Granite and sedimentary beds use
    # irregular polygon fans, the boulders use six quad patches. Count opposing half-edges, area and tangent frames.
    edges=set()
    maximum=-1
    shells=[]
    base=0
    start=0
    volume=0.
    for index,(tri,record) in enumerate(zip(faces,data)):
        a,b,c=tri
        if maximum>=0 and min(tri)>maximum and not edges:
            assert volume>1.e-9,(key,base,volume)
            shells.append((points[base:maximum+1],faces[start:index],base))
            volume=0.
            base=maximum+1
            start=index
        maximum=max(maximum,a,b,c)
        mat,_,uv,_=record
        assert mat.slot=='Crag' and .01<mat.ao<=1. and len(uv)==3
        (p,q),(r,s),(t,u)=uv
        assert abs((r-p)*(u-q)-(s-q)*(t-p))>1.e-6,key
        v0,v1,v2=(points[i] for i in tri)
        n=(v1-v0).cross(v2-v0)
        assert n.length_squared>1.e-20,(key,tri)
        volume+=(v0-points[base]).dot(n)
        for x,y in ((a,b),(b,c),(c,a)):
            assert (x,y) not in edges,(key,x,y)
            if (y,x) in edges: edges.remove((y,x))
            else: edges.add((x,y))
    assert not edges and volume>1.e-9,(key,len(edges),volume)
    shells.append((points[base:maximum+1],faces[start:],base))
    return shells


def anchor(name,items,depth=.07):
    boxes=[]
    trees={}
    for geom,_,__ in items:
        xyz=list(zip(*geom))
        boxes.append(tuple(min(row) for row in xyz)+tuple(max(row) for row in xyz))
    connected={i for i,b in enumerate(boxes) if b[2]<depth}
    def tree(i):
        if i not in trees:
            vs,fs,base=items[i]
            triangles=[tuple(n-base for n in f) for f in fs]
            trees[i]=BVHTree.FromPolygons(vs,triangles,all_triangles=True,epsilon=.001)
        return trees[i]
    def touches(i,j):
        a,b=boxes[i],boxes[j]
        if any(a[k]>b[k+3]+.001 or b[k]>a[k+3]+.001 for k in range(3)): return False
        if tree(i).overlap(tree(j)): return True
        # A fully enclosed chip may lie within its larger host without
        # either surface intersecting the other.
        q=items[i][0][0]
        hit,n,_,d=tree(j).find_nearest(q)
        return (q-hit).dot(n)<=.001
    while True:
        added=set()
        for i in range(len(items)):
            if i not in connected and any(touches(i,j) for j in connected): added.add(i)
        if not added: break
        connected.update(added)
    loose=set(range(len(items)))-connected
    for i in sorted(loose)[:4]: print('Floating',name,i,tuple(round(x,3) for x in boxes[i]))
    return len(loose)

def shore(name,key,m,blocks):
    # A footprint must fit inside its reservation in Harbour.h. Require a
    # continuous path to the seabed for every fragment, including tidal chips.
    radius=max((p.x*p.x+p.y*p.y)**.5 for p in m.vertices)
    assert radius<(29. if name=='SeaStack' else 37.),(key,radius)
    assert min(p.z for p in m.vertices)<-33.,key
    if name=='SeaArch':
        reef=BVHTree.FromPolygons(m.vertices,m.faces,all_triangles=True)
        for x in (-2.25,-1.,0.,1.,2.25):
            for z in (1.5,4.,8.,10.):
                assert not reef.ray_cast(V((x,-32,z)),Y,64)[0],(key,x,z)
        crown=reef.ray_cast(V((0,0,1.)),Z)[0]
        assert crown and 12.<crown.z<28.,(key,crown)
    return anchor(key,blocks,-30.)

count=total=floating=0
for family,group in ((MODELS,'Debris'),(ASSETS,'Edges'),(ROCKS,'Harbour')):
    for name,(make,levels) in family.items():
        if selected and name not in selected: continue
        if group=='Edges' and name not in FORMATIONS and 'Scree' not in name: continue
        rock=name not in LITTER
        sizes=[]
        for index in range(levels):
            m=Kit(index)
            make(m)
            key='SM_'+name+(f'_LOD{index}' if index else '')
            info=json.loads((OUT/group/(key+'.json')).read_bytes())
            n=sum(len(ids)-2 for ids in m.faces)
            assert n==info['tris'],(key,n,info['tris'])
            assert all(isfinite(x) for v in m.vertices for x in v),key
            assert not sizes or sizes[-1]>n,(name,sizes,n)
            sizes.append(n)
            if name=='ShelfFungi':
                # This is a separate attachment, seated on the dead trunk.
                snag=Kit(index)
                MODELS['Snag'][0](snag)
                trunk=BVHTree.FromPolygons(snag.vertices,snag.faces)
                groups=(17,17,9)[index]
                step=len(m.faces)//groups
                assert step*groups==len(m.faces)
                tree=BVHTree.FromPolygons(m.vertices,m.faces)
                joined={a//step for a,b in tree.overlap(trunk)}
                assert len(joined)==groups,(key,groups,joined)
            else:
                assert info['high'][2]>.007 and info['low'][2]<.13,(key,info['low'],info['high'])
            if rock:
                blocks=shells(key,m.vertices,m.faces,m.data)
                total+=len(blocks)
                if name in FORMATIONS or 'Scree' in name:
                    assert info['low'][1]>.03,(key,info['low'])
                if group=='Harbour': floating+=shore(name,key,m,blocks)
                if name in FORMATIONS and (index<3 or name not in ('LavaRock','BasaltCut')):
                    floating+=anchor(key,blocks)
            count+=1
        print(name,sizes,flush=True)
assert selected or count==146,count
assert floating==0,floating
print('RIVWAY QUARRY PASS',count,'models',total,'closed shells')
