"""Attach authored full-size sources to existing static meshes.

Run in the editor commandlet after the base kit has been imported.
RIVWAY_TASK is Canopy, Thicket, or Sward followed by optional prefab
names. Prefix Verify for a read-only check. The original LOD count,
materials and triangle counts must survive a high-resolution import.
"""
import json
import os
from pathlib import Path
import sys
import unreal as u
sys.path.insert(0,str(Path(__file__).resolve().parent))
import meshquality

root=Path(os.environ['RIVWAY_ASSETS'])/'Saved/Scenery'
args=os.environ['RIVWAY_TASK'].split()
verify=args[0]=='Verify'
if verify: args=args[1:]
folder,*only=args
group={'Canopy':'Trees','Sward':'Cover','Thicket':'Ground'}[folder]
editor=u.get_default_object(u.StaticMeshEditorSubsystem)
assets=u.EditorAssetLibrary
files=[p for p in sorted((root/folder).glob('SM_*.fbx'))
       if '_LOD' not in p.stem and (not only or p.stem[3:] in only)]
assert files and (not only or len(files)==len(only)),(folder,only)

def signature(mesh):
    slots=[str(m.material_slot_name) for m in mesh.get_editor_property('static_materials')]
    levels=[]
    for i in range(editor.get_lod_count(mesh)):
        levels.append((mesh.get_num_triangles(i),editor.get_num_uv_channels(mesh,i),
                       [editor.get_lod_material_slot(mesh,i,j) for j in range(mesh.get_num_sections(i))]))
    return slots,levels

for file in files:
    mesh=u.load_asset('/Game/World/'+group+'/'+file.stem)
    assert mesh,file
    base=json.loads((root/group/(file.stem+'.json')).read_text())
    rich=json.loads(file.with_suffix('.json').read_text())
    assert base['tris']<rich['tris'] and set(base['slots'])==set(rich['slots']),(base,rich)
    before=signature(mesh)
    assert before[1][0][0]==base['tris'],(file,before,base)
    if not verify:
        u.log(f'RIVWAY DETAIL BEGIN {folder} {file.stem} {rich["tris"]}')
        assert editor.import_nanite_hi_res_mesh(mesh,str(file),False),file
    path=Path(editor.get_nanite_source_filename(mesh))
    assert path.name==file.name and path.parent.name==folder,(path,file)
    meshquality.preserve(mesh,group,True)
    assert before==signature(mesh),(before,signature(mesh))
    if not verify: assert assets.save_loaded_asset(mesh,False)
    u.log(f'RIVWAY DETAIL {folder} {file.stem} {rich["tris"]} {before[1][0][0]} {len(before[1])} levels')
    mesh=None
    u.SystemLibrary.collect_garbage()
u.log(f'RIVWAY DETAIL PASS {folder} {len(files)} sources')
