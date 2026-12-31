"""Render garage previews from the same high geometry and attachment sockets.
Blender --background --factory-startup --python Tools/fleet_preview.py -- Challenger M4
Use review, close or cabin after -- to render additional art-review angles.
"""
from pathlib import Path
import math,sys
import bpy
from mathutils import Vector as V, Matrix
root=Path(__file__).resolve().parent
sys.path.insert(0,str(root))
from fleet import models,FRAMES,wheel_id
from coach import CIVIL
from kit import init,Kit,OUT

args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
close='close' in args
review='review' in args
zebra='zebra' in args
cabin='cabin' in args
patrol='patrol' in args
choices=[n for n in args if n in FRAMES]
if not choices:
    choices=list(FRAMES)[:20]
folder=OUT/('Review' if review or cabin or close else 'Portraits')
folder.mkdir(exist_ok=True,parents=True)
recipes=models()
if 'fleetam' in args:
    from functools import partial
    from prepare_fleet import assemble, BodyKit
    for key in choices:
        recipes[key]=(partial(assemble,key=key),4)
    folder=OUT/'FleetAM'
    folder.mkdir(exist_ok=True)
if 'amjviz' in args:
    import revuelto
    assert choices==['Revuelto']
    recipes['Revuelto']=(revuelto.body,4)
    recipes['WheelRevuelto']=(revuelto.wheel,4)
    folder=OUT/'RevueltoAM'
    folder.mkdir(exist_ok=True)
init()
scene=bpy.context.scene
scene.render.engine='CYCLES'
scene.cycles.samples=5 if review else 9 if cabin or close else 22
if 'fleetam' in args and not review:
    scene.cycles.samples=12
if 'gpu' in args:
    prefs=bpy.context.preferences.addons['cycles'].preferences
    prefs.compute_device_type='OPTIX'
    prefs.refresh_devices()
    if any(device.type=='OPTIX' for device in prefs.devices):
        for device in prefs.devices:
            device.use=device.type=='OPTIX'
        scene.cycles.device='GPU'
scene.cycles.max_bounces=4
scene.cycles.use_denoising=True
scene.cycles.transparent_max_bounces=12
scene.render.resolution_x=1160 if review or cabin else 1440
scene.render.resolution_y=626 if review or cabin else 688
scene.render.resolution_percentage=100
if 'proof' in args:
    scene.render.resolution_percentage=76
    scene.cycles.samples=3
scene.render.film_transparent=True
scene.render.image_settings.file_format='PNG'
scene.render.image_settings.color_mode='RGBA'
scene.world=bpy.data.worlds.new('Pearl')
scene.world.color=(.437,.453,.482)
scene.view_settings.view_transform='AgX'
scene.view_settings.look='AgX - Medium High Contrast'

