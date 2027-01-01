"""Batch FBX transfer with spatial/LOD integrity checks. Run as a UE commandlet."""
from pathlib import Path
import os
import sys
import json
import unreal as u

root = Path(os.environ.get('RIVWAY_ASSETS', Path(__file__).resolve().parents[2]))
source = root / 'Saved/Scenery'
sys.path.insert(0,str(Path(__file__).resolve().parent))
import meshquality
group, *only = os.environ['RIVWAY_TASK'].split()
fleet = group=='Vehicles'
if fleet and os.environ.get('RIVWAY_DENSE_PANELS')=='1':
    # The second export tree holds AM bodies, never base cars or accessories.
    assert only and all(name.endswith('AM') for name in only), (group,only)
    source = root / 'Saved/Dense'
out = '/Game/Models/Vehicles/Fleet' if fleet else '/Game/World/' + group

def surface(slot,file_scope):
    if fleet and slot=='Coach' and file_scope=='SM_SpikeMat' and asset.does_asset_exist(out+'/M_StripRoll'):
        return out+'/M_StripRoll'
    if fleet and slot.startswith('EC135_'):
        import ec135
        return ec135.material(u,tools,source/group,out,slot)
    if fleet and slot not in ('Coach','Glazing'):
        return out+'/M_Enamel'
    return '/Game/World/Surfaces/M_'+slot

asset = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
# In a Python commandlet the editor subsystem module loads late. Its mesh
# tools take a target mesh and do not require a Level Editor instance.
editor = u.get_default_object(u.StaticMeshEditorSubsystem)

def settings(obj, **kwargs):
    for name,value in kwargs.items():
        obj.set_editor_property(name,value)
    return obj

