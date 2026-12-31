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
indices = ('HitA', 'HitB', 'HitC', 'HitD', 'HitE', 'HitF', 'AnglesA', 'AnglesB', 'Burn')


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


# Six independent, continuous contact patches, in component centimetres.
# Each stores x, y and peak displacement. The angle of the impact plane
# sets the inward motion even at a bumper corner or during an oblique hit.
dent = """
float3 patches[6] = {HitA, HitB, HitC, HitD, HitE, HitF};
float directions[6] = {AnglesA.x, AnglesA.y, AnglesA.z, AnglesB.x, AnglesB.y, AnglesB.z};
float3 bend=0., gradient=0.;
float stress=0.;
[unroll] for(int i=0;i<6;i++)
{
    float depth=patches[i].z;
    if(depth<=0.) continue;
    float2 n=float2(cos(directions[i]),sin(directions[i]));
    float2 t=float2(-n.y,n.x);
    float2 delta=P.xy-patches[i].xy;
    float3 inv=rcp(float3(29.+depth*2.0,1.08*(32.+depth*3.2),23.+depth*1.9));
    float3 d=float3(dot(delta,n),dot(delta,t),P.z-(46.+depth*.74))*inv;
    float q=saturate(1.-dot(d,d));
    float f=depth*q*q;
    bend.xy-=n*f;
    stress+=f;
    float3 g=-4.*depth*q*d*inv;
    gradient+=float3(n*g.x+t*g.y,g.z);
}
"""


