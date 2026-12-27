"""Offline geometry and mounting tests. Run in background Blender on demand."""
from pathlib import Path
import sys
import bmesh
import bpy
from mathutils import Vector
from math import isfinite
sys.path.insert(0,str(Path(__file__).resolve().parent))
from fleet import models,FRAMES,wheel_id
from kit import init,Kit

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
    assert seat.z+.844*min(1.085,(shape.roof-.068-seat.z)/.844)<shape.roof-.066
    assert loc('Plate').x<0 and abs(loc('Plate').x+shape.half)<.156
    assert -.131<loc('Pushbar').x-shape.half<-.07
    for lamp in ('Head','Tail','Exhaust'):
        a,b=loc(lamp+'L'),loc(lamp+'R')
        assert a.y<0<b.y and (a-Vector((b.x,-b.y,b.z))).length<.0005,(name,lamp)
    assert loc('HeadR').x>shape.axle and loc('TailR').x<-shape.axle
    assert (loc('ExhaustL').z>.75)==(name=='Hybrid')

levels=0
for key,(recipe,lods) in recipes.items():
    if targets and key not in targets:
        continue
    prev=325000
    baseline={}
    for level in range(lods):
        geometry=Kit(level)
        recipe(geometry)
        model=geometry.build(key)
        data=model.data
        count=corners(key,level,data)
        assert count<prev,(key,level,count)
        prev=count
        if not level:
            baseline=geometry.sockets
            if key in FRAMES:
                mounting(key,baseline)
        else:
            assert geometry.sockets==baseline,(key,level)
        bpy.data.objects.remove(model,do_unlink=True)
        bpy.data.meshes.remove(data)
        levels+=1
    print('FLEET FIT',key,lods)
print('RIVWAY FLEET GEOMETRY PASS',levels,'LODs')
