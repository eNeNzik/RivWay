"""Build the small procedural material library for the fleet and workshop.
Run through UnrealEditor-Cmd -run=pythonscript -nullrhi after importing the meshes.
Only materials created by this script are regenerated.
"""
import os
import unreal as u

tools=u.AssetToolsHelpers.get_asset_tools()
lib=u.MaterialEditingLibrary
dest='/Game/Models/Vehicles/Fleet'
prop=u.MaterialProperty
def set_props(obj,**props):
    for name,value in props.items():
        obj.set_editor_property(name,value)
    return obj

def make_material(name,unlit=False):
    if u.EditorAssetLibrary.does_asset_exist(dest+'/'+name):
        m=u.load_asset(dest+'/'+name)
        lib.delete_all_material_expressions(m)
    else:
        m=tools.create_asset(name,dest,u.Material,u.MaterialFactoryNew())
    set_props(m,two_sided=True)
    if unlit:
        set_props(m,shading_model=u.MaterialShadingModel.MSM_UNLIT)
    return m

def node(kind,x=-840,y=0,**props):
    obj=lib.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y)
    return set_props(obj,**props)

def vec(key,colour,y):
    return node('VectorParameter',y=y,parameter_name=key,default_value=u.LinearColor(*colour))
def scalar(key,value,y):
    return node('ScalarParameter',y=y,parameter_name=key,default_value=float(value))

def custom(name,code,y,dim=3,column=-400,**values):
    inputs=[set_props(u.CustomInput(),input_name=k) for k in values]
    result=node('Custom',column,y,inputs=inputs,description=name,code=code,
                output_type=getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(dim)))
    for k,v in values.items():
        assert lib.connect_material_expressions(v,'',result,k), (name,k)
    return result

def output(value,target):
    assert lib.connect_material_property(value,'',target)
def save():
    # Compile once when the game loads. Editor preview shaders for every node
    # in an intermediate graph aren't needed for a commandlet import.
    assert u.EditorAssetLibrary.save_loaded_asset(mat,False)
    u.log('MATERIAL '+mat.get_name()+' saved')

# Channel one contains continuous chassis-space coordinates, across UV seams.
mat=make_material('M_Enamel')
colour=vec('Color',(.12,.15,.18,1),-700)
finish=vec('Finish',(.87,0,0,1),-530)  # gloss, emitted intensity, workshop
stage=scalar('Badge',0,-355)
uv=node('TextureCoordinate',y=-230,coordinate_index=1)
normal=node('PixelNormalWS',y=-105)
view=node('CameraVectorWS',y=0)
loc=node('WorldPosition',y=155)
space=u.MaterialPositionTransformSource
local=node('TransformPosition',-801,294,transform_source_type=space.TRANSFORMPOSSOURCE_WORLD,
           transform_type=space.TRANSFORMPOSSOURCE_LOCAL)
