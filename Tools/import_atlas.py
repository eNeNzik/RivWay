"""Import the text-free aerial survey built by IslandAtlas.cpp."""
from pathlib import Path
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
source = project / 'Saved' / 'T_IslandAtlas.tga'
assert source.stat().st_size == 4096 * 4096 * 3 + 18
task = u.AssetImportTask()
for key, value in dict(filename=str(source), destination_path='/Game/UI',
                       automated=True, save=False, replace_existing=True).items():
    task.set_editor_property(key, value)
u.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
path = '/Game/UI/T_IslandAtlas'
imported = task.get_editor_property('imported_object_paths')
assert any(str(item).split('.')[0] == path for item in imported), imported
texture = u.load_asset(path)
assert texture and texture.blueprint_get_size_x() == texture.blueprint_get_size_y() == 4096
for key, value in dict(compression_settings=u.TextureCompressionSettings.TC_EDITOR_ICON,
                       lod_group=u.TextureGroup.TEXTUREGROUP_UI, never_stream=True,
                       filter=u.TextureFilter.TF_TRILINEAR, srgb=True,
                       mip_gen_settings=u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE).items():
    texture.set_editor_property(key, value)
assert u.EditorAssetLibrary.save_loaded_asset(texture, False)
u.log('RIVWAY_ATLAS_IMPORT_PASS')
