"""Slope and drainage driven materials for the adaptive highland survey.
The sources are CC0 photogrammetry from Poly Haven (see polyhaven.json).
Large scale projections use metre coordinates. Each channel shares UVs
with its companion maps so that light follows the actual fractures.
"""
from collections import namedtuple

Layer=namedtuple('Layer','colour normal orm')

def projections(api,normal):
    """Bind all three channels of a scan to the same metre-space field.

    Vertical faces can omit the overhead lookup when they will be blended
    into an independent topsoil layer according to the surface normal.
    """
    custom=api['custom']
    sample=api['sample']
    weights=custom('Mutually perpendicular bedding planes',"""
        float3 n=abs(normalize(N));
        float3 w=pow(n,3.62);
        return w/max(.001,dot(w,float3(1.,1.,1.)));
    """,730,x=-4389,N=normal)
    exposed=custom('Exposed faces',"""
        float2 n=N.xy*N.xy;
        return n/max(.002,n.x+n.y);
    """,1054,2,x=-4373,N=normal)
    def layer(key,pair,dist,y,position):
        t=custom(key+' '+pair+' '+str(dist)+' m',f'return float2(P.{pair})/{float(dist)};',
                 y,2,x=-3419,P=position)
        return Layer(*(sample('Haven_'+key+'_'+tag,t,y+244*i,x=-2971)
                       for i,tag in enumerate(('Base','N','ORM'))))
    def project(key,p,metres,y,top=True):
        a=layer(key,'yz',metres,y,p)
        b=layer(key,'xz',metres,y+811,p)
        if top:
            c=layer(key,'xy',metres,y+1622,p)
            def mix(desc,h,x,q,z,is_slope=False):
                code='return '+('float3(0.,A.x,A.y)*W.x+float3(B.x,0.,B.y)*W.y+float3(C.xy,0.)*W.z;' if is_slope
                               else 'A*W.x+B*W.y+C*W.z;')
                return custom(desc,code,y+h,x=-2161,A=x,B=q,C=z,W=weights)
            return Layer(mix(key+' albedo',551,a.colour,b.colour,c.colour),
                         mix(key+' grain',910,a.normal,b.normal,c.normal,True),
                         mix(key+' pores',1264,a.orm,b.orm,c.orm))
        return Layer(custom(key+' mottling','return A*W.x+B*W.y;',y+539,x=-2105,A=a.colour,B=b.colour,W=exposed),
                     custom(key+' seams','return float3(0.,A.x,A.y)*W.x+float3(B.x,0.,B.y)*W.y;',
                            y+799,x=-2105,A=a.normal,B=b.normal,W=exposed),
                     custom(key+' patina','return A*W.x+B*W.y;',y+1102,x=-2105,A=a.orm,B=b.orm,W=exposed))
    return layer,project


