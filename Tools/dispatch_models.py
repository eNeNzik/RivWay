"""Blender background export for airborne patrol and deployable equipment.
Metres. Body points along X. Rotor hubs are local component origins.
"""
from pathlib import Path
from math import sin,cos,pi
import sys
tools=Path(__file__).resolve().parent
sys.path[:0]=[str(tools/'scenery'),str(tools/'autoshop')]
from kit import export_variants,X,Z
from coach import finish,rubber,chrome,metal,steel

white=finish(0xdce3e7,.32,.33)
gold=finish(0xffca38,.32,.14)
lamp=finish(0xffad20,.27,.2,3)
red=finish(0xff3218,.26,.21,2)

def patrol():
    """EC 135 by GRIP420, CC BY 4.0. See Docs/VehicleCredits.txt."""
    import bpy,json,hashlib,struct
    from kit import OUT
    from mathutils import Matrix
    bpy.ops.wm.read_factory_settings(use_empty=True)
    root=OUT/'Vehicles'
    uid='ec30f802c6ac43a8843948fbadb674d2'
    # https://huggingface.co/datasets/allenai/objaverse/resolve/main/glbs/000-111/{uid}.glb
    path=OUT.parent/'FlightLab'/(uid+'.glb')
    blob=path.read_bytes()
    assert hashlib.sha256(blob).hexdigest()=='711d58fe5d3e6addd2895405fabf3d38ab8b2fedb3832ab45635ec0c4d90230d'
    size=struct.unpack_from('<I',blob,12)[0]
    gltf=json.loads(blob[20:20+size])
    names={}
    for i,m in enumerate(gltf['materials']):
        name='EC135_'+str(i)
        names[m['name']]=name
        if i==1: continue
        if i>=8: continue
        pbr=m['pbrMetallicRoughness']
        for channel,ref in [('Base',pbr['baseColorTexture']),('ORM',pbr['metallicRoughnessTexture']),('Normal',m['normalTexture'])]:
            img=gltf['images'][gltf['textures'][ref['index']]['source']]
            view=gltf['bufferViews'][img['bufferView']]
            start=28+size+view['byteOffset']
            (root/('T_'+name+'_'+channel+'.png')).write_bytes(blob[start:start+view['byteLength']])
    bpy.ops.import_scene.gltf(filepath=str(path))
    bpy.context.scene.frame_set(0)
    pieces={'Sparrow':[],'Rotor':[],'TailFan':[]}
    # Use the source's main hub and enclosed tail fan centres. Main diameter 10.2 m.
    scale=1020/60.317
    for ob in list(bpy.context.scene.objects):
        if ob.type!='MESH' or not ob.data.materials: continue
        mat=ob.data.materials[0].name
        if mat not in names or not mat.startswith('EC135_') or 'Bed' in mat: continue
        key='TailFan' if 'Rotor' in mat and ob.dimensions.x<10 else 'Rotor' if 'Rotor' in mat else 'Sparrow'
        pivot=(.665,-29.518,-817.585) if key=='TailFan' else (0,5.294,-812.574 if key=='Rotor' else -820.)
        x,y,z=pivot
        change=Matrix(((0,1,0,-y),(1,0,0,-x),(0,0,1,-z),(0,0,0,1)))
        mesh=ob.data.copy()
        mesh.transform(Matrix.Scale(scale,4)@change@ob.matrix_world)
        mesh.flip_normals()
        mesh.materials.clear()
        mesh.materials.append(bpy.data.materials.get(names[mat]) or bpy.data.materials.new(names[mat]))
        obj=bpy.data.objects.new(key,mesh)
        bpy.context.collection.objects.link(obj)
        pieces[key].append(obj)
    bpy.context.scene.unit_settings.system='METRIC'
    bpy.context.scene.unit_settings.scale_length=.01
    for key,group in pieces.items():
        bpy.ops.object.select_all(action='DESELECT')
        for ob in group: ob.select_set(True)
        bpy.context.view_layer.objects.active=group[0]
        if len(group)>1: bpy.ops.object.join()
        ob=group[0]
        ob.name='SM_'+key
        mesh=ob.data
        mesh.update()
        info=dict(name=ob.name,slots=[s.name for s in ob.material_slots],tris=len(mesh.polygons),
                  low=[min(v.co[i] for v in mesh.vertices)/100 for i in range(3)],
                  high=[max(v.co[i] for v in mesh.vertices)/100 for i in range(3)])
        print(info)
        (root/(ob.name+'.json')).write_text(json.dumps(info))
        bpy.ops.export_scene.fbx(filepath=str(root/(ob.name+'.fbx')),use_selection=True,
            axis_forward='-Y',axis_up='Z',add_leaf_bones=False,bake_anim=False,
            mesh_smooth_type='FACE',use_triangles=True)

def spikes(m):
    for j in range(24):
        y=(j-11.5)*.164
        m.box((0,y,.036),(.407,.158,.06),rubber,.013)
        m.box((0,y,.067),(.394,.068,.021),gold if j%2 else steel,yaw=(-1)**j*.424)
        for x in (-.126,.126):
            m.lathe((x,y,0),Z,[(.066,.041),(.194,.012),(.225,.002)],chrome,9,True)

def gate(m):
    m.box((0,0,.638),(.145,3.7,.424),white,.032)
    for z in (.41,.869):
        m.box((0,0,z),(.172,3.73,.043),steel,.012)
    for x in (-.078,.078):
        for y in (-1.45,1.45):
            for z in (.497,.78):
                m.cylinder((x*1.36,y,z),.032,.032,chrome,8,X)
        for j in range(6):
            m.box((x*1.21,(j-2.5)*.58,.86),(.024,.122,.04),gold,.006)
        for j in range(10):
            m.box((x,(j-4.5)*.36,.638),(.021,.165,.436),red,roll=.398)
    for s in (-1,1):
        m.box((0,s*1.45,.064),(.749,.405,.12),rubber,.038)
        m.box((0,s*1.45,.539),(.139,.157,.918),steel,.019)
        for dx in (-1,1):
            m.tube([(.31*dx,s*1.45,.11),(0,s*1.45,.44)],.025,metal,10)
            m.box((.27*dx,s*1.45,.121),(.098,.387,.017),gold,.005)
        for z in (.92,.965,1.132): m.cylinder((0,s*1.45,z),.136,.033,rubber,20)
        for j in range(10):
            a=2*pi*j/10.
            m.cylinder((.118*cos(a),s*1.45+.118*sin(a),1.045),.006,.139,chrome,6)
        m.cylinder((0,s*1.45,1.04),.117,.159,lamp,16,bevel=.022)

export_variants('Vehicles',dict(SpikeMat=(spikes,1),RoadGate=(gate,1)))
patrol()
