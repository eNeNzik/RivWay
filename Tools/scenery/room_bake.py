"""Bake a lit room box and an independent, alpha-covered near layer.

Blender --background --factory-startup --python-exit-code 1 --python
Tools/scenery/room_bake.py -- [RoomName ... | Pack | Backdrop]
Use the exact dimensions from rooms.py in the parallax projection.
"""
import sys
from array import array
from math import pi
from pathlib import Path
import bpy
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import OUT,channel,init,V,Z
from rooms import WIDTH,HEIGHT,DEPTH,EYE,NEAR,room,TITLES

args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
assert not args or args in (['Pack'],['Backdrop']) or set(args)<=set(TITLES),args
dest=OUT/'Rooms'
dest.mkdir(exist_ok=True)
init()
scene=bpy.context.scene
scene.unit_settings.scale_length=1.
scene.render.engine='CYCLES'
scene.cycles.device='CPU'
scene.cycles.samples=12
scene.cycles.use_adaptive_sampling=True
scene.cycles.use_denoising=True
scene.cycles.max_bounces=3
scene.cycles.sample_clamp_indirect=5
scene.cycles.use_animated_seed=False
scene.view_settings.view_transform='AgX'
scene.view_settings.exposure=.152
scene.render.resolution_x=scene.render.resolution_y=1024
scene.render.pixel_aspect_x=WIDTH/HEIGHT
scene.render.pixel_aspect_y=1
scene.render.resolution_percentage=100
scene.render.image_settings.file_format='PNG'
scene.render.image_settings.color_mode='RGBA'
scene.render.film_transparent=True
scene.world=bpy.data.worlds.new('Occluded daylight')
scene.world.color=(.183,.219,.26)

def link(obj):
    scene.collection.objects.link(obj)
    return obj

def finish(name,metal,glow):
    mat=bpy.data.materials.new(name)
    if not mat.node_tree:
        mat.use_nodes=True
    graph=mat.node_tree
    base=graph.nodes.get('Principled BSDF')
    source=graph.nodes.new(type='ShaderNodeVertexColor')
    source.layer_name='Albedo'
    graph.links.new(source.outputs[0],base.inputs['Base Color'])
    if glow:
        graph.links.new(source.outputs[0],base.inputs['Emission Color'])
        base.inputs['Emission Strength'].default_value=glow
    base.inputs['Roughness'].default_value=.53 if not metal else .34
    base.inputs['Metallic'].default_value=.44 if metal else .031
    return mat

materials={}
def mesh(layout,name):
    data=bpy.data.meshes.new(name)
    data.from_pydata(layout.vertices,[],layout.faces)
    data.update()
    assert not data.validate(),name
    tints=array('f')
    slots={}
    for face,(mat,smooth,*_) in zip(data.polygons,layout.data):
        key=mat.metal>.38,mat.glow
        if key not in slots:
            if key not in materials: materials[key]=finish(name,*key)
            slots[key]=len(slots)
            data.materials.append(materials[key])
        face.material_index=slots[key]
        face.use_smooth=smooth
        rgb=tuple(c**2.2 for c in channel(mat.rgb))
        tints.extend((*rgb,1.)*len(face.vertices))
    data.color_attributes.new(name='Albedo',type='FLOAT_COLOR',domain='CORNER')
    data.color_attributes['Albedo'].data.foreach_set('color',tints)
    return link(bpy.data.objects.new(name,data))

def softbox(location,target,width,watts,color):
    light=bpy.data.lights.new('Window bounce','AREA')
    light.energy=watts
    light.size=width
    light.color=color
    ob=link(bpy.data.objects.new('Softbox',light))
    ob.location=location
    ob.rotation_euler=(V(target)-V(location)).to_track_quat('-Z','Y').to_euler()
    return ob

lens=bpy.data.cameras.new('Room')
lens.sensor_fit='HORIZONTAL'
lens.sensor_width=36
lens.lens=EYE*lens.sensor_width/WIDTH
lens.ortho_scale=WIDTH
lens.clip_start=.01
lens.clip_end=100.
cam=link(bpy.data.objects.new('RoomCamera',lens))
scene.camera=cam
cam.rotation_euler=(pi*.5,0.,0.)
cam.location=(0.,-EYE,.5*HEIGHT)
layers=('Recess','Furniture')
for i,title in enumerate(TITLES):
    if args and args!=['Backdrop'] and title not in args: continue
    a,b,business=room(i)
    assert a.faces and b.faces
    shell=mesh(a,'Room')
    front=mesh(b,'Movable')
    lights=[softbox((-1.625,-1.043,2.32),(.81,2.77,.91),3.4,259,(.808,.921,1.)),
            softbox((0.,3.346,2.967),(0.,3.771,.32),2.6,142 if business else 186,
                    (.883,.935,1.) if business else (1.,.724,.436))]
    if i in (1,3,5,9,13,15):
        lights.append(softbox((1.713,4.741,2.802),(.93,5.728,.87),.8,62,(1.,.792,.544)))
    for k,key in enumerate(layers):
        if k and args==['Backdrop']: continue
        # Moving a chair in parallax must not reveal a disconnected
        # footprint at the original projection on the baked floor.
        front.visible_shadow=front.visible_glossy=front.visible_diffuse=k==1
        front.visible_camera=k==1
        shell.visible_camera=k==0
        lens.type='PERSP' if k==0 else 'ORTHO'
        scene.render.filepath=str(dest/(title+'_'+key+'.png'))
        bpy.ops.render.render(write_still=True)
    for obj in [shell,front,*lights]:
        data=obj.data
        bpy.data.objects.remove(obj,do_unlink=True)
        if isinstance(data,bpy.types.Mesh):
            bpy.data.meshes.remove(data)
        else:
            bpy.data.lights.remove(data)
    print('BAKED',title,len(a.faces),len(b.faces))

if not args or args in (['Pack'],['Backdrop']):
    (OUT/'Textures').mkdir(exist_ok=True)
    n=scene.render.resolution_x
    for k,key in enumerate(layers):
        packed=np.empty((n*4,n*4,4),dtype=np.float32)
        for i,title in enumerate(TITLES):
            src=bpy.data.images.load(str(dest/(title+'_'+key+'.png')))
            assert tuple(src.size)==(n,n)
            cell=np.zeros((n,n,4),dtype=np.float32)
            src.pixels.foreach_get(cell.ravel())
            bpy.data.images.remove(src)
            alpha=cell[:,:,3].copy()
            filled=alpha>=.479
            coverage=filled.sum()/(n*n)
            assert .028<coverage<.961 if k else coverage>.989,(title,key,coverage)
            assert .03<float(cell[filled,:3].mean())<.935,(title,key)
            if k:
                for _ in range(5):
                    start=filled.copy()
                    for a,b in ((0,1),(0,-1),(1,0),(-1,0)):
                        take=np.roll(start,(a,b),(0,1)) & ~filled
                        cell[take,:3]=np.roll(cell,(a,b),(0,1))[take,:3]
                        filled|=take
                cell[:,:,3]=alpha
            x=n*(i%4)
            y=n*(3-i//4)
            packed[y:y+n,x:x+n,:]=cell
            print(key,title,'coverage',round(coverage,4))
        texture=bpy.data.images.new(key,width=n*4,height=n*4,alpha=k==1,float_buffer=False)
        texture.pixels.foreach_set(packed.ravel())
        texture.filepath_raw=str(OUT/'Textures'/('T_'+key+'.png'))
        texture.file_format='PNG'
        texture.save()
        bpy.data.images.remove(texture)
print('RIVWAY ROOMS BAKE PASS')