assert lib.connect_material_expressions(loc,'',local,'')
base=custom('Road livery',"""
float2 pt=(Livery-.5)*600;
float x=pt.x, y=abs(pt.y);
float3 c=Tint.rgb;
if(Pattern>3.5) {
  float z=Body.z;
  float3 midnight=float3(.008,.019,.041);
  float3 light=float3(.78,.828,.882);
  float3 blue=float3(.011,.161,.549);
  // A sweeping door field terminates in the rear quarters. Use local
  // centimetres so none of the graphics slides over moving geometry.
  float shoulder=smoothstep(57.,72.,y);
  float door=1.-smoothstep(58.,59.1,abs(x-2.-(z-54.)*.386));
  c=lerp(midnight,light,door*shoulder*smoothstep(16.,24.,z));
  float belt=z+.079*x;
  float ribbon=(1.-smoothstep(2.8,3.5,abs(belt-32.)));
  ribbon+=1.-smoothstep(.41,.92,abs(belt-36.2));
  c=lerp(c,blue,saturate(ribbon)*shoulder);
  float stripe=1-smoothstep(.84,1.73,abs(y-28.6));
  c=lerp(c,blue,stripe);
  float checker=fmod(floor((x+420.)*.176)+floor((belt+150.)*.177),2.);
  c=lerp(c,light,checker*shoulder*smoothstep(86.,92.,abs(x))*
         (1.-smoothstep(5.13,5.71,abs(belt-48.))));
  // 'POLICE' is built from analytic outlines. Its strokes are filtered
  // using screen derivatives, including when viewed obliquely.
  float side=step(57.,y);
  float2 front=float2(-Body.y/10.,(168.-x)/14.);
  // Short doors above an intake or a lower observation window.
  bool highMark=Pattern>4.5;
  float2 flank=highMark ? float2(sign(Body.y)*(x-12.)/9.6,(z-61.5)/12.6)
                        : float2(sign(Body.y)*(x-3.)/12.1,(z-51.5)/17.1);
  float2 q=lerp(front,flank,side);
  q.x-=.119*q.y;
  float lx=q.x+2.5;
  float g=clamp(floor(lx+.5),0.,5.);
  float2 p=float2(lx-g,q.y);
  float2 a=abs(p);
  float bar=max(abs(p.x+.268)-.108,a.y-.5);
  float top=max(a.x-.344,abs(p.y-.399)-.099);
  float mid=max(a.x-.273,a.y-.085);
  float foot=max(a.x-.348,abs(p.y+.403)-.096);
  float2 box=abs(float2(p.x,p.y-.207))-float2(.108,.064);
  float bowl=abs(length(max(box,0.))+min(0.,max(box.x,box.y))-.139)-.094;
  float2 ring=a-float2(.077,.193);
  float o=abs(length(max(ring,0.))+min(0.,max(ring.x,ring.y))-.211)-.099;
  float glyph=g<.5 ? min(bar,bowl) : g<1.5 ? o : g<2.5 ? min(bar,foot) :
          g<3.5 ? max(a.x-.123,a.y-.5) : g<4.5 ? max(o,min(p.x,.142-a.y)):
          min(min(top,bar),min(mid,foot));
  float aa=clamp(fwidth(glyph)*.61,.004,.149);
  float marking=(1.-smoothstep(-aa,aa,glyph))*smoothstep(24.,39.,z);
  c=lerp(c,lerp(light,midnight,side),marking);
  float2 unit=highMark ? float2((x-55.)*1.16,(z-62.)*1.28) : float2((x-56.)*.93,z-52.);
  float d=length(unit);
  float patch=1.-smoothstep(10.6,11.4,d);
  float rim=1.-smoothstep(.47,1.17,abs(d-9.4));
  float star=1.-smoothstep(-.37,.37,d-(5.54+2.38*cos(5.*atan2(unit.x,unit.y))));
  float3 stamp=lerp(midnight,float3(.838,.586,.174),saturate(rim+star));
  c=lerp(c,stamp,shoulder*patch);
} else if(Pattern>0.5) {
  float stripe=smoothstep(1.5,2.3,y)*(1-smoothstep(15.0,15.9,y));
  stripe+=1-smoothstep(.4,1.15,abs(y-18));
  c=lerp(c,Pattern<1.5?float3(.90,.91,.92):Pattern<2.5?float3(.006,.008,.012):float3(.98,.027,.005),saturate(stripe));
}
return c;
""",-620,Tint=colour,Pattern=stage,Livery=uv,Body=local)
# Local-space adhesion. Wheels spin under the grime and the body can
# pitch or roll without the pattern sliding across the paint.
film=vec('RoadFilm',(0,0,125,1),762)  # loading, sand fraction, half wheelbase (cm)
cover=custom('Wheel spray and windblown dust',"""
if (Deposit.x < .001) return 0.;
struct Speckle
{
    float seed(float2 p)
    {
        float3 r=frac(p.xyx*float3(.1031,.11369,.13787));
        r+=dot(r,r.yzx+19.19);
        return frac((r.x+r.y)*r.z);
    }
    float layer(float2 p)
    {
        float2 i=floor(p),a=frac(p);
        a=a*a*(3.-2.*a);
        return lerp(lerp(seed(i),seed(i+float2(1,0)),a.x),
                    lerp(seed(i+float2(0,1)),seed(i+float2(1,1)),a.x),a.y);
    }
    float grain(float2 p, float chance, float aa)
    {
        float2 i=floor(p);
        float n=seed(i);
        float2 f=frac(p)-.5+.49*(float2(seed(i+55.1),seed(i-6.3))-.5);
        float radius=.064+.174*n*n;
        float dist=length(f*float2(1.,1.23));
        return (1.-smoothstep(radius-aa,radius+aa,dist))*smoothstep(1.-chance,1.,n);
    }
};
Speckle s;
bool wheel=Deposit.z<0.;
float load=saturate(Deposit.x);
float z=Body.z;
float y=abs(Body.y);
float side=smoothstep(34.,83.,y);
float axle=Body.x-(Body.x>0 ? Deposit.z : -Deposit.z);
float behind=1.-smoothstep(-16.,11.,axle);
float arch=1.-smoothstep(27.,88.,length(float2(axle,(z-31.)*.83)));
float tail=1.-smoothstep(-71.,-11.,Body.x+Deposit.z);
float fan=saturate(side*(.21+.89*arch)*(.29+.71*behind)+.53*tail);
float2 p=wheel ? Body.xz : float2(Body.x+.81*Body.y+.75*z, z+.061*Body.y);
float pixels=length(fwidth(p));
float cloud=s.layer(p*float2(.035,.064));
float swirl=s.layer(p*.173+cloud*1.9);
float fleck=s.layer(p*.792);
float grain=lerp(.5,fleck,1.-smoothstep(.8,2.8,pixels));
float breakup=cloud*.44+swirl*.34+grain*.22;
float skirt=1.-smoothstep(9.,45.+load*19.,z+22.*(.5-cloud));
float ceiling=1.-smoothstep(29.+10.*load,78.+24.*load,z);
float body=(skirt*.66+fan*.69*ceiling+side*.11*ceiling);
float accumulation=wheel ? .57 : saturate(body);
float sheet=smoothstep(.24,.92,accumulation+.91*(breakup-.5)+.41*(load-.52));
float aa=clamp(.15*pixels,.022,.26);
float drops=s.grain(p*float2(.171,.218),.59,aa);
drops+=.71*s.grain(p*.492+33.,.53,clamp(aa*2.2,.034,.27));
drops*=1.-smoothstep(1.3,3.4,pixels);
float spray=wheel ? .64 : ceiling*(.27+.91*fan);
float fine=wheel ? .18 : .068+.068*ceiling;
float deposit=fine+.89*sheet+.82*spray*drops;
return saturate(load*deposit*(.81+.34*breakup));
""",647,1,-531,Deposit=film,Body=local)
pigment=custom('Dark loam through to dry sand',"""
float3 clay=lerp(float3(.098,.052,.024),float3(.42,.294,.167),Deposit.y);
return lerp(Paint,clay*(.76+.27*Patina),Patina);
""",-813,Paint=base,Deposit=film,Patina=cover)
output(pigment,prop.MP_BASE_COLOR)
metal=scalar('Metallic',.42,335)
exposed=custom('Metal under the film','return Metal*(1.-Patina);',328,1,Metal=metal,Patina=cover)
output(exposed,prop.MP_METALLIC)
output(custom('Metallic paint and alloys','return .5*step(.29,Metal)*(1.-Patina);',
              471,1,Metal=metal,Patina=cover),prop.MP_SPECULAR)
