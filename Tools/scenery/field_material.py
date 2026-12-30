"""Grounding and wind for the island's dense, fully geometric ground cover."""
import works_material

def plant(api):
    u=api['u']
    node,uv,custom,output=map(api.get,('node','uv','custom','output'))
    mat=api['material']('Sward',instanced=True,two_sided=True)
    api['configure'](mat,shading_model=u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE,
                     dithered_lod_transition=True)
    vertex=node('VertexColor',-2725,-567)
    shape=uv(2,-1229)
    flex=(vertex,'A')
    def datum(k,y):
        return node('PerInstanceCustomData',-3020,y,data_index=k)
    # The same 24-bit sRGB survey is used by the main terrain. Evaluate
    # once per vertex. At a field border the colour is shared by all four
    # adjacent pastures, including those rotated to scatter their seeds.
    habitat=custom('Shared topsoil at the four roots',"""
        uint4 corners=(uint4)round(float4(NW,NE,SW,SE));
        float4 w=float4(1.-Seed.x,Seed.x,1.-Seed.x,Seed.x)*
                 float4(1.-Seed.y,1.-Seed.y,Seed.y,Seed.y);
        float4 r=float4((corners>>16u)&255u);
        float4 g=float4((corners>>8u)&255u);
        float4 b=float4(corners&255u);
        return float3(dot(r,w),dot(g,w),dot(b,w))/255.;
    """,-2283,x=-2331,NW=datum(5,-2718),NE=datum(6,-2537),SW=datum(7,-2356),SE=datum(8,-2157),
            Seed=uv(1,-1962))
    earth=node('VertexInterpolator',-1560,-2122)
    api['input_pin'](habitat,earth,'')
    world=node('WorldPosition',-3021,-1399)
    surface=custom('Granite veins and wind worn fragments',"""
        return (P.xy+float2(.337,-.723)*P.z)*.0128;
    """,-1463,2,x=-2395,P=world)
    # Local projection tracks each moving leaf. It cannot swim as the
    # shoot bends or the player drives past it.
    ribs=custom('Leaf veins and pigment flecks',"""
        float2 p=D-float2(.421,-.207)*G.x;
        return float2(.773*p.x+.642*p.y,G.x+.127*p.y)+Seed*4.;
    """,-1781,2,x=-2395,D=uv(0,-1556),G=shape,Seed=uv(1,-1637))
    flecks=api['sample']('Haven_WildGrass_Base',ribs,-1870,x=-1240)
    veins=api['sample']('Haven_DarkRock_Base',surface,-1528,x=-1240)
    chips=api['sample']('Haven_DarkRock_ORM',surface,-968,x=-1240)
    canopy=api['canopy'](world)
    tone=custom('Grass tips, deep shade at roots and natural stone',"""
        float3 c=pow(saturate(Pigment),2.09);
        float mineral=smoothstep(.77,.974,Shape.y);
        float tip=lerp(smoothstep(-.019,.361,Shape.x),Flex,.57);
        float3 tint=lerp(float3(.856,.923,1.062),float3(1.154,1.046,.731),Variation);
        float3 v=lerp(tint*.64,float3(1.277,1.21,1.)*tint,tip);
        float3 grit=lerp(float3(.619,.612,.59),float3(1.11,1.073,1.029),
                         smoothstep(-.014,.163,Shape.x));
        float3 luma=float3(.237,.665,.098);
        float gritValue=saturate(dot(Rock,luma)*6.4);
        float wax=saturate(dot(Fleck,luma)*4.1);
        float3 dye=clamp(Earth/max(.117,dot(Earth,luma)),.32,1.71);
        float variation=lerp(.844+.337*wax,.624+.899*gritValue,mineral);
        float leaf=smoothstep(.04,.36,Pigment.g-Pigment.b);
        float3 light=lerp(v,grit,mineral)*variation;
        float3 pigment=lerp(1.,dye,lerp(leaf*.352,.44,mineral));
        return c*light*pigment*(1.-Under*lerp(.261,.133,tip));
    """,-1454,Pigment=vertex,Shape=shape,Flex=flex,Fleck=flecks,Rock=veins,Earth=earth,
           Variation=node('PerInstanceRandom',-1582,-1415),Under=canopy)
    output('BASE_COLOR',tone)
    output('SUBSURFACE_COLOR',custom('Backlit grass',"""
        float tip=smoothstep(.001,.53,Follow.x);
        float membrane=lerp(.57,1.26,tip)*(.73+.37*Flex);
        return saturate(Pigment*float3(.762,.853,.428)*membrane*
                        (1.-smoothstep(.55,.955,Follow.y)));
    """,-1073,Pigment=tone,Follow=shape,Flex=flex))
    output('ROUGHNESS',custom('Polished leaves and chipped stone',"""
        float leaf=lerp(.861,.581,smoothstep(.01,.532,Shape.x)*(.39+Flex*.61));
        return lerp(leaf,clamp(Chips.g,.522,.927),smoothstep(.77,.974,Shape.y));
    """,-756,1,Chips=chips,Shape=shape,Flex=flex))
    output('AMBIENT_OCCLUSION',custom('Darken the base',"""
        return lerp(.637,1.,smoothstep(-.014,.184,Shape.x))*
               lerp(1.,Chips.r,smoothstep(.77,.974,Shape.y)*.56)*(1.-.52*Under);
    """,-218,1,Shape=shape,Chips=chips,Under=canopy))
    # Four explicit loads use the integer lattice, without filtering across
    # unrelated cells. A 4096-wide atlas allows more than six million pegs
    # to share a single texture. It is rebuilt from the actual map at load.
    table=node('TextureObjectParameter',-1660,248,parameter_name='PlantSurvey',
               texture=u.load_asset(api['DEST']+'/T_Flint_ORM'),
               sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    offset=custom('Surface triangles, planted pivots and breeze',"""
        if (Pack<1.) return float3(0,0,0);
        uint dims=uint(Pack+.5);
        uint2 n=uint2(dims&15u,(dims>>4u)&15u);
        float2 r=clamp(Seed,.0,.99999)*float2(n);
        uint2 i=(uint2)floor(r);
        float2 uv=frac(r);
        uint a=(uint)round(First)+i.x+i.y*(n.x+1u);
        uint b=a+1u, c=b+n.x, d=c+1u;
        float4 A=Survey.Load(int3(a&4095u,a>>12u,0));
        float4 B=Survey.Load(int3(b&4095u,b>>12u,0));
        float4 C=Survey.Load(int3(c&4095u,c>>12u,0));
        float4 D=Survey.Load(int3(d&4095u,d>>12u,0));
        float diag=step(0.,A.w);
        A.w=abs(A.w); B.w=abs(B.w); C.w=abs(C.w); D.w=abs(D.w);
        float left=uv.x, up=uv.y;
        float tog=lerp(max(0.,left+up-1.),min(left,up),diag);
        float4 mixSlope=A+D-B-C;
        float4 foot=A+left*(B-A)+up*(C-A)+tog*mixSlope;
        float2 grad=lerp(step(1.,left+up).xx,float2(step(left,up),1.-step(left,up)),diag);
        float3 dx=B.xyz-A.xyz+grad.x*mixSlope.xyz;
        float3 dy=C.xyz-A.xyz+grad.y*mixSlope.xyz;
        float3 normal=cross(dx,dy);
        normal=(normal.z<0.?-1.:1.)*normal*rsqrt(max(dot(normal,normal),1.e-7));
        float3 rise=normalize(lerp(float3(0,0,1),normal,Shape.y)+float3(0,0,.0001));
        float3 east=normalize(float3(dx.xy,0)+float3(.00001,.00001,0));
        float3 side=normalize(cross(rise,east)+float3(0.,.00001,0.));
        east=cross(side,rise);
        float2 leaf=Offset-float2(.421,-.207)*Shape.x;
        float3 planted=float3(OX,OY,OZ)+foot.xyz;
        float amplitude=.911+.13*sin(.432*planted.x-.633*planted.y)
                             +.128*sin(.982*planted.y+.897*planted.x);
        float alive=smoothstep(.339,.659,foot.w);
        """+works_material.sample('planted.xy',True)+"""
        float3 detail=(east*leaf.x+side*leaf.y+rise*Shape.x)*amplitude;
        float phase=.141*planted.x+.096*planted.y-1.964*TimeSec;
        float wave=sin(phase+.318*sin(planted.x*.917+TimeSec*1.723));
        float gust=.71+.26*sin(phase*.434+.164*planted.y);
        float flutter=sin(3.97*TimeSec+dot(planted.xy,float2(2.427,3.169)));
        float breeze=wave+.528*sin(.76*phase-.81*TimeSec)+.251*flutter;
        float bend=Flex*min(1.,max(0.,Shape.x)*1.883)*Wind;
        float2 direction=float2(.084+.021*wave,.024+.033*flutter);
        detail.xy+=direction*breeze*bend*gust;
        detail.z-=.007*wave*wave*bend;
        // Clearance tapers the shoot into the ground next to walls,
        // underwater and at the edge of the asphalt.
        planted+=detail*alive;
        planted.z-=.29*(1.-alive);
        return planted*100.-Position;
    """,584,Survey=table,**works_material.inputs(api),First=datum(0,479),Pack=datum(1,624),OX=datum(2,772),
        OY=datum(3,932),OZ=datum(4,1081),Seed=uv(1,1190),Offset=uv(0,1401),Shape=shape,Flex=flex,
        Position=node('WorldPosition',-1600,1633),TimeSec=node('Time',-1658,1861),
        Wind=api['scalar']('WindStrength',1.,2065))
    output('WORLD_POSITION_OFFSET',offset)
    api['finish']()
