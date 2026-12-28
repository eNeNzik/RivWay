"""RivWay building finishes. Called from the Unreal surfaces commandlet."""

PAGES=('Firebrick','Plaster','CedarBoards','Precast','Shutter','RoofSlate','Terracotta','Hangar')

def cladding(api):
    u=api['u']
    node=api['node']
    custom=api['custom']
    output=api['output']
    api['material']('Cladding')
    tone=node('VertexColor',-2473,-1184)
    style=custom('Facade construction','return round(7.*saturate(A));',
                 -935,1,x=-2137,A=(tone,'A'))
    st=api['uv'](0,-770)
    props=api['uv'](1,40)
    light=api['uv'](2,411)
    phase=node('PerInstanceRandom',-1808,-1481)
    coords=custom('Datum and board courses',"""
        // Anchor courses to the model so a building can be moved anywhere.
        // Roof laps and brick rows keep their datum at each corner.
        float2 delta=float2(Seed*7.837,0.);
        if(Style==5. || Style==6.) delta.x=0.;
        return UV+delta;
    """,-1263,2,x=-1163,UV=st,Style=style,Seed=phase)
    def layer(suffix,top):
        # The selection is uniform over each triangle. Share the wrap
        # sampler, and form derivatives before the material switch.
        textures={}
        code='float2 ax=ddx(ST),ay=ddy(ST);\nfloat4 t;\n'
        for j,name in enumerate(PAGES):
            tex=u.load_asset(api['DEST']+'/T_Haven_'+name+'_'+suffix)
            assert tex
            mode=dict(Base='COLOR',ORM='MASKS',N='NORMAL')[suffix]
            textures[name]=node('TextureObject',-2932,top+j*205,texture=tex,
                sampler_type=getattr(u.MaterialSamplerType,'SAMPLERTYPE_'+mode))
            code+=('else ' if j else '')+(f'if(Kind<{j}.5) ' if j<7 else '')
            code+='t=Texture2DSampleGrad('+name+',FirebrickSampler,ST,ax,ay);\n'
        code+=('return UnpackNormalMap(t);' if suffix=='N' else 'return t.rgb;')
        return custom('Material at this course '+suffix,code,top+660,x=-790,ST=coords,Kind=style,**textures)
    colour=layer('Base',-3221)
    orm=layer('ORM',-1601)
    normal=layer('N',78)
    pigment=custom('Mineral colour, kiln variation and run-off',"""
        float bright[8]={.1819,.6641,.194,.1916,.233,.259,.1427,.02672};
        float3 c=pow(saturate(Pigment),2.2);
        float lum=dot(Scan,float3(.295,.514,.191));
        float curved=lum/bright[(int)Style];
        float variance=Style==1.?.808:Style==5.?1.12:.968;
        float a=clamp(1.+(curved-1.)*variance,.186,2.731);
        float3 d=Scan/max(.018,lum);
        float3 base=c*a*lerp(1.,d,Style==2.?.046:Style==0.?.167:.129);
        // Pale mortar and the occasional lighter fired brick survive
        // recolouring of a painted elevation.
        if(Style==0.) base=lerp(base,Scan,.68*(1.-smoothstep(.04,.32,d.r-d.b)));
        float rain=saturate(.367+(.945-Maps.r)*.86-.272*Maps.g);
        float stain=.5+.5*sin(ST.x*2.2+.56*sin(ST.y*1.419+ST.x*.46));
        float value=1.+.059*(stain-.5)-rain*.151;
        return saturate(base*value);
    """,-917,Pigment=tone,Scan=colour,Maps=orm,Style=style,ST=coords)
    output('BASE_COLOR',pigment)
    output('METALLIC',custom('Metal shutter','return P.y*W.r;',-648,1,P=props,W=orm))
    output('ROUGHNESS',custom('Kiln, lime and damp paint',
        'return clamp(P.x*.51+Maps.g*.518-.181*P.y,.147,.971);',-421,1,P=props,Maps=orm))
    output('AMBIENT_OCCLUSION',custom('Mortar and overhangs',
        'return saturate(W.r*B.y);',-202,1,W=orm,B=light))
    output('NORMAL',custom('Sawn grain and flush pointing',
        'return normalize(float3(N.xy*(Kind==1.?1.2:.982),max(.11,N.z)));',
        152,N=normal,Kind=style))
    api['finish']()

