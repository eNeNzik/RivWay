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
float2 foot=fwidth(UV);
float2 width=fwidth(q);
if (UV.x>19.5 && UV.x<29.5) {
    float a=fwidth(q.x)+fwidth(q.y);
    float edge;
    if (UV.x<21.5) {
        // chipped stone and flaked paint
        edge=max(max(abs(q.x+.213*q.y)-.861,abs(q.y-.191*q.x)-.71),
                 abs(q.y)+.641*abs(q.x)-1.);
    } else if(UV.x<23.5) {
        // narrow torn fibres
        edge=max(abs(q.x)-.902,abs(q.y-.271*q.x)+.579*abs(q.x)-.72);
        edge+=.087*sin(q.y*23.+q.x);
    } else if(UV.x<25.5) {
        edge=max(max(q.y-.831,-q.x-.726),.813*q.x-.53*q.y-.318);
    } else if(UV.x<27.5) {
        float p=atan2(q.y+.00001,q.x+.00001);
        edge=length(q)-(.648+.169*cos(p*5.));
    } else {
        edge=max(abs(q.x)-.846,abs(q.y-.349*sin(3.1*q.x))-.418);
    }
    return OpacityIn*(1.-smoothstep(-.017,clamp(.318*a,.016,.213),edge));
}
if (UV.x>29.5) {
    float mist=1.-dot(q,q);
    float curl=.623+.138*sin(3.31*q.x+11.14*q.y)+.092*cos(11.3*q.x-7.1*q.y);
    return OpacityIn*SurfaceFade*saturate(mist)*saturate(mist)*curl;
}
if (UV.x < 1.5 || UV.x > 17.5) {
    // UV.y is in metres. The four patterns have different periods. Filter
    // each by its own cycles/pixel and keep the average amount of rubber
    // when the ribs and sipes become smaller than a pixel.
    float w=abs(q.x);
    float4 cycles=float4(4.*foot.x,5.4*foot.y+1.6552*foot.x,
                         3.68*foot.y+.4775*foot.x,10.07*foot.y+.1592*foot.x);
    float4 keep=1.-smoothstep(.19,.535,cycles);
    // All longitudinal patterns fit the 100 m wrap in FTyreEffects::Trail.
    float wear=keep.z*sin(23.122122*UV.y+3.*u)+.47*keep.w*sin(63.271676*UV.y-u);
    float groove=smoothstep(.65,.97,cos(25.132741*(u-.5)));
    float grooves=1.-.43*lerp(.19577,groove,keep.x);
    float tread=sin(33.929201*UV.y+5.2*w);
    float cuts=lerp(.16939,smoothstep(.72,.99,tread),keep.y);
    float print=grooves*(.93+.046*wear)*(1.-.27*cuts*smoothstep(.23,.68,w));
    float edge=1.-smoothstep(.71,1.,w+.036*wear);
    if (UV.x > 17.5) {
        print*=.73-.31*cuts+.21*smoothstep(.59,.84,w);
        edge=1.-smoothstep(.66,.99,w+.068*wear);
    } else {
        // Front and rear wheel ribbons overlap during a lockup. Leave
        // aggregate and the underlying painted lines visible through both.
        print*=.60;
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
if(UV.x>19.5) {
    float2 p=float2(frac(UV.x),UV.y)*2.-1.;
    if (UV.x>29.5) return Tint*(.59+.157*p.y);
    if (UV.x<21.5) return Tint*(.267+.18*step(.122,p.x+p.y));
    if (UV.x<23.5) return Tint*(.531+.124*sin(19.*p.y-5.*p.x));
    if (UV.x<25.5) return Tint*(.213+.331*step(0.,p.x-.319*p.y)
        +1.41*(1.-smoothstep(.03,.19,abs(.817*p.x-.53*p.y-.261))));
    if (UV.x<27.5) return Tint*(.49+.31*(1.-smoothstep(.01,.109,abs(p.y))));
    return Tint*(.394+.286*abs(p.y)+.23*p.x);
}
if(UV.x<1.5 || UV.x>17.5) return Tint*.24;
if(UV.x>3.5 && UV.x<5.5) {
    float core=1.-smoothstep(.015,.312,abs(frac(UV.x)-.5));
    return Tint*(5.72+7.14*core);
}
float2 q=float2(frac(UV.x),UV.y)*2.-1.;
if(UV.x>11.5 && UV.x<15.5) return Tint*(.21+.33*saturate(.44+q.y-.41*q.x));
return Tint*(UV.x>5.5 ? .51 : .81)*(.93-.17*dot(q,q));
""", -130, u.CustomMaterialOutputType.CMOT_FLOAT3, {"UV": (uv, ""), "Tint": (color, "")})
assert lib.connect_material_property(alpha, "", u.MaterialProperty.MP_OPACITY)
assert lib.connect_material_property(light, "", u.MaterialProperty.MP_EMISSIVE_COLOR)
assert u.EditorAssetLibrary.save_loaded_asset(material, False)
u.log("MATERIAL " + name + " saved")
