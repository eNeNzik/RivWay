"""Check the four game LODs and the high-resolution source and measure the leafy and woody footprint.

Run in Blender after exporting all 16 trees. 'verify' compares against the
committed survey. Without it a candidate is written under Saved/Scenery.
"""
from pathlib import Path
import sys
import math
import json
sys.path.insert(0,str(Path(__file__).resolve().parent/'scenery'))
from kit import Kit,OUT,ROOT,init
from trees import TREES,recipe
from canopy import build

init()
catalogue=['// Radial extent across all geometry LODs, in millimetres. Tools/check_grove.py',
           '// Species, crown, wood, height above the planting point.']
count=0
for name,values in TREES.items():
    radius=wood=top=0.
    levels=[]
    for i in (-1,0,1,2,3):
        model=Kit(max(0,i))
        (build if i<0 else recipe)(model,name)
        key='SM_'+name+(f'_LOD{i}' if i>0 else '')
        entry=json.loads((OUT/('Canopy' if i<0 else 'Trees')/(key+'.json')).read_bytes())
        triangles=sum(len(face)-2 for face in model.faces)
        assert triangles==entry['tris'],(key,triangles,entry['tris'])
        assert not levels or levels[-1][0]>triangles,key
        assert all(math.isfinite(x) for p in model.vertices for x in p)
        canopy=0
        for ids,(mat,smooth,uv,weights) in zip(model.faces,model.data):
            if mat.slot=='Bark':
                wood=max(wood,max(math.hypot(*model.vertices[q].xy) for q in ids))
                continue
            assert mat.slot in ('Leaves','Branches','Crown'),mat.slot
            assert weights and max(weights)>0 and min(weights)>=0 and max(weights)<=1,key
            if mat.slot!='Leaves':
                assert uv and all(0<=x<=1 and 0<=y<=1 for x,y in uv)
            canopy+=1
        assert canopy>0
        high=max(v.z for v in model.vertices)
        low=min(v.z for v in model.vertices)
        assert low<-.17 and .87*values[1]<=high<1.38*values[1],(key,low,high)
        peak=max(math.hypot(*v.xy) for v in model.vertices)
        levels.append((triangles,high,peak))
        if i<3:
            radius=max(radius,peak)
            top=max(top,high)
        count+=1
    for _,h,r in levels[1:4]:
        assert abs(h-levels[0][1])<.07*top,(key,levels)
        assert .717<r/levels[0][2]<1.31,(key,levels)
    assert levels[1][0]>17000 and levels[-1][0]<90
    assert .04<wood<=radius and radius<12.
    print(name,'triangles',[t for t,_,_ in levels],round(radius,3),round(wood,3),round(top,3))
    catalogue.append(f'RIV_TREE({name}, {math.ceil(radius*1000)}, {math.ceil(wood*1000)}, {math.ceil(top*1000)})')
data='\n'.join(catalogue)+'\n'
(OUT/'CrownFootprints.inl').write_text(data,encoding='ascii',newline='\n')
if 'verify' in sys.argv:
    assert (ROOT/'Source/RivWay/CrownFootprints.inl').read_text(encoding='ascii')==data
assert count==80
print('RIVWAY GROVE PASS',count,'meshes')
