"""Validate the actual FBX source meshes and all room coordinates in Blender."""
from pathlib import Path
from math import isfinite
import json
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from check_civil import shape
from kit import init,OUT,ROOT,bpy,V
from architecture import SITES
from districts import RECIPES
from frontage import TILES
from facades import PAGES
from rooms import TITLES,WIDTH,HEIGHT,DEPTH,EYE,NEAR

def run():
    init()
    args=set(sys.argv[sys.argv.index('--')+1:]) if '--' in sys.argv else set()
    maps=json.loads((ROOT/'Tools/scenery/polyhaven.json').read_text(encoding='utf8'))
    assert len(PAGES)==len(TILES)==8
    assert all(abs(maps[p]['metres']-s)<.001 for p,s in zip(PAGES,TILES))
    assert len(TITLES)==16 and (HEIGHT,WIDTH,DEPTH,EYE,NEAR)==(3.,4.8,5.7,2.55,2.05)
    for key in ('Furniture','Recess'):
        tex=bpy.data.images.load(str(OUT/'Textures'/('T_'+key+'.png')))
        assert tuple(tex.size)==(4096,4096),key
        bpy.data.images.remove(tex)
    verified=set()
    openings=set()
    surfaces=set()
    windows=count=total=0
    for group,models in (('Sites',SITES),('Districts',RECIPES)):
        for name,(generate,levels) in models.items():
            if args and name not in args:continue
            seen=[]
            def check(layout):
                nonlocal windows
                generate(layout)
                if name in SITES:
                    # The apron is only 94 cm deep. Foundation panels
                    # and footings are separate slope-fitted modules.
                    low=min(v.z for v in layout.vertices)
                    if name=='Workshop':
                        # Wall creepers can extend below the slab lip.
                        assert -2.17<low<=-.93,(name,low)
                    else:
                        assert -.96<low<=-.93,(name,low)
                pages=set()
                for face,(paint,_,uv,_) in zip(layout.faces,layout.data):
                    if paint.slot=='Cladding':
                        page=abs(paint.treatment)
                        assert page in range(8) and paint.tile>.1,name
                        surfaces.add(page)
                    if paint.slot!='Window': continue
                    windows+=1
                    idx=paint.glow
                    assert len(face)==len(uv)==4 and idx in range(len(TITLES))
                    assert .001<min(min(t) for t in uv) and max(max(t) for t in uv)<.999,(name,uv)
                    assert 0<=paint.ao<1. and 1.5<paint.metal<5. and 1.79<paint.rough<13.,(name,paint)
                    p=[layout.vertices[i] for i in face]
                    for i in range(4):
                        j=(i+1)%4
                        span=V(((uv[j][0]-uv[i][0])*paint.rough,
                                (uv[j][1]-uv[i][1])*paint.metal))
                        # No stretching over a row of display windows.
                        assert abs(span.length-(p[j]-p[i]).length)<2e-5,(name,paint,uv,span)
                    pages.add(idx)
                seen.append(pages)
                openings.update(pages)
            meshes=[shape(group,name,check,i) for i in range(levels)]
            assert meshes==sorted(meshes,reverse=True),(name,meshes)
            assert min(meshes)>0,(name,meshes)
            if name in SITES or name in ('GlassTower','NorthSpire','AlpineInn','Market','HarborCafe'):
                assert all(seen),name
            count+=levels
            total+=sum(meshes)
            verified.add(name)
    assert verified and args<=verified
    if not args:
        assert openings=={0,4,8,9,10,11,12,13,14,15},openings
        assert surfaces==set(range(8)),surfaces
    print('RIVWAY TOWN PASS',count,'meshes',total,'triangles',windows,'room openings')

if __name__=='__main__': run()
