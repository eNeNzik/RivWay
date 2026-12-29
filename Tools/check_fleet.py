"""Offline geometry and mounting tests. Run in background Blender on demand."""
from pathlib import Path
import sys
import bmesh
import bpy
from mathutils import Matrix,Vector
from math import isfinite,cos,sin,pi
sys.path.insert(0,str(Path(__file__).resolve().parent))
from fleet import Coach,models,FRAMES,wheel_id
from kit import init,Kit
from cabin import PANEL
from aero import motor
from coach import seq,glass,MID_ENGINE
from mathutils.bvhtree import BVHTree

init()
recipes=models()
targets=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
assert set(targets)<=set(recipes)

def corners(key,level,data):
    # Triangulate a copy, including lettering and non-quad end caps, so we
    # can test both the geometric surface and the tangent space seen by UE.
    mesh=bmesh.new()
    mesh.from_mesh(data)
    bmesh.ops.triangulate(mesh,faces=mesh.faces[:],quad_method='FIXED',ngon_method='BEAUTY')
    mesh.to_mesh(data)
    mesh.free()
    data.update()
    data.calc_loop_triangles()
    data.calc_tangents(uvmap='Surface')
    uv=data.uv_layers['Surface'].data
    assert all(isfinite(v) for p in data.vertices for v in p.co)
    for face in data.loop_triangles:
        p,q,r=[uv[i].uv.copy() for i in face.loops]
        uv_area=abs((q-p).cross(r-p))
        if (face.area<1.e-9 or uv_area<1.e-12 or
            any(data.loops[i].tangent.length<.95 for i in face.loops)):
            raise RuntimeError((key,level,face.area,uv_area,
                                [tuple(data.vertices[i].co) for i in face.vertices]))
    return len(data.loop_triangles)

def mounting(name,sockets):
    shape=FRAMES[name]
    assert wheel_id(name) in recipes
    def loc(k):
        return Vector(sockets[k])*.01
    for i in range(4):
        expected=Vector((shape.axle if i<2 else -shape.axle,
                         shape.track if i%2 else -shape.track,shape.tyre))
        assert (loc('Axle'+str(i))-expected).length<.0001,name
    seat=loc('DriverSeat')
    steering=loc('Column')
    assert abs(steering.y-seat.y)<.001 and .46<steering.x-seat.x<.61
    for dial in ('Tach','Speed'):
        centre=loc(dial)
        tip=loc(dial+'Tip')-centre
        assert .07<centre.x-steering.x<.14 and .042<centre.z-steering.z<.11,(name,dial,centre)
        assert .035<tip.y<.067 and abs(tip.x)+abs(tip.z)<.0001,(name,dial,tip)
    assert .11<(loc('Speed')-loc('Tach')).length<.20,name
    assert seat.z+.844*min(1.085,(shape.roof-.068-seat.z)/.844)<shape.roof-.066
    assert loc('Plate').x<0 and abs(loc('Plate').x+shape.half)<.156
    assert -.131<loc('Pushbar').x-shape.half<-.07
    for lamp in ('Head','Tail','Exhaust'):
        a,b=loc(lamp+'L'),loc(lamp+'R')
        assert a.y<0<b.y and (a-Vector((b.x,-b.y,b.z))).length<.0005,(name,lamp)
    assert loc('HeadR').x>shape.axle and loc('TailR').x<-shape.axle
    for port in ('ExhaustL','ExhaustR'):
        pipe=loc(port)
        assert .225<pipe.z<.767 and abs(pipe.x+shape.half)<.25,(name,pipe)
        assert (pipe.z>.45)==(name in ('Huayra','Utopia','Revuelto','STO','Senna','M750','F8')),name

