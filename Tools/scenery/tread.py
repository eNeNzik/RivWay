"""Bake the two-metre contact pattern, then run the same file as an Unreal commandlet.

The cavity, slope and roughness derive from the same millimetre height field.
U spans the tread, V advances in the direction of travel. Each longitudinal
period divides the 100 m UV wrap. No diffuse photo or baked lighting.
"""
from pathlib import Path
import os
import sys

DEST = '/Game/Models/Vehicles/Fleet'
CACHE = Path(__file__).resolve().parents[2] / 'Saved/Scenery/Tread'
NAMES = ('T_Contact_N', 'T_Contact_ORM')


def bake():
    import numpy as np
    from PIL import Image

    def ramp(a, b, x):
        t = np.clip((x - a) / (b - a), 0., 1.)
        return t*t*(3.-2.*t)

    width, length = 256, 2048
    u, v = np.meshgrid((np.arange(width)+.5)/width-.5, (np.arange(length)+.5)/length)
    rng = np.random.default_rng(735001)
    # Low-pass rough grains and pits, circular convolution along the roll axis.
    grain = rng.normal(size=(length, width))
    for axis in (0, 1, 0):
        grain = .5*grain+.25*(np.roll(grain, 1, axis)+np.roll(grain, -1, axis))
    x = abs(u)*2.
    tau = 2.*np.pi
    lane = .057*np.sin(tau*(3*v+u))+.031*np.sin(tau*(2*u-7*v))
    grooves = ramp(.63, .98, np.cos(tau*(u*4.+.014*lane)))
    cuts = ramp(.65, .98, np.cos(tau*(v*17+x*.83+lane+.14*(u>0)))) * ramp(.21, .67, x)
    sipe = ramp(.76, 1., np.sin(tau*(v*34+x*1.61+lane))) * ramp(.18, .38, x)
    print_mask = (1.-.45*grooves)*(1.-.43*cuts)*(1.-.18*sipe)
    block = print_mask*ramp(1., .79, x+.028*grain+lane*.34)
    # Pressed compact soil, a raised lip at the outer edge, and granular debris.
    height = (-3.91*block + 1.64*np.exp(-((x-.899)*17.)**2)+.34*grain)*ramp(.984, .926, x)
    du = .5*(np.roll(height, -1, 1)-np.roll(height, 1, 1)) * width/255.
    dv = .5*(np.roll(height, -1, 0)-np.roll(height, 1, 0)) * length/2000.
    normal = np.stack((-du, -dv, np.ones_like(du)), axis=2)
    normal /= np.linalg.norm(normal, axis=2, keepdims=True)
    ao = .991-.235*block-.102*abs(grain)
    rough = .891-.095*block+.119*grain-.049*lane
    ink = np.clip(.91*print_mask+lane+.119*grain, .12, 1.)
    # Edge fade is analytic in the material so even the last mip keeps a
    # rounded feathered shoulder with no rectangular boundary.
    orm = np.stack((ao, rough, ink), axis=2)
    assert np.max(abs(normal[:, :, 0]))>.45 and np.min(normal[:, :, 2])>.2
    assert np.max(abs(normal[:, 0:1]-normal[:, -1:]))<.009
    CACHE.mkdir(exist_ok=True, parents=True)
    for name, channels in zip(NAMES, (normal*.5+.5, orm)):
        pixels = np.rint(np.clip(channels, 0., 1.)*255).astype(np.uint8)
        Image.fromarray(pixels).save(CACHE/(name+'.png'))
        print(name, pixels.shape, 'mean', pixels.mean(axis=(0,1)).round(1))