def police_sheet(high_mark):
    """Evaluate the game livery on two flanks and a hood for Cycles.
    Mapping and units match the body-space shader in finish_materials.py.
    This image only lives for the duration of the Blender process.
    """
    import numpy as np
    title='Patrol projection high' if high_mark else 'Patrol projection'
    existing=bpy.data.images.get(title)
    if existing is not None:
        return existing
    w,h=2160,720
    out=np.ones((3*h,w,4),dtype=np.float32)
    navy=(.008,.019,.041)
    silver=(.78,.828,.882)
    blue=(.011,.161,.549)
    gold=(.838,.586,.174)
    x=((np.arange(w,dtype=np.float32)+.5)*.25-270)[None,:]
    v=((np.arange(h,dtype=np.float32)+.5)*.25)[:,None]
    for i,side in enumerate((0,-1,1)):
        page=out[i*h:(i+1)*h,:,:3]
        page[:]=navy
        if side:
            z=v
            belt=z+.079*x
            page[(np.abs(x-2.-(z-54.)*.386)<58.55)&(z>20)]=silver
            page[(np.abs(belt-32)<3.15)|(np.abs(belt-36.2)<.69)]=blue
            check=(np.floor((x+420)*.176)+np.floor((belt+150)*.177))%2>0
            page[check&(np.abs(x)>89)&(np.abs(belt-48)<5.42)]=silver
            u=side*(x-12.)/9.6 if high_mark else side*(x-3.)/12.1
            t=(z-61.5)/12.6 if high_mark else (z-51.5)/17.1
        else:
            y=v-90
            page[np.broadcast_to(np.abs(np.abs(y)-28.6)<1.28,page.shape[:2])]=blue
            u=y/10.
            t=(168.-x)/14.
        lx=u-.119*t+2.5
        letter=np.clip(np.floor(lx+.5),0,5)
        a=lx-letter
        bar=(np.abs(a+.268)<.108)&(np.abs(t)<.5)
        arm=(np.abs(a)<.344)&(np.abs(np.abs(t)-.4)<.1)
        mid=(np.abs(a)<.273)&(np.abs(t)<.085)
        def ring(u,v,rx,ry,r,width):
            dx,dy=np.abs(u)-rx,np.abs(v)-ry
            edge=np.hypot(np.maximum(dx,0),np.maximum(dy,0))+np.minimum(0,np.maximum(dx,dy))
            return np.abs(edge-r)<width
        bowl=ring(a,t-.207,.108,.064,.139,.094)
        oval=ring(a,t,.077,.193,.211,.099)
        strokes=[bar|bowl,oval,bar|(arm&(t<0)),(np.abs(a)<.123)&(np.abs(t)<.5),
                 oval&((a<0)|(np.abs(t)>.142)),arm|bar|mid]
        for j,stroke in enumerate(strokes):
            page[stroke&(letter==j)]=navy if side else silver
        if side:
            dx,dy=((x-55.)*1.16,(z-62.)*1.28) if high_mark else ((x-56.)*.93,z-52.)
            d=np.hypot(dx,dy)
            page[d<11.]=navy
            page[(np.abs(d-9.4)<.82)|(d<5.54+2.38*np.cos(5.*np.arctan2(dx,dy)))]=gold
    img=bpy.data.images.new(title,width=w,height=3*h,float_buffer=True)
    img.colorspace_settings.name='Non-Color'
    img.pixels.foreach_set(out.ravel())
    img.update()
    return img

def material(mat,pigment,rim,duty,high_mark):
    slot=mat.name
    mat.use_nodes=True
    nodes=mat.node_tree.nodes
    nodes.clear()
    def link(a,b):
        mat.node_tree.links.new(a,b)
    def set_pin(node,key,value):
        if isinstance(value,bpy.types.NodeSocket):
            link(value,node.inputs[key])
        else:
            node.inputs[key].default_value=value
    def rgb(hex_value):
        return (*[((hex_value>>i&255)/255)**2.2 for i in (16,8,0)],1)
    def channel(name,index):
        uv=nodes.new('ShaderNodeUVMap')
        uv.uv_map=name
        dec=nodes.new('ShaderNodeSeparateXYZ')
        link(uv.outputs[0],dec.inputs[0])
        return dec.outputs[index]
    def maths(op,a,b):
        n=nodes.new('ShaderNodeMath')
        n.operation=op
        set_pin(n,0,a)
        set_pin(n,1,b)
        return n.outputs[0]
    out=nodes.new('ShaderNodeOutputMaterial')
    shader=nodes.new('ShaderNodeBsdfPrincipled')
    col=nodes.new('ShaderNodeVertexColor')
    col.layer_name='Tint'
    gamma=nodes.new('ShaderNodeGamma')
    set_pin(gamma,0,col.outputs[0]); set_pin(gamma,1,2.2)
    color=gamma.outputs[0]
    rough=channel('Finish',0)
    metal=maths('SUBTRACT',1.,channel('Finish',1))
    emit=maths('MAXIMUM',channel('EmissionAO',0),0.)
    if slot=='Paint':
        color=rgb(pigment)
        if duty:
            point=nodes.new('ShaderNodeTexCoord')
            xyz=nodes.new('ShaderNodeSeparateXYZ')
            link(point.outputs['Object'],xyz.inputs[0])
            x,y,z=xyz.outputs[:3]
            hood=maths('LESS_THAN',maths('ABSOLUTE',y,0.),57.)
            flank=maths('ADD',1.,maths('LESS_THAN',y,0.))
            height=maths('ADD',z,maths('MULTIPLY',flank,180.))
            v=maths('ADD',maths('MULTIPLY',hood,maths('ADD',y,90.)),
                    maths('MULTIPLY',maths('SUBTRACT',1.,hood),height))
            coords=nodes.new('ShaderNodeCombineXYZ')
            set_pin(coords,0,maths('DIVIDE',maths('ADD',x,270.),540.))
            set_pin(coords,1,maths('DIVIDE',v,540.))
            sheet=nodes.new('ShaderNodeTexImage')
            sheet.image=police_sheet(high_mark)
            link(coords.outputs[0],sheet.inputs[0])
            color=sheet.outputs['Color']
        rough=.253
        metal=.32
        set_pin(shader,'Coat Weight',.71)
        set_pin(shader,'Coat Roughness',.136)
    if slot=='Rim':
        color=rgb(rim)
    if slot in ('SirenRed','SirenBlue'):
        emit=3.1
    if slot=='Ice':
        emit=2.1
    if slot=='Glazing':
        # Dielectric Fresnel reflection over transparent, tinted panes.
        color=rgb(0xaac3d4)
        rough=.031
        metal=.061
    for param,value in [('Base Color',color),('Roughness',rough),('Metallic',metal),
                        ('Emission Color',color),('Emission Strength',emit)]:
        set_pin(shader,param,value)
    final=shader.outputs[0]
    if slot=='Glazing':
        fresnel=nodes.new('ShaderNodeFresnel')
        set_pin(fresnel,0,1.56)
        transparent=nodes.new('ShaderNodeBsdfTransparent')
        set_pin(transparent,0,(.81,.88,.933,1))
        gloss=nodes.new('ShaderNodeMixShader')
        set_pin(gloss,0,maths('ADD',fresnel.outputs[0],.021))
        set_pin(gloss,1,transparent.outputs[0])
        set_pin(gloss,2,final)
        final=gloss.outputs[0]
    link(final,out.inputs[0])

