"""Shared planar projection for studio lacquer, coastal water and lake."""
import unreal as u

def projected(material,position,perturbation,x,y):
    lib=u.MaterialEditingLibrary
    def expr(kind,a,b,**properties):
        e=lib.create_material_expression(material,getattr(u,'MaterialExpression'+kind),a,b)
        for key,val in properties.items():
            e.set_editor_property(key,val)
        return e
    src={}
    for i,axis in enumerate(('Eye','Forward','Right','Up')):
        src['Plane'+axis]=expr('VectorParameter',x-460,y+160*i,parameter_name='Plane'+axis,
            default_value=u.LinearColor(0.,0.,0.,1.))
    src['Live']=expr('ScalarParameter',x-460,y+642,parameter_name='PlaneActive',default_value=0.)
    src['Surface']=position
    src['Ripple']=perturbation
    src['Planar']=expr('TextureObjectParameter',x-460,y+754,parameter_name='PlaneView',
                        texture=u.load_asset('/Game/World/Surfaces/T_Swell_ORM'),
                        sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    code="""
    if (Live<.001) return float4(0.,0.,0.,0.);
    // Use the last *captured* camera basis, so a car moving at 350 km/h
    // can still run at full display rate while the reflection is throttled.
    float3 d=Surface-PlaneEye;
    float z=dot(PlaneForward,d);
    float2 at=.5+float2(dot(PlaneRight,d),dot(PlaneUp,d))/max(1.,z);
    float2 frame=min(at,1.-at);
    float opacity=Live*smoothstep(1.,8.,z)*smoothstep(.012,.071,min(frame.x,frame.y));
    float2 q=clamp(at+Ripple.xy,.001,.999);
    // Avoid sparkling at grazing angles. Reprojection stays sharp on a
    // calm lake; steep crests pick progressively wider footprints.
    float scatter=saturate(dot(abs(Ripple.xy),float2(108.,76.)));
    float lod=.064+1.18*scatter+.41*smoothstep(17300.,68200.,z);
    float3 rgb=Texture2DSampleLevel(Planar,PlanarSampler,q,lod).rgb;
    return float4(max(0.,rgb),opacity);
    """
    params=[]
    for k in src:
        pin=u.CustomInput()
        pin.set_editor_property('input_name',k)
        params.append(pin)
    result=expr('Custom',x,y,inputs=params,description='Clipped planar reflection',
                code=code,output_type=u.CustomMaterialOutputType.CMOT_FLOAT4)
    for k,v in src.items():
        assert lib.connect_material_expressions(v,'',result,k),k
    return result