# Local centimetres keep all shards fixed to the car across LOD changes.
# UV2 distinguishes the lamp covers in the shared glass slot. Burn.y is
# the per-wreck seed. The three outputs are edge light, holes and soot.
fracture = """
if(Burn.x<=0. || Kind.y<.7) return float3(0.,0.,0.);
// Use the actual pane plane. An angular projection stretches the
// centre of the windshield and puts the fracture outside low sports cars.
float3 N=normalize(cross(ddx(P),ddy(P))+float3(1.e-8,0.,0.));
bool side=abs(N.y)>.68;
float seed=Burn.y+(side ? sign(P.y)*1.7 : sign(P.x)*3.1);
float rise=P.z-103.-5.*cos(1.7*seed);
float2 uv=side ? float2(P.x,rise) : float2(P.y,rise-.48*(abs(P.x)-56.));
float centre=side ? clamp(Impact.x*.54,-52.,22.) : clamp(Impact.y*.34,-35.,35.);
float2 q=uv-float2(centre+6.*sin(2.1*seed),0.);
float r=length(q);
float aa=clamp(.45*length(fwidth(uv)),.06,1.9);
float2 warp=q+.25*sin(q.yx*.92+seed)+.08*sin(q.yx*2.6);
float2 tile=warp/(side ? 5.4 : 6.6)+seed;
float2 cell=floor(tile),f=frac(tile);
float first=8.,second=8.,shard=0.;
[unroll] for(int y=-1;y<=1;y++) [unroll] for(int x=-1;x<=1;x++)
{
    float2 offset=float2(x,y);
    float2 index=cell+offset;
    float3 h=frac(index.xyx*float3(.1031,.11369,.13787));
    h+=dot(h,h.yzx+19.19);
    float3 rnd=frac((h.xxy+h.yzz)*h.zyx);
    float2 v=offset+.09+.82*rnd.xy-f;
    float d=dot(v,v);
    if(d<first) { second=first; first=d; shard=rnd.z; }
    else second=min(second,d);
}
float edge=(sqrt(second)-sqrt(first))*(side ? 2.7 : 3.3);
float t=atan2(warp.y,warp.x)+seed;
float radius=r*(1.+.12*sin(3.*t)+.068*cos(7.*t));
float cluster=1.-smoothstep(4.,side ? 31. : 23.,radius);
float fissure=(1.-smoothstep(.015,.115+aa,edge))*(.24+.64*shard);
float theta=t+.062*sin(5.*t)+.028*cos(9.*t);
float crackPhase=theta*2.069014+.065*sin(.33*r+3.*t)+.013*sin(1.8*r+5.*t);
float spoke=abs(frac(crackPhase)-.5)*r*.48332;
float ray=(1.-smoothstep(.01,.135+aa,spoke))*(1.-smoothstep(15.,55.+23.*cos(3.*t+2.*seed),r));
float rings=abs(frac(1.74*sqrt(radius+.05)+.15*sin(t*5.))-.5)*sqrt(radius+.05);
float arc=(1.-smoothstep(.01,.095+aa,rings))*smoothstep(-.4,.6,sin(6.*t+r*.27))*cluster;
float core=1.-smoothstep(.8,3.5+aa,radius);
float holes=smoothstep(.95-.38*Burn.x,.98-.38*Burn.x,shard)*cluster;
float fade=1.-smoothstep(.65,1.9,aa);
float cracks=max(max(ray,arc),fissure*(cluster+(side ? .19 : .045)));
return float3(cracks*fade,max(core,holes),.33+.26*shard);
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
        if key == 'CabinGlass':
            assert any(isinstance(expr, u.MaterialExpressionCustom)
                       and fracture in expr.get_editor_property('code') for expr in nodes)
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
        return bend*min(1.,11./max(.01,length(bend)));
    """, -920, 1340, **inputs)
    space = u.MaterialVectorCoordTransform
    world = transform(moved, space.TRANSFORM_WORLD, 1340)
    assert lib.connect_material_property(world, '', prop.MP_WORLD_POSITION_OFFSET)
    if key == 'CabinGlass':
        shards = custom('Shattered safety glass', fracture, -630, 2100,
                        P=inputs['P'], Burn=inputs['Burn'], Impact=inputs['HitA'], Kind=node('TextureCoordinate', -1050, 2160, coordinate_index=2))
        for slot, label, code in (
            (prop.MP_OPACITY, 'Missing fragments', 'return (Original.x*(1.-Shards.y)).xxx;'),
            (prop.MP_EMISSIVE_COLOR, 'Fracture glints',
             'return Original*(1.-Shards.z)+Shards.x*float3(.24,.277,.29);')
        ):
            original = lib.get_material_property_input_node(mat, slot)
            blend = custom(label, code, -240, 2220 if slot == prop.MP_OPACITY else 2070,
                           Original=original, Shards=shards)
            assert lib.connect_material_property(blend, '', slot)
    else:
        # Blend exposed primer into the bent metal. Cold wrecks lose the
        # factory paint and lamp emission gradually as the fire dies out.
        for slot in (prop.MP_BASE_COLOR, prop.MP_EMISSIVE_COLOR):
            original = lib.get_material_property_input_node(mat, slot)
            if not original:
                continue
            output = lib.get_material_property_input_node_output_name(mat, slot)
            base = slot == prop.MP_BASE_COLOR
            code = (dent + '''
                float2 p=float2(P.x+P.y,P.z);
                float grain=frac(52.982*frac(dot(floor(p*2.11),float2(.06711,.005837))));
                float band=floor(p.y*1.72+.075*p.x+.13*sin(p.x*.61));
                float cut=frac(sin(band*19.32)*700.33);
                float stripe=cut*abs(sin(p.y*3.1+.127*p.x+grain*.27));
                float chips=smoothstep(.82,4.7,stress)*smoothstep(.62,.94,stripe)*grain;
                float3 coat=lerp((float3)Original,float3(.16,.139,.115),chips*.89);
                float soot=sin(P.z*.181+cos(P.y*.14))*sin(.085*p.x+.75*sin(.46*P.z));
                float ash=.021+.027*grain+.018*soot;
                return lerp(coat,float3(ash,ash*.87,ash*.74),saturate(Burn.x*(1.45+.35*soot)));
            ''' if base else 'return (float3)Original*(1.-saturate(Burn.x));')
            # Reconnect a named RGB pin when the original expression is
            # multi-output, such as a texture or a material function.
            links = dict(inputs) if base else dict(Burn=inputs['Burn'])
            blend = custom('Pressed paint' if base else 'Burnt lamp', code, -220, 2210 if base else 2430,
                           Original=original, **links)
            if output:
                connect(original, blend, 'Original', output)
            assert lib.connect_material_property(blend, '', slot)
        for slot, target in ((prop.MP_ROUGHNESS, .93), (prop.MP_METALLIC, .033), (prop.MP_SPECULAR, .14)):
            original = lib.get_material_property_input_node(mat, slot)
            if not original:
                continue
            pin = lib.get_material_property_input_node_output_name(mat, slot)
            blend = custom('Heat damage', 'return lerp(Original.x, ' + str(target) + ', saturate(Burn.x)).xxx;',
                           40, 2560, Original=original, Burn=inputs['Burn'])
            if pin:
                connect(original, blend, 'Original', pin)
            assert lib.connect_material_property(blend, '', slot)
    if key == 'Enamel':
        # WPO does not bend the original normals. Differentiate the same
        # surface so clearcoat reflections follow the indentation too.
        slope = custom('Paint slope', dent + """
            return gradient*min(1.,11./max(.01,stress));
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
