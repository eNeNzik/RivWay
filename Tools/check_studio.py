"""Exercise the cutaway set and the moving garage camera, in background Blender."""
from itertools import product
from math import cos, sin, isfinite
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
from fleet import FRAMES
from kit import Kit, V, Z
from dispatch import dispatch, pane
from mathutils.bvhtree import BVHTree


def check_windows(room, shell):
    windows = 0
    for face, (material, _, uv, _) in zip(room.faces, room.data):
        assert material.slot == "Studio" and material.glow in (-3, -2, -1)
        if material != pane:
            continue
        assert len(uv) == len(face)
        for axis in zip(*uv):
            assert abs(min(axis)) < .0001 and abs(max(axis)-1.) < .0001
        # The black panel behind a port must not cover its centre.
        centre = sum((room.vertices[i] for i in face), V())/len(face)
        a,b,c = (room.vertices[i] for i in face[:3])
        normal = (b-a).cross(c-a).normalized()
        assert normal.dot(-centre) > 0
        for fraction in (.04, .31, .62):
            for i in face[::5]:
                target = centre.lerp(room.vertices[i], fraction)
                origin = centre + normal*.44
                ray = target-origin
                hit, _, index, _ = shell.ray_cast(origin, ray.normalized(), .91)
                assert index is not None and room.data[index][0] == pane, (windows, index)
                assert (hit-target).length < .0001
        windows += 1
    assert windows == 7
    return windows


def route(half):
    # Camera centres in local metres, including switches between views. Sample the whole ease, not just the ends.
    scale = .49+.51*half/2.51
    shots = [(-.78,7.46,.82),(-.73,8.95,1.02),(-1.74,10.2,.78),
             (-1.22,8.95,1.02),(-2.25,5.17,.17)]
    for (angle,radius,pan),(end,dist,shift) in product(shots,repeat=2):
        for step in range(9):
            t = step/8.
            for swing in (-.085,.085):
                theta = (1-t)*angle+t*end+swing
                reach = scale*((1-t)*radius+t*dist)
                pivot = (1-t)*pan+t*shift
                high = (.94 if angle == -1.22 else 1.57)-swing
                yield V((reach*cos(theta)-pivot*sin(theta),reach*sin(theta)+pivot*cos(theta),high))


def check_cameras(shell):
    probes = 0
    for name, shape in list(FRAMES.items())[10:20]:
        # Body, tyres, mirrors and the emergency bar fit inside this volume.
        points = [V((x,y,z)) for x,y,z in product(
            (-shape.half-.08, 0., shape.half+.19), (-shape.width-.18, shape.width+.18), (.048,shape.roof+.16))]
        for p in points:
            assert abs(p.x)<2.88 and abs(p.y)<1.25 and p.z<1.98, (name,p)
        for camera in route(shape.half):
            for p in points:
                ray = p-camera
                pos, _, _, _ = shell.ray_cast(camera,ray.normalized(),ray.length)
                assert pos is None,(name,camera,p,pos)
                probes += 1
        for sign, side in product((-1,1),repeat=2):
            hub = V((shape.axle*sign, shape.track*side, shape.tyre))
            floor = shell.ray_cast(hub, -Z, shape.tyre+.01)[0]
            assert floor is not None and abs(floor.z)<.002, (name,hub,floor)
    return probes


if __name__ == "__main__":
    room=Kit()
    dispatch(room)
    assert all(isfinite(t) for v in room.vertices for t in v)
    shell=BVHTree.FromPolygons(room.vertices,room.faces)
    windows=check_windows(room,shell)
    probes=check_cameras(shell)
    print(f'RIVWAY GARAGE PASS {windows} clear ports, {probes} camera rays, 40 tyre contacts')
