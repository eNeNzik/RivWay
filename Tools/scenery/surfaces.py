"""Create the reusable RivWay materials, using the UE Python commandlet.
RIVWAY_TASK contains space-separated groups to regenerate. To update a
shader only, omit Textures. All material sources are here, including HLSL.
"""
from pathlib import Path
import os
import unreal as u

ROOT = Path(os.environ.get('RIVWAY_ASSETS',Path(__file__).resolve().parents[2]))
SOURCE = ROOT / 'Saved/Scenery/Textures'
TASK = os.environ.get('RIVWAY_TASK', 'Textures Masonry Terrain').split()
DEST = '/Game/World/Surfaces'
lib = u.MaterialEditingLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
assets = u.EditorAssetLibrary
mp = u.MaterialProperty

def configure(obj, **kwargs):
    for key,value in kwargs.items():
        obj.set_editor_property(key,value)
    return obj

def import_textures(files):
    assert files
    tasks = [configure(u.AssetImportTask(),filename=str(p),destination_name=p.stem,
                       destination_path=DEST,save=False,automated=True,replace_existing=True,
                       replace_existing_settings=True) for p in files]
    tools.import_asset_tasks(tasks)
    for p in files:
        t = u.load_asset(DEST+'/'+p.stem)
        assert t,p
        if p.stem.endswith('_N'):
            configure(t,srgb=False,compression_settings=u.TextureCompressionSettings.TC_NORMALMAP,
                      lod_group=u.TextureGroup.TEXTUREGROUP_WORLD_NORMAL_MAP)
        elif p.stem.endswith('_ORM'):
            configure(t,srgb=False,compression_settings=u.TextureCompressionSettings.TC_MASKS)
        else:
            configure(t,srgb=True,compression_settings=u.TextureCompressionSettings.TC_DEFAULT)
        assert assets.save_loaded_asset(t,False)
        u.log('RIV TEXTURE '+p.stem)

def material(name, instanced=True, two_sided=False):
    global mat
    full = DEST+'/M_'+name
    if assets.does_asset_exist(full):
        mat = u.load_asset(full)
        lib.delete_all_material_expressions(mat)
    else:
        mat = tools.create_asset('M_'+name,DEST,u.Material,u.MaterialFactoryNew())
    configure(mat,two_sided=two_sided)
    if instanced:
        lib.set_base_material_usage(mat,u.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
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

def sample(short,coords,y,x=-920):
    texture = u.load_asset(DEST+'/T_'+short)
    assert texture,short
    mode = 'NORMAL' if short.endswith('_N') else 'MASKS' if short.endswith('_ORM') else 'COLOR'
    tex = node('TextureSample',x,y,texture=texture,sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+mode))
    input_pin(coords,tex,'UVs')
    return tex

def output(prop,source,pin=''):
    assert lib.connect_material_property(source,pin,getattr(mp,'MP_'+prop)),prop