def install(api,verge_mesh=False):
    material=api['material']
    node=api['node']
    custom=api['custom']
    ports={}
    output=ports.__setitem__ if verge_mesh else api['output']
    mat=material('LandMargin' if verge_mesh else 'Land',instanced=False,two_sided=True)
    api['configure'](mat,tangent_space_normal=False)
    world=node('WorldPosition',-5100,-1035)
    position=custom('Terrain in metres','return Surface*.01;',-1039,x=-4670,Surface=world)
    vertex=node('VertexColor',-4938,-497)
    normal=node('VertexInterpolator',-4512,227)
    api['input_pin'](node('VertexNormalWS',-4990,267),normal,'')
    erosion=api['uv'](0,2402)
    tints=custom('Terrain palette',"""
        float3 c=pow(saturate(Tint),2.2);
        float3 soil=lerp(float3(.023,.032,.017),float3(.014,.012,.011),smoothstep(.061,.292,c.r));
        return c*.913+soil;
    """,-386,x=-4493,Tint=vertex)
    layer,project=projections(api,normal)
    # Large displacements are low frequency. The small, sharp layers have
    # much less warp, preserving the proportions of the individual stones.
    folds=custom('Weathered folds',"""
        float3 s=P.yzx*float3(.0221,.0267,.0314);
        float3 v=P*.059+sin(s.zxy);
        return P+8.91*sin(s+sin(P.zxy*.0117))+
                 2.641*cos(v.zxy+cos(P*.091))+1.374*sin(P.yzx*.121+v);
    """,-3021,x=-3970,P=position)
    bed=custom('Gently dipping beds',"""
        // Layering remains continuous across the ridgeline. Vary the dip
        // over several metres and rotate the two upright projections so
        // the same bright crevice cannot trace a ladder up a mountainside.
        float3 buckling=sin(P.yzx*.036+1.729*sin(P.zxy*.018+P*.013));
        float3 shift=sin(P.zxy*.074+P*.039+1.44*buckling);
        float3 v=P+5.271*buckling+1.641*shift+.694*sin(P.yzx*.19+P.zxy*.023);
        return float3(v.x+.281*v.z,v.y-.414*v.z,v.z+.237*v.x-.163*v.y)+.372*sin(P.zxy*.31);
    """,-947,x=-3917,P=position)
    scree=custom('Pattern of fallen slabs',"""
        float2 v=float2(.859*P.x+.512*P.y,.859*P.y-.512*P.x);
        float2 bend=sin(v*.0186+cos(v.yx*.033));
        return float3(v+P.zz*float2(.372,.246)+8.643*bend+
                      1.731*sin(.09*v+1.912*bend.yx),P.z);
    """,1803,x=-4141,P=position)
    verge=custom('Grass and shingle',"""
        // Two rotations at different scales hide both the axis of the
        // fine soil scan and its repeat interval on a distant plateau.
        float2 p=float2(.824*P.x-.567*P.y,.567*P.x+.824*P.y)+P.zz*float2(.137,.252);
        float2 drift=sin(p.yx*.0257+1.617*sin(.0138*p));
        float2 offset=sin(p*.079+.933*drift.yx+sin(.026*p.yx));
        float2 v=p+11.7*drift+2.45*offset;
        v+=.346*sin(p.yx*.517+sin(.172*p));
        return float3(v+.074*sin(.921*v),P.z);
    """,2472,x=-4163,P=position)
    shell=custom('Wind-dried surface',"""
        float2 v=float2(.925*P.x+.38*P.y,.925*P.y-.38*P.x);
        return float3(v+P.zz*float2(-.143,.317)+.098*sin(1.62*v.yx),P.z);
    """,3341,x=-4139,P=position)
    rock=project('Clifftop',folds,83.172,-4404)
    quartz=project('Marble',bed,21.67,-1847,False)
    slabs=layer('BrokenRock','xy',91.79,-169,scree)
    gravel=layer('Hillside','xy',15.531,829,verge)
    # Mix a second continuous projection of the same scan in when the
    # first one is too small to resolve. An unvarying mip of the whole
    # scan would erase all the grasses and pebbles from open countryside.
    hummocks=layer('Hillside','xy',63.127,4191,scree)
    far=custom('Blend two spatial frequencies without a visible ring',"""
        float d=length(Camera*.01-P);
        float a=.56+.221*sin(.043*P.y+sin(P.x*.12))+.171*sin(P.x*.077+P.z*.036);
        return .048+.882*smoothstep(47.,323.,d*(.82+.35*a))+.06*a;
    """,4169,1,x=-2314,P=position,Camera=node('CameraPositionWS',-2831,3941))
    pasture=Layer(*[custom('Soil at two scales '+channel,
                       f'return lerp(Nearby,lerp({centre},Wide,{contrast}),RangeWeight);',
                       3821+j*283,x=-1496,RangeWeight=far,Nearby=a,Wide=b)
                  for j,(channel,a,b,centre,contrast) in enumerate(zip(
                        ('colour','normal','roughness'),gravel,hummocks,
                        ('float3(.129,.131,.118)','float3(0.,0.,1.)','float3(.91,.74,.0)'),
                        ('.624','.49','.57')))])
    dry=layer('DryBed','xy',4.137,1840,shell)
    cover=layer('ForestFloor','xy',2.211,2812,verge)
    basin=custom('Exposed bedrock, alluvium, snow shelf and dryness',"""
        float3 up=normalize(N);
        float v=abs(up.z);
        float lowland=smoothstep(.456,.937,v);
        float g=dot(Big,float3(.332,.493,.175));
        float crack=saturate((.135-g)*5.68);
        // Protect pale stone and wheat. The local colour remains continuous
        // as ochre dunes give way to vegetated pasture and pale granite.
        float salt=smoothstep(.082,.269,C.r-C.g);
        float dry=smoothstep(.029,.244,C.r-C.g+.018*crack)*.84+.16*salt;
        float pools=smoothstep(.179,.788,Flow.x+.86*Flow.y+.268*crack);
        float crown=smoothstep(.069,.431,-Flow.y);
        float wave=.118*sin(P.y*.082+1.776*sin(P.x*.038))+
                    .107*sin(P.x*.054+P.z*.026+1.61*sin(P.y*.044));
        float tilted=clamp(1.-v+wave*.318,0.,1.);
        float edge=smoothstep(.036,.587,tilted+.145*crown+.126*crack-.051);
        float ribs=pow(saturate(.66*Slab.r+.29*Slab.g),.72);
        float exposed=smoothstep(.124,.541,tilted+.239*ribs+wave+.132*crack+.16*Flow.x);
        float height=P.z+75.*wave+39.*sin(P.x*.023+P.y*.011)+55.*pools;
        float snow=smoothstep(873.,1087.,height);
        float lip=.31+.206*snow+.561*max(Flow.y,0.)+.173*pools-.21*crown
                 -.117*dot(up,normalize(float3(-.573,.607,.55)))+.077*crack;
        float powder=snow*smoothstep(-.147,.131,lip-tilted-(g-.119)*.533);
        return float4(saturate(edge+.275*exposed),lowland*exposed,powder,dry);
    """,-913,4,x=-1452,N=normal,C=tints,Big=rock.colour,Slab=slabs.colour,Flow=erosion,P=position)
    import works_material
    canopy=api['canopy'](world)
    common=dict(Mix=basin,N=normal,Yard=works_material.survey(api,position))
    output('BASE_COLOR',custom('Turf, dry banks, moraine, cliff bands and meltwater',"""
        float cliff=Mix.x;
        float dry=Mix.w;
        float snowy=Mix.z;
        float3 faults=P.yzx*float3(.061,.039,.103)+1.52*sin(P*.027)+2.13*Big;
        float braid=dot(sin(faults),float3(.851,.624,.427));
        float bedLine=.532*sin(dot(P,float3(.0286,-.0473,.2283))+
                   1.31*braid+.067*sin(.261*P.y)+1.713*Big.b)+.437*sin(braid+.04*P.z);
        float patchWave=sin(dot(P,float3(.019,.016,.01))+sin(P.y*.0031));
        float moss=smoothstep(.008,.05,Big.g-Big.b);
        float3 luma=float3(.317,.486,.197);
        float lichen=clamp(dot(Big,luma)/.108,.206,2.967);
        float benches=clamp(dot(Slabs,luma)/.056,.261,2.569);
        float grains=clamp(dot(Turf,luma)/.126,.391,1.915);
        float chips=clamp(dot(Grit,luma)/.201,.323,2.172);
        float meadow=clamp(dot(Weeds,luma)/.225,.346,1.936);
        float band=clamp(dot(Quartz,luma)/.273,.332,1.812);
        float altitude=smoothstep(550.,940.,P.z);
        float water=smoothstep(.119,.653,Flow.x+.793*Flow.y);
        float ridge=smoothstep(.19,.67,Big.r+Big.g+Quartz.r*.46+.128*bedLine);
        float flake=smoothstep(.18,.642,Quartz.r*.598+Big.b+.143*ridge+.086*bedLine);
        float3 drySoil=lerp(float3(.146,.074,.037),float3(.37,.19,.091),grains*.637);
        float3 hillside=lerp(C,C*float3(1.073,1.035,.834),.51+.45*patchWave);
        float3 bedrock=lerp(hillside,hillside*.679+drySoil*.399,dry);
        float leaf=saturate((1.-dry)*(.183+.643*grains));
        bedrock*=clamp(lerp(chips,meadow,leaf)*.629+grains*.527-.116,.198,2.215);
        float3 gray=lerp(float3(.071,.078,.076),float3(.221,.218,.193),flake);
        gray=lerp(gray,gray*float3(.768,.874,.981),altitude*.92);
        float3 desert=lerp(float3(.287,.126,.067),float3(.413,.235,.146),.422+.322*bedLine+.209*flake);
        float3 rock=lerp(gray,desert,dry);
        float3 clean=rock*lerp(float3(.927,.914,.863),float3(1.14,1.087,1.032),flake);
        rock=lerp(clean,C*.663+rock*.497,moss*.641*(1.-altitude)*(1.-dry));
        rock*=clamp(.342+.731*lichen+.241*(band-1.)+.043*bedLine,.186,2.93);
        float3 outcrop=lerp(rock,bedrock*benches,.436*Mix.y);
        float3 material=lerp(bedrock,outcrop,saturate(cliff+.318*Mix.y));
        material*=clamp(1.-.286*water+.132*max(-Flow.y,0.)+.054*patchWave,.663,1.28);
        float snowBed=saturate(.344+.29*lichen+.279*dot(normalize(N),float3(-.57,.63,.54)));
        float3 snow=lerp(float3(.324,.421,.508),float3(.872,.921,.982),snowBed);
        // Worn dirt has a broken margin rather than a straight rectangular
        // change in colour. Deep wheel bands follow the machine's local axis.
        float3 dust=lerp(float3(.129,.109,.087),float3(.209,.128,.072),dry);
        float3 aggregate=dust*clamp(.57*chips+.38*benches+.18*grains,.246,2.36);
        aggregate*=1.-.124*Yard.y-.387*Yard.z;
        float edge=smoothstep(.038,.958,Yard.x+.366*(chips-1.)*Yard.x*(1.-Yard.x));
        material=lerp(material,aggregate,edge*.931);
        return lerp(material,snow,snowy*(1.-.71*Yard.y))*lerp(.539,1.,Shade)*(1.-.23*Under);
    """,-1522,x=-537,**common,P=position,C=tints,Shade=(vertex,'A'),Flow=erosion,Under=canopy,
        Big=rock.colour,Quartz=quartz.colour,Slabs=slabs.colour,Turf=pasture.colour,
        Grit=dry.colour,Weeds=cover.colour))
    output('NORMAL',custom('Oriented strata and rough deposits',"""
        float3 n=normalize(N);
        float2 grit=lerp(Weeds.xy,Grit.xy,Mix.w);
        float2 low=grit*.71+Turf.xy*.932+Slate.xy*(.147+.837*Mix.y);
        float3 d=lerp(float3(low,0.),Big*.856+Quartz*.661,Mix.x);
        d=lerp(d,float3(Grit.xy*.869+Slate.xy*.608,0.),Yard.x);
        d-=n*dot(d,n);
        return normalize(n+d*(1.-.591*Mix.z));
    """,737,x=-555,**common,Big=rock.normal,Quartz=quartz.normal,Grit=dry.normal,
        Turf=pasture.normal,Slate=slabs.normal,Weeds=cover.normal))
    packed=custom('Porosity, ambient occlusion and roughness',"""
        float2 grass=lerp(Weeds.rg,Rock.rg,Mix.w);
        float2 base=lerp(.475*grass+.525*Turf.rg,Slabs.rg,Mix.y*.636);
        float2 cliff=.671*Cliff.rg+.329*Quartz.rg;
        float2 finalMix=lerp(base,cliff,Mix.x);
        return float2(saturate((.516+.519*finalMix.x)*Shade*(1.-.592*Under)),
                      clamp(finalMix.y-.121*Flow.x-Mix.z*.187,.429,.978));
    """,1735,2,x=-641,Mix=basin,Rock=dry.orm,Cliff=rock.orm,Weeds=cover.orm,Slabs=slabs.orm,
                  Turf=pasture.orm,Quartz=quartz.orm,Shade=(vertex,'A'),Flow=erosion,Under=canopy)
    output('ROUGHNESS',custom('Rock and soil roughness','return S.y;',1441,1,S=packed))
    output('AMBIENT_OCCLUSION',custom('Sheltered cracks','return S.x;',1908,1,S=packed))
    if verge_mesh:
        finish_verge(api,ports,normal,position)
    api['finish']()

