"""Run via the UE Python commandlet on the local editor build."""
from pathlib import Path
import unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
dest='/Game/Models/Vehicles'
for name,skel in [('SM_Sprint',False),('SK_Frame',True)]:
    task=u.AssetImportTask()
    for key,value in dict(filename=str(root/'Art/Vehicles'/(name+'.fbx')),destination_name=name,
        destination_path=dest,automated=True,save=True,replace_existing=True,
        replace_existing_settings=True).items():
        task.set_editor_property(key,value)
    ui=u.FbxImportUI()
    for key,value in dict(automated_import_should_detect_type=False,import_mesh=True,
        import_as_skeletal=skel,import_animations=False,create_physics_asset=skel,
        import_materials=False,import_textures=False,
        mesh_type_to_import=u.FBXImportType.FBXIT_SKELETAL_MESH if skel else u.FBXImportType.FBXIT_STATIC_MESH).items():
        ui.set_editor_property(key,value)
    data=ui.get_editor_property('skeletal_mesh_import_data' if skel else 'static_mesh_import_data')
    data.set_editor_property('convert_scene',True)
    if not skel:
        data.set_editor_property('combine_meshes',True)
        data.set_editor_property('auto_generate_collision',False)
        data.set_editor_property('generate_lightmap_u_vs',False)
    task.set_editor_property('options',ui)
    u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
    asset=u.load_asset(dest+'/'+name)
    if skel:
        assert asset and asset.get_editor_property('physics_asset')
        for prop in ('skeleton','physics_asset'):
            assert u.EditorAssetLibrary.save_loaded_asset(asset.get_editor_property(prop),False)
        assert u.EditorAssetLibrary.save_loaded_asset(asset,False)
        u.log('FRAME '+str(asset.get_editor_property('physics_asset')))
    else:
        bounds=asset.get_bounds().box_extent
        slots=[str(s.material_slot_name) for s in asset.get_editor_property('static_materials')]
        u.log('SPRINT '+str(bounds)+' '+str(slots))
        assert 195<bounds.x<210 and 90<bounds.y<100 and len(slots)==5
u.log('RIVWAY_IMPORT_PASS')
