"""Build the unlit, depth-tested material for road marks, tyre smoke and dislodged debris."""
import unreal as u

lib = u.MaterialEditingLibrary
root = "/Game/Models/Vehicles/Fleet"
name = "M_TyreFX"
if u.EditorAssetLibrary.does_asset_exist(root + "/" + name):
    material = u.load_asset(root + "/" + name)
    lib.delete_all_material_expressions(material)
else:
    material = u.AssetToolsHelpers.get_asset_tools().create_asset(
        name, root, u.Material, u.MaterialFactoryNew())
material.set_editor_property("two_sided", True)
material.set_editor_property("shading_model", u.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property("blend_mode", u.BlendMode.BLEND_TRANSLUCENT)


def node(cls, x, y):
    return lib.create_material_expression(material, cls, x, y)


def custom(label, code, y, dtype, sources):
    result = node(u.MaterialExpressionCustom, -360, y)
    result.set_editor_property("code", code)
    result.set_editor_property("description", label)
    result.set_editor_property("output_type", dtype)
    params = []
    for key in sources:
        parameter = u.CustomInput()
        parameter.set_editor_property("input_name", key)
        params.append(parameter)
    result.set_editor_property("inputs", params)
    for key, (source, socket) in sources.items():
        assert lib.connect_material_expressions(source, socket, result, key)
    return result


uv = node(u.MaterialExpressionTextureCoordinate, -820, -120)
color = node(u.MaterialExpressionVertexColor, -820, 120)
# The continuous V coordinate along each track avoids a repeat seam. U selects
# the type of primitive, so even sparks and smoke share a single draw call.
contact = node(u.MaterialExpressionDepthFade, -820, 360)
contact.set_editor_property("fade_distance_default", 31.)
contact.set_editor_property("opacity_default", 1.)
alpha = custom("Rubber, displaced soil, dust and debris", """
float u=frac(UV.x);
float2 q=float2(u,UV.y)*2.-1.;
float2 width=fwidth(q);
if (UV.x < 1.5 || UV.x > 17.5) {
    // Four raised bands of tread, sipes at the edge, and breaks where
    // coarse asphalt shows through. All high frequencies have a fade.
    float w=abs(q.x);
    float closeUp=1.-smoothstep(.21,.53,width.x+width.y);
    float wear=sin(UV.y*23.1+3.*u)+.47*sin(UV.y*63.3-u);
    float edge=1.-smoothstep(.71,1.,w+.036*wear*closeUp);
    float grooves=1.-.43*smoothstep(.65,.97,cos(25.13274*(u-.5)))*closeUp;
    float tread=sin(33.9292*UV.y+5.2*w);
    float cuts=smoothstep(.72,.99,tread)*closeUp;
    float print=grooves*(.93+.046*wear*closeUp)*(1.-.27*cuts*smoothstep(.23,.68,w));
    if (UV.x > 17.5) {
        print*=.73-.31*cuts+.21*smoothstep(.59,.84,w);
        edge=1.-smoothstep(.66,.99,w+.068*wear*closeUp);
    }
    return OpacityIn*saturate(print*edge);
}
float fade=saturate(1.-dot(q,q));
if (UV.x>3.5 && UV.x<5.5) return OpacityIn*fade;
if (UV.x>11.5 && UV.x<15.5) {
    // Wind-blown dry blades, or angular grains and gravel.
    float cut=UV.x>13.5 ? abs(q.y+.25*sin(4.*q.x))+.48*abs(q.x) :
        max(abs(q.x-.23*q.y),max(dot(q,float2(.4,.91)),abs(q.y+.19*q.x)));
    return OpacityIn*(1.-smoothstep(.54,.93,cut));
}
float2 sw=sin(q.yx*float2(6.,7.)+q*2.51);
float2 px=q+.165*sw+.059*sin(q.yx*17.+sw);
float lobes=saturate(1.-dot(px,px));
float curl=dot(sin(px*float2(10.,13.)+3.*sw),float2(.139,.116));
float grit=sin(px.x*29.+q.y*14.)*sin(px.y*27.+q.x*13.);
float noise=.83+curl+grit*.086*(1.-smoothstep(.05,.16,width.x+width.y));
float plume=UV.x>5.5 ? (.54*fade+.46*lobes)*fade : (.81*fade+.19*lobes)*fade;
return OpacityIn*SurfaceFade*plume*noise;
""", 170, u.CustomMaterialOutputType.CMOT_FLOAT1, {
    "UV": (uv, ""), "OpacityIn": (color, "A"), "SurfaceFade": (contact, "")})
light = custom("Dust albedo and glowing sparks", """
if(UV.x<1.5 || UV.x>17.5) return Tint*.24;
if(UV.x>3.5 && UV.x<5.5) return Tint*8.;
float2 q=float2(frac(UV.x),UV.y)*2.-1.;
if(UV.x>11.5 && UV.x<15.5) return Tint*(.21+.33*saturate(.44+q.y-.41*q.x));
return Tint*(UV.x>5.5 ? .51 : .81)*(.93-.17*dot(q,q));
""", -130, u.CustomMaterialOutputType.CMOT_FLOAT3, {"UV": (uv, ""), "Tint": (color, "")})
assert lib.connect_material_property(alpha, "", u.MaterialProperty.MP_OPACITY)
assert lib.connect_material_property(light, "", u.MaterialProperty.MP_EMISSIVE_COLOR)
assert u.EditorAssetLibrary.save_loaded_asset(material, False)
u.log("MATERIAL " + name + " saved")
