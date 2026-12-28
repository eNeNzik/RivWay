"""Bake far silhouettes directly from our high meshes in Cycles.
Run after leaf_atlas.py. Use -- Meadow to pack the grass and flower beds.
"""
from pathlib import Path
import sys
import bpy
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import Kit, OUT, V, X, Y, Z, init
from trees import grow, extent, TREES
from undergrowth import SPECIES

only=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
meadow=bool(only and only[0]=='Meadow')
if meadow: only=only[1:]
models=SPECIES if meadow else TREES
views=(-Y,X,Z) if meadow else (-Y,X)
texel,cols,rows=(256,16,8) if meadow else (512,4,8)
atlas_name='Meadow' if meadow else 'Crowns'

init()
scene=bpy.context.scene
scene.render.engine='CYCLES'
scene.cycles.device='CPU'
scene.cycles.samples=6 if meadow else 3
scene.cycles.use_denoising=False
scene.cycles.max_bounces=1
scene.cycles.transparent_max_bounces=56
scene.render.resolution_x=scene.render.resolution_y=texel
scene.render.resolution_percentage=100
scene.view_settings.view_transform='Standard'
scene.render.image_settings.file_format='PNG'
scene.render.image_settings.color_mode='RGBA'
scene.render.film_transparent=True
boughs=bpy.data.images.load(str(OUT/'Textures/T_Botany.png'))
directory=OUT/('MeadowBake' if meadow else 'CrownBake')
directory.mkdir(exist_ok=True)

def shader(mat):
    mat.use_nodes=True
    tree=mat.node_tree
    tree.nodes.clear()
    def node(kind):
        return tree.nodes.new('ShaderNode'+kind)
    def connect(a,b):
        tree.links.new(a,b)
    output=node('OutputMaterial')
    vertex=node('VertexColor')
    vertex.layer_name='Tint'
    gamma=node('Gamma')
    gamma.inputs[1].default_value=2.12
    connect(vertex.outputs['Color'],gamma.inputs[0])
    base=gamma.outputs[0]
    if mat.name=='Branches':
        tex=node('TexImage')
        tex.image=boughs
        tex.interpolation='Linear'
        uv=node('UVMap')
        uv.uv_map='Surface'
        connect(uv.outputs[0],tex.inputs['Vector'])
        tint=node('MixRGB')
        tint.blend_type='MULTIPLY'
        tint.inputs[0].default_value=1.
        connect(base,tint.inputs[1])
        connect(tex.outputs[0],tint.inputs[2])
        base=tint.outputs[0]
    # Keep lighting independent of sun bearing. This represents self
    # occlusion and the amount of sky visible to the top of a bough.
    normal=node('NewGeometry')
    sep=node('SeparateXYZ')
    connect(normal.outputs['Normal'],sep.inputs[0])
    diffuse=node('MapRange')
    diffuse.inputs[1].default_value=-1.
    diffuse.inputs[2].default_value=1.
    diffuse.inputs[3].default_value=.49
    diffuse.inputs[4].default_value=1.1
    connect(sep.outputs[2],diffuse.inputs[0])
    light=node('Emission')
    connect(base,light.inputs[0])
    connect(diffuse.outputs[0],light.inputs[1])
    surface=light.outputs[0]
    if mat.name=='Branches':
        mask=node('Math')
        mask.operation='GREATER_THAN'
        mask.inputs[1].default_value=.323
        connect(tex.outputs['Alpha'],mask.inputs[0])
        empty=node('BsdfTransparent')
        mix=node('MixShader')
        connect(mask.outputs[0],mix.inputs[0])
        connect(empty.outputs[0],mix.inputs[1])
        connect(surface,mix.inputs[2])
        surface=mix.outputs[0]
    connect(surface,output.inputs['Surface'])

camera=bpy.data.cameras.new('Ortho')
camera.type='ORTHO'
camera.clip_end=18000
scene.camera=bpy.data.objects.new('ImpostorCamera',camera)
scene.collection.objects.link(scene.camera)
ready=set()
for index,name in enumerate(models):
    if only and name not in only:
        continue
    m=Kit()
    if meadow: SPECIES[name](m)
    else: grow(m,name)
    z,w=extent(m)
    ob=m.build(name)
    for mat in ob.data.materials:
        if mat.name not in ready:
            shader(mat)
            ready.add(mat.name)
    camera.ortho_scale=w*100
    for k,d in enumerate(views):
        scene.camera.location=Z*z*100+d*6300
        scene.camera.rotation_euler=(0.,0.,0.) if d==Z else (-d).to_track_quat('-Z','Y').to_euler()
        scene.render.filepath=str(directory/f'{index+len(models)*k:02d}.png')
        bpy.ops.render.render(write_still=True)
    data=ob.data
    bpy.data.objects.remove(ob,do_unlink=True)
    bpy.data.meshes.remove(data)
    print(atlas_name,name,'PASS')
if not only or only==['Pack']:
    # Bake all views for each family into one sampler. Images use
    # bottom-left origin inside Blender, rows are numbered from the top.
    import numpy as np
    pixels=np.zeros((texel*rows,texel*cols,4),dtype=np.float32)
    for layer in range(len(models)*len(views)):
        src=bpy.data.images.load(str(directory/f'{layer:02d}.png'))
        cell=np.zeros((texel,texel,4),dtype=np.float32)
        src.pixels.foreach_get(cell.ravel())
        coverage=(cell[:,:,3]>.43).sum()
        assert coverage>(184 if meadow else 2048),(layer,coverage)
        if meadow:
            # Thin stems stay coloured when the first mip is averaged.
            alpha=cell[:,:,3].copy()
            filled=alpha>.34
            for _ in range(4):
                start=filled.copy()
                for a,b in ((0,1),(1,0),(0,-1),(-1,0)):
                    valid=np.roll(start,(a,b),(0,1)) & ~filled
                    cell[valid,:3]=np.roll(cell,(a,b),(0,1))[valid,:3]
                    filled|=valid
            cell[:,:,3]=np.power(alpha,.811)
        y=texel*(rows-1-layer//cols)
        x=texel*(layer%cols)
        pixels[y:y+texel,x:x+texel,:]=cell
        bpy.data.images.remove(src)
    # Keep the packed RGBA8 values in texture space, with no second
    # view transform on top of the Cycles render.
    atlas=bpy.data.images.new(atlas_name,width=texel*cols,height=texel*rows,alpha=True,float_buffer=False)
    atlas.pixels.foreach_set(pixels.ravel())
    atlas.filepath_raw=str(OUT/'Textures'/('T_'+atlas_name+'.png'))
    atlas.file_format='PNG'
    atlas.save()
print('RIVWAY MEADOW BAKE PASS' if meadow else 'RIVWAY CROWN BAKE PASS')