def build():
    import unreal as ue
    lib = ue.MaterialEditingLibrary
    verify = 'Verify' in os.environ.get('RIVWAY_TASK', '').split()
    name = 'M_Tread'
    tex = []
    for index, stem in enumerate(NAMES):
        if not verify:
            task = ue.AssetImportTask()
            for key, value in dict(filename=str(CACHE/(stem+'.png')), destination_path=DEST,
                                   automated=True, save=False, replace_existing=True,
                                   replace_existing_settings=True).items():
                task.set_editor_property(key, value)
            ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
        t = ue.load_asset(DEST+'/'+stem)
        assert isinstance(t, ue.Texture2D), stem
        settings = dict(srgb=False, compression_no_alpha=True, never_stream=False,
                        virtual_texture_streaming=False, address_x=ue.TextureAddress.TA_CLAMP,
                        address_y=ue.TextureAddress.TA_WRAP,
                        mip_gen_settings=ue.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE,
                        lod_group=ue.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP if not index
                                  else ue.TextureGroup.TEXTUREGROUP_WORLD,
                        compression_settings=ue.TextureCompressionSettings.TC_NORMALMAP if not index
                                             else ue.TextureCompressionSettings.TC_MASKS)
        for key, value in settings.items():
            if not verify:
                t.set_editor_property(key, value)
            assert t.get_editor_property(key)==value, (stem,key)
        if not verify:
            assert ue.EditorAssetLibrary.save_loaded_asset(t, False)
        tex.append(t)
    if ue.EditorAssetLibrary.does_asset_exist(DEST+'/'+name):
        mat = ue.load_asset(DEST+'/'+name)
        if not verify:
            lib.delete_all_material_expressions(mat)
    else:
        assert not verify
        mat = ue.AssetToolsHelpers.get_asset_tools().create_asset(name, DEST, ue.Material, ue.MaterialFactoryNew())
    options = dict(blend_mode=ue.BlendMode.BLEND_TRANSLUCENT,
                   shading_model=ue.MaterialShadingModel.MSM_DEFAULT_LIT,
                   translucency_lighting_mode=ue.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING,
                   translucency_pass=ue.MaterialTranslucencyPass.MTP_BEFORE_DOF, two_sided=False)
    for key, value in options.items():
        if not verify:
            mat.set_editor_property(key, value)
        assert mat.get_editor_property(key)==value, key
    if verify:
        ue.log('RIVWAY TREAD PASS ' + mat.get_path_name())
        return

    def node(cls, x, y, **settings):
        obj = lib.create_material_expression(mat, cls, x, y)
        for key, value in settings.items():
            obj.set_editor_property(key, value)
        return obj

    def output(label, prop, code, y, **links):
        params = []
        for key in links:
            param = ue.CustomInput()
            param.set_editor_property('input_name', key)
            params.append(param)
        scalar = prop not in ('NORMAL', 'BASE_COLOR')
        n = node(ue.MaterialExpressionCustom, -410, y, code=code, description=label,
                 output_type=ue.CustomMaterialOutputType.CMOT_FLOAT1 if scalar
                             else ue.CustomMaterialOutputType.CMOT_FLOAT3, inputs=params)
        for key, source in links.items():
            pin = ''
            if isinstance(source, tuple):
                source, pin = source
            assert lib.connect_material_expressions(source, pin, n, key), key
        assert lib.connect_material_property(n, '', getattr(ue.MaterialProperty, 'MP_'+prop))

    uv = node(ue.MaterialExpressionTextureCoordinate, -1460, -180, v_tiling=.5)
    controls = node(ue.MaterialExpressionVertexColor, -900, -610)
    normal, mask = [
        node(ue.MaterialExpressionTextureSample, -955, y, texture=texture, sampler_type=sampler)
        for y, texture, sampler in ((390, tex[0], ue.MaterialSamplerType.SAMPLERTYPE_NORMAL),
                                    (-120, tex[1], ue.MaterialSamplerType.SAMPLERTYPE_MASKS))]
    for sample in (normal, mask):
        assert lib.connect_material_expressions(uv, '', sample, 'UVs')
    # Vertex controls: R=loose ground, G=local water film, B=sand, A=load * lifetime.
    output('Compacted earth and dry rubber', 'BASE_COLOR', """
        float3 dirt=lerp(float3(.062,.037,.021),float3(.177,.105,.043),Control.b);
        float3 body=lerp(float3(.0071,.0083,.0095),dirt,Control.r);
        return body*(.56+.44*Pack.r)*(1.-.38*Control.g);
    """, -810, Pack=mask, Control=controls)
    output('A damp print stays rougher than a puddle', 'ROUGHNESS',
           'return clamp(Pack.g+.069*(1.-Control.r)-Control.g*.244,.52,.98);',
           -531, Pack=mask, Control=controls)
    output('Reflections only from trapped water', 'SPECULAR', 'return .205*Control.g;',
           -335, Control=controls)
    output('Pressure and shoulder', 'OPACITY', """
        float w=abs(Coord.x*2.-1.);
        float feather=1.-smoothstep(.68,.997,w+.018*(Pack.g-.77));
        float ink=lerp(.131+.49*Pack.b,.142+.697*Pack.b,Control.r);
        return saturate(Coverage*feather*ink*(1.-.239*Control.g));
    """, -128, Pack=mask, Control=controls, Coverage=(controls,'A'), Coord=uv)
    output('Tangent space relief', 'NORMAL', """
        float depth=lerp(.17,1.,Control.r);
        return normalize(float3(Bump.xy*depth,max(.08,Bump.z)));
    """, 276, Bump=normal, Control=controls)
    assert ue.EditorAssetLibrary.save_loaded_asset(mat, False)
    ue.log('RIVWAY TREAD PASS ' + mat.get_path_name())


if __name__ == '__main__':
    if 'unreal' in sys.modules:
        build()
    else:
        bake()
