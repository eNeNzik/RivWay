"""Build damaged finishes after finish_materials, scenery/surfaces and import_donors.
Use -DonorDentsOnly after a donor material update. Run UnrealEditor-Cmd -run=pythonscript -nullrhi to build.
Use -VerifyDents for a read-only graph audit or -AllowCommandletRendering
-RenderOffscreen to also compile the shaders.
"""
import unreal as u

lib = u.MaterialEditingLibrary
assets = u.EditorAssetLibrary
tools = u.AssetToolsHelpers.get_asset_tools()
fleet = '/Game/Models/Vehicles/Fleet'
surfaces = '/Game/World/Surfaces'
prop = u.MaterialProperty
indices = ('Port', 'Starboard', 'Door', 'Nose', 'Tail')


def connect(source, target, pin='', output=''):
    assert lib.connect_material_expressions(source, output, target, pin), (source, target, pin)


def clone_finish(source, name):
    """Rebuild from the current paint/lens/trim graph without touching the source."""
    if assets.does_asset_exist(fleet + '/' + name):
        result = u.load_asset(fleet + '/' + name)
        lib.delete_all_material_expressions(result)
    else:
        result = tools.create_asset(name, fleet, u.Material, u.MaterialFactoryNew())
    for setting in ('two_sided', 'blend_mode', 'shading_model'):
        result.set_editor_property(setting, source.get_editor_property(setting))
    copies = {expr: lib.duplicate_material_expression(result, None, expr)
              for expr in lib.get_material_expressions(source)}
    for expr, copy in copies.items():
        for pin, link, output in zip(lib.get_material_expression_input_names(expr),
                                     lib.get_inputs_for_material_expression(source, expr),
                                     lib.get_input_node_output_names_for_material_expression(expr)):
            if link:
                connect(copies[link], copy, pin, output)
    for slot in (prop.MP_BASE_COLOR, prop.MP_METALLIC, prop.MP_ROUGHNESS, prop.MP_SPECULAR,
                 prop.MP_NORMAL, prop.MP_AMBIENT_OCCLUSION, prop.MP_EMISSIVE_COLOR, prop.MP_OPACITY):
        link = lib.get_material_property_input_node(source, slot)
        if link:
            output = lib.get_material_property_input_node_output_name(source, slot)
            assert lib.connect_material_property(copies[link], output, slot)
    return result


# The six ellipsoids never intersect. Evaluate just one per vertex. The
# nonnegative Y coordinates of the centres are mirrored by the struck side.
# Dimensions and primitive slots are shared with CoachWear.h.
dent = """
bool door = abs(P.x) < 110.;
float3 depths = P.y < 0. ? Port : Starboard;
float depth = door ? depths.x : P.x > 0. ? depths.y : depths.z;
float3 centre = door ? Door : P.x > 0. ? Nose : Tail;
centre.y *= P.y < 0. ? -1. : 1.;
float3 inv = 1. / (door ? float3(40., 21., 26.) : float3(22., 32., 26.));
float3 d = (P - centre) * inv;
float falloff = saturate(1. - dot(d, d));
"""