def reflection_bands(mat):
    """Alternating studio strips in the reflection vector reveal kinks."""
    tree=mat.node_tree
    tree.nodes.clear()
    def node(kind):
        return tree.nodes.new('ShaderNode'+kind)
    coords=node('TexCoord')
    project=node('VectorMath')
    project.operation='DOT_PRODUCT'
    project.inputs[1].default_value=(.43,.23,1.)
    tree.links.new(coords.outputs['Reflection'],project.inputs[0])
    value=project.outputs['Value']
    for op,factor in [('MULTIPLY',34.),('SINE',0.),('GREATER_THAN',0.),('ADD',.035)]:
        stage=node('Math')
        stage.operation=op
        tree.links.new(value,stage.inputs[0])
        stage.inputs[1].default_value=factor
        value=stage.outputs[0]
    emission=node('Emission')
    tree.links.new(value,emission.inputs[0])
    tree.links.new(emission.outputs[0],node('OutputMaterial').inputs[0])

def point(obj,at):
    obj.rotation_euler=(V(at)-obj.location).to_track_quat('-Z','Y').to_euler()

def area(pos,wide,depth,energy,tint=(1,1,1)):
    lamp=bpy.data.lights.new('Strip','AREA')
    lamp.energy=energy
    lamp.color=tint
    lamp.shape='RECTANGLE'
    lamp.size=wide
    lamp.size_y=depth
    ob=bpy.data.objects.new('Softbox',lamp)
    scene.collection.objects.link(ob)
    ob.location=pos
    point(ob,(0,0,65))

area((440,114,623),538,101,4300000,(1.,.935,.866))
area((-356,218,512),609,87,3960000,(.778,.911,1))
area((0,649,288),712,82,3740000,(.911,.932,1.))
area((-118,-448,461),661,191,6600000)
area((17,17,1007),543,354,1800000)
cam=bpy.data.objects.new('Studio',bpy.data.cameras.new('Camera'))
scene.collection.objects.link(cam)
scene.camera=cam
cam.data.clip_end=7000
cam.data.clip_start=.486
def render(label,where,target,lens):
    cam.data.lens=lens
    cam.location=where
    point(cam,target)
    if 'amjviz' in args and label=='T_Revuelto':
        label+='AM'
    scene.render.filepath=str(folder/(label+'.png'))
    bpy.ops.render.render(write_still=True)

