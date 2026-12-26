"""Build a small editable coupe in centimetres, no textures or add-ons."""
from pathlib import Path
import bpy, math
out=Path(__file__).resolve().parents[1]/'Art/Vehicles'
out.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.scale_length=.01
def material(name,color):
    m=bpy.data.materials.new(name)
    m.diffuse_color=(*[int(color[i:i+2],16)/255 for i in (0,2,4)],1)
    return m
paint=material('Paint','fd5010')
trim=material('Trim','111827')
glass=material('Glass','243951')
lamp=material('Lamp','ff1429')
white=material('Ice','ebfaff')
def shell(name,rings,mat,bevel=1):
    points=[]; faces=[]
    for x,width,z,top,h in rings:
        points.extend([(x,-width,z),(x,width,z),(x,top,h),(x,-top,h)])
    faces.append((3,2,1,0))
    for i in range(len(rings)-1):
        for j in range(4):
            a=i*4+j; b=i*4+(j+1)%4
            faces.append((a,b,b+4,a+4))
    n=len(points)
    faces.append((n-4,n-3,n-2,n-1))
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(points,[],faces); mesh.update()
    obj=bpy.data.objects.new(name,mesh)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(mat)
    if bevel:
        m=obj.modifiers.new('Edge','BEVEL');m.width=bevel;m.segments=2
    return obj
def box(name,xyz,dims,mat,bevel=1,angle=0):
    bpy.ops.mesh.primitive_cube_add(size=1,location=xyz)
    obj=bpy.context.object;obj.name=name;obj.dimensions=dims
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    obj.rotation_euler.z=math.radians(angle)
    obj.data.materials.append(mat)
    if bevel:
        m=obj.modifiers.new('Edge','BEVEL');m.width=bevel;m.segments=2
    return obj
shell('Coupe',[(-198,75,30,76,72),(-177,87,26,84,82),(-123,89,26,85,85),
 (-60,83,25,81,78),(63,83,25,80,76),(124,89,26,85,80),(181,83,28,77,65),(200,72,31,69,55)],paint,5)
shell('Greenhouse',[(-157,75,75,71,83),(-72,77,76,63,126),(14,76,74,62,126),(102,72,70,68,77)],glass,4)
shell('Roof',[(-83,64,121,62,126),(-62,65,125,64,131),(9,65,124,64,130),(24,63,119,62,125)],paint,2)
box('Rear panel',(-198,0,59),(6,148,23),trim,2)
box('Light bridge',(-201,0,65),(2,134,3),lamp)
box('Blade',(-182,0,88),(17,168,5),trim,2)
box('Splitter',(186,0,26),(31,163,6),trim,2)
box('Intake',(198,0,41),(7,98,17),trim,2)
box('Diffuser',(-191,0,32),(19,155,15),trim,3)
box('Badge',(-202,0,55),(2,26,6),white)
for side in (-1,1):
    box('Sill',(0,side*83,26),(168,9,9),trim,2)
    box('Mirror',(51,side*87,92),(22,19,10),paint,4)
    box('Pillar',(-41,side*70,101),(9,5,52),trim,1).rotation_euler.x=side*0.26
    box('Light',(-201,side*51,61),(4,37,6),lamp,2)
    box('LED',(188,side*57,57),(18,36,7),white,2,-side*15)
    box('Exhaust',(-201,side*54,33),(5,22,7),white,2)
    box('Vent',(-204,side*54,33),(2,17,4),trim)
    box('Mount',(-181,side*53,83),(8,5,10),trim)
for y in (-27,-9,9,27):
    box('Fin',(-191,y,24),(24,3,13),trim)
bpy.ops.object.select_all(action='SELECT')
bpy.context.view_layer.objects.active=bpy.data.objects['Coupe']
bpy.ops.object.convert(target='MESH')
bpy.ops.object.join()
car=bpy.context.object
car.name='SM_Sprint'
bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
bpy.ops.object.mode_set(mode='EDIT')
bpy.ops.mesh.select_all(action='SELECT')
bpy.ops.mesh.normals_make_consistent(inside=False)
bpy.ops.uv.smart_project(island_margin=0.003)
bpy.ops.object.mode_set(mode='OBJECT')
print('BODY',tuple(car.dimensions),sum(len(p.vertices)-2 for p in car.data.polygons))
bpy.ops.object.select_all(action='DESELECT')
body=box('SK_Frame',(0,0,51),(350,150,42),trim,0)
bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
bpy.ops.object.armature_add()
rig=bpy.context.object;rig.name='Armature'
rig.data.bones[0].name='Chassis'
bpy.ops.object.mode_set(mode='EDIT')
chassis=rig.data.edit_bones['Chassis']
chassis.tail=(0,10,0)
for label,x,y in [('FL',118,79),('FR',118,-79),('RL',-118,79),('RR',-118,-79)]:
    wheel=rig.data.edit_bones.new('Wheel_'+label)
    wheel.parent=chassis
    wheel.head=(x,y,33.5)
    wheel.tail=(x,y+5,33.5)
bpy.ops.object.mode_set(mode='OBJECT')
group=body.vertex_groups.new(name='Chassis')
group.add(list(range(8)),1,'REPLACE')
body.parent=rig
body.modifiers.new('Armature','ARMATURE').object=rig
rig.hide_render=True;body.hide_render=True
bpy.ops.wm.save_as_mainfile(filepath=str(out/'Sprint.blend'))
