"""Create the reusable RivWay materials, using the UE Python commandlet.
RIVWAY_TASK contains space-separated groups to regenerate. To update a
shader only, omit Textures. All material sources are here, including HLSL.
"""
from pathlib import Path
import os,sys
import unreal as u

ROOT = Path(os.environ.get('RIVWAY_ASSETS',Path(__file__).resolve().parents[2]))
SOURCE = ROOT / 'Saved/Scenery/Textures'
TASK = os.environ.get('RIVWAY_TASK', 'Textures Masonry Terrain').split()
sys.path.insert(0,str(ROOT/'Tools'/'scenery'))
import texture_plan
import weather_material
DEST = '/Game/World/Surfaces'
TILES='Conventional' not in TASK
lib = u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
assets = u.EditorAssetLibrary
mp = u.MaterialProperty

def configure(obj, **kwargs):
    for key,value in kwargs.items():
        obj.set_editor_property(key,value)
    return obj

def surface_texture(t,verify=False):
    key=t.get_name()
    assert key.startswith('T_'),key
    short=key[2:]
    plan=texture_plan.plan(short,TILES)
    settings=dict(never_stream=False,virtual_texture_streaming=plan.virtual,
                  srgb=plan.sampler=='COLOR',compression_no_alpha=not plan.alpha,
                  compression_settings=getattr(u.TextureCompressionSettings,plan.compression),
                  mip_gen_settings=u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE,
                  lod_group=u.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP if plan.sampler=='NORMAL'
                            else u.TextureGroup.TEXTUREGROUP_WORLD)
    if short in ('Trim_ORM','Hide_N','Lacquer_N'):
        settings.update(lod_group=u.TextureGroup.TEXTUREGROUP_VEHICLE_NORMAL_MAP if plan.sampler=='NORMAL'
                else u.TextureGroup.TEXTUREGROUP_VEHICLE)
    if short in ('Botany','Crowns','Meadow'):
        clip=.372 if short=='Botany' else .296
        settings.update(do_scale_mips_for_alpha_coverage=True,
                        alpha_coverage_thresholds=u.Vector4(0.,0.,0.,clip))
    if not verify:
        configure(t,**settings)
        assert assets.save_loaded_asset(t,False)
    for name,value in settings.items():
        if name=='alpha_coverage_thresholds':
            continue
        current=t.get_editor_property(name)
        assert current==value,(key,name,value,current)
    width=t.blueprint_get_size_x()
    height=t.blueprint_get_size_y()
    assert width>0 and height>0 and width&(width-1)==0 and height&(height-1)==0,key
    u.log(f'RIV TEXTURE {key} {width}x{height} {plan.format} vt={int(plan.virtual)}')
    return plan

def texture_pass(verify):
    from collections import Counter
    counts=Counter()
    paths=[p for p in assets.list_assets(DEST,recursive=False) if p.split('/')[-1].startswith('T_')]
    assert paths
    for i,name in enumerate(sorted(paths)):
        t=assets.load_asset(name)
        spec=surface_texture(t,verify)
        counts[spec.format]+=1
        counts['virtual' if spec.virtual else 'regular']+=1
        del t
        if i%8==7:
            u.SystemLibrary.collect_garbage()
    assert all(counts[k]>0 for k in ('BC4','DXT1','BC5','BC7')),counts
    u.log('RIVWAY WORLD TEXTURE PASS '+str(dict(counts)))

def import_textures(files):
    assert files
    tasks = [configure(u.AssetImportTask(),filename=str(p),destination_name=p.stem,
                       destination_path=DEST,save=False,automated=True,replace_existing=True,
                       replace_existing_settings=True) for p in files]
    tools.import_asset_tasks(tasks)
    for p in files:
        t = u.load_asset(DEST+'/'+p.stem)
        assert t,p
        surface_texture(t)

def material(name, instanced=True, two_sided=False):
    global mat,connections,distant_mix
    distant_mix=None
    connections=set()
    full = DEST+'/M_'+name
    if assets.does_asset_exist(full):
        mat = u.load_asset(full)
        lib.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset('M_'+name,DEST,u.Material,u.MaterialFactoryNew())
    configure(mat,two_sided=two_sided)
    if instanced:
        lib.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
        lib.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_NANITE)
        if name in ('Bark','Branches','Leaves') and u.SystemLibrary.get_console_variable_int_value('r.Nanite.AllowVoxels'):
            lib.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_VOXELS)
    return mat

def node(kind,x=-1500,y=0,**props):
    return configure(lib.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y),**props)

def input_pin(source,target,name):
    src,pin = source if isinstance(source,tuple) else (source,'')
    assert lib.connect_material_expressions(src,pin,target,name),(src,pin,target,name)

def custom(name,code,y,width=3,x=-460,**inputs):
    size = getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(width))
    params = [configure(u.CustomInput(),input_name=k) for k in inputs]
    expression = node('Custom',x,y,code=code.strip(),description=name,inputs=params,output_type=size)
    for k,source in inputs.items():
        input_pin(source,expression,k)
    return expression

def uv(i,y):
    return node('TextureCoordinate',y=y,coordinate_index=i)

def scalar(name,default,y):
    return node('ScalarParameter',y=y,parameter_name=name,default_value=float(default))

def colour(name,value,y):
    return node('VectorParameter',y=y,parameter_name=name,default_value=u.LinearColor(*value))

# Keep signs, masked silhouettes, instance lookup atlases, glass, car
# finishes and user interface textures out of the landscape mip policy.
DISTANCE_MIPS={'M_Land','M_LandMargin','M_BankSoil','M_Sward','M_Crag','M_Stone','M_Road',
               'M_Gravel','M_Pavers','M_Bark','M_Masonry','M_Cladding'}

def far_mip():
    global distant_mix
    if distant_mix is None:
        strength=configure(scalar('DistantMipBias',0.,-3809),
                           use_custom_primitive_data=True,primitive_data_index=0)
        distant_mix=custom('Far texture smoothing in metres',"""
            return Amount*smoothstep(92.,415.,Depth*.01);
        """,-3606,1,x=-1286,Amount=strength,Depth=node('PixelDepth',-1700,-3518))
    return distant_mix

def sample(short,coords,y,x=-920):
    texture = u.load_asset(DEST+'/T_'+short)
    assert texture,short
    plan=texture_plan.plan(short,TILES)
    actual=texture.get_editor_property('virtual_texture_streaming')
    mode=('VIRTUAL_' if actual else '')+plan.sampler
    tex = node('TextureSample',x,y,texture=texture,sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+mode))
    if short.startswith('Haven_'):
        configure(tex,sampler_source=u.SamplerSourceMode.SSM_WRAP_WORLD_GROUP_SETTINGS)
    # The last atlas mips represent several unrelated species in a single
    # pixel. Keep the final isolated silhouette (8 samples per axis for
    # whole trees, 4 for small sprays). Do not bias larger projections.
    if short in ('Botany','Botany_N','Crowns'):
        configure(tex,mip_value_mode=u.TextureMipValueMode.TMVM_MIP_BIAS)
        footprint='float2(32.,64.)' if short=='Crowns' else 'float2(16.,16.)'
        lower=custom('Separate neighbouring foliage cells',"""
            float2 uv=AtlasUV*"""+footprint+""";
            float2 x=ddx(uv), y=ddy(uv);
            return -.5*log2(max(1.,max(dot(x,x),dot(y,y))));
        """,y+105,1,x=-1325,AtlasUV=coords)
        input_pin(lower,tex,'MipBias')
    if mat.get_name() in DISTANCE_MIPS:
        configure(tex,mip_value_mode=u.TextureMipValueMode.TMVM_MIP_BIAS)
        input_pin(far_mip(),tex,'MipBias')
    input_pin(coords,tex,'UVs')
    return tex