def panes(api):
    # Static walls plus a movable near plane. See room_bake.py for the
    # metric camera, which looks INTO the room. Texture Y points down.
    u=api['u']
    node=api['node']
    custom=api['custom']
    output=api['output']
    sample=api['sample']
    api['material']('Window')
    tint=node('VertexColor',-2356,-1234)
    st=api['uv'](0,-740)
    dims=api['uv'](1,-591)
    key=api['uv'](2,-425)
    eye=node('CameraVectorWS',-2528,162)
    normal=node('PixelNormalWS',-2517,337)
    phase=node('PerInstanceRandom',-2341,-1495)
    tangent=node('Transform',-1934,41,
                 transform_source_type=u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                 transform_type=u.MaterialVectorCoordTransform.TRANSFORM_TANGENT)
    api['input_pin'](eye,tangent,'')
    kind=custom('Room directory and blinds',"""
        float id=round(Key.x);
        float v=frac(Key.y*.829591+Phase*2.49274);
        float shift=frac(.849*Phase+Key.y*.974196);
        if(id==12. && v<.39) id=4.;
        if(id==10. && v<.37) id=8.;
        if(id==15. && v<.27) id=3.;
        if(id==0. || id==4.) id+=floor(v*4.);
        float drop=(id==13. || (id>=8. && id<12.))?0.:
            (shift<.173?.85:shift<.41?.13+.517*v:0.);
        return float4(fmod(id,4.),floor(id*.25),v,drop);
    """,-1439,4,x=-1748,Key=key,Phase=phase)
    layers=custom('Ray exits a five sided room',"""
        float2 p=clamp(UV,.001,.999);
        // Normalise by room height. The eye in the bake was 2.55 m
        // outside a 3 m high room. Walls return to 5.7 m behind the glass.
        float2 ray=-Eye.xy/max(.029,Eye.z)*float2(Room.y/Room.x,1.);
        float2 d=lerp(p,1.-p,step(0.,ray))/max(abs(ray),.0001);
        float t=min(min(d.x,d.y),1.9);
        float2 back=.5+(p+t*ray-.5)*(.85/(.85+t));
        float2 fore=p+.68333333*ray;
        return float4(back,fore);
    """,-732,4,x=-1376,UV=st,Eye=tangent,Room=dims)
    def plate(pair,y):
        return custom('Bounded '+pair+' projection',"""
            float2 q=Points."""+pair+""";
            float2 border=clamp(fwidth(q)*.89,.0025,.22);
            return (Cell.xy+clamp(q,border,1.-border))*.25;
        """,y,2,x=-971,Cell=kind,Points=layers)
    tail=sample('Recess',plate('xy',-1677),-1666,x=-706)
    furniture=sample('Furniture',plate('zw',-1336),-1316,x=-706)
    dust_uv=custom('Seal grime','return UV*float2(1.817,2.134);',1079,2,x=-1492,UV=st)
    deposits=sample('Grain_ORM',dust_uv,1089,x=-925)
    room=custom('Recessed lights and independent furnishings',"""
        float2 q=abs(Pair.zw-.5);
        float2 mask=1.-smoothstep(.482,.5,q);
        float3 colour=lerp(Far,Front,Alpha*mask.x*mask.y);
        float3 grade=pow(saturate(Colour),1.27);
        float sunlight=.416+Cell.z*.464;
        float shop=step(7.5,Key.x)*step(Key.x,14.5);
        float light=lerp(.658,1.054,shop);
        float3 balance=lerp(float3(.772,.931,1.11),float3(1.15,.972,.775),frac(Cell.z*5.47));
        // Printed edges of the screen slowly vanish at distance.
        float2 delta=abs(UV-.5);
        float shade=1.-.387*smoothstep(.336,.511,max(delta.x,delta.y));
        // Lumen replaces the derivative with a scalar in the card compute pass.
        float2 span=fwidth(UV);
        float dim=saturate(max(span.x,span.y)*4.21);
        colour=lerp(colour,float3(.141,.156,.177),dim);
        return colour*grade*light*sunlight*balance*shade;
    """,-950,x=-391,Far=tail,Front=furniture,Alpha=(furniture,'A'),Cell=kind,
                 Pair=layers,Colour=tint,UV=st,Key=key)
    light=custom('Venetian slats and daylight through glass',"""
        float c=saturate(dot(View,N));
        float3 ray=reflect(-View,N);
        float horizon=smoothstep(-.162,.231,ray.z);
        float sky=saturate(.639+.26*ray.x+.119*ray.y);
        float angle=atan2(ray.y,ray.x);
        float street=sin(26.*angle)+.483*sin(71.*angle)+.214*sin(113.*angle);
        float urban=(1.-smoothstep(.052,.123,ray.z+street*.044))*.636;
        float3 env=lerp(float3(.071,.084,.092),float3(.54,.726,.92)*sky,horizon);
        env*=1.-urban;
        float fres=.083+.734*pow(1.-c,4.57);
        float2 q=UV-Tan.xy/max(.214,Tan.z)*float2(Room.y/Room.x,1.)*.0481;
        float blind=1.-smoothstep(Cell.w-.001,Cell.w+.005,q.y);
        blind*=step(.0001,Cell.w);
        float slats=q.y*61.;
        float coverage=1.-smoothstep(.091,.615,fwidth(slats));
        float rib=lerp(.503,.5+.5*cos(slats*6.28318),coverage);
        float slat=lerp(.921,smoothstep(.001,.203,rib),coverage);
        float3 blinds=float3(.346,.369,.383)*(.411+rib*.514);
        float grime=saturate(.137+(Dust.g-.46)*.133+(.5-Dust.r)*.311);
        float3 inside=lerp(Scene,blinds,blind*slat);
        float3 veil=env*(.118+fres)+float3(.009,.014,.023)*(1.-fres);
        return (1.-grime)*inside*(1.-fres)+veil;
    """,-454,x=-144,Scene=room,N=normal,View=eye,Tan=tangent,Cell=kind,UV=st,Room=dims,Dust=deposits)
    output('EMISSIVE_COLOR',light)
    output('BASE_COLOR',custom('Glass dye','return pow(saturate(Tint),2.2)*.012;',-202,Tint=tint))
    output('SPECULAR',custom('Coating','return .514;',-12,1,C=tint))
    output('ROUGHNESS',custom('Wind streaks',
        'return clamp(.114+(.991-P.r)*.23+(P.g-.414)*.077,.096,.36);',
        192,1,P=deposits))
    api['finish']()