def finish():
    assert assets.save_loaded_asset(mat,False)
    u.log('RIV MATERIAL '+mat.get_name())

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
        return Glow.x*Tint+pow(1-Props.x,4.)*bounce;
    """,105,Glow=emissive,Tint=base,Props=finishmap,
                  EyeVec=node('CameraVectorWS',-1240,280),Nrm=node('PixelNormalWS',-1240,405)))
    output('NORMAL',custom('Grain strength','return normalize(float3(Micro.xy*P.x*1.65,Micro.z));',
                           440,Micro=micro,P=finishmap))
    finish()

def pavement(name,map_name,tile):
    material(name,instanced=True,two_sided=True)
    world = node('WorldPosition',-1900,-1160)
    projection='World.xy' if name=='Road' else '(World.xy+World.zz*float2(.373,.615))'
    coords = custom('Continuous world tiling','return '+projection+'/'+str(float(tile))+';',-1120,2,x=-1340,World=world)
    normal = sample(map_name+'_N',coords,424)
    orm = sample(map_name+'_ORM',coords,-405)
    macro = custom('Break the grid',"""
        float2 p=World.xy*.00051;
        return p*float2(.81,.94)+p.yx*float2(-.34,.34)+.031*sin(p*.71);
    """,-839,2,x=-1340,World=world)
    detail = sample(map_name+'_ORM',macro,-860)
    tint = colour('Color',(.11,.14,.16,1),-520)
    if name=='Land':
        tint = custom('Blend the biome palette at the grid vertices',
                      'return pow(saturate(Palette),2.2)*.83;',-553,x=-934,
                      Palette=node('VertexColor',-1480,-574))
    if name=='Road':
        channels = uv(0,148)
        stripe = custom('Rubber polish in paired wheel paths',"""
            float d=abs(RoadUV.x);
            float axle=abs(frac(d*.25)-.5);
            float wheel=1.-smoothstep(.013,.073,abs(axle-.195));
            float patches=smoothstep(.20,.54,Tar.b);
            return smoothstep(.1,1.,d)*wheel*patches;
        """,0,1,x=-810,RoadUV=channels,Tar=detail)
        output('BASE_COLOR',custom('Dry aggregate and worn tracks',"""
            float value=.93+.84*(Grit.b-.49)+.85*(Tar.b-.5)-Polish*.11;
            return C*max(.16,value);
        """,-748,C=tint,Grit=orm,Tar=detail,Polish=stripe))
        output('ROUGHNESS',custom('Asphalt and tyre tracks',"""
            return clamp(.75*Grit.g+.32*(Tar.b-.48)-Polish*.17,.24,.95);
        """,-412,1,Grit=orm,Tar=detail,Polish=stripe))
    else:
        # Two vertical projections plus the soil's XY projection.
        # World space keeps the layering continuous across landscape tiles.
        sx=custom('North strata',"""
            float2 u=float2(Position.x,Position.z+.177*Position.x-.084*Position.y);
            return u/2170.+.015*sin(u*.00089);
        """,-1446,2,x=-1290,Position=world)
        sy=custom('East strata',"""
            float2 u=float2(Position.y,Position.z+.177*Position.x-.084*Position.y);
            return u/2170.+.015*sin(u*.00089);
        """,-1670,2,x=-1290,Position=world)
        north=sample('Strata_ORM',sx,-1455)
        east=sample('Strata_ORM',sy,-1715)
        face=custom('Pick the facing of the mountain',"""
            float3 weights=abs(Normals);
            float slope=smoothstep(.18,.846,1.-weights.z);
            float2 nx=weights.xy*weights.xy;
            float3 ledge=lerp(A,B,nx.x/max(.001,nx.x+nx.y));
            float3 local=lerp(Grain,ledge,slope);
            local.b+=(ledge.b-.48)*.44*slope;
            return local;
        """,-1250,x=-685,A=north,B=east,Grain=orm,Normals=node('PixelNormalWS',-1024,-1111))
        output('BASE_COLOR',custom('Weather and soil variation',"""
            float3 p=World*.01;
            float vein=sin(dot(p,float3(.042,.011,.29))+.81*sin(p.x*.08)+2.4*Grain.b);
            float erosion=sin(p.y*.023+p.x*.029+sin(p.z*.091)+2.71*Coarse.b);
            float d=Coarse.b-.49;
            float slope=smoothstep(.18,.85,1.-abs(Normals.z));
            float t=1.+d*1.34+(Grain.b-.5)*1.34+.119*erosion+.101*slope*vein;
            float3 soil=C*float3(1.+d*.22,1.,1.-d*.23);
            float3 igneous=lerp(soil,dot(soil,float3(.32,.41,.27))*float3(.93,.963,1.024),
                                  .644*saturate((soil.g-soil.r)*42)*slope);
            return igneous*clamp(t,.216,1.92);
        """,-855,C=tint,Coarse=detail,Grain=face,World=world,Normals=node('PixelNormalWS',-940,-176)))
        output('ROUGHNESS',custom('Rock and soil roughness','return Layer.g;',-452,1,Layer=face))
    if name=='Road':
        output('AMBIENT_OCCLUSION',orm,'R')
    else:
        output('AMBIENT_OCCLUSION',custom('Bank shadows','return Layer.r;',-183,1,Layer=face))
    output('NORMAL',normal)
    finish()

def foliage(name,sprays=False):
    material(name,instanced=True,two_sided=True)
    configure(mat,shading_model=u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE,
              dithered_lod_transition=True)
    vertex = node('VertexColor',-1520,-912)
    coordinates = uv(0,-515)
    if sprays:
        configure(mat,blend_mode=u.BlendMode.BLEND_MASKED,opacity_mask_clip_value=.35 if name=='Branches' else .278)
        sprig=sample('Crowns' if name=='Crown' else 'Botany',coordinates,-528)
        output('OPACITY_MASK',sprig,'A')
        tint=custom('Tints across the crown',"""
            float3 hue=lerp(float3(.866,.914,1.04),float3(1.149,1.073,.838),Variation);
            return hue*Leaves*pow(saturate(Pigment),1.72);
        """,-773,Leaves=sprig,Pigment=vertex,Variation=node('PerInstanceRandom',-1072,-1182))
    else:
        tint=custom('Grass, petal or stamen','return pow(saturate(Pigment),2.2);',-773,Pigment=vertex)
    output('BASE_COLOR',tint)
    output('SUBSURFACE_COLOR',custom('Transmission through chlorophyll',"""
        return saturate(Pigment*float3(1.15,1.23,.86)*(.69+.47*Flex));
    """,-410,Pigment=tint,Flex=(vertex,'A')))
    output('ROUGHNESS',scalar('Roughness',.688,-281))
    output('AMBIENT_OCCLUSION',custom('Dense leaf bases','return saturate(Ambient.y);',
                                      -180,1,Ambient=uv(2,-125)))
    output('EMISSIVE_COLOR',custom('Leaf edges',"""
        float f=pow(1.-saturate(abs(dot(Nrm,Look))),3.);
        return Pigment*(.044+.134*f);
    """,58,Pigment=tint,Look=node('CameraVectorWS',-1020,227),Nrm=node('PixelNormalWS',-1010,38)))
    finish()

def wood():
    material('Bark')
    st = uv(0,-810)
    bark = uv(1,-121)
    grain=sample('Grain_ORM',st,-587)
    wave=custom('Splinter direction',"""
        return float2(Tex.x*3.65+.095*sin(Tex.y*8.+Tex.x*.41),Tex.y*.53);
    """,-1037,2,x=-1213,Tex=st)
    moss=sample('Loam_ORM',wave,-937)
    normals=sample('Grain_N',wave,257)
    output('BASE_COLOR',custom('Bark fibre and lichen',"""
        float relief=clamp(.87+(Maps.b-.5)*1.32+(Detail.b-.43)*1.38,.21,1.95);
        return pow(saturate(ColorIn),2.2)*relief;
    """,-727,ColorIn=node('VertexColor',-1512,-1236),Maps=grain,Detail=moss))
    output('NORMAL',custom('Crevices','return normalize(float3(Fibre.xy*2.7,Fibre.z));',
                           197,Fibre=normals))
    output('ROUGHNESS',custom('Rough cut','return saturate(P.x+Coat.g*.23-.09);',
                              -407,1,P=bark,Coat=grain))
    output('AMBIENT_OCCLUSION',custom('Trunk hollows','return saturate(Maps.r*AO.y);',
                                      -218,1,Maps=moss,AO=uv(2,23)))
    finish()

def crag():
    material('Crag')
    st=uv(0,-813)
    world=node('WorldPosition',-1630,-1225)
    horizontal=custom('Rock bedding',"""
        return Tex*float2(.357,.478)+.017*sin(Tex*.661);
    """,-1370,2,x=-1205,Tex=st)
    fault=sample('Strata_ORM',horizontal,-1304)
    fissure=sample('Loam_ORM',st,-610)
    close=custom('Fine mineral scale','return TC*5.23;',-987,2,x=-1225,TC=st)
    mineral=sample('Grain_ORM',close,-983)
    n1=sample('Loam_N',st,244)
    n2=sample('Grain_N',close,512)
    n3=sample('Strata_N',horizontal,728)
    output('BASE_COLOR',custom('Sedimentary beds and veins',"""
        float3 p=Pos*.01;
        float z=p.z+.093*p.x+.059*p.y+.21*sin(dot(p.xy,float2(.83,.62)))+.075*Fleck.b;
        float seams=pow(saturate(.5+.5*sin(z*8.16+2.13*sin(z*.43))),8.);
        float value=.958+(Relief.b-.47)*.731+(Fleck.b-.478)*.604-.16*seams+.047*sin(z*1.72);
        value+=(Fissure.b-.47)*1.628;
        return pow(saturate(ColorIn),2.2)*clamp(value,.181,1.88);
    """,-794,ColorIn=node('VertexColor',-1074,-1548),Pos=world,Fleck=mineral,Relief=fissure,Fissure=fault))
    output('ROUGHNESS',custom('Chipped rock','return clamp(M.g+P.g*.19-.13,.51,.94);',
                              -461,1,M=fissure,P=mineral))
    output('NORMAL',custom('Layered relief',
                           'return normalize(float3(Coarse.xy+Fine.xy+Bed.xy*2.16,Coarse.z*Fine.z*Bed.z));',
                           215,Coarse=n1,Fine=n2,Bed=n3))
    output('AMBIENT_OCCLUSION',custom('Creases','return A.r*B.r*C.r;',-176,1,A=mineral,B=fissure,C=fault))
    finish()

def studio():
    # Directional wet edge highlights keep the equipment behind the car
    # legible at the same exposure as the backlit glazing.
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
        float3 r=reflect(-V,Nrm);
        float rim=pow(1.-saturate(abs(dot(Nrm,V))),3.);
        float window=pow(saturate(dot(r,normalize(float3(-.69,.31,.21)))),11.);
        float sheen=pow(1.-Props.x,1.7)*(rim*.28+window*.63);
        float pool=.59+.41*cos(loc.x*1.51+.48*loc.y);
        float l=.082+.105*saturate(dot(Nrm,normalize(float3(-.17,-.19,1.))));
        float groundAO=.213+.787*smoothstep(.025,.721,loc.z);
        float3 tint=lerp(float3(.61,.807,1.),float3(1.,.732,.51),pool);
        float haze=pow(saturate(1.-length(loc.xy-float2(-11.,1.))*.119),2.8);
        return c*Aux.x+float3(.051,.039,.027)*haze + tint*groundAO*
            ((c*l+sheen*lerp(.244,c,Props.y))*(.22+.61*pool)*(.51+Grain.b));
    """,-117,Pigment=node('VertexColor',-1530,-705),Props=uv(1,-596),Aux=uv(2,389),
            V=eye,P=pos,Nrm=normal,Grain=maps))
    finish()

