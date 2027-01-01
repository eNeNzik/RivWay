"""Wheel-free exterior meshes. Run with UE's Python commandlet and legacy FBX.

RIVWAY_DONORS unset imports all bodies. A space-separated list selects meshes.
Previews imports the 20 menu images. Verify reads all 30 meshes and 20 images
without modifying them. Verify GT3 or Verify Previews checks just that subset.
Finish updates the master, instances and linear maps without replacing meshes.
Mesh imports the new geometry with previously verified source textures.
"""
import json
import os
from pathlib import Path
import re
import sys

import unreal as u

root=Path(os.environ.get('RIVWAY_ASSETS',Path(__file__).resolve().parents[1]))
source=root/'Saved/Scenery/Donors'
sys.path.insert(0,str(root/'Tools'/'autoshop'))
from donor_stations import STATIONS
dest='/Game/Models/Vehicles/Donors'
assets=u.EditorAssetLibrary
tools=u.AssetToolsHelpers.get_asset_tools()
editor=u.get_default_object(u.StaticMeshEditorSubsystem)
lib=u.MaterialEditingLibrary
mp=u.MaterialProperty
levels=((1.,1.),(.54,.262),(.235,.088),(.095,.031))
controls=('Repaint','Brake','Dirt','Law','Stripe')

# Measured on the two orthographic projections of each source atlas.
# Each lens runs from the inner to the outer half-width, at a fraction
# of roof height. The last pair is the rise towards the outer edge.
lamps={
    'Challenger':(.47,.76,.451, .44,.69,.628, .027,.004),
    'M4':        (.44,.76,.499, .43,.72,.637, .051,.022),
    'GT3':       (.51,.79,.497, .43,.76,.606, .099,.005),
    'RS5':       (.46,.756,.474,.51,.733,.626,.052,.022),
    'Stingray':  (.36,.66,.486, .18,.648,.664,.048,-.012),
    'Huayra':    (.46,.714,.452,.48,.694,.624,.062,.029),
    'F8':        (.47,.753,.521,.12,.738,.676,.096,.009),
    'M750':      (.49,.744,.493,.35,.727,.618,.065,.017),
    'Chiron':    (.49,.766,.491,.03,.688,.646,.091,-.031),
    'Revuelto':  (.50,.74,.49,  .23,.689,.517,.087,-.046),
    'Charger':   (.443,.721,.447,.448,.69,.529,.023,.009),
    'M5':        (.46,.739,.458,.451,.752,.597,.043,.022),
    'Panamera':  (.487,.822,.485,.41,.745,.606,.056,.014),
    'RS6':       (.473,.76,.474,.45,.73,.599,.044,.022),
    'ZR1':       (.503,.776,.524,.47,.723,.667,.119,.026),
    'Utopia':    (.493,.775,.539,.0,.803,.688,.103,.006),
    'F812':      (.491,.811,.496,.38,.731,.641,.092,-.016),
    'Senna':     (.553,.827,.491,.49,.761,.53,.112,-.008),
    'Divo':      (.433,.687,.461,.338,.69,.58,.039,-.013),
    'STO':       (.463,.629,.487,.341,.642,.57,.117,.012),
    'Corolla':   (.463,.743,.467,.53,.716,.613,.041,.036),
    'Clio':      (.458,.752,.46,.552,.695,.609,.057,.024),
    'Octavia':   (.47,.746,.473,.466,.74,.581,.037,.023),
    'Maverick':  (.483,.713,.512,.668,.765,.572,.005,.001),
    'E450':      (.47,.724,.485,.43,.726,.608,.035,.014),
    'CRV':       (.464,.761,.505,.506,.764,.623,.037,.021),
    'Leaf':      (.416,.679,.471,.49,.735,.603,.056,.014),
    'Golf':      (.46,.736,.472,.51,.741,.624,.056,.013),
    'Soul':      (.432,.63,.552,.499,.653,.646,.008,.014),
    'ZAZ':       (.463,.786,.483,.456,.781,.536,.002,.001),
}


