"""Keep the authored distance levels and a full Nanite source on each island kit.

Called by import_world.py. Run separately with RIVWAY_TASK='Trees Ground'
or 'All' to upgrade existing packages, or prefix Verify for a read-only pass.
"""
import os
import unreal as u

assets=u.EditorAssetLibrary
editor=u.get_default_object(u.StaticMeshEditorSubsystem)
lib=u.MaterialEditingLibrary
usage=u.MaterialUsage.MATUSAGE_NANITE
groups=('Trees','Ground','Edges','Debris','Structures','Districts','Sites','Harbour','Roadside','Civic','Cover','Rural')
checked=set()


def materials(mesh,verify):
    for slot in mesh.get_editor_property('static_materials'):
        mat=slot.material_interface
        if not mat or mat.get_path_name() in checked:
            continue
        assert mat.get_path_name().startswith('/Game/World/Surfaces/'),mat.get_path_name()
        assert mat.get_editor_property('blend_mode') in (u.BlendMode.BLEND_OPAQUE,u.BlendMode.BLEND_MASKED)
        if not lib.has_material_usage(mat,usage):
            assert not verify,mat.get_path_name()
            lib.set_base_material_usage(mat,usage)
            assert lib.has_material_usage(mat,usage)
            assert assets.save_loaded_asset(mat,False)
            u.log('RIVWAY VIRTUAL MATERIAL '+mat.get_name())
        if mat.get_name() in ('M_Bark','M_Branches','M_Leaves') and u.SystemLibrary.get_console_variable_int_value('r.Nanite.AllowVoxels'):
            if not lib.has_material_usage(mat,u.MaterialUsage.MATUSAGE_VOXELS):
                assert not verify,mat.get_path_name()
                lib.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_VOXELS)
                assert lib.has_material_usage(mat,u.MaterialUsage.MATUSAGE_VOXELS)
                assert assets.save_loaded_asset(mat,False)
        checked.add(mat.get_path_name())


def preserve(mesh,group,verify=False):
    if group not in groups:
        return
    materials(mesh,verify)
    settings=editor.get_nanite_settings(mesh)
    shape=u.NaniteShapePreservation.NONE
    if group in ('Trees','Ground','Cover'):
        shape=u.NaniteShapePreservation.PRESERVE_AREA
    if group=='Trees' and u.SystemLibrary.get_console_variable_int_value('r.Nanite.AllowVoxels'):
        # Unlike a ground tuft, a distant crown has several layers of
        # disconnected leaves. Select by volume when Nanite supports it.
        shape=u.NaniteShapePreservation.VOXELIZE
    # Retain each imported LOD, including the complete level 0 used near
    # the camera on raster-only hardware. No budget reduction at import.
    wanted=dict(enabled=True,explicit_tangents=True,
                position_precision=4,normal_precision=10,tangent_precision=10,
                shape_preservation=shape,
                keep_percent_triangles=1.,trim_relative_error=0.,
                generate_fallback=u.NaniteGenerateFallback.ENABLED,
                fallback_target=u.NaniteFallbackTarget.PERCENT_TRIANGLES,
                fallback_percent_triangles=1.,fallback_relative_error=0.)
    def signature():
        # Tangent seams can split render vertices without altering topology.
        return [(mesh.get_num_triangles(i),mesh.get_num_sections(i),
                 editor.get_num_uv_channels(mesh,i)) for i in range(editor.get_lod_count(mesh))]
    before=signature()
    assert len(before)>=1 and all(v>0 and s>0 and n>=3 for v,s,n in before),mesh
    changes={k:v for k,v in wanted.items() if settings.get_editor_property(k)!=v}
    if changes:
        assert not verify,(mesh.get_path_name(),changes)
        settings.set_editor_properties(changes)
        editor.set_nanite_settings(mesh,settings,True)
        assert before==signature(),(mesh.get_path_name(),before,signature())
    u.log('RIVWAY VIRTUAL MESH '+mesh.get_name()+' '+str(before))


def main():
    args=os.environ.get('RIVWAY_TASK','All').split()
    verify=args[0]=='Verify'
    if verify:
        args=args[1:]
    selected=groups if args==['All'] else args
    assert selected and set(selected)<=set(groups),selected
    total=0
    for group in selected:
        files=assets.list_assets('/Game/World/'+group,recursive=False)
        assert files,group
        for name in sorted(files):
            mesh=assets.load_asset(name)
            if not isinstance(mesh,u.StaticMesh):
                continue
            preserve(mesh,group,verify)
            if not verify:
                assert assets.save_loaded_asset(mesh,False)
            total+=1
            if group=='Trees' and not verify:
                # Release large per-species builders before working on the next crown.
                del mesh
                u.SystemLibrary.collect_garbage()
        u.log('RIVWAY VIRTUAL GROUP '+group+' '+str(len(files)))
        u.SystemLibrary.collect_garbage()
    u.log(f'RIVWAY VIRTUAL MESH PASS {total} packages and {len(checked)} materials')


if __name__=='__main__':
    main()