def finish_verge(api,ports,n,world):
    """Carry road gravel across the seam and close the bank on the land shader.

    UV1.x is gravel fraction, UV1.y is the exposed cut. They fade with
    actual distance from the edge of the loose surface. World UVs and
    slopes are common to both sides of each join.
    """
    custom=api['custom']
    output=api['output']
    road={}
    api['loose_gravel'](road.__setitem__)
    _,project=projections(api,n)
    shelf=custom('Dip in the exposed cut',"""
        float3 r=P+.064*sin(P.yzx*1.361+P*.147)+.35*sin(P.zxy*.36);
        r.z+=.039*P.x-.141*P.y+.087*sin(.913*r.x-.22*r.y);
        return r;
    """,-5837,x=-4241,P=world)
    stone=project('DarkRock',shelf,2.88,-7092)
    masks=custom('Weathered road edge and exposed lip',"""
        float raw=saturate(Section.x);
        float grit=dot(Mottle,float3(.32,.49,.19));
        float drift=.201*sin(dot(P,float3(2.36,1.76,.92)))+
                   .237*sin(P.x*.96+P.y*1.377)+.733*clamp((grit-.068)*3.,-.36,.37);
        float earth=smoothstep(0.,1.,raw+drift*(1.-raw)*raw*1.96);
        float rock=saturate(Section.y)*(.41+.54*smoothstep(.017,.352,1.-abs(normalize(N).z)));
        return float2(earth,rock);
    """,-4810,2,x=-1888,Section=api['uv'](1,3038),Mottle=stone.colour,N=n,P=world)
    output('BASE_COLOR',custom('Tumbled stones into grass',"""
        float f=clamp(dot(Ledge,float3(.32,.49,.19))/.067,.237,2.383);
        float3 chip=Turf*(.275+.749*f);
        chip=lerp(chip,Ledge*float3(1.178,1.089,.869),.245);
        return lerp(lerp(Turf,chip,Weights.y),Dust,Weights.x);
    """,-2839,x=-572,Ledge=stone.colour,Turf=ports['BASE_COLOR'],Dust=road['BASE_COLOR'],Weights=masks))
    output('NORMAL',custom('Gravel, broken ledge and turf slopes',"""
        float3 up=normalize(N);
        float3 clash=Chip-dot(up,Chip)*up;
        float3 edge=normalize(Turf+.771*clash*Weights.y);
        float3 sandy=normalize(up+float3(Gravel.xy,0.));
        return normalize(lerp(edge,sandy,Weights.x));
    """,-2351,x=-685,N=n,Chip=stone.normal,Gravel=road['NORMAL'],Turf=ports['NORMAL'],Weights=masks))
    for i,channel in enumerate(('AMBIENT_OCCLUSION','ROUGHNESS')):
        output(channel,custom('Road blend '+channel,
            'return lerp(lerp(Turf,Stone.'+('r','g')[i] +',.633*Weights.y),Gravel,Weights.x);',
            2721+399*i,1,x=-612,Turf=ports[channel],Gravel=road[channel],Stone=stone.orm,Weights=masks))

