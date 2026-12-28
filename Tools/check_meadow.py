"""Rebuild each grass, shrub and flower. Check all source LODs and
the 120-view mip atlas against the exported game mesh manifests."""
from pathlib import Path
import math
import json
import sys
import bpy
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent/'scenery'))
from kit import Kit,OUT,init
from undergrowth import MODELS

init()
texture=bpy.data.images.load(str(OUT/'Textures/T_Meadow.png'))
w,h=texture.size
assert (w,h)==(4096,2048)
atlas=np.zeros((h,w,4),dtype=np.float32)
texture.pixels.foreach_get(atlas.ravel())

assert len(MODELS)==40
total=0
for index,(name,(make,levels)) in enumerate(MODELS.items()):
    assert levels==3
    peak=0.
    steps=[]
    for lod in range(levels):
        model=Kit(lod)
        make(model)
        key='SM_'+name+(f'_LOD{lod}' if lod else '')
        saved=json.loads((OUT/'Ground'/(key+'.json')).read_bytes())
        tris=sum(len(face)-2 for face in model.faces)
        assert tris==saved['tris'],(key,tris,saved['tris'])
        assert not steps or steps[-1]>tris,(key,steps,tris)
        steps.append(tris)
        assert model.vertices and all(math.isfinite(x) for p in model.vertices for x in p)
        low=min(p.z for p in model.vertices)
        high=max(p.z for p in model.vertices)
        assert low<.0001 and .129<high<3.1,(key,low,high)
        if not lod: peak=high
        elif lod==1: assert abs(peak-high)<.01,(key,peak,high)
        else: assert abs(peak-high)<.15,(key,peak,high)
        slots=set()
        visible=0
        for ids,(mat,smooth,uv,wind) in zip(model.faces,model.data):
            slots.add(mat.slot)
            assert mat.slot in ('Leaves','Branches','Meadow'),(key,mat.slot)
            assert wind and min(wind)>=0 and max(wind)<=1 and len(ids)==len(wind),(key,wind)
            if mat.slot!='Leaves' or mat.metal>.5:
                assert uv and all(0<=x<=1 and 0<=y<=1 for x,y in uv),(key,uv)
            visible+=max(wind)>.26
        assert visible and slots==set(saved['slots']),(key,slots,saved['slots'])
        if lod==2:
            assert steps[-1]==24 and slots=={'Meadow'}
            for view in range(3):
                n=index+view*40
                row,col=7-n//16,n%16
                pixels=atlas[row*256:(row+1)*256,col*256:(col+1)*256,3]
                assert (pixels>.31).sum()>140,(key,n)
                assert max(pixels[[0,-1]].max(),pixels[:,[0,-1]].max())<.04,key
        total+=1
    assert 2200<steps[0]<80000
    print(name,round(peak,3),steps)
assert total==120
print('RIVWAY MEADOW PASS',total,'models and atlas views')
