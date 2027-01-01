"""Build the unlit, depth-tested material for tyre smoke and dislodged debris."""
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
# U selects the type of airborne primitive. The lit prints are baked separately
# by scenery/tread.py. Sparks, debris, water spray and smoke share one draw.
contact = node(u.MaterialExpressionDepthFade, -820, 360)
contact.set_editor_property("fade_distance_default", 31.)
contact.set_editor_property("opacity_default", 1.)
alpha = custom("Water spray, dust and debris", """
float u=frac(UV.x);
float2 q=float2(u,UV.y)*2.-1.;
float2 width=fwidth(q);
if (UV.x>41.5) {
    // 42 contact glow, 44 flaked finish, 46 water filament, 48 grit,
    // 50 loose powder, 52 wood fibres, 54 plant husk, 56 broken stone.
    float a=clamp(.34*(width.x+width.y),.032,.42);
    if (UV.x<43.5) {
        float r2=dot(q,q);
        return OpacityIn*saturate(1.-r2)*exp2(-6.5*r2)*lerp(.38,1.,SurfaceFade);
    }
    if (UV.x<45.5) {
        float d=max(abs(q.x+.35*q.y)-.78,abs(q.y-.12*q.x)-.61);
        d=max(d,.79*q.x+.66*q.y-.59);
        return OpacityIn*(1.-smoothstep(-a,a,d));
    }
    if (UV.x<47.5) {
        float radius=abs(q.x)*lerp(2.9,1.2,UV.y);
        return OpacityIn*saturate(1.-radius*radius)*saturate(1.-q.y*q.y);
    }
    if (UV.x<49.5) {
        float d=max(abs(q.x-.31*q.y)-.67,abs(q.y+.19*q.x)-.72);
        return OpacityIn*(1.-smoothstep(-a,a,d));
    }
    if (UV.x<51.5) {
        float2 g=q+float2(.614,-.337)*Tint.r;
        float2 tide=sin(g.yx*4.7+g*3.1+Tint.gb*5.21);
        float2 r=q+.16*tide+.084*sin(g*12.3+tide.yx*2.8);
        float2 grain=sin(27.*r+1.9*sin(15.*g.yx));
        float detail=grain.x*grain.y*(1.-smoothstep(.09,.23,a));
        float opacity=saturate(1.-dot(r,r))*saturate(1.-dot(q,q));
        return OpacityIn*opacity*(.82+.1*tide.x+.096*detail)*lerp(.13,1.,SurfaceFade);
    }
    if (UV.x<53.5) {
        float fibre=abs(q.y+.29*q.x+.053*sin(q.x*14.));
        return OpacityIn*(1.-smoothstep(-a,a,fibre+.49*abs(q.x)-.79));
    }
    if (UV.x<55.5) {
        float edge=abs(q.y+.24*sin(q.x*3.7))+q.x*q.x-.78;
        return OpacityIn*(1.-smoothstep(-a,a,edge));
    }
    float d=max(max(abs(q.x+.32*q.y)-.74,abs(q.y-.13*q.x)-.79),
                max(.39*q.x-q.y-.66,q.x+.62*q.y-.93));
    return OpacityIn*(1.-smoothstep(-a,a,d+.052*sin(12.8*q.x+3.4*q.y)));
}
if(UV.x>39.5) {
    float2 eddy=sin(5.4*q.yx+3.2*q+Tint.b*8.);
    float2 billow=q+.18*eddy+.096*sin(q.yx*13.+eddy*2.1)+.034*sin(q*28.+eddy*5.);
    float falloff=saturate(1.-dot(q,q));
    float density=saturate(1.1-dot(billow,billow));
    return OpacityIn*SurfaceFade*falloff*density*(.85+.15*eddy.x);
}
if(UV.x>31.5) {
    // Vertex colour encodes parcel age and phase. Distort the silhouette
    // and its luminous core together, advecting detail from base to tip.
    float y=saturate(UV.y);
    float phase=Tint.b*6.283;
    float flow=10.*y-6.*Tint.r+phase;
    float warp=sin(flow+q.x*2.2)+.48*sin(2.36*flow-q.x*4.6+phase);
    float x=q.x+(.065+.108*y)*warp;
    float edge=abs(x)/(.89-.64*y)+.101*sin(q.x*14.+flow)+.073*sin(2.3*flow);
    float fadeY=smoothstep(.0,.19,y)*(1.-smoothstep(.49,1.,y));
    return OpacityIn*lerp(.27,1.,SurfaceFade)*fadeY*
        (1.-smoothstep(.91,1.,abs(q.x)))*(1.-smoothstep(.23,1.,edge));
}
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
float fade=saturate(1.-dot(q,q));
if (UV.x>3.5 && UV.x<5.5) {
    float strip=abs(q.x)*(1.11+.97*UV.y);
    return OpacityIn*saturate(1.-strip*strip)*saturate(1.-q.y*q.y)*(.48+.52*(1.-UV.y));
}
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
    "UV": (uv, ""), "OpacityIn": (color, "A"), "Tint": (color, ""), "SurfaceFade": (contact, "")})
light = custom("Dust albedo and glowing sparks", """
if (UV.x>41.5) {
    float2 p=float2(frac(UV.x),UV.y)*2.-1.;
    if (UV.x<43.5) return Tint*(1.8+4.2*exp2(-29.*dot(p,p)));
    if (UV.x<45.5) {
        float edge=1.-smoothstep(.025,.14,abs(p.x+.35*p.y-.63));
        return Tint*(.41+.32*step(.07,p.x+p.y))+.41*edge;
    }
    if (UV.x<47.5) return Tint*(.44+1.12*saturate(.91-p.y-p.x*p.x));
    if (UV.x<49.5) return Tint*(.56+.33*step(.1,p.y-.49*p.x));
    if (UV.x<51.5) return Tint*(.52-.095*p.y+.083*p.x);
    if (UV.x<53.5) return Tint*(.5+.22*sin(19.*p.y+2.*p.x)+.1*p.x);
    if (UV.x<55.5) return Tint*(.46+.31*abs(p.y)+.22*p.x);
    float facet=step(-.12,p.x+.34*p.y)+step(.14,p.y-.71*p.x);
    return Tint*(.26+.33*facet);
}
if(UV.x>39.5) {
    float y=saturate(UV.y);
    float heat=Tint.g*(1.-y);
    return float3(.026,.024,.023)*(.63+.8*y)+heat*heat*float3(.68,.13,.011);
}
if(UV.x>31.5) {
    float y=saturate(UV.y);
    float u=2.*frac(UV.x)-1.;
    float phase=Tint.b*6.283;
    float flow=10.*y-6.*Tint.r+phase;
    float x=u+(.065+.108*y)*(sin(flow+u*2.2)+.48*sin(2.36*flow-u*4.6+phase));
    float hot=saturate(1.3-abs(x)*1.74-.98*y-.72*Tint.r);
    float3 amber=lerp(float3(1.41,.041,.003),float3(9.7,2.27,.076),hot);
    return (amber+hot*hot*hot*float3(3.9,4.3,1.28))*(.63+.51*Tint.g);
}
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
if(UV.x>3.5 && UV.x<5.5) {
    float core=1.-smoothstep(.015,.312,abs(frac(UV.x)-.5));
    return Tint*(4.38+8.71*core)+float3(2.6,1.21,.63)*core*core*(1.-UV.y);
}
float2 q=float2(frac(UV.x),UV.y)*2.-1.;
if(UV.x>11.5 && UV.x<15.5) return Tint*(.21+.33*saturate(.44+q.y-.41*q.x));
return Tint*(UV.x>5.5 ? .51 : .81)*(.93-.17*dot(q,q));
""", -130, u.CustomMaterialOutputType.CMOT_FLOAT3, {"UV": (uv, ""), "Tint": (color, "")})
assert lib.connect_material_property(alpha, "", u.MaterialProperty.MP_OPACITY)
assert lib.connect_material_property(light, "", u.MaterialProperty.MP_EMISSIVE_COLOR)
assert u.EditorAssetLibrary.save_loaded_asset(material, False)
u.log("MATERIAL " + name + " saved")
