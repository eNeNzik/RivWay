"""Test the actual exported solids, including the inside of both arches."""
from pathlib import Path
from math import pi, radians
import json
import sys

import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

sys.path.insert(0, str(Path(__file__).resolve().parent / 'scenery'))
from kit import OUT, init


def read_mesh(key):
    path = OUT / 'Vehicles' / ('SM_' + key + '.fbx')
    info = json.loads(path.with_suffix('.json').read_text())
    bpy.ops.import_scene.fbx(filepath=str(path), use_anim=False)
    obj, = [o for o in bpy.context.selected_objects if o.type == 'MESH']
    mesh = obj.data
    vertices = [Vector((p.x, -p.y, p.z)) for p in
                (obj.matrix_world @ v.co for v in mesh.vertices)]
    faces = [tuple(p.vertices) for p in mesh.polygons]
    assert len(faces) == info['tris']
    return vertices, faces, info['sockets'], mesh


init()
points, body, pins, mesh = read_mesh('RevueltoAM')
tree = BVHTree.FromPolygons(points, body, all_triangles=True)
# UE flips V on import. Optical depth separates the tintable windows
# from the lamp lenses even though both share the Glazing section.
layer = mesh.uv_layers[2].data
groups = set()
for face in mesh.polygons:
    if mesh.materials[face.material_index].name != 'Glazing':
        continue
    x,y,z = (sum((points[j] for j in face.vertices), Vector()) / 3)
    optical = 1. - layer[face.loop_start].uv.y
    if abs(x) > 165:
        assert optical < .2
        groups.add('lens')
    elif optical > .7:
        groups.add(('left' if y < 0 else 'right') if abs(y) > 65 else
                   'windshield' if x > 30 else 'rear')
assert groups == {'left','right','rear','windshield','lens'}, groups
plate = Vector(pins['Plate'])
for dz in (-4,0,4):
    origin = plate + Vector((-50,0,dz))
    _,_,_,depth = tree.ray_cast(origin, (1,0,0))
    assert 50 < depth < 51, depth

wheel, tyre, _, _ = read_mesh('WheelRevueltoAM')
count = 0
for i in range(4):
    hub = Vector(pins['Axle'+str(i)])
    assert abs(abs(hub.x)-138.95) < .01 and abs(abs(hub.y)-85.55) < .01
    for angle in (sorted(set(range(-55,56,5)) | {-32,32}) if i<2 else (0,)):
        rotation = radians(angle) + (0 if i % 2 else pi)
        transform = Matrix.Translation(hub) @ Matrix.Rotation(rotation,4,'Z') @ Matrix.Scale(hub.z/34,4)
        moving = BVHTree.FromPolygons([transform @ v for v in wheel], tyre, all_triangles=True)
        overlaps = tree.overlap(moving)
        assert not overlaps, (i,angle,len(overlaps),points[body[overlaps[0][0]][0]])
        count += 1
print('RIVWAY REVUELTO FIT PASS', count, 'wheel poses, glass, lenses and rear plate')