def canopy(world):
    # The texture lives in metres and is aligned with the ground, independent
    # of camera jitter, texture tiling and the atlas UVs of individual plants.
    shade=node('TextureObjectParameter',-3681,4405,parameter_name='CrownShade',
               texture=u.load_asset(DEST+'/T_Flint_ORM'),
               sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    return custom('Sky visibility below tree crowns',"""
        float2 p=P.xy*.01;
        float2 d=p-Eye.xy*.01;
        float v=1.-smoothstep(103.*103.,162.*162.,dot(d,d));
        [branch] if(Frame.z<=0. || v<=.0) return 0.;
        float2 key=(p-Frame.xy)*Frame.z;
        if(any(key<.0) || any(key>1.)) return 0.;
        float occluded=Texture2DSampleLevel(Crowns,CrownsSampler,key,0.).r;
        return v*occluded;
    """,4158,1,x=-2884,P=world,Eye=node('CameraPositionWS',-3681,4203),Crowns=shade,
                Frame=colour('ShadeFrame',(0.,0.,0.,1.),4512))

def output(prop,source,pin=''):
    # Metalness and specular are independent inputs in the UE lighting
    # model. Do not let the default dielectric highlight leak back onto
    # painted markings, soil, concrete, foliage or rubber.
    if prop=='METALLIC':
        assert not pin
        source=custom('Bare metal or metallic paint',
            'return Value*smoothstep(.29,.35,Value);',-510,1,x=-205,Value=source)
        if 'SPECULAR' not in connections:
            output('SPECULAR',custom('Metal edge light',
                'return .5*step(.01,Metal);',-319,1,x=-47,Metal=source))
    assert lib.connect_material_property(source,pin,getattr(mp,'MP_'+prop)),prop
    connections.add(prop)

def finish():
    if 'SPECULAR' not in connections and mat.get_editor_property('shading_model')!=u.MaterialShadingModel.MSM_UNLIT:
        output('SPECULAR',node('Constant',-281,-111,r=0.))
    assert assets.save_loaded_asset(mat,False)
    u.log('RIV MATERIAL '+mat.get_name())

def thatch():
    # UV0 is in metres in either the circular end plate or unwrapped
    # side, so fibres stay aligned when a bale is placed on a slope.
    material('Thatch')
    vertex=node('VertexColor',-1540,-341)
    coords=uv(0,-134)
    plane=uv(2,134)
    grain=custom('Wound straw and stalk fragments',"""
        float2 p=UV;
        float r=length(p);
        float a=atan2(p.y,p.x+.00001);
        float2 dir=p/max(r,.001);
        float disk=step(.5,Face.x);
        float w=lerp(p.x,r,disk);
        float t=lerp(p.y,a*.215,disk);
        float pix=max(.0002,length(fwidth(p)));
        float fine=1.-smoothstep(.0014,.009,pix);
        float coarse=1.-smoothstep(.009,.049,pix);
        float2 q=p*float2(31.32,47.28);
        float ripples=sin(q.x+.28*sin(q.y))+sin(q.y*1.75-.13*cos(q.x*2.11));
        float wrap=6.2831853*w*19.-a*disk+1.19*ripples+.85*sin(q.x*.73+q.y);
        float furrow=pow(.5+.5*cos(wrap),2.869);
        float width=w+(.0026+.0019*disk)*ripples;
        float phase=width*1397.+7.8*sin(8.*t+13.*w)+1.72*sin(47.*t+231.*w);
        float chip=width*2047.+3.53*sin(37.12*t-97.*w);
        float sliver=.5*sin(phase)+.23*cos(chip)+.27*sin(3.13*phase-21.*t);
        float groove=coarse*(.263*furrow*disk+.071*ripples);
        float relief=(.097+.074*disk)*fine*sliver+.093*coarse*disk*sin(wrap);
        float2 n=lerp(float2(1.,0.),dir,disk)*relief;
        return float3(n,1.03+fine*.287*sliver-groove);
    """,-124,3,x=-935,UV=coords,Face=plane)
    output('BASE_COLOR',custom('Golden stems and cut ends',
        'return pow(saturate(Tint),2.2)*Fields.z;',-322,Tint=vertex,Fields=grain))
    output('ROUGHNESS',node('Constant',-374,-88,r=.93))
    output('NORMAL',custom('Ridges in straw',
        'return normalize(float3(Fields.xy,1.));',206,Fields=grain))
    finish()

def masonry():
    material('Masonry')
    vertex = node('VertexColor',-1570,-910)
    coords = uv(0,-384)
    finishmap = uv(1,-240)
    emissive = uv(2,145)
    orm = sample('Grain_ORM',coords,-604)
    micro = sample('Grain_N',coords,410)
    base = custom('Pigment and aggregate',"""
        float3 c=pow(saturate(Pigment),2.2);
        return c*(1+(Maps.b-.5)*saturate(Params.x*1.8)*.78);
    """,-780,Pigment=vertex,Maps=orm,Params=finishmap)
    output('BASE_COLOR',base)
    output('METALLIC',custom('Metal film','return P.y;',-530,1,P=finishmap))
    output('ROUGHNESS',custom('Vary the finish','return clamp(F.x*(1+.56*(MapIn.g-.63)),.055,1.);',
                              -370,1,F=finishmap,MapIn=orm))
    output('AMBIENT_OCCLUSION',custom('Recesses and pits','return saturate(MapIn.r*AO.y);',
                                      -165,1,MapIn=orm,AO=emissive))
    output('EMISSIVE_COLOR',custom('Luminaires and sky sheen',"""
        float fres=pow(1-saturate(dot(EyeVec,Nrm)),4);
        float3 r=reflect(-EyeVec,Nrm);
        float3 bounce=float3(.35,.55,.74)*(.13+smoothstep(-.3,.2,r.z)*.23+fres*.52);
        return Glow.x*Tint+smoothstep(.29,.35,Props.y)*pow(1-Props.x,4.)*bounce;
    """,105,Glow=emissive,Tint=base,Props=finishmap,
                  EyeVec=node('CameraVectorWS',-1240,280),Nrm=node('PixelNormalWS',-1240,405)))
    output('NORMAL',custom('Grain strength','return normalize(float3(Micro.xy*P.x*1.65,Micro.z));',
                           440,Micro=micro,P=finishmap))
    finish()

def signals():
    # All lights on a street axis share a cycle, with a short all-red
    # interval. Rounded visors use the normal opaque metal material.
    material('TrafficLens')
    key=uv(2,-712)
    tint=node('VertexColor',-1490,-588)
    normal=node('PixelNormalWS',-1622,-314)
    eye=node('CameraVectorWS',-1638,-109)
    time=node('Time',-1548,180)
    output('EMISSIVE_COLOR',custom('Crossing signal, amber and clearance',"""
        float phase=fmod(T+step(abs(N.x),abs(N.y))*17.,34.);
        float id=round(Key.x);
        float lit=id==1.?step(15.5,phase):id==2.?(step(12.,phase)-step(15.5,phase)):
                 id==3.?(1.-step(12.,phase)):1.-step(12.,phase)*step(phase,27.);
        float beam=.35+.65*pow(saturate(abs(dot(Eye,N))),3.);
        return pow(saturate(Tint),2.2)*(.014+beam*lit*2.047);
    """,-649,T=time,Eye=eye,N=normal,Tint=tint,Key=key))
    output('BASE_COLOR',custom('Smoked glass','return pow(saturate(Tint),2.2)*.082;',-338,Tint=tint))
    output('ROUGHNESS',custom('Weather seal','return .21;',-163,1,K=key))
    finish()

def civil():
    # Keep fasteners, wood, powder coat and concrete in a single instanced
    # section. Wrapped borders protect bilinear and trilinear filtering.
    material('Civil')
    tone=node('VertexColor',-1820,-818)
    coords=uv(0,-321)
    props=uv(1,-165)
    light=uv(2,68)
    style=custom('Roll, cast, sawn, painted','return round(saturate(Id)*3.);',-704,1,x=-1290,Id=(tone,'A'))
    def sheet(suffix,normal,y):
        tex=u.load_asset(DEST+'/T_Craft_'+suffix)
        assert tex
        sampler=u.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal else u.MaterialSamplerType.SAMPLERTYPE_MASKS
        obj=node('TextureObject',-1840,y,texture=tex,sampler_type=sampler)
        code="""
            float2 where=float2(fmod(Kind,2.),floor(Kind*.5))*.5;
            float2 p=where+.015625+frac(ST)*.46875;
            float2 dx=ddx(ST)*.46875;
            float2 dy=ddy(ST)*.46875;
            // Average the signal at grazing angles before the hardware
            // starts to sample across the page border.
            float width=max(dot(dx,dx),dot(dy,dy));
            float fade=1.-smoothstep(.00019,.0024,width);
            float cap=rsqrt(max(1.,width*4900.));
            float4 tap=Texture2DSampleGrad(Atlas,AtlasSampler,p,dx*cap,dy*cap);
        """
        code+=('return lerp(float3(0,0,1),UnpackNormalMap(tap),fade);' if normal else
               'return lerp(float3(.94,.52,.5),tap.rgb,fade);')
        return custom('Finish sheet '+suffix,code,y,3,x=-1010,Atlas=obj,Kind=style,ST=coords)
    wear=sheet('ORM',False,-494)
    micro=sheet('N',True,335)
    pos=node('WorldPosition',-1480,687)
    pigment=custom('Weathered faces',"""
        float3 base=pow(saturate(Tint),2.2);
        float sun=.5+.5*sin(dot(WorldPos.xy,float2(.00133,.00146))+.73*sin(.00174*WorldPos.z));
        float grain=(MapIn.b-.508)*(Kind==2. ? 1.269 : Kind==1. ? 1.14 : .753);
        float grime=saturate((1.-MapIn.r)*2.3-.06);
        float oxide=Kind==3. ? smoothstep(.669,.872,MapIn.g)*saturate(grime*2.91) : 0.;
        float3 colour=base*max(.27,1.+grain+.092*(sun-.5)-.214*grime);
        return lerp(colour,float3(.178,.051,.022)*(.618+sun*.638),oxide*.832);
    """,-777,Tint=tone,Kind=style,MapIn=wear,WorldPos=pos)
    output('BASE_COLOR',pigment)
    output('METALLIC',custom('Coating','return P.y*(.87+.13*Maps.r);',-535,1,P=props,Maps=wear))
    output('ROUGHNESS',custom('Steel, aggregate and grain',
        'return clamp(P.x+.683*(MapIn.g-.512),.122,.99);',-386,1,P=props,MapIn=wear))
    output('AMBIENT_OCCLUSION',custom('Surface cavities','return saturate(MapIn.r*Light.y);',
        -191,1,Light=light,MapIn=wear))
    output('EMISSIVE_COLOR',custom('Polished rim and luminaires',"""
        float edge=pow(1.-saturate(dot(EyeVec,Nrm)),3.6);
        float blue=pow(saturate(1.-P.x),2.9);
        float3 sky=float3(.36,.52,.68)*(.076+.264*edge)*blue;
        return Tint*Light.x+sky*smoothstep(.29,.35,P.y);
    """,7,Tint=pigment,Light=light,P=props,
        EyeVec=node('CameraVectorWS',-1080,551),Nrm=node('PixelNormalWS',-1080,721)))
    output('NORMAL',custom('Spangles, pinholes, rings and oxide',
        'return normalize(float3(V.xy*(Kind==2. ? 1.18 : .91),max(.09,V.z)));',366,V=micro,Kind=style))
    finish()

def enamel_sign():
    material('EnamelSign')
    vertex = node('VertexColor',-1570,-910)
    coords = uv(0,-384)
    properties = uv(1,-240)
    intensity = uv(2,145)
    orm = sample('Grain_ORM',coords,-604)
    normal = sample('Grain_N',coords,410)
    tint = custom('Silkscreen pigment',"""
        return pow(saturate(Pigment),2.2)*(.91+Maps.b*.16);
    """,-780,Pigment=vertex,Maps=orm)
    output('BASE_COLOR',tint)
    output('METALLIC',custom('Metal backing','return P.y;',-530,1,P=properties))
    output('ROUGHNESS',custom('Beaded paint','return clamp(P.x+.22*(MapIn.g-.63),.19,.81);',
                              -370,1,P=properties,MapIn=orm))
    output('AMBIENT_OCCLUSION',custom('Porosity','return saturate(MapIn.r*AO.y);',
                                      -165,1,MapIn=orm,AO=intensity))
    output('EMISSIVE_COLOR',custom('Sign legibility near the vehicle',"""
        float incidence=pow(saturate(dot(EyeVec,Nrm)),2.6);
        float fromCar=1.-smoothstep(4700.,16000.,length(Camera-Position));
        return Tint*ReturnPower.x*(.61+.12*incidence*fromCar);
    """,97,Tint=tint,ReturnPower=intensity,EyeVec=node('CameraVectorWS',-1140,209),
               Nrm=node('PixelNormalWS',-1140,319),Camera=node('CameraPositionWS',-1140,457),
               Position=node('WorldPosition',-1140,591)))
    output('NORMAL',custom('Spherical glass grit','return normalize(float3(Micro.xy*.145,1.));',
                           552,Micro=normal))
    finish()

def soil_cut():
    import sys
    sys.path.insert(0,str(ROOT/'Tools'/'scenery'))
    import uplands
    uplands.cut(globals())

def hardscape():
    material('Pavers',instanced=False)
    coords=uv(0,-552)
    world=node('WorldPosition',-2030,424)
    uv_grain=custom('Continuous aggregate','return P.xy*.00267;',-913,2,x=-1231,P=world)
    normal=sample('Grain_N',uv_grain,481)
    grain=sample('Grain_ORM',uv_grain,-921)
    grout=custom('Bedded paving slabs',"""
        float2 t=abs(frac(St)-.5);
        float2 foot=max(.00025,fwidth(St));
        float2 e=smoothstep(.482-foot*.54,.498+foot*.54,t);
        float joint=max(e.x,e.y)*(1.-smoothstep(.075,.51,max(foot.x,foot.y)));
        float2 cell=floor(St);
        float shift=frac(13.462*frac(dot(cell,float2(.1031,.7431))));
        float damp=saturate(.833-St.y)*.21;
        return float3(shift,joint,damp);
    """,-611,x=-847,St=coords)
    tile_uv=custom('Staggered sidewalk courses',"""
        return float2(St.x*.59,St.y*.428);
    """,-1754,2,x=-1826,St=coords)
    blocks=sample('Haven_Pavers_Base',tile_uv,-1582)
    base_n=sample('Haven_Pavers_N',tile_uv,-1938)
    wear=sample('Haven_Pavers_ORM',tile_uv,-1318)
    output('BASE_COLOR',custom('Weathered limestone',"""
        float3 slab=lerp(float3(.217,.211,.199),float3(.305,.282,.246),G.x);
        slab=lerp(slab*.831,Stone*float3(1.142,1.132,1.133),.836);
        return slab*(.796+T.b*.427)*(1.-G.y*.16)*(1.-G.z);
    """,-773,G=grout,T=grain,Stone=blocks))
    output('AMBIENT_OCCLUSION',custom('Mortar','return T.r*P.r*(1.-G.y*.13);',-431,1,G=grout,T=grain,P=wear))
    output('ROUGHNESS',custom('Rain stains','return clamp(T.g*.39+.697*P.g-.553*G.z,.39,.897);',
                              -244,1,G=grout,T=grain,P=wear))
    output('NORMAL',custom('Rounded paver edges',"""
        float2 q=frac(St)-.5;
        float2 falloff=1.-smoothstep(.0,.21,fwidth(St));
        float2 seam=sign(q)*smoothstep(.464,.499,abs(q))*.49*falloff;
        return normalize(float3(Norm.xy*.559+Bed.xy+seam*.163,Norm.z));
    """,273,St=coords,Norm=normal,Bed=base_n))
    finish()

    material('Gravel',instanced=False)
    loose_gravel(output)
    finish()

def loose_gravel(output):
    world=node('WorldPosition',-2010,181)
    uv0=custom('Crushed gravel','return P.xy*.00163;',-943,2,x=-1311,P=world)
    uv1=custom('Runoff','return P.xy*.000116;',-1206,2,x=-1235,P=world)
    normal=sample('Loam_N',uv0,412)
    orm=sample('Loam_ORM',uv0,-882)
    grit=sample('Aggregate_ORM',uv1,-1219)
    noise=sample('Grain_ORM',uv0,-209)
    output('BASE_COLOR',custom('Dry gravel and tire dust',"""
        float3 sand=lerp(float3(.119,.097,.076),float3(.261,.205,.143),saturate(A.b*.59+G.b*.411));
        return sand*clamp(.89+(N.b-.532)*2.+(A.b-.42)*1.069,.46,1.59);
    """,-727,N=noise,G=grit,A=orm))
    output('AMBIENT_OCCLUSION',custom('Pebble pockets','return A.r*G.r;',-389,1,A=orm,G=noise))
    output('ROUGHNESS',custom('Dry soil','return clamp(A.g+.054,.493,.926);',-206,1,A=orm))
    output('NORMAL',custom('Irregular grains','return normalize(float3(N.xy*1.746,N.z));',219,N=normal))

def pavement(name,map_name,tile):
    if name=='Land':
        import sys
        sys.path.insert(0,str(ROOT/'Tools'/'scenery'))
        import uplands
        uplands.install(globals())
        return
    material(name,instanced=True,two_sided=True)
    world = node('WorldPosition',-1900,-1160)
    projection='World.xy' if name=='Road' else '(World.xy+World.zz*float2(.373,.615))'
    coords = custom('Continuous world tiling','return '+projection+'/'+str(float(tile))+';',-1120,2,x=-1340,World=world)
    normal = sample(map_name+'_N',coords,424)
    orm = sample(map_name+'_ORM',coords,-405)
    macro = custom('Break the grid',"""
        float2 p=World.xy*.00046+World.zz*float2(.00011,.00027);
        float2 k=float2(.79,.97)*p+p.yx*float2(-.29,.242);
        return k+.171*sin(p*.677)+.124*sin(k.yx*1.341);
    """,-839,2,x=-1340,World=world)
    detail = sample(map_name+'_ORM',macro,-860)
    tint = colour('Color',(.11,.14,.16,1),-520)
    if name=='Road':
        import sys
        sys.path.insert(0,str(ROOT/'Tools'/'scenery'))
        import lanes
        configure(mat,tangent_space_normal=True)
        channels=uv(0,148)
        widths=uv(1,338)
        clip=uv(2,569)
        local=uv(3,850)
        meta=node('VertexColor',-2113,1116)
        damp_coords=custom('Passing showers',"""
            float2 p=World.xy*.000164;
            return p+float2(.051,-.032)*sin(8.7*p.yx+sin(9.*p.xy));
        """,355,2,x=-1971,World=world)
        rain=sample('Loam_ORM',damp_coords,630,x=-1100)
        seam_uv=custom('Resurfaced course',"""
            float2 p=World.xy*.01;
            float2 drift=sin(p.xy*.059+cos(p.yx*.176))*float2(.062,.179);
            return RoadUV/float2(16.,32.)+drift;
        """,1213,2,x=-1587,RoadUV=channels,World=world)
        cuts=sample('RoadWear_ORM',seam_uv,1191)
        bond=sample('RoadWear_N',seam_uv,1522)
        chip_uv=custom('Chipped stone course',"""
            float2 p=World.xy*.001228;
            return float2(.923*p.x+.386*p.y,.923*p.y-.386*p.x);
        """,1979,2,x=-1607,World=world)
        chip=sample('Cinder_ORM',chip_uv,1970)
        chips=sample('Cinder_N',chip_uv,2276)
        repair=custom('Reinstated utility trench',lanes.INLAY,2463,2,x=-815,
                      UV=channels,Tag=meta,Coarse=detail,Grain=orm,Fracture=chip,Region=rain)
        stripe=custom('Rubber polish in paired wheel paths',lanes.WEAR,-1441,1,x=-805,
                      RoadUV=channels,Field=rain,Mask=detail,Cuts=cuts,Tag=meta)
        mosaic=custom('Course variation in world metres',lanes.COURSE,2616,1,x=-921,World=world)
        water=custom('Surface moisture',"""
            float2 p=World.xy*.01;
            float span=.131*sin(p.x*.0107+cos(p.y*.0173))+.179*sin(p.y*.0118+p.x*.0076);
            float shower=.412+span+.201*sin((p.x-p.y)*.043);
            float low=(Soil.b-.499)*.574+(Tar.b-.459)*.418;
            float amount=shower+low+.097*Track+.091*Course;
            float cap=((int)round(Tag.b*255.)&2)!=0?.18:1.;
            // The open sandy basin dries out sooner than the uplands.
            float2 plan=p/11.5+float2(770.,725.);
            float dry=smoothstep(461.,527.,plan.x)*(1.-smoothstep(369.,451.,plan.y));
            return smoothstep(.232,.799,amount)*cap*(1.-.89*dry);
        """,79,1,x=-509,World=world,Soil=rain,Tar=detail,Track=stripe,Tag=meta,Course=mosaic)
        props=dict(UV=channels,Width=widths,Clip=clip,Local=local,Tag=meta)
        marks=custom('Thermoplastic markings',lanes.MARKS,-1128,4,x=-659,
                     **props,Grit=orm,Coarse=detail,Cuts=cuts,Polish=stripe,Chip=chip)
        fittings=custom('Comb joints, cast drains and shoulder grooves',lanes.FIXINGS,1590,4,x=-556,**props)
        coats=custom('Resurfacing, forecourt, stains and expansion cuts',lanes.COATS,
                     -2317,4,x=-1347,UV=channels,Tag=meta,Track=stripe,Cuts=cuts,fracture=chip,Field=orm)
        track=custom('Two metre course along the direction of travel',"""
            float2 warp=sin(World.xy*.00118+World.yx*.00057)*.114;
            return RoadUV*.5+warp;
        """,-3952,2,x=-2357,RoadUV=channels,World=world)
        worn=custom('Chip seal over four metres','return Track*.5;',-2793,2,x=-2020,Track=track)
        bay=custom('Cast panels','return RoadUV*.5;',-4878,2,x=-2357,RoadUV=channels)
        maps={suffix:{key:sample('Haven_'+name+'_'+suffix,st,-4901+j*956+i*311,x=-1636)
              for j,(key,name,st) in enumerate((('Pad','Apron',bay),('Race','Racing',track),
                                                ('Asphalt','Asphalt',worn)))}
              for i,suffix in enumerate(('Base','N','ORM'))}
        pores=custom('Worn road and concrete pores',"""
            return lerp(lerp(Asphalt.rg,Race.rg,Dress.x),Pad.rg,Dress.y);
        """,-2115,2,x=-825,Dress=coats,**maps['ORM'])
        pool=custom('Drainage, shallow water and rain impacts',weather_material.BASIN,2867,4,x=-664,
            World=world,UV=channels,Tag=meta,Track=stripe,Coarse=rain,Tar=detail,Ink=marks,Cuts=cuts,Metal=fittings,
            Seconds=scalar('StormClock',0,2944),Film=colour('WetRoad',(0,0,0,1),2713),Pores=pores)
        output('EMISSIVE_COLOR',custom('Sky beyond screen space',weather_material.ROAD_REFLECTION,2495,
            V=node('CameraVectorWS',-1827,3162),P=world,Pool=pool,Tint=colour('SkySheen',(1,1,1,1),3386),
            Solar=colour('Solar',(-.573,.607,.55,1.),3627),Paint=marks,Grain=orm,
            Lamps=colour('ProjectorSource',(0,0,0,1),3837),
            Aim=colour('ProjectorAxis',(0,0,0,1),4088)))
        output('BASE_COLOR',custom('Dry chips and worn tracks',lanes.STONE,-667,x=-187,C=tint,Grit=orm,
               Tar=detail,Track=stripe,Wet=water,Ink=marks,Cuts=cuts,Hardware=fittings,Wash=rain,Chip=chip,
               Local=local,RoadUV=channels,Tag=meta,Dress=coats,Repair=repair,Pool=pool,Course=mosaic,**maps['Base']))
        output('NORMAL',custom('Joint creases, rubber and aggregate',lanes.BUMPS,521,x=-172,
               RoadUV=channels,Micro=normal,Bond=bond,Gravel=chips,Cuts=cuts,Hardware=fittings,
               Wet=water,Ink=marks,Track=stripe,Dress=coats,Repair=repair,Pool=pool,**maps['N']))
        output('ROUGHNESS',custom('Asphalt, tar and crushed glass',"""
            float pore=.193*(Grit.b-.466)+.099*(Tar.b-.466);
            float wet=Wet*(1.-smoothstep(.019,.148,pore));
            float rough=.51+.317*Grit.g+.161*Chip.g+pore-.127*wet-Track*.042-Cuts.g*.067+Ink.a*.046+.047*Course;
            rough+=.229*(Pores.g-.75)+.044*Dress.y-.169*Dress.z+.077*Dress.w;
            float seal=saturate(.38*Track+.54*Repair.x+.55*Cuts.g+.221*Ink.a);
            float level=lerp(.728,.479,saturate(wet+.28*seal));
            rough=lerp(max(rough,.711),level+.071*pore,saturate(.97*wet+.41*seal));
            float solid=clamp(lerp(rough,.431-.081*wet,Hardware.b),.32,.958);
            float layer=lerp(solid,.396+pore*.33,Pool.x*.812);
            return lerp(layer,.052+length(Pool.zw),Pool.y);
        """,-412,1,Grit=orm,Tar=detail,Track=stripe,Wet=water,Cuts=cuts,Hardware=fittings,Ink=marks,
            Chip=chip,Pores=pores,Dress=coats,Repair=repair,Pool=pool,Course=mosaic))
        output('SPECULAR',custom('Thin moisture film and embedded glass',"""
            float binder=saturate(Track*.43+Repair.x*.57+Cuts.g*.72);
            float film=smoothstep(.21,.912,Wet+.45*(.71-Pores.g));
            float reflection=Pool.x*(.187+binder*.051+.093*film+.026*Ink.a);
            float solid=lerp(reflection*(1.-.68*Dress.y),.5,smoothstep(.12,.37,Hardware.b));
            return lerp(max(solid,Pool.x*.15),.42,Pool.y);
        """,1822,1,Track=stripe,Wet=water,Repair=repair,Cuts=cuts,Ink=marks,
            Hardware=fittings,Dress=coats,Pores=pores,Pool=pool))
        output('METALLIC',custom('Cast iron','return Hardware.b*.571;',1276,1,Hardware=fittings))
        output('AMBIENT_OCCLUSION',custom('Open fissures and drain slots',"""
            return saturate(Grit.r*Pores.r*(1.-.643*Cuts.r)*(1.-.483*Dress.w)*min(1.,.293+Hardware.r));
        """,956,1,Hardware=fittings,Grit=orm,Cuts=cuts,Pores=pores,Dress=coats))
    else:
        # A smooth tangent frame from the same height samples as the tree
        # sockets. Project the mineral strata independently onto each face.
        configure(mat,tangent_space_normal=False)
        vertex_n=node('VertexInterpolator',-1770,825)
        input_pin(node('VertexNormalWS',-2110,825),vertex_n,'')
        sx=custom('North strata',"""
            float2 u=float2(Position.x,Position.z+.177*Position.x-.084*Position.y);
            return u/2660.+.123*sin(u.yx*.000739)+.071*sin(u*.000598);
        """,-1446,2,x=-1290,Position=world)
        sy=custom('East strata',"""
            float2 u=float2(Position.y,Position.z+.177*Position.x-.084*Position.y);
            return u/2260.+.143*sin(u.yx*.000852)+.041*sin(u*.000532);
        """,-1670,2,x=-1290,Position=world)
        north=sample('Strata_ORM',sx,-1455)
        east=sample('Strata_ORM',sy,-1715)
        macro_north=custom('Eroded western face',"""
            float2 q=(Position.xz+Position.yy*float2(.237,.126))/27846.;
            return q+.139*sin(q.yx*2.49)+.063*sin(q*5.276)
                   +.018*sin(q.yx*14.72+.79*sin(q*7.82));
        """,1152,2,x=-1438,Position=world)
        macro_east=custom('Eroded eastern face',"""
            float2 q=(Position.yz+Position.xx*float2(-.226,-.168))/22754.;
            return q+.096*sin(q.yx*3.277)+.047*sin(q*5.391)
                   +.032*sin(q.yx*10.277+.851*sin(q*5.37));
        """,1498,2,x=-1438,Position=world)
        nx=sample('Erosion_N',macro_north,1138)
        ny=sample('Erosion_N',macro_east,1418)
        rgbx=sample('Erosion_ORM',macro_north,1755)
        rgby=sample('Erosion_ORM',macro_east,2002)
        output('NORMAL',custom('Orient eroded channels along the cliff',"""
            float3 n=normalize(Raw);
            float cliff=smoothstep(.143,.731,1.-abs(n.z));
            float2 proj=n.xy*n.xy;
            float k=proj.x/max(.0001,proj.x+proj.y);
            float3 flutes=lerp(float3(A.x,0.,A.y),float3(0.,B.x,B.y),k);
            float3 surface=lerp(float3(Grain.xy,0.)*.92,flutes*1.845,cliff);
            surface-=n*dot(surface,n);
            return normalize(n+surface);
        """,725,A=nx,B=ny,Grain=normal,Raw=vertex_n))
        face=custom('Select mineral layer and soil',"""
            float3 weights=abs(normalize(Normals));
            float slope=smoothstep(.113,.693,1.-weights.z);
            float2 nx=weights.xy*weights.xy;
            float k=nx.x/max(.001,nx.x+nx.y);
            float3 ledge=lerp(A,B,k);
            float3 large=lerp(WideN,WideE,k);
            float3 local=lerp(Grain,ledge,slope);
            local.r*=lerp(1.,large.r,slope);
            local.g=lerp(local.g,large.g,slope*.469);
            local.b+=(ledge.b-.48)*.45*slope+(large.b-.469)*(.33+1.08*slope);
            return local;
        """,-1250,x=-685,A=north,B=east,WideN=rgbx,WideE=rgby,Grain=orm,Normals=vertex_n)
        cover_uv=custom('Organic ground cover',"""
            float2 q=World.xy/67991.+World.zz*float2(-.00000721,.0000131);
            return q+.028*sin(q.yx*16.32);
        """,2305,2,x=-1438,World=world)
        peat=sample('Loam_ORM',cover_uv,2225)
        contact=scalar('RockShade',1.,431)
        basin=custom('Isolated rock face','return float2(0,0);',2411,2,F=contact)
        output('BASE_COLOR',custom('Runoff, snow shelves and soil variation',"""
            float3 p=World*.01;
            float vein=sin(dot(p,float3(.042,.011,.29))+.81*sin(p.x*.08)+2.4*Grain.b);
            float d=Coarse.b-.49;
            float patch=Peat.b-.484;
            float slope=smoothstep(.109,.664,1.-abs(normalize(Normals).z));
            float t=1.+d*.754+(Grain.b-.511)*1.61+.48*patch+.075*slope*vein;
            float3 soil=C*float3(1.+patch*.482,1.-patch*.093,1.-patch*.24);
            float3 gray=dot(soil,float3(.32,.41,.27))*float3(.925,.969,1.015);
            float3 igneous=lerp(soil,gray,.871*saturate((soil.g-soil.r)*42)*slope);
            // Pelitic bands and limestone exposed along weak, eroded seams.
            float crack=Grain.b-.47;
            float band=smoothstep(.071,.679,abs(vein)+.81*patch)*slope;
            float channel=smoothstep(.148,.756,Flow.x+.751*Flow.y+.231*patch-.269*crack);
            float crown=smoothstep(.039,.603,-Flow.y+crack*.191);
            float fresh=clamp(1.-.379*channel+.236*crown+.132*band,.49,1.49);
            igneous=lerp(igneous,igneous*float3(1.029,1.044,.941),band);
            igneous*=lerp(1.,fresh,saturate(slope+.179));
            // Patchy snow collects in shallow gullies and on upturned shelves,
            // with exposed ribs even above the usual snow line.
            float high=smoothstep(324.,685.,p.z);
            float cold=smoothstep(863.,1117.,p.z+81.*d+157.*patch+115.*channel);
            float sun=dot(normalize(Normals),normalize(float3(-.573,.607,.55)));
            float shelves=.29+.17*cold+saturate(Flow.y)*.7+.138*channel
                         -.201*crown-.1*sun+patch*.67+.27*crack;
            float dust=smoothstep(-.083,.081,shelves-slope)*cold;
            float frost=high*smoothstep(.378,.587,-crack)*saturate(.46-slope+channel);
            float3 snow=lerp(float3(.269,.376,.478),float3(.831,.891,.957),saturate(.491+crack+.291*sun));
            igneous=lerp(igneous,snow,saturate(dust+.27*frost));
            return igneous*clamp(t,.24,1.837)*lerp(.39,1.,Horizon);
        """,-855,C=tint,Coarse=detail,Grain=face,World=world,Normals=vertex_n,Peat=peat,Horizon=contact,Flow=basin))
        output('ROUGHNESS',custom('Rock and soil roughness','return Layer.g;',-452,1,Layer=face))
        output('AMBIENT_OCCLUSION',custom('Horizon and bank shadows','return Layer.r*Horizon;',
                                          -183,1,Layer=face,Horizon=contact))
    finish()

def breeze(vertex):
    # Values are centimetres. The same field drives the branch mesh, the
    # high silhouette and the far crown. Local Z is independent of elevation,
    # scale and island origin. A vertex on the root plane never translates.
    output('WORLD_POSITION_OFFSET',custom('Coastal wind, rooted flex and leaf flutter',"""
        // Nanite's fixed voxel raster does not move its occupancy cells.
        // Moving their previous position in the base pass alone writes
        // spurious motion vectors. Keep wind on the actual leaf triangles.
        #if defined(NANITE_SHADING_PASS_FORCE_VOXELS)
            return float3(0.,0.,0.);
        #else
        float z=max(LocalPoint.z,0.);
        float2 loc=Position.xy*.01;
        float2 wind=float2(.95106,.30902);
        float2 side=float2(-wind.y,wind.x);
        float reach=dot(loc,wind);
        float across=dot(loc,side);
        float phase=reach*.114-TimeSec*1.56;
        float wave=sin(phase+.534*sin(across*.114+TimeSec*.59));
        float rolling=sin(reach*.064-across*.042-TimeSec*.89);
        float gust=saturate(.583+.266*rolling+.194*wave);
        float d=distance(Camera,Position);
        float rooted=smoothstep(1.8,31.,z);
        float crown=min(30.,max(z-74.,0.)*.0137);
        float2 bend=wind*(.21+.73*wave+.41*rolling)+side*(.211*rolling-.153*wave);
        float2 sway=bend*(crown*gust);
        float close=1.-smoothstep(4900.,17400.,d);
        float tip=sin(phase*3.13+.712*across+.0117*z-TimeSec*1.857);
        float rustle=sin(.879*reach-.192*across+.0174*z-4.185*TimeSec);
        float flex=saturate(Flex)*rooted;
        float spring=clamp(z*.122,.0,5.18);
        float2 response=wind*(.33+.643*wave+.449*tip+.171*rustle)
                       +side*(.31*rolling+.213*tip+.229*rustle);
        float2 tendril=flex*close*spring*(.32+.94*gust)*response;
        float distanceFade=1.-smoothstep(19000.,42700.,d);
        float2 xy=sway+tendril;
        float dz=-.43*dot(xy,xy)/max(9.,z)+.443*flex*close*rustle;
        return float3(xy,dz)*distanceFade*WindStrength;
        #endif
    """,852,Position=node('WorldPosition',-1530,496),
                   LocalPoint=node('PreSkinnedPosition',-1530,663),Flex=(vertex,'A'),
                   TimeSec=node('Time',-1530,810),Camera=node('CameraPositionWS',-1530,948),
                   WindStrength=scalar('WindStrength',1.,1157)))

def wind_litter():
    """Windborne silk, seeds, leaves and distant birds in a single pass.
    Only the larger wings use a polygon outline. An individual 3-D frame
    carries the lobes and venation as the leaf tumbles in world space.
    """
    material('WindLife',instanced=False,two_sided=True)
    configure(mat,shading_model=u.MaterialShadingModel.MSM_UNLIT,
              blend_mode=u.BlendMode.BLEND_TRANSLUCENT)
    vertex=node('VertexColor',-1560,-311)
    coords=uv(0,103)
    result=custom('Petiole, veins, bracts and samara',"""
        if(UV.x<1.5) return float4(pow(max(Tint,0.),2.1),Fade);
        float2 p=float2(frac(UV.x),UV.y)*2.-1.;
        float2 a=abs(p);
        float w=clamp(length(fwidth(p))*.483,.018,.49);
        float r=length(p);
        float phi=atan2(p.x,p.y+.000001);
        float stem=max(a.x-.039,abs(p.y+.612)-.34);
        float midrib=a.x+.014*r;
        float noise=.031*sin(16.*p.y+3.*sin(12.*p.x));
        float silhouette=r-.92;
        float grain=1.;
        float detail=1.-smoothstep(.17,.48,w);
        if(UV.x<3.5) {
            float taper=.855-.36*p.y+.037*sin(p.y*33.)*detail;
            silhouette=min(stem,length(float2(p.x/taper,(p.y-.156)*1.21))-.938);
        }
        else if(UV.x<5.5) {
            float lobe=.71+.135*cos(5.*phi)+.086*cos(10.*phi);
            silhouette=min(stem,r-lobe+.28*smoothstep(1.96,2.85,abs(phi))+noise*detail);
            midrib=min(midrib,r*abs(sin(2.5*phi)));
        }
        else if(UV.x<7.5) {
            silhouette=length(float2(p.x+.16*p.y*p.y,p.y)*float2(1.71,1.))-.95;
            grain=.79+.21*p.x;
        }
        else if(UV.x<9.5) {
            float kernel=length(float2(p.x*.41,p.y+.66))-.235;
            float rotor=length(float2((p.x+.32*p.y)*.97,(p.y-.18)*1.2))-.82;
            silhouette=min(kernel,rotor);
            grain=kernel<=0 ? .47 : .82+.08*cos(17.*p.x+sin(p.y*4.));
        }
        else if(UV.x<11.5) {
            silhouette=r-.85+.12*smoothstep(.32,.87,p.y)*cos(4.*phi)-p.y*.077;
            grain=lerp(.61,1.23,smoothstep(-1.,.52,p.y));
        }
        else if(UV.x<13.5) {
            silhouette=r-.85+.091*cos(phi*9.);
        }
        else {
            float silk=pow(.5+.5*cos(15.*phi+r*4.),3.);
            float opacity=(1.-smoothstep(.14,1.,r))*(.28+.68*silk*detail+.46*(1.-detail));
            return float4(pow(max(Tint,0.),2.1)*1.24,Fade*opacity);
        }
        float rib=1.-smoothstep(.029,.099,midrib);
        float vein=smoothstep(.82,.99,cos(26.*p.y-11.*a.x-3.*p.x*p.x));
        grain*=.853+.147*(1.-r)+detail*(.217*rib+.097*vein+noise);
        float opacity=1.-smoothstep(-w,w,silhouette);
        return float4(pow(max(Tint,0.),2.1)*grain,Fade*opacity);
    """,3,4,x=-861,Tint=vertex,UV=coords,Fade=(vertex,'A'))
    for target,rgb in [('EMISSIVE_COLOR',True),('OPACITY',False)]:
        mask=node('ComponentMask',-351,-82 if rgb else 147,r=rgb,g=rgb,b=rgb,a=not rgb)
        input_pin(result,mask,'')
        output(target,mask)
    finish()

def wind_cloth():
    material('WindCloth',two_sided=True)
    vertex=node('VertexColor',-1500,-233)
    paint=custom('Woven nylon','return pow(saturate(Pigment),2.2);',-785,Pigment=vertex)
    output('BASE_COLOR',paint)
    output('ROUGHNESS',scalar('Roughness',.69,-27))
    output('EMISSIVE_COLOR',custom('Translucent sunlit fabric','return Pigment*.13;',-419,Pigment=paint))
    output('WORLD_POSITION_OFFSET',custom('Wind sleeve with a fixed ring',"""
        float along=max(0.,(LocalPoint.x-58.6)*.0025025);
        float t=Seconds*3.74+Seed*6.283;
        float ripple=sin(7.422*along-t);
        float flap=sin(10.824*along-1.83*t);
        float crosswind=sin(t*.53+Seed)+.361*ripple;
        float lift=sin(t*.47-Seed)+.686*ripple+.219*flap;
        return float3(-13.1*crosswind,39.43*crosswind,18.6*lift)
                *along*along*Strength;
    """,326,LocalPoint=node('PreSkinnedPosition',-1580,155),
                   Seconds=node('Time',-1580,309),Seed=node('PerInstanceRandom',-1580,453),
                   Strength=scalar('WindStrength',1.,673)))
    finish()

def foliage(name,sprays=False):
    material(name,instanced=True,two_sided=True)
    configure(mat,shading_model=u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE,
              dithered_lod_transition=True)
    vertex = node('VertexColor',-1520,-912)
    coordinates = uv(0,-515)
    if sprays:
        configure(mat,blend_mode=u.BlendMode.BLEND_MASKED,opacity_mask_clip_value=.372 if name=='Branches' else .296)
        atlas={'Crown':'Crowns','Meadow':'Meadow','Branches':'Botany'}[name]
        sprig=sample(atlas,coordinates,-528)
        if name=='Branches':
            # At 1-2 texels per twig the four conifer cells average
            # 0.19-0.34, below the shared clip value. Retain the narrow
            # tapered centre of a shoot as needles merge. A transparent
            # texel stays transparent, even at the base of a branch.
            output('OPACITY_MASK',custom('Fine needle coverage',"""
                float2 p=frac(UV*4.);
                float span=abs(p.x*2.-1.);
                float r=.24+1.36*p.y*(1.-p.y)+.09*p.y;
                float needle=(1.-step(.25,UV.y))*saturate((r-span)*4.4+.48);
                float support=needle*smoothstep(.022,.16,p.y)*(1.-smoothstep(.87,1.,p.y));
                float footprint=max(length(ddx(UV)),length(ddy(UV)))*4.;
                // Keep individual gaps on a near spray. Only the cells in
                // the conifer row need the transition. Below 43 pixels
                // per spray the original coverage is fully restored.
                support*=.30+.70*smoothstep(.006,.023,footprint);
                float fade=smoothstep(.052,.32,footprint);
                float2 q=(p-float2(.5,.509))*float2(2.68,2.24);
                float blade=step(.25,UV.y)*fade*saturate(1.36-dot(q,q));
                return saturate(Alpha*(1.+1.77*support+.938*blade));
            """,-214,1,Alpha=(sprig,'A'),UV=coordinates))
        elif name=='Crown':
            # Slender palm blades are the last cell in each half of this
            # atlas. Preserve their cutouts as the fronds approach one
            # texel. Never fill a transparent pixel or boost other species.
            output('OPACITY_MASK',custom('Distant palm fronds',"""
                float2 cell=UV*float2(4.,8.);
                float palm=step(3.,cell.x)*step(3.,fmod(cell.y,4.));
                float footprint=max(length(ddx(cell)),length(ddy(cell)));
                float lift=smoothstep(.021,.053,footprint);
                return saturate(Alpha*(1.+.27*lift*palm));
            """,-214,1,Alpha=(sprig,'A'),UV=coordinates))
        else:
            output('OPACITY_MASK',sprig,'A')
        point=node('VertexInterpolator',-1640,-1526)
        input_pin(node('PreSkinnedPosition',-1991,-1517),point,'')
        tint=custom('Tints across the crown',"""
            float3 hue=lerp(float3(.808,.902,1.071),float3(1.133,1.054,.787),Variation);
            float height=smoothstep(61.,1060.,LocalTree.z);
            float tip=.82+.244*height+.086*Flex;
            float cluster=.041*cos(LocalTree.x*.0396-LocalTree.z*.0215+LocalTree.y*.0331);
            float3 value=Leaves*pow(saturate(Pigment),1.71);
            return value*hue*(tip+cluster);
        """,-773,Leaves=sprig,Pigment=vertex,Variation=node('PerInstanceRandom',-1072,-1182),
                       Flex=(vertex,'A'),LocalTree=point)
        if name=='Branches':
            ridges=sample('Botany_N',coordinates,-1512)
            output('NORMAL',custom('Veins and curved needles',"""
                float amount=.67+.426*Flex;
                return normalize(float3(N.xy*amount,N.z));
            """,-1291,N=ridges,Flex=(vertex,'A')))
    else:
        shape=uv(2,-1157)
        surface=uv(1,-1425)
        variance=node('PerInstanceRandom',-1146,-1171)
        relief=custom('Midrib, veins and petal corrugation',"""
            float x=UV.x*2.-1.;
            float r=abs(x);
            float v=UV.y;
            float mask=step(.55,Surface.y);
            float petal=step(.48,Shape.x);
            float broad=step(.27,Shape.x)*(1.-petal);
            float center=1.-smoothstep(.008,.096,r);
            float rim=smoothstep(.894,.992,r);
            float rib=saturate(1.-fwidth(x)*4.5);
            float fan=step(.368,Shape.x)*(1.-petal);
            float stem=(v-r*(.24+.119*sin(v*4.4)))*57.;
            float spread=atan2(v-.086,max(.0001,r));
            stem=lerp(stem,spread*18.+.35*sin(8.*r),fan);
            float cell=sin(stem+.62*sin(v*23.))*.5+.5;
            float grain=sin(x*36.+1.3*sin(9.*v)+v*6.);
            float flute=lerp(grain,pow(cell,6.)*1.6-.49,broad);
            float fine=sin(2.57*stem+x*6.74+.91*sin(21.2*v));
            float curl=.5+.5*cos(r*3.14);
            float freckle=sin(71.*r+cos(18.*v))*sin(65.*v+cos(16.*x));
            float color=.064*flute+.221*center+.104*rim+.031*freckle;
            color+=broad*(.037*fine+.132*curl-.106+.102*v);
            color+=petal*(.112*grain-.34*(1.-smoothstep(.04,.47,v)));
            float bend=-sign(x)*(center*.29+.121*broad*r)+.103*flute+.031*fine*broad;
            return mask*float3(color*rib,bend*rib,cos(stem)*.077*broad*rib);
        """,-1224,x=-908,Shape=shape,UV=coordinates,Surface=surface)
        tint=custom('Grass blade, petal or stamen',"""
            float flower=step(.48,Shape.x)*step(.55,Surface.y);
            float3 hue=lerp(float3(.867,.94,1.073),float3(1.183,1.044,.741),Variability);
            float3 light=lerp(hue,1.,flower*.71);
            float green=step(.104,Shape.x)*(1.-step(.47,Shape.x));
            float3 chlorophyll=lerp(float3(.832,.913,.946),float3(1.044,1.047,.915),
                                    smoothstep(.113,.924,Shape.y));
            return pow(saturate(Pigment),2.11)*(1.+Relief.x)*light*lerp(1.,chlorophyll,green);
        """,-773,Pigment=vertex,Shape=shape,Surface=surface,Relief=relief,Variability=variance)
        output('NORMAL',custom('Light across the vein',"""
            return normalize(float3(Relief.y,Relief.z,1.));
        """,-1525,Relief=relief))
    output('BASE_COLOR',tint)
    if sprays:
        thickness=custom('Needles, stems and thin edges',"""
            float tissue=saturate(Leaves.g*1.47+.34*Leaves.r);
            // Thin at the edges of a blade, denser through brown twigs.
            float green=smoothstep(-.149,.11,Leaves.g-Leaves.r);
            float stem=.62+.38*green;
            return (.49+.471*tissue+.237*(1.-Coverage))*stem;
        """,-563,1,x=-679,Leaves=sprig,Coverage=(sprig,'A'))
    else:
        thickness=custom('Less transmission through the midrib',"""
            float midrib=1.-smoothstep(.012,.104,abs(UV.x-.5));
            float thin=smoothstep(.07,.69,UV.y);
            return (.69+.45*thin-.212*midrib)*(1.-.16*saturate(abs(Veins.y)));
        """,-512,1,x=-684,UV=coordinates,Veins=relief)
    output('SUBSURFACE_COLOR',custom('Transmission through chlorophyll',"""
        float lum=dot(Pigment,float3(.219,.688,.093));
        float3 dye=lerp(Pigment,sqrt(max(Pigment,0.)),.284);
        float age=smoothstep(.012,.165,lum);
        float3 warm=lerp(float3(.92,1.18,.711),float3(1.18,1.258,.828),age);
        return saturate(dye*warm*(.66+.388*Flex)*Tissue);
    """,-410,Pigment=tint,Flex=(vertex,'A'),Tissue=thickness))
    output('ROUGHNESS',custom('Waxy growth and shaded petioles',"""
        return clamp(.751-.196*Flex+.088*Variation,.431,.874);
    """,-281,1,Flex=(vertex,'A'),Variation=node('PerInstanceRandom',-1304,-247)))
    output('AMBIENT_OCCLUSION',custom('Dense leaf bases','return saturate(Ambient.y);',
                                      -180,1,Ambient=uv(2,-125)))
    breeze(vertex)
    finish()

def wood():
    material('Bark')
    configure(mat,dithered_lod_transition=True)
    coordinates=uv(0,-1081)
    surface=uv(1,-119)
    props=uv(2,-483)
    vertex=node('VertexColor',-1763,-1476)
    height=node('VertexInterpolator',-1537,586)
    input_pin(node('PreSkinnedPosition',-1917,577),height,'')
    profile=custom('Furrows, horizontal birch flakes and palm rings',"""
        float type=Props.x;
        float2 q=UV;
        if(type>.16 && type<.55)
            q=float2(1.792*UV.y,UV.x*.594);
        if(type>.6 && type<.733) q.x*=1.5;
        return q;
    """,-1134,2,x=-1374,UV=coordinates,Props=props)
    scales=sample('Rind_ORM',profile,-1211)
    clefts=sample('Rind_N',profile,591)
    fine_uv=custom('Axial grain',"""
        float2 v=float2(UV.x*4.,UV.y*1.73);
        return v+.028*sin(UV.yx*26.+.17*v);
    """,-854,2,x=-1325,UV=coordinates)
    grain=sample('Grain_ORM',fine_uv,-891)
    hair=sample('Grain_N',fine_uv,321)
    lichen=sample('Loam_ORM',coordinates,-399)
    variance=node('PerInstanceRandom',-1052,-1718)
    axis=custom('Wrap along the actual branch',"""
        // U is an integral number of turns. Keep it periodic at the
        // seam regardless of how tall the tree grows or how it leans.
        float2 shift=Phase*float2(2.339,5.933);
        float rows=Kind.x>.379 && Kind.x<.525 ? 1.642 : Kind.x<.059 ? 1.528 : 1.903;
        float u=ST.x+.017*sin(ST.y*6.871+1.257*Phase);
        return float2(u,-ST.y*rows)+shift;
    """,-3951,2,x=-2612,Kind=props,ST=coordinates,Phase=variance)
    def wrap(suffix,y):
        inputs={}
        for i,name in enumerate(('Conifer','Platanus','Palm','Sequoia')):
            inputs[name]=sample('Haven_'+name+'_'+suffix,axis,y+i*304,x=-2114)
        return custom('Bark family '+suffix,"""
            if(Kind.x<.055) return Conifer;
            if(Kind.x<.341) return Platanus;
            if(Kind.x<.548) return Palm;
            return Sequoia;
        """,y+371,x=-1313,Kind=props,**inputs)
    pigment=wrap('Base',-4105)
    knots=wrap('N',-2680)
    texture=wrap('ORM',1313)
    output('BASE_COLOR',custom('Bole plates, sap and moss at the foot',"""
        float type=Props.x;
        float high=smoothstep(12.,172.,PointCm.z+147.*(Moss.b-.517));
        float bark=Rind.b-.463;
        float grain=Hair.b-.517;
        float relief=clamp(1.12+1.974*bark+1.33*grain,.184,2.1);
        float lum=dot(Grain,float3(.316,.496,.188));
        float mid=type<.055?.095:type<.34?.067:type<.55?.075:.055;
        float scale=type>.798?.12:type>.17 && type<.33?.243:.783;
        float warmth=clamp((Grain.r-Grain.g)/mid,-.187,.497);
        float mottling=clamp(lum/mid,.149,2.575);
        float3 heart=pow(saturate(Pigment),2.2)*lerp(relief,relief*.416+mottling*.614,scale);
        heart*=lerp(1.,float3(1.+.278*warmth,1.,1.-.29*warmth),scale);
        float debris=smoothstep(.061,.135,Grain.g+.147*Grain.b-Grain.r*.59);
        heart=lerp(heart,float3(.237,.259,.144),scale*.493*debris);
        if(type>.15 && type<.339)
        {
            heart=lerp(heart*.47,float3(.913,.84,.683),
                       smoothstep(.091,.636,Rind.b*.77+grain*.56)*.61);
            float scar=1.-smoothstep(.027,.173,Rind.b+.44*grain);
            heart*=1.-.831*scar;
        }
        float damp=.673+.347*high;
        float patches=smoothstep(.584,.743,Moss.b+.128*grain-.127*bark+.193*(1.-high));
        if(type>.88) patches=0.;
        if(type>.34 && type<.56) patches*=.44;
        float3 lichen=lerp(float3(.059,.076,.019),float3(.236,.236,.152),high);
        float3 value=lerp(heart*damp,lichen*relief,patches*(.711-.427*high));
        return value*(.862+.246*Variation);
    """,-713,Rind=scales,Hair=grain,Moss=lichen,Pigment=vertex,Props=props,
        PointCm=height,Variation=variance,Grain=pigment))
    output('NORMAL',custom('Split bark with younger growth across',"""
        float type=Props.x;
        float2 mainN=Ridge.xy;
        if(type>.16 && type<.55) mainN=mainN.yx*.737;
        float strength=type>.84?.66:type>.57?2.11:1.54;
        float amount=type>.837?.066:type>.157 && type<.362?.411:1.;
        float2 grooves=Knots.xy*float2(1.21,-1.21);
        return normalize(float3(mainN*strength*(1.-.628*amount)+Fibre.xy*.576+
                                grooves*amount,Ridge.z));
    """,352,Ridge=clefts,Fibre=hair,Props=props,Knots=knots))
    output('ROUGHNESS',custom('Bark sheen','return clamp(Rind.g*.396+Gloss.g*.474+FinishValue.x*.171,.491,.974);',
                              -293,1,Rind=scales,FinishValue=surface,Gloss=texture))
    output('AMBIENT_OCCLUSION',custom('Trunk hollows','return saturate(Rind.r*Moss.r*Props.y*Pores.r);',
                                      -89,1,Rind=scales,Moss=lichen,Props=props,Pores=texture))
    breeze(vertex)
    finish()

def crag():
    import sys
    sys.path.insert(0,str(ROOT/'Tools'/'scenery'))
    import uplands
    material('Crag')
    configure(mat,tangent_space_normal=False)
    world=node('WorldPosition',-3710,570)
    normal=node('VertexInterpolator',-3043,48)
    input_pin(node('VertexNormalWS',-3551,48),normal,'')
    props=uv(2,1891)
    tint=node('VertexColor',-1424,-2314)
    variation=node('PerInstanceRandom',-3043,-1686)
    weights=custom('Weight three world projections',"""
        float3 q=abs(normalize(N));
        float3 w=q*q;
        w*=w;
        return w/max(.001,w.x+w.y+w.z);
    """,-91,x=-2456,N=normal)
    # UV coordinates remain in metres even when the same rock is used as
    # an outcrop or a small piece of talus. They meet across mesh seams.
    geography=custom('Fold and cross bedding in metres',"""
        float3 p=World*.01;
        float2 slope=float2(.099,-.141);
        float dip=dot(p.xy,slope)+.137*sin(dot(p.xy,float2(.61,-.36)));
        float seam=.061*sin(dot(p,float3(.47,.24,.58)))+.027*sin(p.x*.773+p.z*1.992);
        p.z+=dip+seam;
        p.xy+=.146*sin(p.z*.562+p.yx*.39);
        return p;
    """,-2018,x=-3233,World=world)
    def layer(short,p,metres,y):
        colour=[]
        gradient=[]
        for i,plane in enumerate(('yz','xz','xy')):
            t=y+i*681
            tc=custom(short+' '+plane.upper(),f"""
                float2 q=P.{plane}*{1./metres:.9f};
                return q+float2(.31,.69)*Phase;
            """,t,2,x=-2561,P=p,Phase=variation)
            colour.append(sample(short+'_ORM',tc,t,-1721))
            gradient.append(sample(short+'_N',tc,t+276,-1721))
        channels=custom(short+' joint mask',"""
            return XMap*Weights.x+YMap*Weights.y+ZMap*Weights.z;
        """,y+413,x=-1214,XMap=colour[0],YMap=colour[1],ZMap=colour[2],Weights=weights)
        relief=custom(short+' slope in world coordinates',"""
            return float3(0,XMap.x,XMap.y)*Weights.x+float3(YMap.x,0,YMap.y)*Weights.y+
                   float3(ZMap.x,ZMap.y,0)*Weights.z;
        """,y+848,x=-1214,XMap=gradient[0],YMap=gradient[1],ZMap=gradient[2],Weights=weights)
        return channels,relief
    bed,macro=layer('RockBed',geography,8.37,-2197)
    real=custom('Grain at natural scale','return W*.01;',513,x=-3157,W=world)
    grain,fine=layer('Flint',real,1.14,-62)
    tc=custom('Fissures collecting runoff',"""
        float2 q=P.xy*.0316+P.zz*float2(.0101,.0761);
        return q+.094*sin(q.yx*2.73);
    """,2163,2,x=-2381,P=geography)
    weather=sample('Erosion_ORM',tc,2072,-1610)
    organic=custom('Moss and splash zones',"""
        float3 unitN=normalize(N);
        float flat=saturate(unitN.z*1.23+.083);
        float growth=lerp(.16,.92,saturate(1.-abs(Kind.x-.869)*19.));
        float rusty=smoothstep(.57,.644,Kind.x)*(1.-smoothstep(.771,.832,Kind.x));
        float salt=step(.929,Kind.x);
        float streak=Weather.b+.43*Beds.b+.251*Grain.b;
        float moss=smoothstep(.74,1.006,streak+.086*flat)*smoothstep(.114,.573,flat);
        moss*=growth*(1.-rusty)*(1.-salt*.79);
        float water=min(abs(P.z+41.),abs(P.z-660.));
        float wet=(1.-smoothstep(.053,1.342,water+.341*streak-.173))*salt;
        float snow=smoothstep(860.,1103.,P.z+56.*(streak-.98))*
                   smoothstep(.564,.829,unitN.z-.372*(Beds.b-.44));
        return saturate(float3(moss,wet,snow));
    """,2011,x=-911,P=real,N=normal,Kind=props,Weather=weather,Beds=bed,Grain=grain)
    # Photogrammetric inclusions share one coverage field across base
    # colour, slopes, roughness and occlusion. Keep the scale independent
    # of the prefab scale, even on the kilometre-long cliffs.
    layer_xy,project=uplands.projections(globals(),normal)
    shells=custom('Rotated lichen growth',"""
        float3 p=W+.286*sin(W.zxy*.322+sin(W.xyz*.95));
        return float3(p.xy+float2(.251,.167)*W.z,W.z);
    """,3367,x=-4171,W=real)
    ballast=custom('Joints and weathered slips',"""
        return P+Phase*float3(7.314,5.893,6.135)+.0476*sin(1.99*P.yzx+.26*P.zxy);
    """,-3782,x=-4129,P=geography,Phase=variation)
    fault=project('DarkRock',ballast,2.143,-8974)
    rust=project('Ochre',geography,3.698,-6327)
    slip=project('Marble',ballast,18.72,-3801,False)
    lichen=layer_xy('Lichen','xy',2.407,2971,shells)
    mix=custom('Mineral family on this outcrop',"""
        float desert=smoothstep(.593,.626,Kind.x)*(1.-smoothstep(.775,.799,Kind.x));
        float light=1.-smoothstep(.031,.154,abs(.392-Kind.x));
        float quartz=1.-smoothstep(.027,.108,abs(.168-Kind.x));
        float slab=1.-smoothstep(.035,.114,abs(.274-Kind.x));
        float3 n=normalize(N);
        float side=1.-smoothstep(.71,.962,abs(n.z));
        float slips=saturate(.225+.681*light+.255*slab+.447*quartz);
        float growth=smoothstep(.023,.146,Lichen.g+.074*(Fracture.b-.417));
        float specks=lerp(.147,.839,saturate(Life.x+.154*slab));
        return float3(desert,side*slips*(1.-desert),
                      specks*growth*smoothstep(.26,.73,n.z)*(1.-desert));
    """,-2612,x=-1027,N=normal,Life=organic,Kind=props,Lichen=lichen.colour,Fracture=grain)
    output('BASE_COLOR',custom('Minerals, oxide, lichen and alpine dust',"""
        float3 p=BedPoint;
        float3 stone=pow(saturate(Tint),2.171);
        float strata=smoothstep(.214,.253,Kind.x)*(1.-smoothstep(.76,.844,Kind.x));
        float sandy=smoothstep(.593,.626,Kind.x)*(1.-smoothstep(.775,.799,Kind.x));
        float quartz=1.-smoothstep(.019,.093,abs(Kind.x-.168));
        float z=p.z*6.52+.73*sin(p.z*2.13)+3.13*Beds.b+.581*Grain.b;
        float thin=pow(saturate(.5+.5*sin(z*4.26+sin(z*.49))),5.);
        float broad=.5+.5*sin(z*.921+1.941*sin(p.x*.241-p.y*.196));
        float exposure=Kind.y;
        float l=1.055+(Beds.b-.486)*1.176+(Grain.b-.463)*1.632+
                (Weather.b-.488)*.51+(.5-Phase)*.142;
        l+=(broad-.51)*strata*.143-thin*strata*.109;
        l*=.784+.216*exposure;
        float fungal=smoothstep(.62,.701,Beds.b+.379*(Grain.b-.41)+.157*(Weather.b-.55));
        float crystals=smoothstep(.667,.761,Grain.b+.116*(Beds.b-.51));
        float iron=saturate((.541-Weather.b)*2.371+sandy*.313);
        float3 oxide=lerp(float3(.986,1.018,1.068),float3(1.23,.911,.771),iron);
        float3 bare=stone*oxide;
        bare=lerp(bare,bare*float3(1.21,1.23,1.18)+.009,broad*sandy*.481);
        bare+=float3(.27,.258,.233)*crystals*(.162+.777*quartz);
        float3 growth=lerp(float3(.066,.106,.032),float3(.277,.311,.114),fungal);
        float3 luma=float3(.311,.487,.202);
        float flakes=clamp(dot(Dark,luma)/.067,.206,2.621);
        float bleach=clamp(dot(Marble,luma)/.273,.271,2.031);
        float earth=clamp(dot(Ochre,luma)/.119,.166,2.316);
        float3 light=lerp(bare*float3(1.036,1.043,1.077),Marble,.143);
        float3 chalk=light*clamp(.127+.585*bleach+.336*flakes,.17,2.475);
        float3 slate=bare*clamp(.039+.848*flakes+.123*bleach,.134,2.169);
        float3 red=lerp(bare*(.189+.834*earth),Ochre*float3(1.392,1.113,1.043),.297);
        bare=lerp(lerp(slate,chalk,Mix.y),red,Mix.x);
        bare=lerp(bare,growth,Life.x*.714);
        bare=lerp(bare,(Lichen+.037)*float3(1.367,1.483,1.157),Mix.z);
        bare=lerp(bare,float3(.683,.73,.754),Life.z);
        bare*=lerp(1.,.578,Life.y);
        return saturate(bare*clamp(l*.774+.214,.296,1.828));
    """,-1425,Tint=tint,BedPoint=geography,Kind=props,Weather=weather,Beds=bed,
        Grain=grain,Life=organic,Phase=variation,Mix=mix,Dark=fault.colour,
        Marble=slip.colour,Lichen=lichen.colour,Ochre=rust.colour))
    pores=custom('Occlusion and wear on rock faces',"""
        float2 dry=lerp(lerp(Dark.rg,Marble.rg,Mix.y),Ochre.rg,Mix.x);
        return lerp(dry,Lichen.rg,Mix.z);
    """,2337,2,x=-1531,Mix=mix,Dark=fault.orm,Marble=slip.orm,Lichen=lichen.orm,Ochre=rust.orm)
    output('ROUGHNESS',custom('Polished crystals and damp rock',"""
        float quartz=1.-smoothstep(.022,.083,abs(Kind.x-.168));
        float rough=Grain.g*.683+Beds.g*.317-.223*quartz+.067*Life.x;
        return clamp(lerp(lerp(rough,Pores.y,.579),.679,Life.y),.618,.946);
    """,-615,1,Grain=grain,Beds=bed,Kind=props,Life=organic,Pores=pores))
    output('NORMAL',custom('Project chipped lips along surface',"""
        float3 n=normalize(N);
        float3 gray=lerp(Dark,Marble,Mix.y*.723);
        float3 red=lerp(gray,Ochre,Mix.x);
        float3 scanned=lerp(red,float3(Lichen.xy,0.),Mix.z);
        float3 g=Macro*1.196+Fine*.644+scanned*.937;
        g-=n*dot(n,g);
        return normalize(n+g*(1.-Life.z*.482));
    """,409,N=normal,Macro=macro,Fine=fine,Life=organic,Mix=mix,Dark=fault.normal,
        Marble=slip.normal,Lichen=lichen.normal,Ochre=rust.normal))
    output('AMBIENT_OCCLUSION',custom('Fracture shadows',"""
        return saturate(Kind.y*Grain.r*Beds.r*Weather.r*Pores.x);
    """,1251,1,Kind=props,Grain=grain,Beds=bed,Weather=weather,Pores=pores))
    finish()

def studio():
    # Painted steel can catch the key light. Uncoated objects stay matte.
    material('Studio',False,True)
    configure(mat,shading_model=u.MaterialShadingModel.MSM_UNLIT)
    st=uv(0,-414)
    maps=sample('Grain_ORM',st,-390)
    eye=node('CameraVectorWS',-1527,11)
    pos=node('WorldPosition',-1527,592)
    normal=node('PixelNormalWS',-1527,175)
    output('EMISSIVE_COLOR',custom('Bay lights, ageing, rolled edges',"""
        float3 c=pow(saturate(Pigment),2.2);
        float3 loc=P*.01-float3(0,0,1500);
        if(Aux.x < -.5) {
            // The command unit has no powered fixtures. The lining is
            // matte, with just a little blue spill below the windows.
            float3 shade=float3(.0011,.00165,.0025);
            if(Aux.x < -2.5) {
                float2 q=abs(loc.xy);
                float2 gap=max(0.,q-float2(1.77,.61));
                float shadow=1.-.84*exp(-dot(gap,gap)*3.8);
                float2 tyre=abs(q-float2(1.366,.834));
                shadow*=1.-.76*exp(-dot(tyre,tyre)*24.);
                float2 washUV=float2(.46*(abs(loc.x+.18*loc.y-.405)-2.63),.32*(loc.y-1.38));
                float wash=exp(-dot(washUV,washUV));
                float fade=1.-smoothstep(3.7,6.55,length(q));
                return shade+shadow*fade*(c*(.32+.095*Grain.b)+float3(.005,.011,.023)*wash);
            }
            if(Aux.x < -1.5) {
                float2 v=abs(WindowUV*2.-1.);
                float edge=1.-smoothstep(.57,1.03,max(v.x,v.y));
                float mist=.78+.22*sin(3.4*WindowUV.x+2.11*loc.x+.63*loc.y);
                float sky=smoothstep(.13,.92,(loc.z-1.56)*2.);
                return shade+c*(.147+edge*.24+.29*sky)*mist;
            }
            float height=loc.z-1.79;
            float bounce=exp(-height*height*2.67);
            float span=1.-smoothstep(.09,1.55,abs(loc.x-.405));
            float side=smoothstep(2.06,2.66,loc.y);
            float rear=1.-smoothstep(-4.51,-3.95,loc.x);
            float window=bounce*(side*(1.-span)+rear*(1.-smoothstep(1.2,1.67,abs(loc.y))));
            float foot=.54+.46*smoothstep(.08,1.,loc.z);
            return shade+c*foot*(.266+.20*window+.021*Grain.b)
                 +float3(.0008,.0035,.009)*window;
        }
        float3 r=reflect(-V,Nrm);
        float rim=pow(1.-saturate(abs(dot(Nrm,V))),3.);
        float window=pow(saturate(dot(r,normalize(float3(-.69,.31,.21)))),11.);
        float sheen=smoothstep(.29,.35,Props.y)*pow(1.-Props.x,1.7)*(rim*.28+window*.63);
        float pool=.59+.41*cos(loc.x*1.51+.48*loc.y);
        float l=.082+.105*saturate(dot(Nrm,normalize(float3(-.17,-.19,1.))));
        float groundAO=.213+.787*smoothstep(.025,.721,loc.z);
        float3 tint=lerp(float3(.61,.807,1.),float3(1.,.732,.51),pool);
        float haze=pow(saturate(1.-length(loc.xy-float2(-11.,1.))*.119),2.8);
        return c*Aux.x+float3(.051,.039,.027)*haze + tint*groundAO*
            ((c*l+sheen*lerp(.244,c,Props.y))*(.22+.61*pool)*(.51+Grain.b));
    """,-117,Pigment=node('VertexColor',-1530,-705),Props=uv(1,-596),Aux=uv(2,389),
            V=eye,P=pos,Nrm=normal,Grain=maps,WindowUV=st))
    finish()

def coach():
    # Each metal, rubber and upholstery colour has its own baked finish.
    # Separate material slots are reserved for parts which change at runtime.
    material('Coach',instanced=False,two_sided=True)
    st=uv(0,-710)
    props=uv(1,-338)
    ao=uv(2,68)
    micro=sample('Hide_N',st,557)
    trim=sample('Trim_ORM',st,731)
    normal=node('PixelNormalWS',-1426,244)
    to_eye=node('CameraVectorWS',-1413,387)
    position=node('WorldPosition',-1541,854)
    axis=custom('Diagonal carbon courses','return float2(ST.x+ST.y,ST.x-ST.y)*17.25;',
                -1543,2,x=-1402,ST=st)
    weave=sample('Twill',axis,-1399)
    pattern=custom('Filtered twill and honeycomb',"""
        if(Select.x< -1.5) {
            float2 uv=ST*41.;
            float2 period=float2(1.,1.73205);
            float2 a=uv-period*floor(uv/period)-.5*period;
            float2 b=uv-period*floor(uv/period+.5);
            float2 g=abs(dot(a,a)<dot(b,b)?a:b);
            float d=max(dot(g,float2(.5,.866025)),g.x);
            float soft=min(.4,fwidth(d)*.5);
            float band=smoothstep(.37-soft,.425+soft,d);
            float dist=saturate(length(fwidth(uv))-.4);
            return lerp(.066+1.37*band,.447,dist);
        }
        if(Select.x<-.5) {
            return .5+Carbon.r;
        }
        // UV1 stores roughness and metal. UV2 separates the dark recess,
        // tyre rubber and seat inlay finishes despite similar roughness.
        float seat=step(.80,P.x)*step(.69,Select.y)*step(Select.y,.73);
        float hide=smoothstep(.51,.565,P.x)*(1.-smoothstep(.64,.67,P.x))*(1.-step(.12,P.y));
        float brush=smoothstep(.6,.8,P.y)*smoothstep(.16,.27,P.x);
        float lines=sin(690.*ST.y)*(1.-smoothstep(.002,.009,fwidth(ST.y)));
        float rubber=smoothstep(.57,.82,P.x)*(1.-seat);
        return 1.+(Grain.r-.49)*(.85*hide+.36*rubber)
                 +1.34*seat*(Grain.g-.57)+brush*lines*.085;
    """,-1022,1,x=-691,Select=ao,ST=st,P=props,Grain=trim,Carbon=weave)
    base=custom('Body hardware and upholstery',"""
        float3 rgb=pow(saturate(Pigment),2.2);
        return rgb*max(.075,Pattern);
    """,-736,Pigment=node('VertexColor',-1530,-1307),Pattern=pattern)
    output('BASE_COLOR',base)
    output('AMBIENT_OCCLUSION',custom('Occluded slots','return AO.y;',-149,1,AO=ao))
    output('SPECULAR',custom('Hide and polished edges',
        'return lerp(.5,.225,smoothstep(.43,.79,P.x));',-205,1,P=props))
    output('METALLIC',custom('Finish','return P.y;',-526,1,P=props))
    output('ROUGHNESS',custom('Micro finish',"""
        return clamp(P.x+.065*(Fibre.r-.49)+.134*(1.-Weave),.066,.98);
    """,-357,1,P=props,Fibre=trim,Weave=pattern))
    output('NORMAL',custom('Micro grain',"""
        return normalize(float3(Fibre.xy*smoothstep(.32,.62,P.x)*.93,1.));
    """,442,Fibre=micro,P=props))
    output('EMISSIVE_COLOR',custom('Ambient bounce, instruments and metal edges',"""
        float3 r=reflect(-EyeVec,Nrm);
        float rim=pow(1.-saturate(abs(dot(Nrm,EyeVec))),4.);
        float3 light=Tint*max(0.,Aux.x);
        // Diffuse bounce inside the roof shadow. Keep engine vents and
        // the centres of gauges black while lifting stitched upholstery.
        float fabric=smoothstep(.40,.58,P.x)*smoothstep(.65,.74,Aux.y);
        float3 bounce=Tint*(.078+.245*fabric)*(.68+.32*Nrm.z);
        float3 sheen=lerp(.017,Tint,P.y);
        float polish=smoothstep(.29,.35,P.y)*pow(1.-P.x,2.);
        // Day and night illumination comes from the scene. Only bulbs
        // and the instrument faces carry emission in the on-road mesh.
        if(Pos.z<140000.) return light;
        // The overhead softboxes are reflected by alloy rims, trim and
        // metal controls. Rubber and upholstery keep diffuse lighting.
        float3 q=Pos*.01-float3(0,0,1500);
        float3 dist=(sign(r)*float3(14.,12.,9.)-q)*sign(r)/max(.0001,abs(r));
        float3 hit=q+r*max(0.,min(dist.x,min(dist.y,dist.z)));
        float u=lerp(hit.x,hit.y,step(dist.x,dist.y));
        float strip=smoothstep(1.86,2.33,hit.z)*(1.-smoothstep(4.23,4.89,hit.z));
        strip*=.33+.67*smoothstep(.018,.137,abs(frac(.94*u)-.5));
        float roof=(1.-smoothstep(.495,.961,abs(abs(hit.y)-3.5)))*smoothstep(8.38,8.97,hit.z);
        float3 sky=float3(.75,.859,1.)*(.119+.214*r.z+.829*roof)+float3(.96,.779,.582)*strip;
        float diffuse=.236+.254*saturate(Nrm.z)+.32*saturate(dot(Nrm,normalize(float3(.419,-.731,1.))));
        float contact=.37+.63*smoothstep(.031,.65,q.z);
        return light+contact*Aux.y*(diffuse*Tint+bounce+sky*polish*(sheen+.311*rim));
    """,136,Tint=base,Aux=ao,EyeVec=to_eye,Nrm=normal,Pos=position,P=props))
    finish()

def glazing():
    material('Glazing',instanced=False,two_sided=True)
    lib.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    configure(mat,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,
              shading_model=u.MaterialShadingModel.MSM_UNLIT)
    normal=node('PixelNormalWS',-1408,-281)
    eye=node('CameraVectorWS',-1431,-123)
    layer=uv(2,275)
    flecks=sample('Grain_ORM',uv(0,412),455)
    angle=custom('Optical path through the tinted pane',"""
        float c=saturate(abs(dot(Nrm,V)));
        return .081+.919*pow(1.-c,2.32);
    """,-345,1,x=-912,Nrm=normal,V=eye)
    output('OPACITY',custom('Tint and anti-glare coating',"""
        return min(.897,.044+.363*Kind.y+Fres*(.23+.32*Kind.y));
    """,84,1,Fres=angle,Kind=layer))
    output('EMISSIVE_COLOR',custom('Blue smoke dye and dust',"""
        float dirt=saturate(.42+1.71*(Speck.b-.462));
        float3 tint=lerp(float3(.037,.066,.094),float3(.009,.021,.033),Depth);
        return tint*(.594+.279*Kind.y+.167*dirt);
    """,-183,Depth=angle,Kind=layer,Speck=flecks))
    finish()

def weather_particles():
    material('Squall',False,True)
    configure(mat,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,shading_model=u.MaterialShadingModel.MSM_UNLIT,
              enable_responsive_aa=True)
    vertex=node('VertexColor',-1630,-414)
    coords=uv(0,212)
    softness=node('DepthFade',-1170,594,fade_distance_default=17.,opacity_default=1.)
    profile=custom('Rain, saltation, chaff and windblown petals',weather_material.DRIFT,-147,2,x=-990,
                   Alpha=(vertex,'A'),UV=coords,Seconds=scalar('SquallClock',0.,448))
    output('EMISSIVE_COLOR',custom('Refraction and glints','return Tint*Mask.y;',-323,Tint=vertex,Mask=profile))
    output('OPACITY',custom('Feather at the depth buffer',"""
        bool splash=(UV.x>1.5 && UV.x<3.5) || (UV.x>15.5 && UV.x<17.5);
        return Mask.x*(splash ? 1. : Feather);
    """,42,1,UV=coords,Mask=profile,Feather=softness))
    finish()

def cloudscape():
    material('Cloudscape',False,True)
    configure(mat,is_sky=True,shading_model=u.MaterialShadingModel.MSM_UNLIT)
    clock=custom('Integrated cloud travel', 'return lerp(Engine,Track.x,Track.y);',
                 60,1,-2180,Engine=node('Time',-2480,131),Track=colour('AirTime',(0,0,0,1),88))
    eye=node('CameraPositionWS',-2180,-220)
    view=node('CameraVectorWS',-2180,-80)
    light=colour('Solar',(-.573,.607,.55,1.),378)
    sky=node('SkyAtmosphereViewLuminance',-1300,182)
    layer=custom('Cloud deck at 2900 metres',"""
        float3 ray=-V;
        float altitude=max(0.,2900.-Origin.z*.01);
        float reach=altitude*rsqrt(.009+pow(max(0.,ray.z),2.));
        return (Origin.xy*.01+ray.xy*reach+Seconds*float2(8.4,2.3))*.000071+float2(.73,.55);
    """,-315,2,x=-1770,V=view,Origin=eye,Seconds=clock)
    fine=custom('Higher, wind-sheared wisps',"""
        return float2(1.38*UV.x+.67*UV.y,-.41*UV.x+1.46*UV.y+.028*sin(UV.x*18.))
              +float2(.00021,-.00054)*Seconds;
    """,-98,2,x=-1470,UV=layer,Seconds=clock)
    # A lower, broken layer moves faster in parallax than the high deck.
    # Re-use the packed optical thickness and light field, no extra atlas.
    lower=custom('Scattered cumulus at 1720 metres',"""
        float3 ray=-V;
        float above=max(0.,1720.-Origin.z*.01);
        float path=above*rsqrt(.0064+pow(max(0.,ray.z),2.));
        float2 p=(Origin.xy*.01+ray.xy*path+Seconds*float2(5.47,1.78))*.000102;
        p+=.013*sin(p.yx*13.+Seconds*.009);
        return p+float2(.38,.754);
    """,340,2,x=-1828,V=view,Origin=eye,Seconds=clock)
    cloud=sample('Sky_ORM',lower,580)
    deck=sample('Sky_ORM',layer,-565)
    wisps=sample('Sky_ORM',fine,-265)
    # These are also the two diffuse lighting probes. Keep the cloud motion,
    # moving sun and stars separate from the low-frequency photographed sky.
    def probe(key,y):
        hdr=u.load_asset('/Game/World/Lighting/Env_'+key)
        assert isinstance(hdr,u.TextureCube)
        return node('TextureObject',-853,y,texture=hdr,
                    sampler_type=u.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    output('EMISSIVE_COLOR',custom('Sun track, moon, cold front and drifting banks',weather_material.DOME,
        -182,FairSky=probe('Clear',1521),GreySky=probe('Cloud',1721),V=view,Sun=light,SkyTint=sky,Bank=deck,Thin=wisps,Low=cloud,Seconds=clock,
        Arc=colour('SkyArc',(1,0,0,1),953),Air=colour('SkyAir',(0,0,0,1),1231),
        Front=colour('WeatherCell',(0,0,0,1),1930),Bearing=scalar('FlashBearing',0.,2121)))
    finish()

def waterways():
    import sys
    sys.path.insert(0,str(ROOT/'Tools'/'scenery'))
    import mirror
    material('Water',False,False)
    configure(mat,tangent_space_normal=False)
    depth=uv(0,-935)
    world=node('WorldPosition',-2610,-750)
    eye=node('CameraVectorWS',-2610,385)
    clock=node('Time',-2610,-465)
    point=colour('PlaneOrigin',(0,0,0,1),-1545)
    plane=colour('PlaneNormal',(0,0,1,1),-1734)
    # The sea and stream share a reflection and a shader. The inclined
    # reach blends into the marine wave field over its final 12 m fall.
    mode=scalar('Body',0,-1284)
    sea=scalar('TideHeight',-4100,-1405)
    fresh=custom('Estuary current',"""
        return (1.-Lake)*smoothstep(18.,1200.,P.z-Tide);
    """,-865,1,x=-1730,P=world,Tide=sea,Lake=mode)
    uv0=custom('Long wind waves',"""
        return P.xy*(Kind<.5 ? .000377 : .000627)+float2(.021,-.011)*Seconds;
    """,-473,2,x=-2010,P=world,Kind=mode,Seconds=clock)
    # Mix normals after sampling. Blending UVs instead stretches the
    # ripples into lines at the mouth as the animation clock grows.
    channel=custom('Downstream current',"""
        return P.xy*.000627+float2(.022,.070)*Seconds;
    """,-618,2,x=-2010,P=world,Seconds=clock)
    uv1=custom('Ruffled crosswind',"""
        float2 q=World.xy*.001117;
        return float2(.79*q.x-.613*q.y,.613*q.x+.79*q.y)+Seconds*float2(-.022,.035);
    """,-215,2,x=-2010,World=world,Seconds=clock)
    long=sample('Swell_N',uv0,-449,x=-1570)
    flow=sample('Swell_N',channel,-640,x=-1250)
    short=sample('Swell_N',uv1,-180,x=-1570)
    orm=sample('Swell_ORM',uv0,-730,x=-1570)
    breakers=custom('Seaward wave trains',"""
        float2 p=P.xy*.01;
        float2 q=float2(.838*p.x+.545*p.y,.837*p.y-.545*p.x)/136.;
        return q+float2(.0029,-.0038)*Sec+.074*sin(q.yx*2.813);
    """,-1092,2,x=-2031,P=world,Sec=clock)
    deep=sample('Swell_N',breakers,-1310,x=-1452)
    spray=sample('Swell_ORM',breakers,-1189,x=-1250)
    front=colour('SeaWeather',(1,0,1,1),-2353)
    slope=custom('Directional wave slopes',"""
        float2 n=lerp(A.xy,Flow.xy,Stream)+.625*float2(.79*B.x+.613*B.y,-.613*B.x+.79*B.y);
        float2 swell=float2(.838*D.x-.545*D.y,.545*D.x+.837*D.y);
        float2 relief=n*(Kind>.5 ? .51 : lerp(1.089,.83,Stream))
              +swell*(Kind>.5 ? .411 : lerp(1.18,.17,Stream));
        float breeze=smoothstep(.37,1.42,Front.z);
        float lake=lerp(.486,.986,breeze);
        // Sheltered water retains the shore silhouette. The sea, running
        // river and rain still break up long reflected edges.
        return relief*lerp(.772+.228*Front.z,lake,Kind)+B.xy*Front.y*.593;
    """,-276,2,x=-1030,A=long,B=short,Kind=mode,D=deep,Flow=flow,Stream=fresh,Front=front)
    output('NORMAL',custom('Water surface','return normalize(float3(Wave,1.));',-467,Wave=slope))
    output('SPECULAR',custom('Index of refraction','return .261;',-778,1,Kind=mode))
    uv2=custom('Sunlight refracted onto the bed',"""
        float h=clamp(Bed.x,0.,15.);
        float2 shallow=World.xy*.01-V.xy*h/max(.68,.5+.45*V.z);
        return shallow*.177+float2(.024,-.047)*Seconds+Wave*.145;
    """,80,2,x=-1520,World=world,Bed=depth,V=eye,Wave=slope,Seconds=clock)
    uv3=custom('Intersecting wave train',"""
        return (q.yx*float2(-1.22,1.14)+float2(.073,-.061)*Seconds);
    """,251,2,x=-1270,q=uv2,Seconds=clock)
    c1=sample('Swell_ORM',uv2,96)
    c2=sample('Swell_ORM',uv3,325)
    def projection(i,pos):
        page=uv(i,pos)
        return custom('Waterline projection '+str(i),"""
            float index=floor(Bed.y+.5);
            float slot="""+('fmod(index,16.);' if i==1 else 'floor(index/16.);')+"""
            float2 cell=float2(fmod(slot,4.),floor(slot/4.));
            return (cell+clamp(Project,.03125,.96875))*.25;
        """,pos,2,x=-2030,Bed=depth,Project=page)
    water_a=sample('Wash_ORM',projection(1,1012),1024,x=-1380)
    water_b=sample('Wash_ORM',projection(2,1329),1316,x=-1370)
    contact=custom('Wash, broken curl and thin rim at the waterline',"""
        // Each page has a neutral gutter. Combine the nearer surfaces
        // where the wave washes across both a pier and a small boat.
        float3 q=max(FieldA,FieldB)*step(.5,FloorDepth.y);
        float2 p=World.xy*.01;
        float irregular=sin(dot(p,float2(1.17,-.92))+Sec*1.44)+.44*sin(p.y*3.2-Sec*1.71);
        float rising=sin(q.r*13.1-Sec*2.533+irregular*.936+2.111*Cross.b);
        float wake=saturate(q.r+.36*Wave.y+.2*(Src.b-.36));
        float froth=smoothstep(.021,.599,Src.b*.89+Cross.b*.639+Crests.b*.816+.071*irregular);
        float band=smoothstep(.272,.914,rising)*smoothstep(.044,.413,wake);
        float pulse=.581+.144*sin(Sec*1.57+irregular*1.53);
        float eddies=q.g*(.394+.784*froth)*(.314+band*.666+pulse*.201);
        float swash=q.b*(.84+.256*froth)+eddies;
        return saturate(swash)*(Kind>.5 && Kind<1.5 ? .557 : .915);
    """,1134,1,x=-705,FieldA=water_a,FieldB=water_b,FloorDepth=depth,World=world,Sec=clock,
                   Wave=slope,Cross=c2,Src=c1,Crests=spray,Kind=mode)
    output('ROUGHNESS',custom('Glint and aerated water',
        'return lerp(clamp(MapIn.g*1.28,.123,.29),.527,saturate(Amount));',-632,1,MapIn=orm,Amount=contact))
    bed=custom('Shallows, scattered light and foam',"""
        float h=max(0.,Below.x);
        float inland=max(Kind,Stream);
        // Cool silt at the edge gives way to much darker water at depth.
        // Sky and shore are reflected separately, never baked into the bed.
        float3 deep=lerp(float3(.004,.014,.032),float3(.006,.022,.037),inland);
        float3 bank=lerp(float3(.032,.071,.102),float3(.047,.076,.072),Stream);
        float shoal=exp(-h*.332);
        float3 water=lerp(deep,bank,shoal);
        float narrow=1.-smoothstep(.13,1.54,h+.29*Wave.y);
        float phase=h*3.168+.851*sin(dot(P.xy,float2(.0017,-.0041)))+TimeSec*1.491;
        // Green carries the wind waves. The blue caustic lattice is
        // projected onto the bottom, never magnified onto open water.
        float swell=saturate(.46+18.*(Spray.g-.16));
        float crest=smoothstep(.411,.974,sin(phase-.326*Wave.x+swell*1.8));
        float wavefront=(1.-smoothstep(1.17,5.41,h))*crest;
        float broken=smoothstep(.14,.194,A.g*.57+B.g*.43+Wave.x*.029);
        float wash=(1.-inland)*wavefront*(.11+.62*broken+.265*swell);
        float windward=smoothstep(.104,.314,dot(Wave,float2(-.545,.838)));
        float caps=smoothstep(.62,.95,swell)*windward*broken*.291;
        float surf=saturate(narrow*(.28+.72*B.b+.87*A.b)+
                         Stream*smoothstep(.183,.314,abs(Wave.y))+wash+caps);
        water*=.936+.112*swell;
        float3 still=lerp(water,float3(.59,.675,.709),surf);
        return lerp(still,float3(.65,.731,.791),Around);
    """,-941,Below=depth,A=c1,B=c2,Wave=slope,Kind=mode,TimeSec=clock,P=world,Spray=spray,Around=contact,Stream=fresh)
    output('BASE_COLOR',bed)
    distort=custom('Displace the reflected ray',"""
        return float2(Wave.x*.026,Wave.y*.066)*(1.-.716*saturate(V.z));
    """,658,2,x=-1760,Wave=slope,V=eye)
    reflection=mirror.projected(mat,world,distort,-880,759)
    output('EMISSIVE_COLOR',custom('Fresnel reflection and moving caustics',"""
        float3 normalWS=normalize(N+float3(Wave,0.));
        float3 drift=P-O;
        float fit=1.-smoothstep(71.,423.,abs(dot(drift,N)));
        float grazing=pow(1.-saturate(dot(normalWS,V)),4.33);
        float calm=saturate(1.-.49*Front.z-.77*Front.y);
        float reflectance=.056+.614*grazing+Kind*calm*.067*(1.-grazing);
        float3 offView=lerp(float3(.039,.061,.105),float3(.138,.198,.264),grazing);
        // Compress the bright sky in the planar capture. Keep the dark
        // contours of trees, hulls and bridge piers in the same exposure.
        float3 brought=max(ViewMap.rgb,0.);
        float3 returned=brought*float3(.708,.749,.786)/(1.+.931*dot(brought,float3(.24,.62,.14)));
        float3 sheen=lerp(offView*Tint,returned,ViewMap.a*fit);
        float focus=max(A.b*B.b*3.96,(A.b+B.b)*.41);
        float amount=exp(-.53*max(0.,FloorDepth.x))*(1.-grazing)*(1.-.52*saturate(Front.z-.49));
        return sheen*reflectance*(1.-.586*Around)+float3(.126,.176,.189)*(focus*amount)*Front.x*(1.-Front.y)
              +float3(.079,.098,.116)*Around*Tint;
    """,85,FloorDepth=depth,V=eye,A=c1,B=c2,Wave=slope,ViewMap=reflection,P=world,O=point,N=plane,
        Around=contact,Front=front,Kind=mode,Tint=colour('SkySheen',(1,1,1,1),1941)))
    finish()

if 'TreeVoxels' in TASK or 'VerifyTreeVoxels' in TASK:
    assert u.SystemLibrary.get_console_variable_int_value('r.Nanite.AllowVoxels')
    for tree_material in ('Bark','Branches','Leaves'):
        target=assets.load_asset(DEST+'/M_'+tree_material)
        usage=u.MaterialUsage.MATUSAGE_VOXELS
        if not lib.has_material_usage(target,usage):
            assert 'VerifyTreeVoxels' not in TASK,tree_material
            lib.set_base_material_usage(target,usage)
            assert assets.save_loaded_asset(target,False)
        assert lib.has_material_usage(target,usage)
    u.log('RIVWAY TREE VOXELS PASS')

if 'VehicleResidency' in TASK:
    # Retain the imported textures and vehicle LOD groups. The road startup
    # requests their full resolution only while real components register.
    for key in ('Trim_ORM','Hide_N','Lacquer_N'):
        tile=assets.load_asset(DEST+'/T_'+key)
        assert tile,key
        surface_texture(tile)
        surface_texture(tile,True)
        u.log('RIV VEHICLE STREAM '+key)
if 'VehicleTiles' in TASK:
    import_textures([SOURCE/('T_'+name+'.png') for name in ('Trim_ORM','Hide_N','Lacquer_N')])
if 'Packing' in TASK or 'Twill' in TASK or 'Cars' in TASK and not assets.does_asset_exist(DEST+'/T_Twill'):
    import_textures([SOURCE/'T_Twill.png'])
if 'Packing' in TASK or 'VerifyPacking' in TASK:
    texture_pass('VerifyPacking' in TASK)
if 'Scans' in TASK:
    import json
    catalog=json.loads((ROOT/'Tools/scenery/polyhaven.json').read_text(encoding='utf8'))
    for key,info in catalog.items():
        if any(t.startswith('Only=') for t in TASK) and 'Only='+key not in TASK: continue
        import_textures([SOURCE/('T_Haven_'+key+'_'+ch+'.jpg') for ch in info['files']])
if 'VerifyScans' in TASK:
    import json
    catalog=json.loads((ROOT/'Tools/scenery/polyhaven.json').read_text(encoding='utf8'))
    channels={'Base':'TC_BC7','N':'TC_NORMALMAP','ORM':'TC_MASKS'}
    for key,info in catalog.items():
        size=int(info['resolution'][:-1])*1024
        assert set(info['files'])==set(channels)
        for ch,compression in channels.items():
            path=DEST+'/T_Haven_'+key+'_'+ch
            t=u.load_asset(path)
            assert t and t.blueprint_get_size_x()==size and t.blueprint_get_size_y()==size,path
            assert t.get_editor_property('srgb')==(ch=='Base'),path
            assert t.get_editor_property('compression_settings')==getattr(u.TextureCompressionSettings,compression),path
    u.log('RIVWAY SCANS PASS | maps='+str(len(catalog)*3))
if 'CraftMaps' in TASK:
    import_textures([SOURCE/'T_Craft_N.png', SOURCE/'T_Craft_ORM.png'])
if 'Civil' in TASK:
    civil()
if 'Hardscape' in TASK:
    hardscape()
if 'Signs' in TASK:
    enamel_sign()
if 'SealCoat' in TASK:
    import_textures([SOURCE/'T_Cinder_N.png',SOURCE/'T_Cinder_ORM.png'])
if 'RoadWear' in TASK:
    import_textures([SOURCE/'T_RoadWear_N.png',SOURCE/'T_RoadWear_ORM.png'])
if 'Erosion' in TASK:
    import_textures([SOURCE/'T_Erosion_N.png',SOURCE/'T_Erosion_ORM.png'])
if 'Clouds' in TASK:
    import_textures([SOURCE/'T_Sky_ORM.png'])
if 'WindLife' in TASK:
    wind_litter()
if 'Squall' in TASK:
    weather_particles()
if 'Sky' in TASK:
    cloudscape()
if 'Wash' in TASK:
    import_textures([SOURCE/'T_Wash_ORM.png'])
if 'Water' in TASK:
    waterways()

# Separate from the environment glazing used by parked scenery. The
# dynamic vehicle material keeps lens covers clear while tinting the cabin.
if 'CabinGlass' in TASK or 'Cars' in TASK:
    material('CabinGlass',instanced=False,two_sided=True)
    # Accumulate moving glazing with its own motion, not the landscape
    # behind it. Clear lens covers stay below the velocity depth threshold.
    configure(mat,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,
              shading_model=u.MaterialShadingModel.MSM_UNLIT,
              translucency_pass=u.MaterialTranslucencyPass.MTP_BEFORE_DOF,
              output_translucent_velocity=True,opacity_mask_clip_value=.50)
    normal=node('PixelNormalWS',-1408,-281)
    eye=node('CameraVectorWS',-1431,-123)
    layer=uv(2,275)
    film=scalar('WindowTint',.6,576)
    inside=scalar('DriverView',0.,700)
    facing=node('TwoSidedSign',-1440,560)
    pos=node('WorldPosition',-1765,843)
    # Use the undeformed local mesh for both heater wires and rain.
    # Neither simulation travel nor elastic offsets should slide these UVs.
    body=node('LocalPosition',-1434,859,included_offsets=u.PositionIncludedOffsets.EXCLUDE_OFFSETS)
    rain=colour('PanelWater',(0,1,0,1),1126)
    beads=custom('Screen rain',(ROOT/'Tools/vehicle_rain.ush').read_text(encoding='utf-8'),
                 1350,3,x=-920,Panel=rain,Body=body)
    angle=custom('Optical path through the tinted pane',"""
        float c=saturate(abs(dot(Nrm,V)));
        return .081+.919*pow(1.-c,2.32);
    """,-345,1,x=-912,Nrm=normal,V=eye)
    output('OPACITY',custom('Tint and anti-glare coating',"""
        // UV2 distinguishes window film from optical covers sharing this draw.
        // Tint is the fraction of transmitted light blocked by the film.
        // A fully closed film passes no cabin light, even at normal incidence.
        float glass=step(.7,Kind.y);
        float coating=lerp(.22*Kind.y,saturate(Tint),glass);
        float base=.047+Fres*(.28+.48*Kind.y);
        float opacity=lerp(base,1.,coating);
        // A second pane visible across the cabin mustn't paint its own
        // sky over the near one when Unreal changes the triangle order.
        // UV2 tags the single-layer meshes with outward glass normals.
        float farPane=step(.90,Kind.y)*step(Facing,0.)*(1.-Inside);
        return opacity*lerp(1.,.37,Inside*glass)*lerp(1.,.08*(1.-coating),farPane);
    """,84,1,Fres=angle,Kind=layer,Tint=film,Inside=inside,Facing=facing))
    output('EMISSIVE_COLOR',custom('Laminated glass and heated rear screen',"""
        float3 r=reflect(-V,normalize(Nrm));
        float3 sky=lerp(float3(.015,.022,.028),float3(.27,.425,.58),smoothstep(-.08,.39,r.z));
        float3 windows=float3(.27,.38,.51);
        if(World.z>140000.) {
            float3 p=World*.01-float3(0,0,1500);
            // Reflect the broad light strips. Narrow repeated mullions
            // magnify tiny normal changes across the curved windshield.
            float3 t=(float3(14,12,9)-p*sign(r))/max(.001,abs(r));
            float3 hit=p+r*max(0.,min(t.x,min(t.y,t.z)));
            float bar=1.-smoothstep(.30,1.04,abs(abs(hit.y)-3.5));
            float pane=smoothstep(1.76,2.49,hit.z)*(1.-smoothstep(4.13,4.94,hit.z));
            sky=.047*windows+pane*float3(.50,.40,.30)+bar*smoothstep(8.3,9.,hit.z)*windows;
        }
        float film=step(.7,Kind.y)*saturate(Tint);
        float3 dye=lerp(float3(.032,.061,.084),float3(.004,.007,.010),film);
        // Rear heater filaments. Fade at sub-pixel spacing. Lamp covers
        // use the same slot but carry a separate optical depth in UV2.
        float3 dx=ddx(Body.xyz),dy=ddy(Body.xyz);
        float footprint=max(length(dx),length(dy));
        float3 plane=abs(cross(dx,dy));
        float endPane=1.-smoothstep(.52,.78,plane.y/max(length(plane),.00001));
        float rear=smoothstep(48.,88.,-Body.x)*smoothstep(61.,87.,Body.z)*endPane;
        float h=(Body.z-.31*Body.x)*.266;
        // Coverage of a fixed-width filament over the projected pixel.
        // Widening the line without reducing its energy creates moire.
        float span=max(.018,fwidth(h));
        float width=.009;
        float offset=abs(frac(h)-.5);
        float trace=max(0.,min(width,offset+.5*span)-max(-width,offset-.5*span))/span;
        float wire=rear*trace*(1.-smoothstep(.09,.24,span))*step(.7,Kind.y)*step(0.,Facing);
        float3 reflectance=sky*(.18+.82*Depth)*lerp(.58,1.,Kind.y);
        reflectance*=1.-.62*film*(1.-Depth);
        // Laminated skins can have two overlapping optical surfaces. At
        // blackout their opposite normals must show the same sky response.
        float laminate=(1.-step(.9,Kind.y))*smoothstep(.86,1.,film)*(1.-Inside);
        float3 darkSky=float3(.024,.041,.067)*(.74+.38*saturate(V.z));
        reflectance=lerp(reflectance,darkSky,laminate);
        // Keep the driver's view clear and match reflected daylight to
        // the outside sky. Do not light the far pane through the cabin.
        float outside=(1.-Inside)*step(0.,Facing)*step(.38,Kind.y);
        float light=saturate(Panel.g);
        reflectance*=lerp(.108,1.,light);
        // Glints below a pixel otherwise flash like a field of white dots.
        // Filter on the unwarped footprint, independent of the droplet seed.
        float resolved=1.-smoothstep(.14,.60,footprint);
        float wet=outside*lerp(1.,resolved,step(.7,Kind.y))*Beads.z;
        reflectance*=1.+.70*wet;
        reflectance+=float3(.54,.69,.86)*max(0.,wet)*(.022+.34*light);
        return dye+lerp(reflectance,.01*reflectance,Inside*step(.7,Kind.y))+wire*float3(.21,.094,.045);
    """,-183,Depth=angle,Kind=layer,World=pos,Body=body,Nrm=normal,V=eye,Tint=film,Inside=inside,
                       Facing=facing,Beads=beads,Panel=rain))
    finish()

if 'Studio' in TASK:
    studio()
if 'Glass' in TASK:
    glazing()
if 'Cars' in TASK or 'Cabin' in TASK:
    coach()
if 'Cars' in TASK:
    glazing()

if 'Strata' in TASK:
    import_textures([SOURCE/'T_Strata_N.png',SOURCE/'T_Strata_ORM.png'])
if 'Outcrop' in TASK:
    import_textures([SOURCE/('T_'+surface+'_'+suffix+'.png') for surface in ('Flint','RockBed')
                     for suffix in ('ORM','N')])
if 'Cover' in TASK:
    import sys
    sys.path.insert(0,str(ROOT/'Tools'/'scenery'))
    import field_material
    field_material.plant(globals())
if 'Crag' in TASK:
    crag()
if 'Bank' in TASK or 'Hardscape' in TASK:
    soil_cut()
if 'Rind' in TASK:
    import_textures([SOURCE/'T_Rind_N.png',SOURCE/'T_Rind_ORM.png'])
if 'Botany' in TASK:
    import_textures([SOURCE/'T_Botany.png',SOURCE/'T_Botany_N.png'])
if 'Crowns' in TASK:
    import_textures([SOURCE/'T_Crowns.png'])
if 'Meadow' in TASK:
    import_textures([SOURCE/'T_Meadow.png'])
if 'Meadow' in TASK or 'Wind' in TASK or 'MeadowCoverage' in TASK:
    foliage('Meadow',True)
if 'Wind' in TASK:
    wind_cloth()
if 'Crowns' in TASK or 'Wind' in TASK or 'CrownCoverage' in TASK:
    foliage('Crown',True)
if 'Plants' in TASK or 'Wind' in TASK or 'Trunks' in TASK:
    wood()
if 'Plants' in TASK or 'Wind' in TASK or 'BranchCoverage' in TASK:
    foliage('Branches',True)
if 'Plants' in TASK or 'Wind' in TASK or 'GroundCover' in TASK:
    foliage('Leaves')
if 'Textures' in TASK:
    import_textures(sorted([p for p in SOURCE.glob('T_*.png') if p.stem.endswith(('_N','_ORM'))]))
if 'Rooms' in TASK:
    import_textures([SOURCE/'T_Recess.png',SOURCE/'T_Furniture.png'])
if 'Window' in TASK or 'Cladding' in TASK:
    import sys
    sys.path.insert(0,str(ROOT/'Tools'/'scenery'))
    import facades
    if 'Cladding' in TASK:
        facades.cladding(globals())
    if 'Window' in TASK:
        facades.panes(globals())
if 'Signals' in TASK:
    signals()
if 'Thatch' in TASK:
    thatch()
if 'Masonry' in TASK:
    masonry()
if 'LandMargin' in TASK or 'Terrain' in TASK:
    import sys
    sys.path.insert(0,str(ROOT/'Tools'/'scenery'))
    import uplands
    uplands.install(globals(),True)
if 'Landscape' in TASK:
    pavement('Land','Loam',559)
if 'Uplands' in TASK:
    pavement('Land','Loam',559)
    pavement('Stone','Grain',336)
if 'Asphalt' in TASK or 'Terrain' in TASK:
    pavement('Road','Aggregate',251)
if 'Terrain' in TASK:
    pavement('Land','Loam',559)
    pavement('Stone','Grain',336)
u.log('RIVWAY MATERIALS PASS')
