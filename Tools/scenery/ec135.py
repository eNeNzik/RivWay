"""Import EC135 textures exported by dispatch_models.py in the same pass as the mesh."""
def material(u,tools,source,out,slot):
    assets=u.EditorAssetLibrary
    edit=u.MaterialEditingLibrary
    prop=u.MaterialProperty
    name='M_'+slot
    path=out+'/'+name
    if assets.does_asset_exist(path): return path
    mat=tools.create_asset(name,out,u.Material,u.MaterialFactoryNew())
    if slot=='EC135_1':
        mat.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
        mat.set_editor_property('two_sided',True)
        mat.set_editor_property('translucency_lighting_mode',u.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
        tint=edit.create_material_expression(mat,u.MaterialExpressionConstant3Vector,-350,0)
        tint.set_editor_property('constant',u.LinearColor(.022,.062,.086,1))
        assert edit.connect_material_property(tint,'',prop.MP_BASE_COLOR)
        for i,(field,v) in enumerate(((prop.MP_OPACITY,.67),(prop.MP_ROUGHNESS,.115),(prop.MP_SPECULAR,.74))):
            node=edit.create_material_expression(mat,u.MaterialExpressionConstant,-350,120+i*120)
            node.set_editor_property('r',v)
            assert edit.connect_material_property(node,'',field)
        edit.recompile_material(mat)
        assert assets.save_loaded_asset(mat,False)
        return path
    for i,channel in enumerate(('Base','Normal','ORM')):
        base='T_'+slot+'_'+channel
        task=u.AssetImportTask()
        for key,value in dict(filename=str(source/(base+'.png')),destination_path=out,
                              automated=True,save=False,replace_existing=True).items():
            task.set_editor_property(key,value)
        tools.import_asset_tasks([task])
        tex=u.load_asset(out+'/'+base)
        assert tex
        if i:
            tex.set_editor_property('compression_settings',u.TextureCompressionSettings.TC_NORMALMAP if i==1 else u.TextureCompressionSettings.TC_MASKS)
            tex.set_editor_property('srgb',False)
        if i==1: tex.set_editor_property('flip_green_channel',True)
        assets.save_loaded_asset(tex,False)
        node=edit.create_material_expression(mat,u.MaterialExpressionTextureSample,-400,i*320)
        node.set_editor_property('texture',tex)
        node.set_editor_property('sampler_type',[u.MaterialSamplerType.SAMPLERTYPE_COLOR,u.MaterialSamplerType.SAMPLERTYPE_NORMAL,u.MaterialSamplerType.SAMPLERTYPE_MASKS][i])
        for output,p in [[('RGB',prop.MP_BASE_COLOR)],[('RGB',prop.MP_NORMAL)],
                         [('R',prop.MP_AMBIENT_OCCLUSION),('G',prop.MP_ROUGHNESS),('B',prop.MP_METALLIC)]][i]:
            if not i and slot in ('EC135_3','EC135_6'):
                # Police paint replaces medical markings. Keep the original
                # fasteners, panel seams, normals and roughness underneath.
                local=edit.create_material_expression(mat,u.MaterialExpressionLocalPosition,-700,-200)
                local.set_editor_property('included_offsets',u.PositionIncludedOffsets.EXCLUDE_OFFSETS)
                uv=edit.create_material_expression(mat,u.MaterialExpressionTextureCoordinate,-700,-400)
                custom=edit.create_material_expression(mat,u.MaterialExpressionCustom,-120,-150)
                pins=[]
                for key in ('Pos','UV','Paint'):
                    pin=u.CustomInput()
                    pin.set_editor_property('input_name',key)
                    pins.append(pin)
                custom.set_editor_property('inputs',pins)
                custom.set_editor_property('output_type',u.CustomMaterialOutputType.CMOT_FLOAT3)
                code="""
float3 base=Paint;
float3 navy=float3(.015,.039,.095);
float3 cobalt=float3(.014,.128,.42);
float3 silver=float3(.64,.71,.77);
float h=Pos.z;
float band=smoothstep(-52.,-51.,h)-smoothstep(-12.,-11.,h);
float3 colour=lerp(h < -52. ? navy : silver,cobalt,band);
float2 u=frac(UV);
u.y=min(u.y,1-u.y);
bool paint=Paint.r>Paint.b*1.25 && Paint.r>.035;
if(TAIL){
    if(length(UV-float2(.092,.15))<.038 || length(UV-float2(.715,.596))<.04 ||
       (UV.x>.31 && UV.x<.54 && UV.y>.21 && UV.y<.49)) return navy;
    if(Paint.b>Paint.r*2. || (UV.x<.32 && UV.y>.31 && UV.y<.486) ||
        (UV.x>.56 && UV.y>.76 && UV.y<.975)) return cobalt;
    return paint?lerp(navy,silver,smoothstep(21.,24.,h))*(.45+.55*Paint.r):base;
}
// These two islands carry the original ADAC livery on both doors.
bool mark=u.y<.345 || (u.x>.43 && u.x<.78) || (abs(Pos.y)>42. && h<88.);
if(!paint && !mark) return base;
colour*=mark?1.:(.53+.47*Paint.r);
if(h>-53. && h< -48.) colour=silver;
if(h>-16. && h< -13.) colour=navy;
if(abs(Pos.y)>62. && Pos.x>90. && Pos.x<190. && h< -19. && h> -44.){
    float cell=floor((Pos.x+h*.48)/13.)+floor((h+44.)/12.5);
    if(frac(cell*.5)>.1) colour=silver;
}
float2 st=float2(60.+Pos.x*sign(Pos.y)*.83,h+45.);
if(abs(Pos.y)>40. && st.x>=0 && st.x<120. && st.y>0. && st.y<26.){
    int letter=int(st.x/20.);
    float2 a=float2(frac(st.x/20.),st.y/26.);
    bool l=a.x>.07 && a.x<.25, r=a.x>.71 && a.x<.89;
    bool edge=a.x>.07 && a.x<.89;
    bool top=edge && a.y>.84, bot=edge && a.y<.16, mid=edge && abs(a.y-.5)<.08;
    bool ink=letter==0 ? (l||top||mid||(r&&a.y>.5)) :
        letter==1 ? (l||r||top||bot) : letter==2 ? (l||bot) :
        letter==3 ? abs(a.x-.5)<.11 : letter==4 ? (l||top||bot) : (l||top||mid||bot);
    if(ink) colour=.94;
}
return colour;
"""
                custom.set_editor_property('code',code.replace('TAIL','true' if slot=='EC135_3' else 'false'))
                for expr,outlet,key in [(local,'','Pos'),(uv,'','UV'),(node,'RGB','Paint')]:
                    assert edit.connect_material_expressions(expr,outlet,custom,key)
                assert edit.connect_material_property(custom,'',p)
            else:
                assert edit.connect_material_property(node,output,p)
    edit.recompile_material(mat)
    assert assets.save_loaded_asset(mat,False)
    return path
