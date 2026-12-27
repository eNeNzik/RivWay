"""Build the small procedural material library for the fleet and workshop.
Run through UnrealEditor-Cmd -run=pythonscript -nullrhi after importing the meshes.
Only materials created by this script are regenerated.
"""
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

def custom(name,code,y,**values):
    inputs=[set_props(u.CustomInput(),input_name=k) for k in values]
    result=node('Custom',-400,y,inputs=inputs,description=name,code=code,
                output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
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
base=custom('Road livery',"""
float2 pt=(Livery-.5)*600;
float x=pt.x, y=abs(pt.y);
float3 c=Tint.rgb;
if(Pattern>3.5) {
  float door=(1-smoothstep(74,76,abs(x+22)))*smoothstep(45,60,y);
  c=lerp(float3(.008,.016,.029),float3(.78,.87,.98),door);
  float stripe=1-smoothstep(1,2,abs(y-26));
  c=lerp(c,float3(.035,.26,.66),stripe);
} else if(Pattern>0.5) {
  float stripe=smoothstep(1.5,2.3,y)*(1-smoothstep(15.0,15.9,y));
  stripe+=1-smoothstep(.4,1.15,abs(y-18));
  c=lerp(c,Pattern<1.5?float3(.90,.91,.92):Pattern<2.5?float3(.006,.008,.012):float3(.98,.027,.005),saturate(stripe));
}
return c;
""",-620,Tint=colour,Pattern=stage,Livery=uv)
output(base,prop.MP_BASE_COLOR)
output(scalar('Metallic',.42,335),prop.MP_METALLIC)
output(scalar('Roughness',.26,448),prop.MP_ROUGHNESS)
glow=custom('Reflected strip lights',"""
float3 r=reflect(-Eye,Norm);
float rim=pow(1-saturate(dot(Eye,Norm)),4);
float shine=Params.x;
float3 light=ColorIn*Params.y;
float3 sky=float3(.58,.78,1)*(smoothstep(-.16,.13,r.z)*.10+.08*saturate(r.z)+.35*rim);
if(Params.z < .5) return light+sky*shine+ColorIn*.055;
// Long industrial windows and two banks of overhead soft boxes.
float3 p=Pos*0.01-float3(0,0,1500);
float3 inv=sign(r)/max(.001,abs(r));
float3 d=(sign(r)*float3(14,12,9)-p)*inv;
float3 hit=p+r*max(0,min(d.x,min(d.y,d.z)));
float a=lerp(hit.x,hit.y,step(d.x,d.y));
float glass=smoothstep(1.95,2.18,hit.z)*(1-smoothstep(4.4,4.77,hit.z));
glass*=.28+.72*smoothstep(.024,.085,abs(frac(a*.94)-.5));
glass*=.3+.7*smoothstep(.02,.13,abs(frac(hit.z*1.84)-.5));
float boxes=(1-smoothstep(.52,.85,abs(abs(hit.y)-3.5)))*smoothstep(8.65,8.98,hit.z);
boxes*=smoothstep(.018,.07,abs(frac(hit.x*.3)-.5));
float3 warmth=Params.z>1.5?float3(.38,.69,1):float3(1,.63,.36);
float3 reflections=glass*warmth*.53+boxes*float3(.9,.94,1)*.62;
reflections+=.042*float3(.65,.8,1)*saturate(r.z+.2);
reflections+=.12*warmth*pow(saturate(dot(r,normalize(float3(-.6,-.55,.3)))),8.0);
float diffuse=.20+.27*saturate(Norm.z)+.35*saturate(dot(Norm,normalize(float3(.35,-.6,1))));
float occlusion=.36+.64*smoothstep(.02,.75,p.z);
return light+occlusion*(diffuse*ColorIn+(reflections*(.42+1.55*rim)+rim*float3(.16,.19,.23))*shine);
""",-90,ColorIn=base,Params=finish,Eye=view,Norm=normal,Pos=loc)
output(glow,prop.MP_EMISSIVE_COLOR)
save()

mat=make_material('M_Workshop',True)
normal=node('PixelNormalWS',y=135)
view=node('CameraVectorWS',y=270)
loc=node('WorldPosition',y=410)
theme=vec('Tone',(1,.65,.36,1),545)
stage=custom('Hangar and polished concrete',"""
float3 p=Pos*0.01-float3(0,0,1500);
float2 tile=p.xy;
float3 n=abs(Norm);
float a=n.y>.5?p.x:p.y;
float2 v=float2(a,p.z);
float2 grid=n.z>.5?tile:v;
float noise=frac(sin(dot(floor(grid*68),float2(72.54,39.32)))*3934.536);
float smudge=sin(grid.x*3+sin(grid.y*7)*.34)*sin(grid.y*1.7+grid.x*.6);
float3 iron=float3(.021,.026,.031);
float3 cold=float3(.61,.79,1.);
float3 col=iron*(.6+.1*smudge+.18*noise);
if(n.z>.5 && p.z<1) {
    float2 seam=abs(frac(tile*float2(.235,.32)+.5)-.5);
    float joint=1-smoothstep(.0002,.0025,min(seam.x,seam.y));
    float bay=max(abs(p.x)/3.7,abs(p.y)/2.25);
    float patch=1-smoothstep(.9,1.02,bay);
    float floorLine=1-smoothstep(.009,.014,abs(bay-1.015));
    float ring=1-smoothstep(.004,.011,abs(length(tile)-3.07));
    // Wet, irregular glints stretch away from the windows.
    float3 r=reflect(-Eye,float3(0,0,1));
    float2 reach=(sign(r.xy)*float2(14,12)-tile)*sign(r.xy)/max(.001,abs(r.xy));
    float3 reflected=p+r*min(reach.x,reach.y);
    float across=reach.x<reach.y?reflected.y:reflected.x;
    float streak=across+noise*.35+sin(grid.x*27)*.05+smudge*.19;
    float band=pow(saturate(1-abs(reflected.z-3.1)*.235),1.2);
    float spec=band*(.18+.32*pow(abs(sin(streak*1.2)),4.0)+.47*pow(abs(sin(streak*.5)),8.0));
    float pale=pow(saturate(1-abs(abs(tile.x)-3.4)*.72),3.0)*.045;
    col+=float3(.038,.043,.049)*patch+.025*smudge+.019*noise+pale;
    col+=Tone*(spec*(.24+noise*.1)+.11*floorLine+.043*ring);
    col+=cold*(.006+.034*pow(saturate(1-abs(tile.y-1.6)),3.0));
    col*=1-.65*joint;
    // Occlusion at the tyres and undertray.
    float shade=max(abs(tile.x)/2.35,abs(tile.y)/.94);
    float tyre=length((abs(tile)-float2(1.34,.83))*float2(1.7,2.35));
    col*=.035+.965*smoothstep(.69,1.27,shade)*smoothstep(.14,.86,tyre);
} else if(n.z>.5) {
    float truss=smoothstep(.03,.04,abs(frac(p.x*.32)-.5));
    col*=truss;
    col+=cold*2.6*(1-smoothstep(.30,.35,abs(abs(p.y)-3.5)))*smoothstep(.032,.04,abs(frac(p.x*.31)-.5));
} else {
    float h=p.z;
    float gap=abs(frac(a*.235)-.5);
    float minor=abs(frac(a*.94)-.5);
    float pane=abs(frac((h-2.05)*1.84)-.5);
    float section=smoothstep(.028,.04,gap);
    float glass=smoothstep(2,2.06,h)*(1-smoothstep(4.45,4.50,h));
    float frames=smoothstep(.019,.035,minor)*smoothstep(.032,.065,pane);
    float distant=.65+.25*sin(a*.50)+.19*sin(floor(a*.94)*8.42+floor(h*1.84));
    float rim=pow(saturate(1-abs(h-2.82)*.35),3.0);
    col+=glass*Tone*section*(.03+frames*1.63)*distant;
    col+=Tone*(.036*rim+.016*glass);
    col+=cold*.033*section*(1-smoothstep(.02,.07,abs(h-1.77)));
    col+=Tone*.08*(1-smoothstep(.01,.045,abs(h-.64)));
    col*=.49+.51*section;
    col+=cold*.62*(1-smoothstep(.018,.043,abs(h-1.33)))*smoothstep(.28,.34,gap);
    col+=Tone*.035*pow(saturate(1-abs(h-1.3)*.82),2.0);
}
return max(.001,col);
""",0,Pos=loc,Eye=view,Norm=normal,Tone=theme)
output(stage,prop.MP_EMISSIVE_COLOR)
save()
u.log('RIVWAY_MATERIAL_PASS')
