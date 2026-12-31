"""Import the fleet or audit a previous import in an Unreal Python commandlet.
Run Tools/fleet.py and Tools/fleet_preview.py with Blender first. The meshes
and the menu images are produced from the same modelling recipes. Optionally
set RIVWAY_TASK to Verify or Portraits for a selective commandlet pass.
"""
import json
import os
from pathlib import Path
import runpy
import re
import unreal as u

root=Path(os.environ.get('RIVWAY_ASSETS',Path(__file__).resolve().parents[1]))
source=root/'Saved/Scenery'
dest='/Game/Models/Vehicles/Fleet'
tools=u.AssetToolsHelpers.get_asset_tools()
editor=u.get_default_object(u.StaticMeshEditorSubsystem)
# Only import models in the live roster. FBX intermediates in Saved/
# can outlive a vehicle replacement or be shared by selective exports.
garage=(root/'Source/RivWay/Garage.h').read_text(encoding='utf-8')
playable=re.findall(r'^\s*\{"[^"]+","[^"]+","(\w+)",\d{4},',garage,re.M)
assert len(set(playable))==len(playable)==20
civil=(root/'Source/RivWay/CivilFleet.h').read_text(encoding='utf-8')
traffic=re.findall(r'^\s*\{"[^"]+","[^"]+","(\w+)",\d{4},',civil,re.M)
assert len(set(traffic))==len(traffic)==10 and set(playable).isdisjoint(traffic)
roster=playable+traffic
components='Caliper Yoke Steering Pointer ParkingBoot Patrol NudgeBar Pilot Commuter RaceLid Cap Glove UpperArm Forearm'.split()
fleet=roster+['Wheel'+model for model in roster]+components
task=os.environ.get('RIVWAY_TASK','')
revuelto=task=='RevueltoAM'
enhanced=task.split(' ',1)[0] in ('FleetAM','FleetGeometry','FleetImages','FleetFinalize')
finalize=task.startswith('FleetFinalize')
if enhanced:
    dense=os.environ.get('RIVWAY_DENSE_PANELS')=='1' and task.split()[0] in ('FleetGeometry','FleetFinalize')
    eligible=roster if dense else [name for name in roster if name!='Revuelto']
    models=task.split()[1:] or eligible
    assert set(models)<=set(eligible)
    targets=[name+'AM' for name in models]
only_previews=task=='Portraits' or '-RivWayPreviewsOnly' in u.SystemLibrary.get_command_line()
only_previews=only_previews or task.startswith('FleetImages')
if not only_previews and task!='Verify':
    if revuelto:
        targets=['RevueltoAM','WheelRevueltoAM']
    elif not enhanced:
        targets=task.split()[1:] or fleet
        assert set(targets)<=set(fleet),set(targets)-set(fleet)
    os.environ['RIVWAY_TASK']='Vehicles '+' '.join(targets)
    runpy.run_path(str(root/'Tools/scenery/import_world.py'),run_name='__main__')

def configure(obj,**settings):
    for key,value in settings.items():
        obj.set_editor_property(key,value)
    return obj

def portraits():
    images=[source/'Portraits'/('T_'+name+'.png') for name in playable]
    if revuelto:
        images=[source/'RevueltoAM/T_RevueltoAM.png']
    if enhanced:
        names=models
        images=[source/'FleetAM'/('T_'+name+'AM.png') for name in names if name in playable and name!='Revuelto']
        if not images:
            return
    assert all(p.is_file() for p in images)
    tasks=[configure(u.AssetImportTask(),filename=str(p),destination_name=p.stem,
                     destination_path=dest,automated=True,save=False,replace_existing=True,
                     replace_existing_settings=True) for p in images]
    tools.import_asset_tasks(tasks)
    for path in images:
        asset=u.load_asset(dest+'/'+path.stem)
        assert asset,path
        assert asset.blueprint_get_size_x()==1440 and asset.blueprint_get_size_y()==688,path
        configure(asset,compression_settings=u.TextureCompressionSettings.TC_EDITOR_ICON,
                  lod_group=u.TextureGroup.TEXTUREGROUP_UI,never_stream=True,
                  filter=u.TextureFilter.TF_TRILINEAR,
                  mip_gen_settings=u.TextureMipGenSettings.TMGS_SIMPLE_AVERAGE)
        assert u.EditorAssetLibrary.save_loaded_asset(asset,False)
    u.log(f'RIVWAY PORTRAITS IMPORT PASS {len(images)}')

