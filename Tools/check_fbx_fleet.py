"""Read back exported vehicle FBXs in a fresh background Blender process."""
import json
import os
from pathlib import Path
import sys

import bpy
from mathutils import Vector

sys.path.insert(0,str(Path(__file__).resolve().parent))
from fleet import FRAMES
from kit import OUT,init


def check(path):
    info=json.loads(path.with_suffix('.json').read_text())
    bpy.ops.import_scene.fbx(filepath=str(path),use_anim=False)
    objects=[ob for ob in bpy.context.selected_objects if ob.type=='MESH']
    assert len(objects)==1,path
    ob=objects[0]
    mesh=ob.data
    mesh.calc_loop_triangles()
    assert len(mesh.loop_triangles)==info['tris'],path
    assert len(mesh.uv_layers)>=3 and mesh.color_attributes,path
    assert [m.name for m in mesh.materials]==info['slots'],path
    bounds=[ob.matrix_world@Vector(v) for v in ob.bound_box]
    for i in range(3):
        lo,hi=sorted([info['low'][i],info['high'][i]])
        if i==1:
            lo,hi=-hi,-lo
        values=[pt[i] for pt in bounds]
        assert abs(min(values)-lo*100)<.01 and abs(max(values)-hi*100)<.01,(path,i,values,lo,hi)
    bpy.data.objects.remove(ob,do_unlink=True)
    bpy.data.meshes.remove(mesh)
    for mat in list(bpy.data.materials):
        if not mat.users:
            bpy.data.materials.remove(mat)


if __name__=='__main__':
    init()
    args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    playable=list(FRAMES)[:20]
    dense=os.environ.get('RIVWAY_DENSE_PANELS')=='1'
    folder=OUT.parent/'Dense' if dense else OUT
    default=[n+'AM' for n in FRAMES]+['WheelRevueltoAM'] if dense else playable+['Wheel'+n for n in playable]
    targets=args or default
    for key in targets:
        for suffix in ('','_LOD1','_LOD2','_LOD3'):
            file=folder/'Vehicles'/('SM_'+key+suffix+'.fbx')
            if dense:
                source=json.loads((OUT/'Vehicles'/file.with_suffix('.json').name).read_text())
                info=json.loads(file.with_suffix('.json').read_text())
                assert source.pop('tris')<=info.pop('tris') and source==info,file
            check(file)
    print('RIVWAY FBX ROUND TRIP PASS',4*len(targets))
