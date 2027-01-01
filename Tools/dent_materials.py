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
    settings = ('two_sided', 'blend_mode', 'shading_model')
    if name == 'M_DentedCabinGlass':
        settings += ('translucency_pass', 'output_translucent_velocity', 'opacity_mask_clip_value')
    for setting in settings:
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
                 prop.MP_CUSTOM_DATA0, prop.MP_CUSTOM_DATA1,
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
float shape[6] = {ShapeA, ShapeB, ShapeC, ShapeD, ShapeE, ShapeF};
float3 bend=0.;
float stress=0.;
[unroll] for(int i=0;i<6;i++)
{
    float depth=patches[i].z;
    float2 delta=P.xy-patches[i].xy;
    if(depth<=0. || dot(delta,delta)>11500.) continue;
    float2 n=float2(cos(directions[i]),sin(directions[i]));
    float2 t=float2(-n.y,n.x);
    // See Car::ContactPatch::Shape. The old format has no contact plane.
    uint info=(uint)round(shape[i]);
    float h=info ? 24.+(info&63u) : 48.+depth*.57;
    float width=info ? ((info>>6)&31u)*4. : 24.;
    float drag=info ? (float(info>>11)-15.)/15. : 0.;
    float along=dot(delta,t);
    float inward=dot(delta,n);
    float broad=saturate(width*.008);
    float halfSpan=31.+2.6*depth+.19*width+abs(drag)*12.;
    float v=(P.z-h)/(17.+1.86*depth+.05*width);
    float u=(along-v*drag*6.)/halfSpan;
    float z=inward/(34.+depth*2.7);
    // The contact face flattens the panel between its ends. Ease out
    // separately across and along the crease, without a circular rim.
    u/=1.+.26*drag*clamp(u,-1.,1.);
    float crease=v+.18*u*drag+.11*u*u+.05*u;
    float section=crease*(1.+.16*u-.12*clamp(crease,-1.,1.));
    float lateral=u*u*lerp(1.,u*u,.35+.54*broad);
    float support=saturate(1.-lateral);
    float band=saturate(1.-section*section-z*z);
    float panel=support*support*(1.+.72*lateral);
    float core=band*band*band*(1.+1.33*(1.-band));
    float compression=1.-smoothstep(.0,.22+.19*broad,abs(crease));
    float f=depth*panel*core*(.78+.22*compression);
    // Metal gathers in short folds above and below the impact line.
    // A glancing contact shifts the upper fold towards the trailing end.
    float fold=1.-smoothstep(.0,.34,abs(section-.55-.18*u));
    float lower=1.-smoothstep(.0,.27,abs(section+.59-.13*u));
    float lip=depth*panel*band*(.091*fold*(1.-drag*u)+.051*lower);
    bend.xy+=n*(lip-f)+t*(.19*drag*f);
    bend.z+=f*(.21*crease-.055*drag*u);
    stress+=f;
}
// A single trilinear rest shape spans all panels and all mesh LODs.
// Four codes per cm. Alpha stores plastic strain even during spring recoil.
[branch] if(FlexActive>.5)
{
    float3 g=clamp(P*.125+float3(36.,16.,1.),0.,float3(72.,32.,24.));
    float2 uv=(float2(g.x,g.y+floor(g.z)*33.)+.5)/float2(73.,825.);
    float4 lo=Texture2DSampleLevel(PanelGrid,PanelGridSampler,uv,0.);
    float4 hi=Texture2DSampleLevel(PanelGrid,PanelGridSampler,uv+float2(0.,1./25.),0.);
    float4 field=lerp(lo,hi,frac(g.z))*255.;
    // Retain the fine folds smaller than one grid cell at the main contacts.
    bend=(field.rgb-128.)/4.+.18*bend;
    stress=max(stress,field.a/8.);
}
bend*=min(1.,31./max(.01,length(bend)));
"""


# Differentiate a C2-continuous reconstruction instead of the piecewise
# linear vertex field. Four bilinear taps per Z slice reproduce a separable
# cubic B-spline on the existing grid. Clamp inside each slice of the atlas.
shading_field = """
    float3 base=floor(g), t=g-base, q=1.-t;
    float3 a=q*q*q/6.;
    float3 b=(4.-6.*t*t+3.*t*t*t)/6.;
    float3 c=(4.-6.*q*q+3.*q*q*q)/6.;
    float3 d=t*t*t/6.;
    float2 leftWeight=a.xy+b.xy;
    float2 at0=clamp(base.xy-a.xy/leftWeight,0.,float2(72.,32.));
    float2 at1=clamp(base.xy+1.+d.xy/(c.xy+d.xy),0.,float2(72.,32.));
    float4 zWeights=float4(a.z,b.z,c.z,d.z);
    float4 field=0.;
    [unroll] for(int layer=0;layer<4;++layer)
    {
        float2 origin=float2(.5,.5+33.*clamp(base.z+layer-1.,0.,24.));
        float2 texel=1./float2(73.,825.);
        float4 p00=Texture2DSampleLevel(PanelGrid,PanelGridSampler,(origin+at0)*texel,0.);
        float4 p10=Texture2DSampleLevel(PanelGrid,PanelGridSampler,(origin+float2(at1.x,at0.y))*texel,0.);
        float4 p01=Texture2DSampleLevel(PanelGrid,PanelGridSampler,(origin+float2(at0.x,at1.y))*texel,0.);
        float4 p11=Texture2DSampleLevel(PanelGrid,PanelGridSampler,(origin+at1)*texel,0.);
        field+=lerp(lerp(p11,p01,leftWeight.x),lerp(p10,p00,leftWeight.x),leftWeight.y)*zWeights[layer];
    }
    field*=255.;
