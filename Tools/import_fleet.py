"""Import the road fleet after running fleet.py and fleet_preview.py in Blender.
Run with the project's UE Python commandlet and legacy FBX import enabled.
"""
from pathlib import Path
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
source=root/'Saved/Fleet'
dest='/Game/Models/Vehicles/Fleet'
tools=u.AssetToolsHelpers.get_asset_tools()
tasks=[]
meshes=sorted(source.glob('SM_*.fbx'))
images=sorted(source.glob('T_*.png'))
assert len(meshes)==15 and len(images)==10
if '-RivWayPreviewsOnly' in u.SystemLibrary.get_command_line():
    meshes=[]

def configure(obj,**settings):
    for key,value in settings.items():
        obj.set_editor_property(key,value)

for path in meshes+images:
    task=u.AssetImportTask()
    configure(task,filename=str(path),destination_name=path.stem,destination_path=dest,
              automated=True,save=True,replace_existing=True,replace_existing_settings=True)
    if path in meshes:
        ui=u.FbxImportUI()
        configure(ui,automated_import_should_detect_type=False,import_mesh=True,
                  import_as_skeletal=False,import_animations=False,create_physics_asset=False,
                  import_materials=False,import_textures=False,
                  mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH)
        data=ui.get_editor_property('static_mesh_import_data')
        configure(data,convert_scene=True,combine_meshes=True,auto_generate_collision=False,
                  generate_lightmap_u_vs=False,
                  normal_import_method=u.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS)
        configure(task,options=ui)
    tasks.append(task)

tools.import_asset_tasks(tasks)
for path in meshes+images:
    asset=u.load_asset(dest+'/'+path.stem)
    assert asset, path
    if path in meshes:
        bounds=asset.get_bounds().box_extent
        slots=set(str(s.material_slot_name) for s in asset.get_editor_property('static_materials'))
        u.log('FLEET '+path.stem+' '+str(bounds)+' '+str(sorted(slots)))
        if 'Wheel' in path.stem:
            assert 33<bounds.x<35 and 12<bounds.y<16 and slots=={'Tyre','Rim','Metal','Lamp'}
        else:
            assert 190<bounds.x<280 and 88<bounds.y<130
            assert slots=={'Paint','Trim','Ice','Lamp','Glass','Metal'}
    else:
        configure(asset,compression_settings=u.TextureCompressionSettings.TC_EDITOR_ICON,
                  lod_group=u.TextureGroup.TEXTUREGROUP_UI,never_stream=True,
                  filter=u.TextureFilter.TF_TRILINEAR,
                  mip_gen_settings=u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
        assert u.EditorAssetLibrary.save_loaded_asset(asset,False)
u.log('RIVWAY_FLEET_IMPORT_PASS')
