"""Create the rolling strip from the normal vehicle finish; run once after importing SpikeMat."""
import unreal as u
lib=u.MaterialEditingLibrary
assets=u.EditorAssetLibrary
folder='/Game/Models/Vehicles/Fleet/'
mat=assets.duplicate_asset('/Game/World/Surfaces/M_Coach',folder+'M_StripRoll')
assert mat
mat.set_editor_property('blend_mode',u.BlendMode.BLEND_MASKED)
mat.set_editor_property('two_sided',True)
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

# The centre of each tread link follows the coil. Retract the spikes
# inside the links before curling the ends up. All distances in cm.
offset=shader("""
float3 q=P;
float edge=(1-saturate(Fold.x))*197.;
float d=max(0.,abs(P.y)-edge);
float radius=12.+d*.061;
float arc=d/radius;
float pin=max(0.,P.z-6.5);
float z=P.z-pin*max(Fold.y,smoothstep(0.,12.,d));
q.y=sign(P.y)*(min(abs(P.y),edge)+(radius-z*.32)*sin(arc));
q.z=z+(radius-z*.32)*(1-cos(arc));
return q-P;
""",u.CustomMaterialOutputType.CMOT_FLOAT3,2100)
world=node('Transform',-850,2100,transform_source_type=u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
           transform_type=u.MaterialVectorCoordTransform.TRANSFORM_WORLD)
assert lib.connect_material_expressions(offset,'',world,'')
assert lib.connect_material_property(world,'',prop.MP_WORLD_POSITION_OFFSET)
fade=shader("""
float3 cell=floor(P*1.6);
float grain=frac(52.982*frac(dot(cell,float3(.06711,.00584,.0351))));
return step(Fold.z,grain);
""",u.CustomMaterialOutputType.CMOT_FLOAT1,2510)
assert lib.connect_material_property(fade,'',prop.MP_OPACITY_MASK)
lib.recompile_material(mat)
assert assets.save_loaded_asset(mat,False)
mesh=u.load_asset(folder+'SM_SpikeMat')
mesh.set_material(0,mat)
assert assets.save_loaded_asset(mesh,False)
u.log('RIV SM_SpikeMat animation ready')