def check_pigment(mesh,index,scratch):
    # A reimport can keep a few shared colours and silently turn the rest
    # white. HasVertexColors only tests for one coloured vertex on any LOD.
    lod=u.GeometryScriptMeshReadLOD(lod_type=u.GeometryScriptLODType.RENDER_DATA,lod_index=index)
    geo,outcome=u.GeometryScript_AssetUtils.copy_mesh_from_static_mesh(
        mesh,scratch,u.GeometryScriptCopyMeshFromAssetOptions(),lod)
    key=(mesh.get_name(),index)
    assert outcome==u.GeometryScriptOutcomePins.SUCCESS,key
    _,colors,valid,_=u.GeometryScript_VertexColors.get_mesh_per_vertex_colors(geo)
    length=u.GeometryScript_List.get_color_list_length(colors)
    assert valid and length>0,(key,'Missing render vertex colours')
    count=min(length,1024)
    swatches=set()
    white=0
    for i in range(count):
        color,found=u.GeometryScript_List.get_color_list_item(colors,i*length//count)
        assert found,key
        rgb=tuple(round(f*255) for f in (color.r,color.g,color.b))
        swatches.add(rgb)
        white+=rgb==(255,255,255)
    assert len(swatches)>=3 and white<count*.05,(key,len(swatches),white,count)
    u.log(f'RIV FLEET {key} swatches={len(swatches)} white={white}/{count}')

def audit():
    items=[source/'Vehicles'/('SM_'+name+'.json') for name in fleet]
    assert all(p.is_file() for p in items)
    rendered=checked=0
    scratch=u.DynamicMesh()
    painted={'SM_'+prefix+model for prefix in ('','Wheel') for model in playable}
    bodies=[]
    wheels=[]
    for path in items:
        data=json.loads(path.read_text())
        key=data['name']
        shape=u.load_asset(dest+'/'+key)
        assert shape,key
        slot_names=[str(a.material_slot_name) for a in shape.get_editor_property('static_materials')]
        assert slot_names==data['slots'],(key,slot_names,data['slots'])
        for i,name in enumerate(slot_names):
            mat=shape.get_material(i)
            target='M_'+name if name in ('Coach','Glazing') else 'M_Enamel'
            assert mat and mat.get_name()==target,(key,i,name,mat)
        lods=[data]+[json.loads(p.read_text()) for p in sorted(path.parent.glob(key+'_LOD*.json'))]
        assert editor.get_lod_count(shape)==len(lods),key
        # Interchange warns about suffixed FBX names. Inspect the built
        # render data in the saved mesh, not just the source sidecars.
        sizes=list(editor.get_lod_screen_sizes(shape))
        assert len(sizes)==len(lods) and abs(sizes[0]-1.)<.0001,(key,sizes)
        assert all(a>b>0 for a,b in zip(sizes,sizes[1:])),(key,sizes)
        triangles=[]
        for idx,row in enumerate(lods):
            count=shape.get_num_triangles(idx)
            # FBX import can discard degenerate triangles along small bevels.
            assert row['tris']*.98<=count<=row['tris'],(key,idx,count,row['tris'])
            assert not triangles or count<triangles[-1],(key,idx,count,triangles)
            assert shape.get_num_sections(idx)==len(row['slots']),(key,idx)
            triangles.append(count)
            rendered+=1
            if key in painted:
                check_pigment(shape,idx,scratch)
                checked+=1
            assert editor.get_num_uv_channels(shape,idx)>=3,key
            for section,slot in enumerate(row['slots']):
                actual=editor.get_lod_material_slot(shape,idx,section)
                assert slot_names[actual]==slot,(key,idx,section,slot_names[actual],slot)
        sockets=data.get('sockets',{})
        if 'Column' in sockets:
            assert len(lods)==4
            assert set(sockets)=={'Axle0','Axle1','Axle2','Axle3','HeadL','HeadR',
                                  'Tach','TachTip','Speed','SpeedTip',
                                  'TailL','TailR','Pushbar','Beacon','DriverSeat','ExhaustL','ExhaustR','Column','Plate'}
            assert set(slot_names)=={'Paint','Coach','Glazing','Lamp','Ice'}
            for name,pos in sockets.items():
                socket=shape.find_socket(name)
                assert socket,(key,name)
                location=socket.get_editor_property('relative_location')
                for a,b in zip(pos,[location.x,location.y,location.z]):
                    assert abs(a-b)<.001,(key,name,pos,location)
            assert sockets['Plate'][0]<-175 and sockets['Column'][1]<-20,key
            assert sockets['HeadL'][1]<0<sockets['HeadR'][1]
            assert sockets['Axle0'][0]==sockets['Axle1'][0]==-sockets['Axle2'][0]
            bodies.append(key)
        elif key.startswith('SM_Wheel'):
            assert len(lods)==4 and set(slot_names)=={'Coach','Rim'}
            outer=shape.find_socket('BrakeOuter').get_editor_property('relative_location')
            for a,b in zip(sockets['BrakeOuter'],[outer.x,outer.y,outer.z]):
                assert abs(a-b)<.001,(key,outer,sockets)
            wheels.append(key)
        else:
            if key in ('SM_Pilot','SM_Commuter'):
                assert set(sockets)=={'Neck','ShoulderL','ShoulderR'}
                for name in sockets:
                    assert shape.find_socket(name)
            assert len(lods)==2
        u.log(f'RIV FLEET {key} render={triangles} screen={sizes}')
    assert set(bodies)=={'SM_'+model for model in roster}
    assert set(wheels)=={'SM_Wheel'+model for model in roster}
    assert checked==4*len(painted),checked
    u.log(f'RIVWAY FLEET COLOUR PASS {checked} LODs')
    u.log(f'RIVWAY FLEET RENDER PASS {rendered} LODs')
    u.log(f'RIVWAY FLEET AUDIT PASS {len(bodies)} bodies, {len(wheels)} wheels, {len(components)} attachments')

if revuelto or (enhanced and not only_previews):
    checks=[name+'AM' for name in roster]+['WheelRevueltoAM'] if finalize else targets
    scratch=u.DynamicMesh() if finalize and dense else None
    for name in checks:
        mesh=u.load_asset(dest+'/SM_'+name)
        assert mesh and editor.get_lod_count(mesh)==4
        sockets=['BrakeOuter'] if name.startswith('Wheel') else [
            'DriverSeat','Column','Tach','TachTip','Speed','SpeedTip','Plate',
            'HeadL','HeadR','TailL','TailR','ExhaustL','ExhaustR','Axle0','Axle1','Axle2','Axle3']
        assert all(mesh.find_socket(pin) for pin in sockets),name
        slots={str(s.material_slot_name) for s in mesh.get_editor_property('static_materials')}
        assert slots==({'Coach','Rim'} if name.startswith('Wheel') else {'Coach','Paint','Glazing','Lamp','Ice'}),slots
        tris=[mesh.get_num_triangles(i) for i in range(4)]
        assert all(x>y>0 for x,y in zip(tris,tris[1:])),(name,tris)
        assert all(editor.get_num_uv_channels(mesh,i)>=3 for i in range(4)),name
        if finalize and dense and not name.startswith('Wheel'):
            folder=root/'Saved/Dense/Vehicles'
            for index,count in enumerate(tris):
                suffix=f'_LOD{index}' if index else ''
                desc=json.loads((folder/f'SM_{name}{suffix}.json').read_text(encoding='utf-8'))
                assert desc['tris']*.98<=count<=desc['tris'],(name,index,count,desc['tris'])
                assert mesh.get_num_sections(index)==len(desc['slots']),(name,index)
                check_pigment(mesh,index,scratch)
                if index==0:
                    for pin,expected in desc['sockets'].items():
                        actual=mesh.find_socket(pin).get_editor_property('relative_location')
                        assert all(abs(a-b)<.01 for a,b in zip(expected,(actual.x,actual.y,actual.z))),(name,pin)
        if finalize and not name.startswith('Wheel'):
            original=u.load_asset(dest+'/SM_'+name[:-2])
            for i in range(4):
                socket='Axle'+str(i)
                expected=original.find_socket(socket).get_editor_property('relative_location')
                actual=mesh.find_socket(socket).get_editor_property('relative_location')
                assert all(abs(getattr(expected,k)-getattr(actual,k))<.01 for k in 'xyz'),(name,socket,expected,actual)
            assert mesh.find_socket('Pushbar') and mesh.find_socket('Beacon'),name
        u.log(f'RIVWAY AM {name} LODs {tris}')
    u.log('RIVWAY REVUELTO AM IMPORT PASS' if revuelto else 'RIVWAY FLEET AM IMPORT PASS')
elif not only_previews:
    audit()
if task.split(' ',1)[0] not in ('Verify','Meshes','FleetGeometry'):
    portraits()
u.log('RIVWAY_FLEET_IMPORT_PASS')