def roster(file):
    text=(root/'Source/RivWay'/file).read_text(encoding='utf-8')
    return re.findall(r'^\s*\{"[^"]+","[^"]+","(\w+)",\d{4},',text,re.M)


def configure(obj,**fields):
    for key,value in fields.items():
        obj.set_editor_property(key,value)
    return obj


def require(name,kind):
    obj=u.load_asset(dest+'/'+name)
    assert isinstance(obj,kind),(name,obj)
    return obj


def editable(name,kind,factory):
    if assets.does_asset_exist(dest+'/'+name):
        return require(name,kind)
    obj=tools.create_asset(name,dest,kind,factory())
    assert obj,name
    return obj


def make_material(liner):
    name='M_DonorLiner' if liner else 'M_Donor'
    mat=editable(name,u.Material,u.MaterialFactoryNew)
    lib.delete_all_material_expressions(mat)

    def node(kind,x,y,**props):
        return configure(lib.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y),**props)

    def wire(src,dst,pin=''):
        assert lib.connect_material_expressions(src,'',dst,pin),(src,dst,pin)

    def output(expr,prop):
        assert lib.connect_material_property(expr,'',prop),prop

    def shader(title,y,code,**inputs):
        pins=[configure(u.CustomInput(),input_name=k) for k in inputs]
        expr=node('Custom',-380,y,description=title,code=code.strip(),inputs=pins,
                  output_type=u.CustomMaterialOutputType.CMOT_FLOAT3)
        for key,value in inputs.items():
            wire(value,expr,key)
        return expr

    if liner:
        output(node('Constant3Vector',-380,0,constant=u.LinearColor(.012,.014,.018,1.)),mp.MP_BASE_COLOR)
        output(node('Constant',-380,160,r=.81),mp.MP_ROUGHNESS)
    else:
        # All three original atlases share the FBX corner UVs.
        atlas=node('TextureSampleParameter2D',-1100,-760,parameter_name='Albedo',
                   texture=u.load_asset('/Engine/EngineResources/DefaultTexture'),
                   sampler_type=u.MaterialSamplerType.SAMPLERTYPE_COLOR)
        space=u.MaterialPositionTransformSource
        local=node('TransformPosition',-1100,-430,transform_source_type=space.TRANSFORMPOSSOURCE_WORLD,
                   transform_type=space.TRANSFORMPOSSOURCE_LOCAL)
        wire(node('WorldPosition',-1450,-430),local)
        extents=node('VectorParameter',-1100,-250,parameter_name='Dimensions',
                     default_value=u.LinearColor(230.,95.,130.,1.))
        paint=node('VectorParameter',-1100,-80,parameter_name='Paint',default_value=u.LinearColor(1.,1.,1.,1.))
        params={key:node('ScalarParameter',-1100,90+140*i,parameter_name=key,default_value=0.)
                for i,key in enumerate(controls)}
        # Only an approximate paint mask can be inferred from a single
        # colour texture. Protect low values, specular highlights and lamps.
        rails=node('VectorParameter',-1100,1420,parameter_name='DoorStops',
                   default_value=u.LinearColor(.35,-.32,.67,1.))
        post=node('VectorParameter',-1100,1580,parameter_name='DoorPost',
                  default_value=u.LinearColor(1.,0.,0.,1.))
        factory=node('VectorParameter',-1100,1770,parameter_name='FactoryColour',
                     default_value=u.LinearColor(.08,.12,.31,1.))
        base=shader('Body paint and markings',-590,"""
float3 p=Body.xyz/Size.xyz;
float y=abs(p.y);
float3 c=Tex.rgb;
float hi=max(c.r,max(c.g,c.b)), lo=min(c.r,min(c.g,c.b));
float light=dot(c,float3(.213,.715,.072));
float mask=smoothstep(.035,.16,hi)*(1.-smoothstep(.65,.96,lo));
float flank=smoothstep(.65,.82,y);
// Paint over the old window silhouettes on the pillars and roof.
float upper=smoothstep(Doors.z-.067,Doors.z+.03,p.z)*(1.-smoothstep(.57,.79,abs(p.x)));
c=lerp(c,Stock.rgb*(.97+.28*saturate(light)),upper*.92);
mask=max(mask,upper);
mask*=1.-smoothstep(.77,.95,abs(p.x))*smoothstep(.29,.42,p.z);
float gain=clamp(.28+1.28*light+.38*(hi-lo),.28,1.15);
float3 tint=lerp(c,PaintRGB.rgb*gain,saturate(Amount));
if(Police>.5) {
    float x=Body.x,z=Body.z,y=abs(Body.y);
    float3 light=float3(.78,.828,.882),midnight=float3(.008,.019,.041);
    float shoulder=smoothstep(57.,72.,y);
    float door=shoulder*(1.-smoothstep(57.,58.5,abs(x-2.-(z-54.)*.386)));
    float belt=z+.079*x;
    float band=shoulder*(1.-smoothstep(2.8,3.5,abs(belt-32.)));
    float3 c=lerp(lerp(midnight,light,door),float3(.01,.14,.57),band);
    {
    float Pattern=Size.z<129. ? 5. : 4.;
"""+(root/'Tools/police_marks.ush').read_text(encoding='utf-8')+"""
    }
    tint=c*clamp(.67+gain*.43,.72,1.1);
    // Protect vents and lenses at the nose.
    mask=max(mask,smoothstep(.02,.12,hi-lo)*(1.-smoothstep(.57,.71,p.z)));
    mask=max(mask,door*smoothstep(.24,.38,p.z)*(1.-smoothstep(.51,.615,p.z)));
} else if(Pattern>.5) {
    float band=(1.-smoothstep(.087,.098,abs(y-.139)))*smoothstep(.52,.68,p.z);
    float3 ink=Pattern<1.5 ? float3(.91,.92,.95) :
               Pattern<2.5 ? float3(.005,.008,.012) : float3(.94,.027,.007);
    tint=lerp(tint,ink*gain,band);
}
float dust=saturate(Soil)*(1.-smoothstep(.08,.57,p.z));
return lerp(lerp(c,tint,mask),float3(.21,.151,.093),dust*.57);
""",Tex=atlas,Body=local,Size=extents,PaintRGB=paint,Doors=rails,Stock=factory,Amount=params['Repaint'],
                    Police=params['Law'],Pattern=params['Stripe'],Soil=params['Dirt'])
        # Draw fine light guides in local space so they stay aligned as
        # the wheels steer, LODs change and texture resolution drops.
        def guide(name,y):
            return node('VectorParameter',-1100,y,parameter_name=name,
                        default_value=u.LinearColor(.45,.73,.5,1.))
        lens=dict(Body=local,Size=extents,Front=guide('HeadGuide',900),
                  Rear=guide('TailGuide',1050),Sweep=guide('LampSweep',1200))
        profile="""
float3 p=Body.xyz/Size.xyz;
float3 anchor=p.x>0. ? Front.rgb : Rear.rgb;
float d=abs(p.y);
float along=(d-anchor.x)/(anchor.y-anchor.x);
float turn=p.x>0. ? Sweep.r : Sweep.g;
float rise=turn*(along-.5)+abs(turn)*.5*(along*along-along);
float h=p.z-anchor.z-rise;
float edge=abs(along-.5);
float span=(1.-smoothstep(.46,.51,edge))*smoothstep(.683,.82,abs(p.x));
float mask=span*(1.-smoothstep(.024,.034,abs(h)+.047*edge*edge));
"""
        coating=shader('Panel gaps, handles, grille and lamp bezels',-210,
            profile+(root/'Tools/donor_finish.ush').read_text(encoding='utf8'),
            Coat=base,Doors=rails,Post=post,**lens)
        stop=shader('LED guides and brake lamps',40,profile+"""
float tail=smoothstep(.75,.93,-p.x)*smoothstep(.22,.36,p.z)*(1.-smoothstep(.62,.78,p.z));
float red=smoothstep(.04,.24,Tex.r-2.*max(Tex.g,Tex.b));
float ledBar=span*(1.-smoothstep(.004,.009,abs(h+.008)+.019*edge*edge));
float projector=mask*(1.-smoothstep(.008,.015,length(float2((along-.39)*.21,h-.006))));
float3 beam=p.x>0. ? float3(.86,1.,1.18)*(1.73*ledBar+3.74*projector) :
    float3(1.,.012,.006)*((1.29+5.*Pedal)*ledBar+.19*mask);
return beam+float3(3.4,.055,.012)*tail*red*saturate(Pedal);
""",Tex=atlas,Pedal=params['Brake'],**lens)
        output(coating,mp.MP_BASE_COLOR)
        rain=node('VectorParameter',-1100,2276,parameter_name='PanelWater',
                  default_value=u.LinearColor(0.,1.,0.,1.))
        beads=shader('Rain beads',2350,(root/'Tools/vehicle_rain.ush').read_text(encoding='utf-8'),
                     Panel=rain,Body=local)
        reflection=shader('Lacquer strip reflections',258,"""
float3 r=reflect(-V,N);
float edge=pow(1.-saturate(abs(dot(N,V))),4.);
float gloss=smoothstep(.005,.13,dot(Colour,float3(.213,.715,.072)));
if(P.z<=140000.) return Beams+float3(.612,.764,.92)*Panel.g*
    (Panel.r*(.013+.051*edge)*saturate(.69+.65*r.z)+max(0.,Beads.z)*.241);
float3 sheen;
{
    float3 p=P*.01-float3(0,0,1500);
    float3 t=(sign(r)*float3(14,12,9)-p)*sign(r)/max(.001,abs(r));
    float3 hit=p+r*max(0.,min(t.x,min(t.y,t.z)));
    float a=t.x<t.y ? hit.y : hit.x;
    float pane=smoothstep(1.96,2.24,hit.z)*(1.-smoothstep(4.4,4.63,hit.z));
    float stripe=1.-smoothstep(.52,.84,abs(abs(hit.y)-3.5));
    sheen=.035*float3(.61,.77,1.)+stripe*smoothstep(8.6,9.,hit.z)*float3(.62,.74,.88)
         +pane*float3(.44,.33,.24)*(.41+.59*smoothstep(.017,.06,abs(frac(.47*a)-.5)));
}
return Beams+Colour*.31+sheen*(.22+.61*gloss)*(.56+edge)*(1.-.84*Soil);
""",Colour=coating,Beams=stop,Soil=params['Dirt'],N=node('PixelNormalWS',-950,1723),
                       V=node('CameraVectorWS',-950,1904),P=node('WorldPosition',-950,2066),
                       Panel=rain,Beads=beads)
        output(reflection,mp.MP_EMISSIVE_COLOR)
        normal=node('TextureSampleParameter2D',-380,420,parameter_name='NormalMap',
                    texture=require('T_NormalGT3',u.Texture2D),
                    sampler_type=u.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        output(shader('Retain scan relief without baked dents',596,
                      'return normalize(float3(M.xy*.39+Beads.xy,1.));',M=normal,Beads=beads),mp.MP_NORMAL)
        packed=node('TextureSampleParameter2D',-780,750,parameter_name='SurfaceMap',
                    texture=require('T_ORMGT3',u.Texture2D),
                    sampler_type=u.MaterialSamplerType.SAMPLERTYPE_MASKS)
        finish=shader('Clear finish and road film',884,"""
return float3(max(.41,Maps.r),lerp(.166+Maps.g*.19-.057*Panel.r,.81,Soil),.13+Maps.b*.36);
""",Maps=packed,Soil=params['Dirt'],Panel=rain)
        for index,prop in enumerate((mp.MP_AMBIENT_OCCLUSION,mp.MP_ROUGHNESS,mp.MP_METALLIC)):
            mask=node('ComponentMask',-370,740+150*index,r=index==0,g=index==1,b=index==2,a=False)
            wire(finish,mask)
            output(mask,prop)
    # PostEditChange refreshes parameter metadata even under -nullrhi.
    mat.set_editor_property('two_sided',liner,u.PropertyAccessChangeNotifyMode.ALWAYS)
    assert assets.save_loaded_asset(mat,False),name
    return mat


def task(file,meta=None):
    assert file.is_file(),file
    job=configure(u.AssetImportTask(),filename=str(file),destination_name=file.stem,destination_path=dest,
                  automated=True,replace_existing=True,replace_existing_settings=True,save=False)
    if meta is not None:
        ui=configure(u.FbxImportUI(),automated_import_should_detect_type=False,import_mesh=True,
                     import_as_skeletal=False,import_animations=False,create_physics_asset=False,
                     import_materials=False,import_textures=False,mesh_type_to_import=u.FBXImportType.FBXIT_STATIC_MESH)
        method=u.FBXNormalImportMethod
        configure(ui.get_editor_property('static_mesh_import_data'),convert_scene=True,combine_meshes=True,
                  vertex_color_import_option=u.VertexColorImportOption.REPLACE,
                  generate_lightmap_u_vs=False,auto_generate_collision=False,
                  normal_import_method=(method.FBXNIM_IMPORT_NORMALS_AND_TANGENTS if meta.get('include_tangents')
                                        else method.FBXNIM_IMPORT_NORMALS))
        configure(job,options=ui)
    return job


def texture(name,preview,verify):
    tex=require(name,u.Texture2D)
    if preview:
        settings=dict(compression_settings=u.TextureCompressionSettings.TC_EDITOR_ICON,
                      lod_group=u.TextureGroup.TEXTUREGROUP_UI,never_stream=True,filter=u.TextureFilter.TF_TRILINEAR)
    else:
        settings=dict(compression_settings=u.TextureCompressionSettings.TC_DEFAULT,compression_no_alpha=True,
                      lod_group=u.TextureGroup.TEXTUREGROUP_VEHICLE,never_stream=False)
    settings.update(srgb=True,virtual_texture_streaming=False,mip_gen_settings=u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
    if not verify:
        configure(tex,**settings)
        assert assets.save_loaded_asset(tex,False),name
    for prop,value in settings.items():
        assert tex.get_editor_property(prop)==value,(name,prop)
    w,h=tex.blueprint_get_size_x(),tex.blueprint_get_size_y()
    if preview:
        assert (w,h)==(1440,688),(name,w,h)
    else:
        assert w>0 and h>0 and w&(w-1)==0 and h&(h-1)==0,(name,w,h)
    return tex


def maps(key,verify):
    result={}
    for label,param in [('Normal','NormalMap'),('ORM','SurfaceMap')]:
        name='T_'+label+key
        normal=label=='Normal'
        if not verify:
            path,=[p for p in source.glob(name+'.*') if p.suffix in ('.jpg','.png')]
            tools.import_asset_tasks([task(path)])
        tex=require(name,u.Texture2D)
        # Tangent Y points up in glTF and down in Unreal.
        settings=dict(srgb=False,flip_green_channel=normal,never_stream=False,
                      virtual_texture_streaming=False,
                      compression_settings=(u.TextureCompressionSettings.TC_NORMALMAP if normal
                                            else u.TextureCompressionSettings.TC_MASKS),
                      lod_group=(u.TextureGroup.TEXTUREGROUP_VEHICLE_NORMAL_MAP if normal
                                 else u.TextureGroup.TEXTUREGROUP_VEHICLE),
                      mip_gen_settings=u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
        if not verify:
            configure(tex,**settings)
            assert assets.save_loaded_asset(tex,False),name
        for prop,value in settings.items():
            assert tex.get_editor_property(prop)==value,(name,prop)
        result[param]=tex
    return result


def instance(key,master,tex,dimensions,verify,maps,stock):
    name='MI_Donor'+key
    anchors=lamps[key]
    a,b,d,e,belt,post=STATIONS[key]
    start=min(.415,(170-a)/156+.046)
    end=max(-.547,(170-e)/156+.066) if post else max(-.289,(170-e)/156+.14)
    guides={'HeadGuide':anchors[:3],'TailGuide':anchors[3:6],
            'FactoryColour':stock,
            'DoorStops':(start,end,belt),'DoorPost':((170-post)/156 if post else 1.,0.,0.),
            'LampSweep':(*anchors[6:],float(key=='Charger'))}
    if not verify:
        mat=editable(name,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew)
        lib.set_material_instance_parent(mat,master)
        lib.clear_all_material_instance_parameters(mat)
        assert lib.set_material_instance_texture_parameter_value(mat,'Albedo',tex),name
        for param,texture in maps.items():
            assert lib.set_material_instance_texture_parameter_value(mat,param,texture),name
        assert lib.set_material_instance_vector_parameter_value(mat,'Dimensions',u.LinearColor(*dimensions,1.)),name
        for param,values in guides.items():
            assert lib.set_material_instance_vector_parameter_value(mat,param,u.LinearColor(*values,1.)),name
        assert assets.save_loaded_asset(mat,False),name
    mat=require(name,u.MaterialInstanceConstant)
    assert mat.get_editor_property('parent')==master,name
    assert lib.get_material_instance_texture_parameter_value(mat,'Albedo')==tex,name
    for param,texture in maps.items():
        assert lib.get_material_instance_texture_parameter_value(mat,param)==texture,(name,param)
    size=lib.get_material_instance_vector_parameter_value(mat,'Dimensions')
    assert all(abs(a-b)<.01 for a,b in zip((size.r,size.g,size.b),dimensions)),name
    for param,values in guides.items():
        v=lib.get_material_instance_vector_parameter_value(mat,param)
        assert all(abs(a-b)<.0001 for a,b in zip((v.r,v.g,v.b),values)),(name,param)
    assert all(lib.get_material_instance_scalar_parameter_value(mat,k)==0. for k in controls),name
    return mat


def build(mesh,meta,materials):
    # Reimports can leave stale material indices. Preserve the FBX's
    # imported names and explicitly bind both the shell and arch liners.
    table=[configure(u.StaticMaterial(),material_slot_name=slot,material_interface=materials[slot])
           for slot in meta['slots']]
    configure(mesh,static_materials=table)
    for i in range(len(table)):
        if editor.get_lod_material_slot(mesh,0,i)!=i:
            editor.set_lod_material_slot(mesh,i,0,i)
    if editor.get_simple_collision_count(mesh) or editor.get_convex_collision_count(mesh):
        assert editor.remove_collisions(mesh),mesh
    for name,xyz in meta['sockets'].items():
        socket=mesh.find_socket(name)
        if not socket:
            socket=configure(u.StaticMeshSocket(outer=mesh),socket_name=name)
            mesh.add_socket(socket)
        configure(socket,relative_location=u.Vector(*xyz))
    reductions=[configure(u.StaticMeshReductionSettings(),percent_triangles=ratio,screen_size=size)
                for ratio,size in levels]
    options=configure(u.StaticMeshReductionOptions(),auto_compute_lod_screen_size=False,reduction_settings=reductions)
    assert editor.set_lods(mesh,options)==len(levels),mesh
    assert editor.set_lod_screen_sizes(mesh,[size for _,size in levels])


def check(mesh,meta,materials):
    key=mesh.get_name()
    box=mesh.get_bounding_box()
    for expected,actual in ((meta['low'],box.min),(meta['high'],box.max)):
        assert all(abs(a*100.-b)<.35 for a,b in zip(expected,(actual.x,actual.y,actual.z))),(key,expected,actual)
    assert not editor.get_simple_collision_count(mesh) and not editor.get_convex_collision_count(mesh),key
    assert not editor.get_lod_build_settings(mesh,0).get_editor_property('recompute_normals'),key
    slots=[str(m.material_slot_name) for m in mesh.get_editor_property('static_materials')]
    assert slots==meta['slots'],(key,slots)
    for i,slot in enumerate(slots):
        assert mesh.get_material(i)==materials[slot],(key,slot)
    for name,xyz in meta['sockets'].items():
        socket=mesh.find_socket(name)
        assert socket,(key,name)
        p=socket.get_editor_property('relative_location')
        assert all(abs(a-b)<.001 for a,b in zip(xyz,(p.x,p.y,p.z))),(key,name,p,xyz)
    sizes=list(editor.get_lod_screen_sizes(mesh))
    assert editor.get_lod_count(mesh)==len(sizes)==len(levels),(key,sizes)
    tris=[]
    for i,(ratio,size) in enumerate(levels):
        count=mesh.get_num_triangles(i)
        # The cockpit trim and both kinds of glass use UV1 and UV2.
        assert abs(sizes[i]-size)<.0001,(key,i,sizes)
        # Reduced LODs have render buffers but no imported MeshDescription.
        # Read UVs from the same vertex buffers used in the game.
        lod=u.GeometryScriptMeshReadLOD(lod_type=u.GeometryScriptLODType.RENDER_DATA,lod_index=i)
        geo,result=u.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(
            mesh,u.DynamicMesh(),u.GeometryScriptCopyMeshFromAssetOptions(),lod)
        assert result==u.GeometryScriptOutcomePins.SUCCESS,(key,i,result)
        assert u.GeometryScript_MeshQueries.get_num_uv_sets(geo)>=3,(key,i,'UV2')
        if os.environ.get('RIVWAY_TANGENTS')=='1':
            _,tx,ty,valid,gaps=u.GeometryScript_Normals.get_mesh_tangent_element_values(geo)
            assert valid and not gaps,(key,i,'missing tangent data')
            for axis,values in (('T',tx),('B',ty)):
                n=u.GeometryScript_List.get_vector_list_length(values)
                assert n>0,(key,i,axis)
                for j in range(n):
                    v,ok=u.GeometryScript_List.get_vector_list_item(values,j)
                    assert ok and .94<v.x*v.x+v.y*v.y+v.z*v.z<1.06,(key,i,axis,j,v)
        if i==0:
            _,colours,valid,_=u.GeometryScript_VertexColors.get_mesh_per_vertex_colors(geo)
            assert valid,key
            n=u.GeometryScript_List.get_color_list_length(colours)
            swatches=set()
            for j in range(512):
                colour,found=u.GeometryScript_List.get_color_list_item(colours,j*n//512)
                assert found,key
                swatches.add(tuple(round(k*255) for k in (colour.r,colour.g,colour.b)))
            assert len(swatches)>4,(key,swatches)
        assert count>0 and (count<tris[-1] if tris else .98*meta['tris']<=count<=meta['tris']),(key,i,count,tris)
        assert abs(editor.get_lod_reduction_settings(mesh,i).get_editor_property('percent_triangles')-ratio)<.0001,(key,i)
        actual=[editor.get_lod_material_slot(mesh,i,j) for j in range(mesh.get_num_sections(i))]
        assert sorted(actual)==list(range(len(slots))),(key,i,actual)
        tris.append(count)
    u.log(f'RIVWAY DONOR {key} triangles={tris} slots={slots} sockets={len(meta["sockets"])}')


def main():
    playable=roster('Garage.h')
    fleet=playable+roster('CivilFleet.h')
    assert len(playable)==20 and len(set(fleet))==len(fleet)==30
    args=os.environ.get('RIVWAY_DONORS','').split()
    mesh_only=args[:1]==['Mesh']
    if mesh_only:
        args=args[1:]
    shader_only=args[:1]==['Shader']
    finish=shader_only or args[:1]==['Finish']
    if finish:
        args=args[1:]
    verify=args[:1]==['Verify']
    if verify:
        args=args[1:]
    previews=args==['Previews'] or (verify and not args)
    keys=[] if args==['Previews'] else args or fleet
    assert len(set(keys))==len(keys) and set(keys)<=set(fleet),keys
    if keys:
        records={}
        for key in keys:
            name='SM_Donor'+key
            meta=json.loads((source/(name+'.json')).read_text(encoding='utf-8'))
            assert meta['name']==name and set(meta['slots'])=={'Donor','Coach','Glazing','Liner'},name
            assert {'Beacon','Plate','ExhaustL','ExhaustR'}<=set(meta['sockets']),name
            assert all(len(xyz)==3 for xyz in meta['sockets'].values()),name
            records[key]=meta
        if not verify:
            maps('GT3',shader_only or mesh_only)
            make_material(False)
            make_material(True)
        master=require('M_Donor',u.Material)
        liner=require('M_DonorLiner',u.Material)
        assert set(controls)<={str(n) for n in lib.get_scalar_parameter_names(master)}
        assert {'Paint','Dimensions'}<={str(n) for n in lib.get_vector_parameter_names(master)}
        for key,meta in records.items():
            atlases=maps(key,verify or shader_only or mesh_only or key=='GT3')
            tex_name='T_Donor'+key
            if not verify and not finish:
                if not mesh_only:
                    tools.import_asset_tasks([task(source/(tex_name+'.png'))])
                # The legacy FBX reimporter consults the saved policy first.
                if assets.does_asset_exist(dest+'/'+meta['name']):
                    prior=require(meta['name'],u.StaticMesh)
                    old=prior.get_editor_property('asset_import_data')
                    if isinstance(old,u.FbxStaticMeshImportData):
                        configure(old,vertex_color_import_option=u.VertexColorImportOption.REPLACE)
                    # These generated LODs will be rebuilt in build(). Drop
                    # them in memory before reimport so UE doesn't reduce
                    # them again for every intermediate material assignment.
                    if editor.get_lod_count(prior)>1:
                        assert editor.remove_lods(prior),meta['name']
                tools.import_asset_tasks([task(source/(meta['name']+'.fbx'),meta)])
            mesh=require(meta['name'],u.StaticMesh)
            tex=texture(tex_name,False,verify or finish or mesh_only)
            dims=[100.*max(abs(a),abs(b)) for a,b in zip(meta['low'],meta['high'])]
            assert all(d>0 for d in dims),key
            materials={'Donor':instance(key,master,tex,dims,verify,atlases,meta['factory_colour']),'Liner':liner,
                       'Glazing':u.load_asset('/Game/World/Surfaces/M_CabinGlass'),
                       'Coach':u.load_asset('/Game/World/Surfaces/M_Coach')}
            assert all(materials.values()),key
            if not verify and not finish:
                build(mesh,meta,materials)
                # Finish the asynchronous mesh build before inspecting GPU data.
                assert assets.save_loaded_asset(mesh,False),key
            check(mesh,meta,materials)
            del mesh,materials,tex
            u.SystemLibrary.collect_garbage()
    if previews:
        for key in playable:
            name='T_Preview'+key
            if not verify:
                tools.import_asset_tasks([task(source/(name+'.png'))])
            texture(name,True,verify)
        u.log('RIVWAY DONOR PREVIEWS PASS 20')
    u.log(f'RIVWAY DONORS {"VERIFY" if verify else "IMPORT"} PASS bodies={len(keys)} previews={len(playable) if previews else 0}')


if __name__=='__main__':
    main()
