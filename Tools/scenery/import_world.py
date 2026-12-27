"""Batch FBX transfer with spatial/LOD integrity checks. Run as a UE commandlet."""
from pathlib import Path
import os
import json
import unreal as u

root = Path(os.environ.get('RIVWAY_ASSETS', Path(__file__).resolve().parents[2]))
source = root / 'Saved/Scenery'
group, *only = os.environ['RIVWAY_TASK'].split()
out = '/Game/World/' + group
asset = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
# In a Python commandlet the editor subsystem module loads late. Its mesh
# tools take a target mesh and do not require a Level Editor instance.
editor = u.get_default_object(u.StaticMeshEditorSubsystem)

def settings(obj, **kwargs):
    for name,value in kwargs.items():
        obj.set_editor_property(name,value)
    return obj

def transfer(file):
    task = settings(u.AssetImportTask(), filename=str(file), destination_path=out,
                    destination_name=file.stem, automated=True, save=False,
                    replace_existing=True, replace_existing_settings=True)
    ui = settings(u.FbxImportUI(), automated_import_should_detect_type=False, import_mesh=True,
                  import_as_skeletal=False, import_animations=False, create_physics_asset=False,
                  import_materials=False, import_textures=False,
                  mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH)
    settings(ui.get_editor_property('static_mesh_import_data'),
             convert_scene=True, combine_meshes=True, auto_generate_collision=False,
             generate_lightmap_u_vs=False, vertex_color_import_option=u.VertexColorImportOption.REPLACE,
             normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
    settings(task, options=ui)
    return task

def verify(mesh, file):
    info = json.loads(file.with_suffix('.json').read_text())
    assert mesh and mesh.get_name()==info['name'], file
    bounds = mesh.get_bounding_box()
    slots = [str(m.material_slot_name) for m in mesh.get_editor_property('static_materials')]
    assert set(slots)==set(info['slots']), (file,slots)
    u.log(f"RIV {file.stem} {bounds} {slots}")
    for desc,extent in [('low',bounds.min),('high',bounds.max)]:
        for value,key in zip(info[desc],'xyz'):
            assert abs(value*100-getattr(extent,key))<.35, (file.stem,desc,key,value,getattr(extent,key))
    if group!='Trial':
        for i,slot in enumerate(slots):
            path = '/Game/World/Surfaces/M_'+slot
            assert asset.does_asset_exist(path),path
            mesh.set_material(i,u.load_asset(path))
    levels = sorted(file.parent.glob(file.stem+'_LOD*.fbx'))
    for i,child in enumerate(levels,1):
        assert child.stem==file.stem+'_LOD'+str(i)
        index = editor.import_lod(mesh,i,str(child))
        assert index==i, (child,index)
    if levels:
        sizes = dict(Trees=[1.,.24,.095,.038],Ground=[1.,.11,.045,.016],
                     Vehicles=[1.,.18,.073,.022]).get(group,[1.,.27,.105,.04])
        assert editor.set_lod_screen_sizes(mesh,sizes[:len(levels)+1])
    assert editor.get_lod_count(mesh)==len(levels)+1
    for i in range(len(levels)+1):
        assert editor.get_num_uv_channels(mesh,i)>=3, (file,i)
    assert asset.save_loaded_asset(mesh, False)

files = [p for p in sorted((source/group).glob('SM_*.fbx'))
         if '_LOD' not in p.stem and (not only or p.stem[3:] in only)]
assert files and (not only or len(files)==len(only)), (group,only)
for start in range(0,len(files),6):
    batch = files[start:start+6]
    tasks = [transfer(p) for p in batch]
    tools.import_asset_tasks(tasks)
    for p in batch:
        verify(u.load_asset(out+'/'+p.stem),p)
u.log(f'RIVWAY {group} IMPORT PASS {len(files)} prefabs')