def asset(name):
    m=BodyKit(0) if 'fleetam' in args and name in choices else Kit(0)
    recipes[name][0](m)
    if "Plate" in m.sockets:
        from coach import enamel_text
        m.sign(V(m.sockets["Plate"])*.01,"RIVWAY",.075,enamel_text,.339,-math.pi/2,True)
    return m.build('SM_'+name),m.sockets

def socket(sockets,name):
    x,y,z=sockets[name]
    return V((x,-y,z))

for key in choices:
    f=FRAMES[key]
    shell,pins=asset(key)
    wheel,marks=asset(wheel_id(key))
    brake,_=asset('Caliper')
    for j in range(4):
        for obj in (wheel,brake):
            part=obj if not j else obj.copy()
            if j:
                scene.collection.objects.link(part)
            part.location=socket(pins,'Axle'+str(j))
            s=f.tyre/.34
            part.scale=(s,s*(1 if j%2 else -1),s)
            if obj==wheel:
                part.scale.x=part.scale.y
            if obj==brake:
                radius,inset,_=marks["BrakeOuter"]
                part.location.y+=inset*s*(1 if j%2==0 else -1)
                part.scale.x*=radius/20
                part.scale.z*=radius/20
                if j>=2:
                    part.rotation_euler.y=math.pi
    yoke,_=asset('Steering' if key in CIVIL else 'Yoke')
    yoke.location=socket(pins,'Column')
    yoke.rotation_euler.y=.286
    for kind,fraction in (('Tach',.336),('Speed',.287)):
        needle,_=asset('Pointer')
        needle.location=socket(pins,kind)
        needle.scale.y=(socket(pins,kind+'Tip')-needle.location).length/6
        # X forward, minus Y right after Kit.build's Blender conversion.
        needle.rotation_euler=(-math.pi*(1.24-1.52*fraction),-.114,0)
    duty=patrol or (key in list(FRAMES)[10:20] and not review and not cabin)
    if duty:
        for name,pin in [('Patrol','Beacon'),('NudgeBar','Pushbar')]:
            tip,_=asset(name)
            tip.location=socket(pins,pin)
    for mat in bpy.data.materials:
        if mat.users:
            color=0x363940 if key in ('M4','F812','Revuelto','STO','M750','Senna','RS6') else 0xa5b2bf
            material(mat,f.tint,color,duty,key in ('Senna','STO','Divo','Utopia'))
    size=f.half/2.22
    if close:
        # The chase view shows the rear width and bumper with very little
        # foreshortening, independent of the larger three-quarter view.
        tail=-100*f.half
        render(key+'Chase',(tail-383,63,108),(tail+25,0,f.roof*46),49)
        tyre=socket(pins,'Axle0')
        render(key+'Hub',tyre+V((22,143,23)),tyre+V((0,9,0)),29)
        if key in ('Revuelto','STO','Senna','M750','F8','Chiron'):
            render(key+'Intake',(-187,43,202),(-107,0,76),43)
        beam=socket(pins,'HeadL')
        render(key+'Prism',beam+V((84,47,65)),beam,54)
    elif review:
        for tag,where,target,lens in [('Front',(666,513,214),(0,0,59),53),
                                     ('Tail',(-626,526,174),(0,0,63),53),
                                     ('Side',(78,948,139),(0,0,62),62),
                                     ('Above',(544,372,701),(0,0,61),55)]:
            eye=V(where)*size*(1.14 if tag in ("Tail","Above") else 1.03)
            render(key+tag,eye,target,lens)
        if zebra:
            reflection_bands(bpy.data.materials['Paint'])
            render(key+'Zebra',V((-467,731,255))*size,(0,0,66),51)
            render(key+'Hood',V((612,477,342))*size,(0,0,61),48)
    elif cabin:
        seat=socket(pins,'Column')
        render(key+'Cabin',seat+V((-54,-21,33)),seat+V((30,-15,-6)),20)
        render(key+'Seats',(189,110,239),(seat.x-15,0,63),64)
    else:
        render('T_'+key+('AM' if 'fleetam' in args else ''),V((564,639,234))*size,(0,0,f.roof*49.),56)
    for ob in list(bpy.data.objects):
        if ob.type=='MESH':
            data=ob.data
            bpy.data.objects.remove(ob,do_unlink=True)
            if data.users==0:
                bpy.data.meshes.remove(data)
    print('CAR VIEW',key,'PASS')
print('RIVWAY PORTRAITS PASS')