rough=scalar('Roughness',.26,448)
output(custom('Mineral roughness','return lerp(BaseRoughness,.914,Patina);',
              903,1,BaseRoughness=rough,Patina=cover),prop.MP_ROUGHNESS)
glow=custom('Reflected strip lights',"""
float3 r=reflect(-Eye,Norm);
float rim=pow(1-saturate(dot(Eye,Norm)),4);
float shine=Params.x*smoothstep(.29,.35,Metal);
float3 light=ColorIn*Params.y;
float3 sky=float3(.58,.78,1)*(smoothstep(-.16,.13,r.z)*.10+.08*saturate(r.z)+.35*rim);
if(Params.z < .5) {
  // Wide sky gradient, a cooler horizon and grazing reflection on clearcoat.
  // Broad, filtered horizon. A high-frequency sine on the reflection
  // vector produced travelling dents even across a perfectly flat door.
  float ridge=.029*r.x-.044*r.y;
  float canopy=smoothstep(-.05,.074,r.z+ridge)*(1.-smoothstep(.097,.284,r.z+ridge));
  float bank=pow(1.-saturate(abs(r.z-.157)),9.);
  float3 spec=sky*(1.-.526*canopy)+float3(.35,.372,.405)*(.189*bank+.113*rim);
  return light+spec*shine+ColorIn*.043;
}
// Long industrial windows and two banks of overhead soft boxes.
float3 p=Pos*0.01-float3(0,0,1500);
float3 inv=(step(0.,r)*2.-1.)/max(.001,abs(r));
if(Params.z>1.5) {
    // In the mobile post only the blue side ports and the door windows
    // supply a reflection. Keep the livery legible without overhead lamps.
    float3 wall=(float3(-4.49,2.55,2.78)-p)*inv;
    float3 lit=float3(.31,.59,1.);
    if(r.y>0. || r.x<0.) {
        float t=min(r.x<0.?wall.x:1e5,r.y>0.?wall.y:1e5);
        float3 port=p+t*r;
        float sidestep=abs(port.x-.405);
        float side=1.-smoothstep(.56,.78,abs(sidestep-1.935*clamp(round(sidestep/1.935),1.,2.)));
        float rear=1.-smoothstep(.39,.57,abs(abs(port.y+.09)-.785));
        lit*=smoothstep(0.,.19,.37-abs(port.z-1.805))*(t==wall.x ? rear : side);
    } else lit=0.;
    float rimLight=.134+.19*saturate(r.z)+.36*rim;
    float3 env=.34*lit+float3(.159,.243,.36)*rimLight;
    float key=.23+.28*saturate(dot(Norm,normalize(float3(.23,-.64,.91))));
    return light+(.38+.62*smoothstep(.015,.69,p.z))*
        (key*ColorIn+shine*(env*(.64+rim)+.12*rim));
}
float3 d=(sign(r)*float3(14,12,9)-p)*inv;
float3 hit=p+r*max(0,min(d.x,min(d.y,d.z)));
float a=lerp(hit.x,hit.y,step(d.x,d.y));
float glass=smoothstep(1.95,2.26,hit.z)*(1-smoothstep(4.4,4.77,hit.z));
float fade=saturate(1.-1.7*length(fwidth(hit)));
glass*=lerp(.9,.38+.62*smoothstep(.02,.074,abs(frac(a*.47)-.5)),fade);
glass*=lerp(.9,.4+.6*smoothstep(.02,.09,abs(frac(hit.z*.91)-.5)),fade);
float boxes=(1-smoothstep(.52,.85,abs(abs(hit.y)-3.5)))*smoothstep(8.65,8.98,hit.z);
boxes*=smoothstep(.018,.07,abs(frac(hit.x*.3)-.5));
float3 warmth=float3(1,.63,.36);
float sun=pow(saturate(dot(r,normalize(float3(-.93,-.208,.349)))),11.);
float3 reflections=glass*warmth*(.287+1.23*sun)+boxes*float3(.9,.94,1)*.68;
reflections+=.042*float3(.65,.8,1)*saturate(r.z+.2);
reflections+=.12*warmth*pow(saturate(dot(r,normalize(float3(-.6,-.55,.3)))),8.0);
float diffuse=.078+.123*saturate(Norm.z)+.176*saturate(dot(Norm,normalize(float3(.35,-.6,1))));
float occlusion=.36+.64*smoothstep(.02,.75,p.z);
return light+occlusion*(diffuse*ColorIn+(reflections*(.42+1.55*rim)+rim*float3(.16,.19,.23))*shine);
""",-90,ColorIn=pigment,Params=finish,Eye=view,Norm=normal,Pos=loc,Metal=exposed)
output(glow,prop.MP_EMISSIVE_COLOR)
save()

