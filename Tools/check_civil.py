"""Check real Blender dimensions, flange shells and projected tangents.

Run in background mode after roadframes.py. Optional names after --
select a subset of the construction modules, for example WBeam RailPost.
"""
from pathlib import Path
from math import isfinite
import sys
import json
sys.path.insert(0,str(Path(__file__).resolve().parent/'scenery'))
from kit import Kit,OUT,init,bpy
from roadframes import ASSETS
from civilworks import ASSETS as STRUCTURES
from wharf import WHARF
from shipyard import VESSELS
from landmarks import RUN,CENTRE,WIDTH,RISE

def closed_press(key,source):
    # Both faces of the zinc sheet must meet their narrow returns.
    # Capping all 60 vertices with a single polygon filled two open
    # grooves with dark wedges at each joint after FBX triangulation.
    edges=set()
    for face in source.faces:
        if source.lod<2:
            assert len(face)==4,(key,len(face))
        for a,b in zip(face,face[1:]+face[:1]):
            assert (a,b) not in edges,(key,a,b)
            if (b,a) in edges: edges.remove((b,a))
            else: edges.add((a,b))
    assert not edges,(key,len(edges))

def shape(group,name,recipe,level):
    source=Kit(level)
    recipe(source)
    key='SM_'+name+('_LOD%d'%level if level else '')
    info=json.loads((OUT/group/(key+'.json')).read_text())
    obj=source.build(key)
    me=obj.data
    assert len(me.uv_layers)==3 and len(me.materials)==len(info['slots'])
    assert all(mat.name in info['slots'] for mat in me.materials)
    p,q=info['low'],info['high']
    assert all(isfinite(v) for v in p+q)
    for a in range(3):
        assert abs(min(source.vertices[i][a] for f in source.faces for i in f)-p[a])<1.e-5,key
        assert abs(max(source.vertices[i][a] for f in source.faces for i in f)-q[a])<1.e-5,key
    me.calc_loop_triangles()
    assert len(me.loop_triangles)==info['tris'],key
    tex=me.uv_layers['Surface'].data
    layers=me.color_attributes['Tint'].data
    for i,(mat,smooth,uv,weights) in enumerate(source.data):
        if mat.slot=='Civil':
            assert abs(layers[me.polygons[i].loop_start].color[3]-abs(mat.treatment)/3)<1.e-5,key
    zeros=[]
    for tri in me.loop_triangles:
        if tri.area<1.e-8:
            zeros.append(tri.polygon_index)
            continue
        a,b,c=(tex[i].uv for i in tri.loops)
        projected=abs((b.x-a.x)*(c.y-a.y)-(c.x-a.x)*(b.y-a.y))
        if projected<1.e-12: zeros.append(tri.polygon_index)
    assert not zeros,(key,'zero area or singular UV',len(zeros),zeros[:12])
    if name in VESSELS:
        hulls={'Skiff':(4.74,5.34,.69,.57,.993),
               'Sloop':(12.4,13.07,15.,1.415,2.876),
               'Trawler':(17.45,17.95,8.,1.317,2.876),
               'Freighter':(102.9,106.,24.,5.78,16.)}
        lo,hi,mast,depth,berth=hulls[name]
        assert lo<q[0]-p[0]<hi and q[2]>mast and -depth<p[2]<0.,(name,p,q)
        # Worst-case lateral displacement at maximum storm strength, even
        # at a corner. Pitch about local Y preserves the lateral component.
        slope=.04663*(1.16 if name=='Skiff' else 1.)
        reach=max(abs(v.y)+slope*abs(v.z) for v in source.vertices)
        assert reach+.019<berth,(key,reach,berth)
    if name=='FishingPier':
        for slot,pose in {'NetShed':[1588.,0.,137.1],'Berth':[1822.,-552.4,0.],'Skiff':[1237.,364.1,0.]}.items():
            assert max(abs(x-y) for x,y in zip(source.sockets[slot],pose))<.001
        assert p[2]<-26 and p[0]<-4.17 and 25.88<q[0]<26.07 and q[1]<2.744 and p[1]>-2.744
    if name=='NetShed':
        assert p[2]>-.005 and q[2]>4.6 and q[1]<2.32 and p[1]>-2.32
    if name=='ChannelBuoy': assert q[2]>2.793 and p[2]<-1.11
    if name=='Daymark':
        assert p[2]<=-24. and q[2]>15.46 and source.sockets=={'Lens':[0.,0.,1283.4]}
    if name=='BeaconLens':
        assert p[2]<-.725 and q[2]>.71 and source.sockets=={'Pivot':[0.,0.,0.]}
        assert all(v.x*v.x+v.y*v.y<.797**2 for v in source.vertices)
    if name=='TunnelFan':
        assert p[2]>6.77 and q[2]>9.13 and len(source.sockets)==2
        assert source.sockets['FanL'][1]==-172 and source.sockets['FanR'][1]==172
    if name=='TunnelRotor':
        assert p[0]>-2.03 and q[0]<2.03
        assert all(v.y*v.y+v.z*v.z<.538**2 for v in source.vertices)
    if name.startswith('TunnelGate'):
        assert source.sockets['Name']==[-202.9,0.,1314.8] and q[2]>15.
    if name in ('TunnelRib','TunnelWideRib'):
        assert p[0]<-6 and q[0]>6 and q[2]>9.45
    if name=='SkyArch':
        assert p[0]<-RUN and q[0]>RUN and p[1]<-WIDTH and q[1]>WIDTH
        assert q[2]>RISE and p[2]<-5.
        assert len(source.sockets)==4 and all(abs(abs(x)-100*RUN)<.003 and
                abs(abs(y)-100*CENTRE)<.003 and z==0 for x,y,z in source.sockets.values())
    if name=='LunaPylon':
        assert p[2]<-52. and q[2]>81. and q[0]>152. and p[0]<-152.
    if name=='StayDamper':
        assert p[0]<0 and 3.88<q[0]<3.95 and -.426<p[1]<-.31 and q[1]<.427
    if name=='Girder':
        assert abs(p[0]+6.09)<.091 and abs(p[1]+7.45)<.081 and q[2]<-1.1
        assert p[2]<-3.2
    if name=='PierCap': assert q[2]>-3.205 and p[2]<-5.12
    if name=='PierLegs': assert p[2]<-4.201 and q[2]>0 and q[0]>1.36
    if name=='PierHead': assert p[2]<-1.81 and q[2]>.65
    if name=='DeckEdge': assert q[1]>.49 and q[2]<-.193
    if name=='WBeam':
        closed_press(key,source)
        assert abs(p[1]+.132)<.014 and .831<q[2]<.839
        assert 10.08<q[0]-p[0]<10.1
    if name=='RailTie': assert q[0]-p[0]<.419 and -.17<p[1]<-.025
    if name=='RailPost': assert q[0]-p[0]<.241 and p[2]<-.33
    if name in ('SeaWall','Parapet','Bollards','FieldFence','SlateWall','LimeWall'):
        assert q[0]-p[0]>10. and q[0]-p[0]<10.22,key
    if name=='Median':
        assert abs(q[0]-p[0]-4.742)<.002 and abs(p[1]+.237)<.034
    if name=='MedianCap': assert abs(q[2]-1.10)<.079
    if name=='RailCap': assert -.51<p[0]<-.45 and .49<q[0]<.559
    print('CIVIL',key,info['tris'],flush=True)
    bpy.data.objects.remove(obj,do_unlink=True)
    bpy.data.meshes.remove(me)
    return info['tris']

def run():
    init()
    selected=set(sys.argv[sys.argv.index('--')+1:]) if '--' in sys.argv else set()
    verified=set()
    count=total=0
    for group,models in (('Edges',ASSETS),('Structures',STRUCTURES),('Harbour',WHARF),('Harbour',VESSELS)):
        for name,(generate,levels) in models.items():
            if group=='Edges' and levels>3: continue
            if selected and name not in selected: continue
            meshes=[shape(group,name,generate,i) for i in range(levels)]
            assert meshes==sorted(meshes,reverse=True),(name,meshes)
            count+=len(meshes)
            total+=sum(meshes)
            verified.add(name)
    assert count and selected<=verified
    print('RIVWAY STEEL AUDIT PASS',len(verified),'modules',count,'meshes',total,'triangles')

if __name__=='__main__':
    run()