def build(folder, key):
    source = u.load_asset(folder + '/M_' + key)
    name = 'M_Dented' + key
    flags = u.SystemLibrary.get_command_line()
    compile_shaders = '-AllowCommandletRendering' in flags
    if compile_shaders or '-VerifyDents' in flags:
        mat = u.load_asset(fleet + '/' + name)
        assert mat and lib.get_material_property_input_node(mat, prop.MP_WORLD_POSITION_OFFSET)
        nodes = set(lib.get_material_expressions(mat))
        crush = [expr for expr in nodes if isinstance(expr, u.MaterialExpressionCustom)
                 and expr.get_editor_property('description') == 'Local crush']
        assert len(crush) == 1 and dent in crush[0].get_editor_property('code')
        for expr in nodes:
            assert all(not parent or parent in nodes for parent in lib.get_inputs_for_material_expression(mat, expr))
        params = {str(expr.get_editor_property('parameter_name')): expr.get_editor_property('primitive_data_index')
                  for expr in nodes if isinstance(expr, u.MaterialExpressionVectorParameter)
                  and expr.get_editor_property('use_custom_primitive_data')}
        assert params == {'Dent' + param: i * 4 for i, param in enumerate(indices)}, params
        for kind in (u.MaterialExpressionVectorParameter, u.MaterialExpressionScalarParameter):
            fields = {str(expr.get_editor_property('parameter_name')) for expr in nodes if isinstance(expr, kind)}
            original = {str(expr.get_editor_property('parameter_name')) for expr in lib.get_material_expressions(source)
                        if isinstance(expr, kind)}
            assert original <= fields, (name, original - fields)
        u.log('RIVWAY DENT GRAPH PASS ' + name + ' ' + str(params))
        if compile_shaders:
            errors = lib.recompile_material(mat)
            assert not errors, (name, errors)
            u.log('RIVWAY DENT SHADER PASS ' + name)
        return
    mat = clone_finish(source, name)

    def node(kind, x, y, **settings):
        value = lib.create_material_expression(mat, getattr(u, 'MaterialExpression' + kind), x, y)
        for setting, data in settings.items():
            value.set_editor_property(setting, data)
        return value

    def custom(label, code, x, y, **links):
        inputs = []
        for pin in links:
            item = u.CustomInput()
            item.set_editor_property('input_name', pin)
            inputs.append(item)
        value = node('Custom', x, y, description=label, code=code, inputs=inputs,
                     output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
        for pin, link in links.items():
            connect(link, value, pin)
        return value

    def transform(value, target, y):
        shifted = node('Transform', -560, y,
                       transform_source_type=u.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL,
                       transform_type=target)
        connect(value, shifted)
        return shifted

    inputs = dict(P=node('LocalPosition', -1370, 1170, included_offsets=u.PositionIncludedOffsets.EXCLUDE_OFFSETS))
    for index, param in enumerate(indices):
        inputs[param] = node('VectorParameter', -1370, 1360 + index * 190, parameter_name='Dent' + param,
                             use_custom_primitive_data=True, primitive_data_index=index * 4)
    moved = custom('Local crush', dent + """
        float3 outward = door ? float3(0., sign(P.y), 0.) : float3(sign(P.x), 0., 0.);
        return -outward * (depth * falloff * falloff);
    """, -920, 1340, **inputs)
    space = u.MaterialVectorCoordTransform
    world = transform(moved, space.TRANSFORM_WORLD, 1340)
    assert lib.connect_material_property(world, '', prop.MP_WORLD_POSITION_OFFSET)
    if key == 'Enamel':
        # WPO does not bend the original normals. Differentiate the same
        # surface so clearcoat reflections follow the indentation too.
        slope = custom('Paint slope', dent + """
            return -4. * depth * falloff * d * inv;
        """, -920, 1760, **inputs)
        normal = custom('Bent clearcoat', 'return normalize(float3(Slope.xy, 1.));', -310, 1760,
                        Slope=transform(slope, space.TRANSFORM_TANGENT, 1760))
        assert lib.connect_material_property(normal, '', prop.MP_NORMAL)

    assert assets.save_loaded_asset(mat, False)
    assert lib.get_material_property_input_node(mat, prop.MP_WORLD_POSITION_OFFSET) == world
    assert all(inputs[param].get_editor_property('primitive_data_index') == i * 4
               for i, param in enumerate(indices))
    u.log('RIVWAY DENT MATERIAL PASS ' + name)


if '-CabinDentsOnly' in u.SystemLibrary.get_command_line():
    build(surfaces, 'CabinGlass')
else:
    if '-DonorDentsOnly' not in u.SystemLibrary.get_command_line():
        build(fleet, 'Enamel')
        build(surfaces, 'Coach')
        build(surfaces, 'CabinGlass')
    build('/Game/Models/Vehicles/Donors', 'Donor')