if os.environ.get('RIVWAY_TASK')!='Enamel':
    mat=make_material('M_Workshop',True)
    normal=node('PixelNormalWS',y=135)
    loc=node('WorldPosition',y=410)
    theme=vec('Tone',(1,.65,.36,1),545)
    def tile_sample(key,plane,frequency,y):
        coords=custom('Studio slab UV',f'return {plane}*{frequency};',y,dim=2,column=-1480,Pos=loc,FaceWS=normal)
        tex=u.load_asset('/Game/World/Surfaces/T_'+key)
        sample=node('TextureSample',-1160,y,texture=tex,sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL
                    if key.endswith('_N') else u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        assert lib.connect_material_expressions(coords,'',sample,'UVs')
        return sample

    surface='(abs(FaceWS.z)>.5?Pos.xy:float2(abs(FaceWS.y)>.5?Pos.x:Pos.y,Pos.z-150000.))'
    grain=tile_sample('Grain_N',surface,.00351,-1243)
    patch=tile_sample('Loam_ORM',surface,.00091,-971)
    grit=tile_sample('Aggregate_ORM',surface,.00223,-724)
    stage=custom('Hangar and brushed concrete',"""
    float3 p=Pos*0.01-float3(0,0,1500);
    // Beyond the open camera side of the truck there is no factory wall.
    if(Tone.b>Tone.r) return float3(.0011,.00165,.0025);
    float2 tile=p.xy;
    float3 n=abs(Norm);
    float a=n.y>.5?p.x:p.y;
    float2 v=float2(a,p.z);
    float2 grid=n.z>.5?tile:v;
    float noise=saturate((Grit.b-.29)*2.44);
    float smudge=sin(grid.x*3+sin(grid.y*7)*.34)*sin(grid.y*1.7+grid.x*.6);
    float3 iron=float3(.021,.026,.031);
    float3 cold=float3(.61,.79,1.);
    float3 col=iron*(.6+.1*smudge+.18*noise);
    if(n.z>.5 && p.z<1) {
        float2 seam=abs(frac(tile*float2(.235,.32)+.5)-.5);
        float joint=1.-smoothstep(.00031,.0031,min(seam.x,seam.y));
        float bay=max(abs(p.x)/3.7,abs(p.y)/2.25);
        float work=1.-smoothstep(.63,1.56,bay);
        float floorLine=1.-smoothstep(.006,.012,abs(bay-1.015));
        float ring=1.-smoothstep(.008,.015,abs(length(tile)-3.07));
        float dry=smoothstep(.23,.641,Layer.b+.091*smudge+.113*noise);
        float worn=smoothstep(.11,.705,noise*1.49-Layer.b+.217);
        float path=1.-smoothstep(.154,.24,abs(abs(tile.y)-.837-.206*sin(.37*p.x)));
        col=lerp(float3(.017,.018,.021),float3(.073,.078,.08),work*.83)
            *(.37+.52*noise+.287*dry+.37*Grit.r);
        col+=Tone*(.133*floorLine+.042*ring)*worn;
        col*=1.-.31*path*worn;
        col*=.47+.53*Layer.r;
        col+=Tone*pow(saturate(1.-abs(tile.y+.104*tile.x)*.283),4.)*.021*worn;
        col*=1.-.71*joint;
        // Occlusion at the tyres and undertray.
        float shade=max(abs(tile.x)/2.35,abs(tile.y)/.94);
        float tyre=length((abs(tile)-float2(1.34,.83))*float2(1.7,2.35));
        col*=.029+.971*smoothstep(.66,1.32,shade)*smoothstep(.094,.95,tyre);
    } else if(n.z>.5) {
        float truss=smoothstep(.03,.04,abs(frac(p.x*.32)-.5));
        col*=truss;
        col+=cold*2.6*(1-smoothstep(.30,.35,abs(abs(p.y)-3.5)))*smoothstep(.032,.04,abs(frac(p.x*.31)-.5));
    } else {
        float h=p.z;
        float gap=abs(frac(a/4.2)-.5);
        float minor=abs(frac(a/1.05)-.5);
        float pane=abs(frac((h-2.142)*1.55)-.5);
        float section=smoothstep(.03,.047,gap);
        float glass=smoothstep(2.059,2.19,h)*(1.-smoothstep(4.431,4.59,h));
        float frames=smoothstep(.018,.042,minor)*smoothstep(.014,.049,pane);
        float patch=sin(floor((a+.521)/1.05)*12.48+floor(h*1.55)*8.07)*.311+.73;
        float frost=clamp(.27+Layer.b*.82+Grit.r*.139-.235*noise,.072,1.);
        float leaks=pow(saturate(1.-minor*.491-abs(Grain.x)),6.);
        float side=lerp(.33,1.,smoothstep(-.1,.45,-p.x*.15));
        float sun=pow(saturate(1.-abs(a+2.904)*.091),4.);
        float bank=side*(.397+.292*smudge+sun*8.75+patch*1.51);
        float edge=pow(saturate(1.-abs(h-2.48)*.33),3.);
        col+=glass*Tone*section*(.09+frames*bank)*patch*frost*(1.26-.53*leaks);
        col+=Tone*(.047*sun+.011*edge);
        col+=cold*.033*section*(1.-smoothstep(.02,.07,abs(h-1.77)));
        col+=Tone*.08*(1.-smoothstep(.01,.045,abs(h-.64)));
        col*=.53+.47*section;
    }
    return max(.001,col);
    """,0,Pos=loc,Norm=normal,Tone=theme,Grain=grain,Layer=patch,Grit=grit)
    output(stage,prop.MP_EMISSIVE_COLOR)
    save()

if os.environ.get('RIVWAY_TASK','') in ('','Garage'):
    # UE runs this pass on the tone-mapped scene, before Canvas/Slate.
    # It is mounted on the garage camera only, never on the world volume.
    mat=make_material('M_BayFocus',True)
    set_props(mat,material_domain=u.MaterialDomain.MD_POST_PROCESS,
              blendable_location=u.BlendableLocation.BL_SCENE_COLOR_AFTER_TONEMAPPING)
    image=node('SceneTexture',y=-190,scene_texture_id=u.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    position=node('WorldPosition',y=190)
    filtered=custom('Soft bay behind the car',"""
    // The view can orbit either end of a short or long car. Focus in
    // studio metres so the optics remain independent of the lens.
    float3 q=abs(World*.01-float3(0,0,1500));
    float border=max(q.x-2.84,max(q.y-1.21,q.z-1.94));
    float blend=smoothstep(.04,1.14,border);
    [branch] if(blend<=0.) return Frame.rgb;
    const int src=PPI_PostProcessInput0;
    float2 uv=GetDefaultSceneTextureUV(Parameters,src);
    float2 pixel=GetSceneTextureBufferSize(src).zw*GetSceneTextureViewSize(src).y/1080.;
    // Circular 13-tap footprint. Clamp for split viewports and resolutions
    // whose post-tonemap buffer is bigger than the actual scene rectangle.
    float3 total=Frame.rgb*.12;
    float2 d=float2(1.,0.);
    [unroll] for(int k=0;k<4;k++) {
        float2 tangent=float2(-d.y,d.x);
        float2 nearUV=uv+1.42*d*pixel;
        float2 midUV=uv+1.63*(d+tangent)*pixel;
        float2 farUV=uv+(3.03*d+.54*tangent)*pixel;
        total+=SceneTextureLookup(ClampSceneTextureUV(nearUV,src),src,true).rgb*.11;
        total+=SceneTextureLookup(ClampSceneTextureUV(midUV,src),src,true).rgb*.065;
        total+=SceneTextureLookup(ClampSceneTextureUV(farUV,src),src,true).rgb*.045;
        d=tangent;
    }
    return lerp(Frame.rgb,total,blend);
    """,0,Frame=image,World=position)
    output(filtered,prop.MP_EMISSIVE_COLOR)
    save()
u.log('RIVWAY_MATERIAL_PASS')