def coach():
    # Each metal, rubber and upholstery colour has its own baked finish.
    # Separate material slots are reserved for parts which change at runtime.
    material('Coach',instanced=False,two_sided=True)
    st=uv(0,-710)
    props=uv(1,-338)
    ao=uv(2,68)
    micro=sample('Grain_N',st,557)
    normal=node('PixelNormalWS',-1426,244)
    to_eye=node('CameraVectorWS',-1413,387)
    position=node('WorldPosition',-1541,854)
    granules=sample('Grain_ORM',st,-922)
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
            float2 v=float2(ST.x+ST.y,ST.x-ST.y)*69.;
            float wave=cos(6.28318*v.x)*cos(6.28318*v.y);
            float over=frac((floor(v.x)+2*floor(v.y))*.25)<.5?1.:-1.;
            float sheen=.228*over+.153*wave;
            return 1.+sheen*(1.-saturate(length(fwidth(v))-.18));
        }
        return 1.+(Grain.b-.48)*saturate(P.x*1.4-.31)*.48;
    """,-1022,1,x=-691,Select=ao,ST=st,P=props,Grain=granules)
    base=custom('Body hardware and upholstery',"""
        return pow(saturate(Pigment),2.2)*Pattern;
    """,-736,Pigment=node('VertexColor',-1530,-1307),Pattern=pattern)
    output('BASE_COLOR',base)
    output('AMBIENT_OCCLUSION',custom('Occluded slots','return AO.y;',-149,1,AO=ao))
    output('METALLIC',custom('Finish','return P.y;',-526,1,P=props))
    output('ROUGHNESS',custom('Micro finish',"""
        return clamp(P.x*(1.+.19*(Fibre.g-.49)+.216*(Weave-1.)),.066,.997);
    """,-357,1,P=props,Fibre=granules,Weave=pattern))
    output('NORMAL',custom('Micro grain',"""
        return normalize(float3(Fibre.xy*smoothstep(.26,.79,P.x)*.36,Fibre.z));
    """,442,Fibre=micro,P=props))
    output('EMISSIVE_COLOR',custom('Ambient bounce, instruments and metal edges',"""
        float3 r=reflect(-EyeVec,Nrm);
        float rim=pow(1.-saturate(abs(dot(Nrm,EyeVec))),4.);
        float3 light=Tint*max(0.,Aux.x);
        float3 sheen=lerp(.017,Tint,P.y);
        float polish=pow(1.-P.x,2.);
        if(Pos.z<140000.) {
            float3 sky=float3(.51,.687,.897)*smoothstep(-.19,.28,r.z);
            float3 spec=sky*(sheen*.38+rim*.214)*polish;
            return light+Aux.y*(spec+Tint*.023);
        }
        // Long softbox reflections reveal tyre contours, spokes, seams
        // and the piano black finish of the instrument surrounds.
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
        return light+contact*Aux.y*(diffuse*Tint+sky*polish*(sheen+.311*rim));
    """,136,Tint=base,Aux=ao,EyeVec=to_eye,Nrm=normal,Pos=position,P=props))
    finish()

def glazing():
    material('Glazing',instanced=False,two_sided=True)
    configure(mat,blend_mode=u.BlendMode.BLEND_TRANSLUCENT,
              shading_model=u.MaterialShadingModel.MSM_UNLIT)
    normal=node('PixelNormalWS',-1408,-281)
    eye=node('CameraVectorWS',-1431,-123)
    pos=node('WorldPosition',-1463,32)
    layer=uv(2,275)
    flecks=sample('Grain_ORM',uv(0,412),455)
    angle=custom('Dielectric reflectivity',"""
        float c=saturate(abs(dot(Nrm,V)));
        return .039+.961*pow(1.-c,5.);
    """,-345,1,x=-912,Nrm=normal,V=eye)
    output('OPACITY',custom('Tint and anti-glare coating',"""
        return min(.92,.011+.319*Kind.y+Fres*(.28+.59*Kind.y));
    """,84,1,Fres=angle,Kind=layer))
    output('EMISSIVE_COLOR',custom('Reflection on bent automotive glass',"""
        float3 r=reflect(-V,Nrm);
        float3 refl=lerp(float3(.049,.063,.083),float3(.454,.662,.86),smoothstep(-.129,.27,r.z));
        if(Pos.z>140000.) {
            float3 p=Pos*.01-float3(0,0,1500);
            float3 d=(sign(r)*float3(14.,12.,9.)-p)*sign(r)/max(.0001,abs(r));
            float3 q=p+r*max(0.,min(d.x,min(d.y,d.z)));
            float u=lerp(q.x,q.y,step(d.x,d.y));
            float windows=smoothstep(1.936,2.098,q.z)*(1.-smoothstep(4.412,4.633,q.z));
            windows*=.14+.86*smoothstep(.014,.068,abs(frac(u*.94)-.5));
            windows*=.59+.41*smoothstep(.035,.124,abs(frac(q.z*1.84)-.5));
            float panel=(1.-smoothstep(.52,.76,abs(abs(q.y)-3.5)))*smoothstep(8.88,8.98,q.z);
            panel*=smoothstep(.018,.07,abs(frac(q.x*.3)-.5));
            float3 key=normalize(float3(-.951,-.143,.679));
            float hot=smoothstep(.86,.997,dot(key,r));
            float dirt=saturate(.43+2.28*(Speck.b-.492));
            float sheet=smoothstep(.127,.249,r.z)*(1.-smoothstep(.58,.84,r.z));
            float sun=pow(saturate(.881*(-r.x)+.341*r.y+.26*r.z),6.);
            refl=(windows*(.429+.61*sun)+hot*1.86+sun*sheet*1.644)
                    *float3(1.,.719,.442)*(.667+.713*dirt)+.043;
            refl+=panel*float3(.823,.921,1.)+.294*sheet*float3(.42,.531,.648);
        } else {
            float mask=sin(r.x*56.+r.y*121.)*.036+sin(r.x*28.-r.y*68.)*.059;
            float band=smoothstep(.009,.068,r.z+mask)*(1.-smoothstep(.13,.31,r.z+mask));
            refl*=1.-.52*band;
        }
        return float3(.011,.024,.037)*Kind.y+refl*(.28+.861*Fres)*(.492+.633*Kind.y);
    """,-183,Fres=angle,Pos=pos,Nrm=normal,V=eye,Kind=layer,Speck=flecks))
    finish()

def cloudscape():
    material('Cloudscape',False,True)
    configure(mat,is_sky=True,shading_model=u.MaterialShadingModel.MSM_UNLIT)
    clock=node('Time',-2180,60)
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
    deck=sample('Sky_ORM',layer,-565)
    wisps=sample('Sky_ORM',fine,-265)
    output('EMISSIVE_COLOR',custom('Slant light and optical thickness',"""
        float3 ray=-V;
        float height=saturate(ray.z);
        float facing=saturate(dot(ray,Sun));
        float horizon=pow(1.-height,4.1);
        float3 zenith=float3(.065,.248,.55);
        float3 sea=float3(.736,.843,.921);
        float3 dome=lerp(zenith,sea,horizon)+min(.79,SkyTint)*float3(.21,.385,.57);
        float dazzle=pow(facing,41.);
        dome+=float3(1.,.733,.437)*(.219*pow(facing,4.)+.71*dazzle);
        float veil=Thin.b*(.05+.252*Thin.g)*smoothstep(.056,.34,height);
        dome=lerp(dome,float3(1.32,1.42,1.53),veil);
        float mask=saturate(Bank.r*.962+.124*Thin.r-.028)*smoothstep(.007,.162,height);
        float3 shade=lerp(float3(.355,.466,.617),float3(2.32,2.26,2.11),pow(Bank.g,1.54));
        float edge=1.-smoothstep(.12,.81,Bank.r);
        shade+=float3(1.,.791,.642)*dazzle*(.62+1.64*edge);
        float3 sky=lerp(dome,shade,mask);
        float disk=1.-smoothstep(.0038,.0079,length(ray-Sun));
        sky+=float3(1.,.84,.63)*(1.-.943*mask)*(disk*31.+pow(facing,521.)*2.65);
        return sky;
    """,-182,V=view,Sun=light,SkyTint=sky,Bank=deck,Thin=wisps))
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
    # 0 = ocean, 1 = alpine lake, 2 = river, following the local grade.
    mode=scalar('Body',0,-1284)
    uv0=custom('Long wind waves',"""
        float2 d=Kind>1.5 ? float2(.022,.070) : float2(.021,-.011);
        return P.xy*(Kind<.5 ? .000377 : .000627)+d*Seconds;
    """,-473,2,x=-2010,P=world,Kind=mode,Seconds=clock)
    uv1=custom('Ruffled crosswind',"""
        float2 q=World.xy*.001117;
        return float2(.79*q.x-.613*q.y,.613*q.x+.79*q.y)+Seconds*float2(-.022,.035);
    """,-215,2,x=-2010,World=world,Seconds=clock)
    long=sample('Swell_N',uv0,-449,x=-1570)
    short=sample('Swell_N',uv1,-180,x=-1570)
    orm=sample('Swell_ORM',uv0,-730,x=-1570)
    slope=custom('Directional wave slopes',"""
        float2 n=A.xy+.625*float2(.79*B.x+.613*B.y,-.613*B.x+.79*B.y);
        return n*(Kind<.5 ? .99 : Kind<1.5 ? .51 : .83);
    """,-276,2,x=-1030,A=long,B=short,Kind=mode)
    output('NORMAL',custom('Water surface','return normalize(float3(Wave,1.));',-467,Wave=slope))
    output('ROUGHNESS',custom('Glint strength','return clamp(MapIn.g*1.28,.123,.29);',
                               -632,1,MapIn=orm))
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
    bed=custom('Shallows, scattered light and foam',"""
        float h=max(0.,Below.x);
        float lake=smoothstep(.1,.95,Kind);
        float river=smoothstep(1.05,1.93,Kind);
        float3 deep=lerp(float3(.008,.064,.125),float3(.011,.111,.141),lake);
        float3 bank=lerp(float3(.073,.359,.334),float3(.095,.33,.251),river);
        float shoal=exp(-h*.173);
        float3 water=lerp(deep,bank,shoal);
        float narrow=1.-smoothstep(.13,1.54,h+.29*Wave.y);
        float surf=saturate(narrow*(.224+.72*B.b+.87*A.b)+
                         river*smoothstep(.183,.314,abs(Wave.y)));
        return lerp(water,float3(.74,.86,.83),surf);
    """,-941,Below=depth,A=c1,B=c2,Wave=slope,Kind=mode)
    output('BASE_COLOR',bed)
    distort=custom('Displace the reflected ray',"""
        return float2(Wave.x*.032,Wave.y*.081)*(1.-.716*saturate(V.z));
    """,658,2,x=-1760,Wave=slope,V=eye)
    reflection=mirror.projected(mat,world,distort,-880,759)
    output('EMISSIVE_COLOR',custom('Fresnel reflection and moving caustics',"""
        float3 normalWS=normalize(float3(Wave,1.));
        float grazing=pow(1.-saturate(dot(normalWS,V)),4.);
        float reflectance=.074+.687*grazing;
        float3 offView=lerp(float3(.09,.194,.245),float3(.519,.725,.89),grazing);
        float3 sheen=lerp(offView,min(3.,ViewMap.rgb),ViewMap.a);
        float focus=max(A.b*B.b*3.96,(A.b+B.b)*.41);
        float amount=exp(-.25*max(0.,FloorDepth.x))*(1.-grazing);
        return sheen*reflectance+float3(.236,.521,.363)*(focus*amount);
    """,85,FloorDepth=depth,V=eye,A=c1,B=c2,Wave=slope,ViewMap=reflection))
    finish()

if 'Clouds' in TASK:
    import_textures([SOURCE/'T_Sky_ORM.png'])
if 'Sky' in TASK:
    cloudscape()
if 'Water' in TASK:
    waterways()

if 'Studio' in TASK:
    studio()
if 'Glass' in TASK:
    glazing()
if 'Cars' in TASK:
    coach()
    glazing()

if 'Strata' in TASK:
    import_textures([SOURCE/'T_Strata_N.png',SOURCE/'T_Strata_ORM.png'])
if 'Crag' in TASK:
    crag()
if 'Botany' in TASK:
    import_textures([SOURCE/'T_Botany.png'])
if 'Crowns' in TASK:
    import_textures([SOURCE/'T_Crowns.png'])
    foliage('Crown',True)
if 'Plants' in TASK:
    wood()
    foliage('Branches',True)
    foliage('Leaves')
if 'Textures' in TASK:
    import_textures(sorted([p for p in SOURCE.glob('T_*.png') if p.stem.endswith(('_N','_ORM'))]))
if 'Masonry' in TASK:
    masonry()
if 'Terrain' in TASK:
    pavement('Road','Aggregate',435)
    pavement('Land','Loam',559)
    pavement('Stone','Grain',336)
u.log('RIVWAY MATERIALS PASS')
