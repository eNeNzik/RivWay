"""Render transparent garage carousel views from the same 3D meshes as the game."""
import bpy, csv, re, math
from pathlib import Path
from mathutils import Vector as V

root=Path(__file__).resolve().parents[1]
folder=root/'Saved/Fleet'
bpy.ops.wm.open_mainfile(filepath=str(folder/'Fleet.blend'))
scene=bpy.context.scene
scene.render.engine='CYCLES'
scene.cycles.samples=16
scene.cycles.max_bounces=4
scene.cycles.use_denoising=True
scene.render.resolution_x=1000
scene.render.resolution_y=480
scene.render.resolution_percentage=100
scene.render.film_transparent=True
scene.render.image_settings.file_format='PNG'
scene.render.image_settings.color_mode='RGBA'
scene.world=bpy.data.worlds.new('Studio')
scene.world.color=(.48,.51,.55)
for mat in bpy.data.materials:
    if mat.name not in ('Paint','Rim','Trim','Glass','Metal','Lamp','Tyre','Ice'): continue
    mat.use_nodes=True
    bsdf=mat.node_tree.nodes.get('Principled BSDF')
    bsdf.inputs['Base Color'].default_value=mat.diffuse_color
    bsdf.inputs['Metallic'].default_value=mat.metallic
    bsdf.inputs['Roughness'].default_value=mat.roughness
    if mat.name in ('Lamp','Ice'):
        bsdf.inputs['Emission Color'].default_value=mat.diffuse_color
        bsdf.inputs['Emission Strength'].default_value=1.2
scene.view_settings.view_transform='AgX'
scene.view_settings.look='AgX - Medium High Contrast'
def point(obj,at):
    obj.rotation_euler=(V(at)-obj.location).to_track_quat('-Z','Y').to_euler()
def light(pos,size,energy):
    lamp=bpy.data.lights.new('Softbox','AREA')
    lamp.energy=energy
    lamp.shape='RECTANGLE'
    lamp.size=size
    lamp.size_y=size*.32
    obj=bpy.data.objects.new('Softbox',lamp)
    scene.collection.objects.link(obj)
    obj.location=pos
    point(obj,(0,0,70))
light((400,-90,570),550,3800000)
light((-300,-380,450),450,4400000)
light((-20,600,370),630,7500000)
cam=bpy.data.objects.new('StudioCam',bpy.data.cameras.new('Camera'))
scene.collection.objects.link(cam)
scene.camera=cam
cam.data.lens=58
cam.data.clip_end=5000
for obj in bpy.data.objects:
    if obj.type=='MESH': obj.hide_render=True
wheels=[]
for i in range(4):
    obj=bpy.data.objects['SM_Wheel'].copy()
    scene.collection.objects.link(obj)
    obj.hide_render=False
    wheels.append(obj)
source=(root/'Source/RivWay/Garage.h').read_text()
colours=re.findall('0x([0-9a-f]{6})',source)
for line in source.splitlines():
    if not line.lstrip().startswith('{"'): continue
    row=next(csv.reader([line.strip().strip(',{}')]))
    if len(row)!=16: continue
    name=row[2]
    obj=bpy.data.objects['SM_'+name]
    obj.hide_render=False
    rgb=colours[int(row[14])]
    paint=bpy.data.materials['Paint'].node_tree.nodes.get('Principled BSDF')
    paint.inputs['Base Color'].default_value=(*[(int(rgb[i:i+2],16)/255)**2.2 for i in (0,2,4)],1)
    paint.inputs['Metallic'].default_value=.38
    base,track,r=(float(x)*100 for x in row[10:13])
    for i,wheel in enumerate(wheels):
        wheel.scale=(r/34,1,r/34)
        wheel.location=(base*(.5 if i<2 else -.5),track*(.5 if i%2 else -.5),r)
        wheel.rotation_euler.z=0 if i%2 else math.pi
    cam.location=(670,792,343)
    point(cam,(0,0,59))
    scene.render.filepath=str(folder/('T_'+name+'.png'))
    bpy.ops.render.render(write_still=True)
    obj.hide_render=True
print('PREVIEW_PASS')
