from pathlib import Path
import bpy
out=Path(__file__).resolve().parents[1]/'Art/Vehicles'
for name in ['SM_Sprint','SK_Frame']:
    bpy.ops.object.select_all(action='DESELECT')
    obj=bpy.data.objects[name]
    obj.select_set(True)
    if obj.parent: obj.parent.select_set(True)
    bpy.context.view_layer.objects.active=obj
    bpy.ops.export_scene.fbx(filepath=str(out/(name+'.fbx')),use_selection=True,
        axis_forward='-Y',axis_up='Z',add_leaf_bones=False,bake_anim=False,
        mesh_smooth_type='FACE',use_custom_props=False)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(out/'SM_Sprint.fbx'))
obj=next(o for o in bpy.context.scene.objects if o.type=='MESH')
print('ROUNDTRIP',tuple(obj.dimensions),len(obj.material_slots))
assert 3.95<obj.dimensions.x<4.2 and 1.8<obj.dimensions.y<2.1 and len(obj.material_slots)==5