def sightlines(key,body):
    # Match FRivMesh::DriverEye, the column rake and the straight-ahead
    # steering pose. Test the physical gauge sweep, not its bounding box.
    if key not in PANEL:
        return
    pilot,yoke=Kit(),Kit()
    recipes['Pilot'][0](pilot)
    recipes['Yoke'][0](yoke)
    def at(name):
        return Vector(body.sockets[name])*.01
    seat=at('DriverSeat')
    height=max(.89,min(1.085,(FRAMES[key].roof-.068-seat.z)/.844))
    neck=Vector(pilot.sockets['Neck'])*.01
    eye=seat+Vector((neck.x+.11,neck.y,(neck.z+.15)*height))
    rake=Matrix.Rotation(16.39*pi/180,3,'Y')
    wheel=BVHTree.FromPolygons([at('Column')+rake@p for p in yoke.vertices],yoke.faces)
    shell=BVHTree.FromPolygons(body.vertices,[f for f,d in zip(body.faces,body.data) if d[0].slot!='Glazing'])
    def clear(tree,p):
        ray=p-eye
        return tree.ray_cast(eye,ray.normalized(),ray.length-.0005)[0] is None
    for name in ('Tach','Speed'):
        pivot=at(name)
        radius=(at(name+'Tip')-pivot).length
        seen=0
        for j in range(81):
            angle=pi*(1.24-1.52*j/80.)
            p=pivot+Matrix.Rotation(-.114,3,'Y')@Vector((0,cos(angle),sin(angle)))*radius
            assert clear(shell,p),(key,name,j,'dial behind fascia')
            seen+=clear(wheel,p)
        assert seen>=77,(key,name,seen,'scale obscured by wheel')
        print('DIAL',key,name,seen,'/ 81')

def glass_fit(key):
    if key not in MID_ENGINE:
        return
    for level in range(2):
        m=Kit(level)
        c=Coach(m,key)
        motor(c)
        power=BVHTree.FromPolygons(m.vertices,m.faces)
        canopy=Kit(level)
        canopy.sheet([[c.screen_at(u,t,False) for u in seq(c.steps(29,17,11),-1,1)]
                      for t in seq(c.steps(18,10,6))],glass)
        pane=BVHTree.FromPolygons(canopy.vertices,canopy.faces)
        overlap=power.overlap(pane)
        if overlap:
            ids=m.faces[overlap[0][0]]
            raise RuntimeError((key,level,'rear glass',len(overlap),[tuple(m.vertices[i]) for i in ids]))

def lamp_aim(key):
    # A convex arch beyond a recessed bonnet can turn lenses inwards.
    # Sample both headlamp seats from eye height and a three-quarter view.
    pockets={'GT3':(.30,.726),'Panamera':(.328,.705),'Huayra':(.399,.746),'Utopia':(.348,.746),
             'M750':(.293,.744),'Senna':(.293,.744),'Divo':(.184,.488),
             'Revuelto':(.389,.729),'STO':(.39,.761),'F8':(.24,.718),'F812':(.329,.695),
             'Stingray':(.31,.741),'ZR1':(.273,.681)}
    if key=='Chiron':
        car=Coach(Kit(),key)
        for side in (-1,1):
            for j in range(4):
                y=side*(.464+j*.111)*car.width(car.L)
                z=.533+j*.013
                lens=car.face(1,y,z)
                assert z+.035<car.height(car.L,y/car.width(car.L))
                aim=(car.face(1,y+.001,z)-lens).cross(car.face(1,y,z+.001)-lens).normalized()
                assert aim.x>.6,(key,side,j,aim)
    if key not in pockets:
        return
    c=Coach(Kit(),key)
    depth,v=pockets[key]
    for side in (-1,1):
        for i in range(-5,6):
            for j in range(-5,6):
                x=c.L-depth+i*.017
                t=(v+j*.015)*side
                p=c.top(x,t)
                facing=(c.top(x+.0002,t)-p).cross(c.top(x,t+.0002)-p).normalized()
                for camera in ((5.82,4.77*side,1.77),(6.5,0,1.14)):
                    assert facing.dot((Vector(camera)-p).normalized())>.22,(key,camera,x,t,facing)

levels=0
for key,(recipe,lods) in recipes.items():
    if targets and key not in targets:
        continue
    prev=float('inf')
    baseline={}
    for level in range(lods):
        geometry=Kit(level)
        recipe(geometry)
        model=geometry.build(key)
        data=model.data
        count=corners(key,level,data)
        assert 0<count<prev,(key,level,count)
        if key.startswith('Wheel'):
            radius,offset,z=geometry.sockets['BrakeOuter']
            assert 13<radius<21 and offset>1 and not z,key
        prev=count
        if not level:
            baseline=geometry.sockets
            if key in FRAMES:
                mounting(key,baseline)
                sightlines(key,geometry)
                lamp_aim(key)
                glass_fit(key)
        else:
            assert geometry.sockets==baseline,(key,level)
        bpy.data.objects.remove(model,do_unlink=True)
        bpy.data.meshes.remove(data)
        levels+=1
    print('FLEET FIT',key,lods)
print('RIVWAY FLEET GEOMETRY PASS',levels,'LODs')