"""
slope = dent[:dent.index('    float2 uv=(float2(g.x')] + shading_field + dent[dent.index('    // Retain the fine folds'):]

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
        grids = [expr for expr in nodes if isinstance(expr, u.MaterialExpressionTextureObjectParameter)
                 and str(expr.get_editor_property('parameter_name')) == 'PanelGrid']
        assert len(grids) == 1 and grids[0] in lib.get_inputs_for_material_expression(mat, crush[0])
        assert grids[0].get_editor_property('sampler_type') == u.MaterialSamplerType.SAMPLERTYPE_MASKS
        if key != 'CabinGlass':
            assert any(isinstance(expr, u.MaterialExpressionCustom)
                       and slope in expr.get_editor_property('code') for expr in nodes), name
        if key == 'CabinGlass':
            for slot in (source, mat):
                assert slot.get_editor_property('output_translucent_velocity')
                assert slot.get_editor_property('translucency_pass') == u.MaterialTranslucencyPass.MTP_BEFORE_DOF
                assert slot.get_editor_property('opacity_mask_clip_value') == .5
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
            if isinstance(link,tuple):
                connect(link[0], value, pin, link[1])
            else:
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
    # Alpha was unused on the six hit vectors. It carries the height,
    # sliding direction and width of contact, leaving old assets at zero.
    for hit in indices[:6]:
        inputs['Shape'+hit[-1]] = (inputs[hit], 'A')
    inputs['FlexActive'] = (inputs['Burn'], 'A')
    inputs['PanelGrid'] = node('TextureObjectParameter', -1370, 3120, parameter_name='PanelGrid',
                               texture=u.load_asset(surfaces+'/T_Flint_ORM'),
                               sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
    moved = custom('Local crush', dent + """
        return bend;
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
                // The contact breaks paint in small clusters. Vary both axes
                // over the hood so a horizontal panel never becomes one stripe.
                float2 uv=float2(p.x*.09,(p.y+.23*P.x-.09*P.y)*.28);
                uv.y+=.24*sin(uv.x*1.86)+.085*grain;
                float2 cell=floor(uv);
                float cut=frac(52.982*frac(dot(cell,float2(.06711,.005837))));
                float2 q=frac(uv)-.5;
                q.y+=q.x*(cut-.78);
                float strain=smoothstep(3.,14.,stress);
                float scratch=saturate(1.-dot(q*q,float2(4.,34.)));
                float chip=smoothstep(.85,1.12,cut+.22*grain);
                float chips=strain*chip*(.18+.82*scratch);
                float3 primer=lerp(float3(.055,.051,.047),float3(.31,.29,.27),grain);
                float3 coat=lerp((float3)Original*(1.-.26*strain),primer,chips);
                float soot=sin(P.z*.181+cos(P.y*.14))*sin(.085*p.x+.75*sin(.46*P.z));
                // Carbon spreads from the engine bay. Both endpoints are
                // exact even on the cooler side or under a mottled patch.
                float nearFire=clamp(P.x*Burn.z*.0045,-1.,1.);
                float t=saturate(Burn.x);
                float carbon=saturate(t+t*(1.-t)*(.83*nearFire+.46*soot+.21));
                float ash=.011+.015*grain+.009*soot;
                return lerp(coat,float3(ash,ash*.87,ash*.74),carbon);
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
    if key in ('Enamel','Coach','Donor'):
        # Differentiate the same deformed surface used by the vertex stage.
        # Reorient in tangent space and retain leather, flake and trim detail.
        original = lib.get_material_property_input_node(mat, prop.MP_NORMAL)
        if original:
            tilt = custom('Panel slope', slope + """
                float3 before=cross(ddx(P),ddy(P));
                float3 after=cross(ddx(P+bend),ddy(P+bend));
                float3 rest=before*rsqrt(max(1.e-16,dot(before,before)));
                float3 deformed=after*rsqrt(max(1.e-16,dot(after,after)));
                return (deformed-rest)*smoothstep(.06,1.5,stress);
            """, -920, 1760, **inputs)
            side = custom('Surface winding', """
                return normalize(cross(ddx(P),ddy(P))+float3(1.e-12,0.,0.));
            """, -920, 1920, P=inputs['P'])
            normal = custom('Bent panel', """
                return normalize(Original+Tilt*sign(Rest.z));
            """, -310, 1760, Original=original,
                Tilt=transform(tilt,space.TRANSFORM_TANGENT,1760),
                Rest=transform(side,space.TRANSFORM_TANGENT,1920))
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
        if '-PaintDentsOnly' not in u.SystemLibrary.get_command_line():
            build(surfaces, 'CabinGlass')
    build('/Game/Models/Vehicles/Donors', 'Donor')
