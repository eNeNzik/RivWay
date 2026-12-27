"""Build the unlit, depth-tested material for road marks and tyre smoke."""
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
alpha = custom("Rubber, smoke and sparks", """
if (UV.x < 1.5) {
    float w = abs(2*UV.x-1);
    float grooves = 1-.23*smoothstep(.76,.98,cos(39*UV.x));
    float tread = .89+.11*sin(11*UV.y+2*w);
    return OpacityIn*grooves*tread*(1-smoothstep(.62,1,w));
}
float2 q=float2(frac(UV.x), UV.y)*2-1;
float fade=saturate(1-dot(q,q));
if (UV.x>3.5) return OpacityIn*fade;
float curl=sin(7*q.x+2*sin(6*q.y))*sin(9*q.y-2*sin(5*q.x));
return OpacityIn*fade*fade*(.81+.19*curl);
""", 170, u.CustomMaterialOutputType.CMOT_FLOAT1, {"UV": (uv, ""), "OpacityIn": (color, "A")})
light = custom("Reflected light", """
return Tint*(UV.x>3.5 ? 8. : UV.x>1.5 ? .83 : .24);
""", -130, u.CustomMaterialOutputType.CMOT_FLOAT3, {"UV": (uv, ""), "Tint": (color, "")})
assert lib.connect_material_property(alpha, "", u.MaterialProperty.MP_OPACITY)
assert lib.connect_material_property(light, "", u.MaterialProperty.MP_EMISSIVE_COLOR)
assert u.EditorAssetLibrary.save_loaded_asset(material, False)
u.log("MATERIAL " + name + " saved")
