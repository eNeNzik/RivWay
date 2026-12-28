"""Measure hard road scenery at LOD 0 for the native clearance audit.

Run with Blender in background mode. Output is an ignored local cache.
Optional arguments after -- select individual models for a quick recheck.
"""
from pathlib import Path
from functools import partial
import sys
from array import array
from struct import pack
sys.path.insert(0,str(Path(__file__).resolve().parent/'scenery'))

from kit import Kit, OUT, init
from trees import recipe, TREES
from streets import ASSETS as street
from wayfinding import ASSETS as wayfinding
from workgear import ASSETS as workgear, PANES as machine_glass
from roadframes import ASSETS as edge
from civilworks import ASSETS as spans
from geology import MODELS as debris
from districts import RECIPES as town
from architecture import SITES, PANES as service_glass
from harbour import ASSETS as docks
from boulevard import ASSETS as civic
from rangeland import STOCK as rural

def snapshot(folder, name, mesh):
    vertices=array('f',(value for p in mesh.vertices for value in p))
    faces=array('I')
    for face,params in zip(mesh.faces,mesh.data):
        # Wind-blown foliage is permeable. Keep the trunk and branches.
        if params[0].slot in ('Branches','Crown','Plants','Botany'):
            continue
        for i in range(2,len(face)):
            faces.extend((face[0],face[i-1],face[i]))
    with (folder/(name+'.mesh')).open('wb') as file:
        file.write(pack('<4sII',b'RW01',len(vertices)//3,len(faces)//3))
        vertices.tofile(file)
        faces.tofile(file)
    return len(faces)//3

def audit():
    init()
    folder=OUT/'Clearance'
    folder.mkdir(parents=True,exist_ok=True)
    only=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ()
    recipes={n:(partial(recipe,name=n),4) for n in TREES}
    for group in (debris,edge,street,wayfinding,workgear,machine_glass,spans,SITES,service_glass,town,docks,civic,rural):
        recipes.update(group)
    safety=set('WBeam BoreRail RailPost RailTie RailCap Median MedianCap Parapet BridgeFill '
               'GardenGate LodgeGate StockGate YardBarrier SeaWall CoastFill FieldFence Bollards '
               'LimeWall SlateWall WorkStrip HazardStrip Fuel CrashDrum'.split())
    count=total=0
    for name,(generate,levels) in recipes.items():
        if only and name not in only: continue
        mesh=Kit(0)
        generate(mesh)
        size=snapshot(folder,name,mesh)
        print('LOD 0',name,size,flush=True)
        total+=size
        count+=1
        if name in safety:
            for level in (1,2):
                path=folder/('LOD%d'%level)
                path.mkdir(exist_ok=True)
                reduced=Kit(min(level,levels-1))
                generate(reduced)
                snapshot(path,name,reduced)
    assert count and all(n in recipes for n in only)
    print('RIVWAY CLEARANCE MESH PASS',count,'models',total,'triangles')

if __name__=='__main__':
    audit()
