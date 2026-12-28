"""Project LOD 0 waterline intersections into a contact-foam atlas.
Run with Python and NumPy, Pillow and SciPy after measure_world.py.
World angles, placement and scale are applied in Breakers.h. Each page
contains a local distance field, never a background photograph.
"""
from pathlib import Path
import re
from struct import unpack
import numpy as np
from scipy.ndimage import distance_transform_edt
from PIL import Image, ImageDraw

ROOT=Path(__file__).resolve().parents[2]
DIR=ROOT/'Saved/Scenery'
PROFILES=ROOT/'Source/RivWay/WashAtlas.inl'
SIZE,SS=512,4

def slices(name,z):
    file=DIR/'Clearance'/(name+'.mesh')
    with file.open('rb') as f:
        sig,n,t=unpack('<4sII',f.read(12))
        assert sig==b'RW01'
        vs=np.fromfile(f,'<f4',n*3).reshape((-1,3))
        triangles=vs[np.fromfile(f,'<u4',t*3).reshape((-1,3))]
    # Clip only triangles straddling the water. Count each vertex exactly
    # on the surface on the wet side to avoid double-counting a seam.
    mask=triangles[:,:,2]<=z
    hit=mask.any(axis=1)&~mask.all(axis=1)
    tri=triangles[hit].astype(np.float64)
    pairs=[]
    for points in tri:
        edge=[]
        for j in range(3):
            a,b=points[j],points[(j+1)%3]
            if (a[2]<=z)==(b[2]<=z): continue
            edge.append(a[:2]+(b[:2]-a[:2])*((z-a[2])/(b[2]-a[2])))
        assert len(edge)==2
        if np.linalg.norm(edge[1]-edge[0])>1.e-6: pairs.append(edge)
    assert pairs,name
    return np.array(pairs)

def page(name,span,x,reach,z,strength,hx,hy):
    shape=slices(name,z)
    shape[:,:,0]-=x
    extent=np.abs(shape).max(axis=(0,1))
    assert max(extent[0]-hx,extent[1]-hy)<=.001,(name,extent)
    assert max(extent)+reach<span*.459,(name,extent)
    n=SIZE*SS
    lines=Image.new('L',(n,n),0)
    draw=ImageDraw.Draw(lines)
    uv=((shape/span+.5)*n).astype(np.int32)
    for edge in uv:
        draw.line(edge.reshape(-1).tolist(),fill=1,width=1)
    d=distance_transform_edt(np.asarray(lines)==0)*span/n
    f=np.maximum(0.,1.-d/reach)
    f=f.reshape((SIZE,SS,SIZE,SS)).mean(axis=(1,3))
    # R stores inverse distance, G the expected breaking strength and B
    # the narrow aerated line where the water meets the object.
    data=np.stack((f,f**.68*strength,f**5.61*strength),axis=-1)
    assert not data[:18].any() and not data[-18:].any()
    assert not data[:,:18].any() and not data[:,-18:].any()
    for i,j in uv.reshape((-1,2))//SS:
        assert data[j,i,0]>.81,(name,i,j,data[j,i,0])
    print(name,len(shape),'segments,',int(np.count_nonzero(f)),'wet texels')
    return (data*255+.5).astype(np.uint8),len(shape)

def main():
    atlas=np.zeros((SIZE*4,SIZE*4,3),np.uint8)
    slots=set()
    tests=0
    for args in re.findall(r'RIV_SURF\(([^)]+)\)',PROFILES.read_text()):
        slot,name,*fields=[s.strip() for s in args.split(',')]
        k=int(slot)
        assert 1<=k<=15 and k not in slots and len(fields)==7
        slots.add(k)
        data,n=page(name,*map(float,fields))
        x,y=(k%4)*SIZE,(k//4)*SIZE
        atlas[y:y+SIZE,x:x+SIZE]=data
        tests+=n
    assert not atlas[:SIZE,:SIZE].any()
    dest=DIR/'Textures/T_Wash_ORM.png'
    dest.parent.mkdir(exist_ok=True)
    Image.fromarray(atlas).save(dest)
    print('RIVWAY FOAM ATLAS PASS',len(slots),'pages,',tests,'waterline segments')

if __name__=='__main__':
    main()