def replace_pigment(mesh):
    # The unattended legacy reimport factory reads the mesh's saved
    # options, even when the task requests replace_existing_settings.
    # IGNORE looks up old colours by exact position and leaves new
    # vertices white. Apply the same policy before importing any LOD.
    data=mesh.get_editor_property('asset_import_data')
    if isinstance(data,u.FbxStaticMeshImportData):
        # A legacy reimport reuses its saved normal policy as well. The
        # artist mesh can gain a verified tangent frame between passes.
        if fleet and mesh.get_name().endswith('AM'):
            sidecar=source/group/(mesh.get_name()+'.json')
            if json.loads(sidecar.read_text()).get('include_tangents',False):
                settings(data,normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
        if data.get_editor_property('vertex_color_import_option')!=u.VertexColorImportOption.REPLACE:
            settings(data,vertex_color_import_option=u.VertexColorImportOption.REPLACE)
            return False
    return True

def transfer(file):
    task = settings(u.AssetImportTask(), filename=str(file), destination_path=out,
                    destination_name=file.stem, automated=True, save=False,
                    replace_existing=True, replace_existing_settings=True)
    ui = settings(u.FbxImportUI(), automated_import_should_detect_type=False, import_mesh=True,
                  import_as_skeletal=False, import_animations=False, create_physics_asset=False,
                  import_materials=False, import_textures=False,
                  mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH)
    has_basis=json.loads(file.with_suffix('.json').read_text()).get('include_tangents',False)
    method=u.FBXNormalImportMethod
    settings(ui.get_editor_property('static_mesh_import_data'),
             convert_scene=True, combine_meshes=True, auto_generate_collision=False,
             generate_lightmap_u_vs=False, vertex_color_import_option=u.VertexColorImportOption.REPLACE,
             normal_import_method=(method.FBXNIM_IMPORT_NORMALS_AND_TANGENTS if has_basis else
                                   method.FBXNIM_IMPORT_NORMALS))
    settings(task, options=ui)
    return task

def verify(mesh, file):
    info = json.loads(file.with_suffix('.json').read_text())
    assert mesh and mesh.get_name()==info['name'], file
    bounds = mesh.get_bounding_box()
    slots = [str(m.material_slot_name) for m in mesh.get_editor_property('static_materials')]
    assert info['slots'] and slots, (file,slots)
    u.log(f"RIV {file.stem} {bounds} {slots}")
    for desc,extent in [('low',bounds.min),('high',bounds.max)]:
        for value,key in zip(info[desc],'xyz'):
            assert abs(value*100-getattr(extent,key))<.35, (file.stem,desc,key,value,getattr(extent,key))
    levels = sorted(file.parent.glob(file.stem+'_LOD*.fbx'))
    sections = [info['slots']]
    for i,child in enumerate(levels,1):
        assert child.stem==file.stem+'_LOD'+str(i)
        index = editor.import_lod(mesh,i,str(child))
        assert index==i, (child,index)
        sections.append(json.loads(child.with_suffix('.json').read_text())['slots'])
    if group!='Trial':
        # Importing each LOD can leave a stale slot, particularly on the
        # first reimport after an artist has changed the material layout.
        # Set the complete table once. Per-slot edits repeatedly trigger
        # Nanite cluster generation on already-imported large meshes.
        slots=list(dict.fromkeys(s for row in sections for s in row))
        desired=[]
        for name in slots:
            path=surface(name,file.stem)
            material=u.load_asset(path)
            assert material,path
            desired.append((name,material))
        def assigned():
            return [(str(slot.material_slot_name),slot.material_interface)
                    for slot in mesh.get_editor_property('static_materials')]
        if assigned()!=desired:
            table=[settings(u.StaticMaterial(),material_interface=mat,material_slot_name=name)
                   for name,mat in desired]
            settings(mesh,static_materials=table)
        assert assigned()==desired,(file,assigned(),desired)
        for level,row in enumerate(sections):
            assert editor.get_lod_count(mesh)>level and mesh.get_num_sections(level)==len(row), (file,level,row)
            for j,slot in enumerate(row):
                if editor.get_lod_material_slot(mesh,level,j)!=slots.index(slot):
                    editor.set_lod_material_slot(mesh,slots.index(slot),level,j)
                assert editor.get_lod_material_slot(mesh,level,j)==slots.index(slot),(file,level,j)
    for name,xyz in info.get('sockets',{}).items():
        socket=mesh.find_socket(name)
        if not socket:
            socket=settings(u.StaticMeshSocket(outer=mesh),socket_name=name)
            mesh.add_socket(socket)
        settings(socket,relative_location=u.Vector(*xyz))
        assert mesh.find_socket(name), (file,name)
    if levels:
        sizes = dict(Trees=[1.,.415,.175,.061],Ground=[1.,.166,.054,.016],
                     Vehicles=[1.,.262,.088,.031]).get(group,[1.,.27,.105,.04])
        if group=='Cover':
            sizes=[1.,.483,.213,.083,.036]
        if group in ('Debris','Edges') and len(levels)==3:
            sizes=[1.,.293,.134,.049] if group=='Debris' else [1.,.389,.151,.051]
        if fleet and file.stem.startswith('SM_Wheel'):
            sizes=[1.,.061,.019,.007]
        if fleet and len(levels)==1:
            sizes=[1.,.044]
        assert editor.set_lod_screen_sizes(mesh,sizes[:len(levels)+1])
    assert editor.get_lod_count(mesh)==len(levels)+1
    for i in range(len(levels)+1):
        # EC135 uses separate glTF atlases. Coach paints store extra data in UV1/2.
        assert editor.get_num_uv_channels(mesh,i)>=(1 if slots[0].startswith('EC135_') else 3), (file,i)
    meshquality.preserve(mesh,group)
    assert asset.save_loaded_asset(mesh, False)

files = [p for p in sorted((source/group).glob('SM_*.fbx'))
         if '_LOD' not in p.stem and (not only or p.stem[3:] in only)]
assert files and (not only or len(files)==len(only)), (group,only)
batch_size=2 if fleet else 6
for start in range(0,len(files),batch_size):
    batch = files[start:start+batch_size]
    if fleet:
        prior=[u.load_asset(out+'/'+p.stem) for p in batch if asset.does_asset_exist(out+'/'+p.stem)]
        for mesh in prior:
            replace_pigment(mesh)
    tasks = [transfer(p) for p in batch]
    tools.import_asset_tasks(tasks)
    for p in batch:
        mesh=u.load_asset(out+'/'+p.stem)
        if fleet and not replace_pigment(mesh):
            # An Interchange asset migrated to the legacy factory can
            # acquire a newly created import data object on the first pass.
            tools.import_asset_tasks([transfer(p)])
            mesh=u.load_asset(out+'/'+p.stem)
            assert replace_pigment(mesh),p
        verify(mesh,p)
    if fleet:
        # A new four-LOD body can coexist with its previous render buffers
        # and FBX source while reimporting. Release the completed tasks.
        del tasks,prior,mesh
        u.SystemLibrary.collect_garbage()
u.log(f'RIVWAY {group} IMPORT PASS {len(files)} prefabs')