def cut(api):
    """The battered and freshly cut faces of shoulders, embankments and passes."""
    mat=api['material']('BankSoil',instanced=False,two_sided=True)
    api['configure'](mat,tangent_space_normal=False)
    node=api['node']
    custom=api['custom']
    sample=api['sample']
    output=api['output']
    normal=node('VertexInterpolator',-4697,1747)
    api['input_pin'](node('VertexNormalWS',-5111,1747),normal,'')
    base=api['colour']('Color',(.184,.143,.081,1),-1968)
    tone=custom('Continuous colour from the foot to the crest',"""
        float3 c=saturate(Tint);
        return Base*c*lerp(c,pow(c,1.2),.92);
    """,-1913,x=-1848,Base=base,Tint=node('VertexColor',-2287,-1588))
    world=custom('Land survey in metres','return P*.01;',-667,x=-5153,P=node('WorldPosition',-5557,-693))
    layer,project=projections(api,normal)
    bank=custom('Horizontal joints above the shoulder',"""
        float3 p=P+.067*sin(1.881*P.yzx+.329*P.zxy);
        p.z+=.061*p.x-.123*p.y+.039*sin(.853*p.x+.292*p.y);
        return p+.363*sin(.361*p.zxy+.128*p);
    """,-2804,x=-4053,P=world)
    terrace=custom('Tilted rock terraces',"""
        float3 p=P+.795*sin(.202*P.zxy-.0163*P.yzx);
        p.z+=.397*sin(dot(P,float3(.367,.169,.234)))+.158*P.y;
        return p;
    """,-906,x=-4065,P=world)
    steppe=custom('Soil mats and scree',"""
        float2 p=P.xy+float2(.236,.335)*P.z;
        p+=.0251*sin(p.yx*4.517)+.1416*sin(.192*p+.381*p.yx);
        return float3(p,P.z);
    """,2240,x=-4011,P=world)
    russet=project('Ochre',bank,3.956,-4176,False)
    quartz=project('Marble',terrace,20.06,-2604,False)
    granite=project('DarkRock',bank,2.364,-968)
    grass=layer('WildGrass','xy',2.022,1526,steppe)
    grit=layer('DryBed','xy',4.117,2373,steppe)
    uv=custom('Surface chips','return float2(P.x+.474*P.y,P.z+.462*P.y-.06*P.x)*1.317;',
             3461,2,x=-3253,P=bank)
    fine=sample('Flint_ORM',uv,3461,-2771)
    blends=custom('Erosion, slope and soil colour',"""
        float steep=1.-abs(normalize(N).z);
        float dry=smoothstep(.042,.115,C.r-C.g);
        float stone=saturate(1.-smoothstep(.006,.035,C.g-C.b));
        float bands=sin(P.z*2.226+.342*P.x+.131*P.y+sin(.734*P.y-.049*P.x));
        float turf=.53+.181*sin(dot(P,float3(.551,.314,.192)))+
                   .238*cos(dot(P,float3(.183,-.411,.668)));
        float green=dot(Grass,float3(-.8,2.137,-.79));
        float gravel=smoothstep(.202,.742,turf+.916*(green-.261)+
                          .562*(F.b-.482)-.386*steep+.121*bands);
        float topsoil=1.-smoothstep(.066,.462,steep+.151*stone+.057*bands-.081*gravel);
        float shelf=1.-smoothstep(.83,.974,1.-steep);
        float cliff=saturate((1.-topsoil)*.572+.418*stone+.414*steep);
        return float4(dry,topsoil*gravel*(1.-.924*dry)*(1.-stone),shelf,cliff);
    """,-1734,4,x=-1324,P=bank,N=normal,C=tone,Grass=grass.colour,F=fine)
    output('BASE_COLOR',custom('Meadow, gravel fans, cut sandstone and limestone',"""
        float3 luma=float3(.312,.492,.196);
        float gray=dot(Granite,luma);
        float light=clamp(gray/.068,.227,2.357);
        float grain=dot(Russet,luma);
        float oxide=clamp(grain/.118,.157,2.351);
        float vein=clamp(dot(Marble,luma)/.279,.278,1.791);
        float turf=clamp(dot(Grass,luma)/.228,.244,2.017);
        float chert=clamp(dot(Grit,luma)/.202,.259,2.419);
        float metal=smoothstep(.082,.161,gray);
        float3 chalk=lerp(C*.944+.009+metal*.018,float3(.147,.152,.149),.314);
        float3 flint=chalk*clamp(.251+.712*light+.175*Mix.z*(vein-.845),.155,1.836);
        flint+=Mix.z*.082*(Marble-float3(.25,.25,.23));
        float3 granite=lerp(flint,C*lerp(.822,1.,metal)*light,.248);
        float3 desert=C*float3(1.102,.928,.769);
        float3 redface=lerp(desert*(.281+.743*oxide),Russet*float3(1.355,1.146,.978),.393);
        float3 cliff=lerp(granite,redface,Mix.x*Mix.z);
        float3 soil=lerp(C*float3(.878,.791,.694),C*float3(1.042,.925,.722),Mix.x)*chert;
        float3 verdant=lerp(C*float3(.691,.936,.432)*turf,Grass*float3(.435,.657,.416),.373);
        float3 earth=lerp(soil,verdant,Mix.y);
        return max(.004,lerp(earth,cliff,Mix.w)*(.797+.428*F.b));
    """,-948,Mix=blends,F=fine,Granite=granite.colour,Marble=quartz.colour,Russet=russet.colour,
        Grass=grass.colour,Grit=grit.colour,C=tone))
    output('NORMAL',custom('Scoured edges with seams in world space',"""
        float3 up=normalize(N);
        float3 ledge=lerp(Granite*.944+Marble*.738*Mix.z,Russet*1.235+Granite*.276,Mix.x*Mix.z);
        float3 earth=float3(lerp(Grit.xy,Grass.xy,Mix.y),0.);
        float3 slope=lerp(earth,ledge,Mix.w);
        slope-=up*dot(up,slope);
        return normalize(up+slope);
    """,328,Mix=blends,N=normal,Granite=granite.normal,Marble=quartz.normal,Russet=russet.normal,
        Grass=grass.normal,Grit=grit.normal))
    finish=custom('Surface roughness and shade',"""
        float2 cliff=lerp(lerp(Gray.rg,Veins.rg,.315*Mix.z),Red.rg,Mix.x*Mix.z);
        float2 earth=lerp(Grit.rg,Grass.rg,Mix.y);
        float2 mixValue=lerp(earth,cliff,Mix.w);
        return float2(saturate(F.r*mixValue.x),clamp(.832*mixValue.y+.116,.511,.974));
    """,1512,2,x=-903,Mix=blends,F=fine,Gray=granite.orm,Red=russet.orm,Veins=quartz.orm,
                     Grit=grit.orm,Grass=grass.orm)
    output('ROUGHNESS',custom('Rocky ledge roughness','return S.y;',1128,1,S=finish))
    output('AMBIENT_OCCLUSION',custom('Deposits','return S.x;',1580,1,S=finish))
    api['finish']()
