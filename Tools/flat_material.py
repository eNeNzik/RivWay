"""Create the punctured tyre from the normal vehicle finish; run once after importing SpikeMat."""
import unreal as u
lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
folder='/Game/Models/Vehicles/Fleet/'
mat=assets.duplicate_asset('/Game/World/Surfaces/M_Coach',folder+'M_TyreFlat')
assert mat


prop=u.MaterialProperty
def node(kind,x,y,**props):
    n=lib.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y)
    for k,v in props.items(): n.set_editor_property(k,v)
    return n

pos=node('LocalPosition',-1530,2100,included_offsets=u.PositionIncludedOffsets.EXCLUDE_OFFSETS)
ctrl=node('VectorParameter',-1530,2300,parameter_name='Fold',use_custom_primitive_data=True,primitive_data_index=0)
def shader(code,kind,y):
    pins=[]
    for name in ('P','Fold'):
        pin=u.CustomInput()
        pin.set_editor_property('input_name',name)
        pins.append(pin)
    fn=node('Custom',-1180,y,inputs=pins,code=code,output_type=kind)
    assert lib.connect_material_expressions(pos,'',fn,'P')
    assert lib.connect_material_expressions(ctrl,'',fn,'Fold')
    return fn

# Fold.xyz = axle frame down, transformed to the spinning wheel's local
# coordinates, times deflation. Only compress the rubber below the rim.
offset=shader("""
float amount=length(Fold.xyz);
float3 down=Fold.xyz/max(.0001,amount);
float depth=dot(P,down);
float footprint=smoothstep(20.,31.,depth);
float3 delta=-down*max(0.,depth-29.8);
delta.y+=sign(P.y)*1.35*footprint*smoothstep(5.,11.,abs(P.y));
return delta*amount;
""",u.CustomMaterialOutputType.CMOT_FLOAT3,2100)
world=node('Transform',-850,2100,transform_source_type=u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
           transform_type=u.MaterialVectorCoordTransform.TRANSFORM_WORLD)
assert lib.connect_material_expressions(offset,'',world,'')
assert lib.connect_material_property(world,'',prop.MP_WORLD_POSITION_OFFSET)
lib.recompile_material(mat)
assert assets.save_loaded_asset(mat,False)
u.log('RIV SM_Wheel deflation material ready')
