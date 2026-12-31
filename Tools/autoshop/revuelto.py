"""Adapt AmJViZ's Revuelto v1 to RivWay. Use Tools/prepare_revuelto.py.
The source stays local, separate from both the procedural and Mint sets.
"""
from functools import lru_cache
from hashlib import file_digest
from math import copysign, hypot, pi, cos, sin, tau

import bpy

from kit import ROOT, X, Y, V
from coach import (Coach, carbon, chrome, cut, finish, glass, ice, lamp, lens,
                   metal, piano, rubber, ruby, mirror, steel, trim, smooth, tyre_half, FRAMES)
from cabin import cluster, led, lime, navy, violet, red_light
from rims import tyre, disc, rim

SOURCE = ROOT / 'Saved/Rev/Revuelto.blend'
SHA256 = '9115196bcdf6226d50694690329ef8cc72912092936354bf7eca2b4c5dc2d058'
NAME = 'Revuelto'
# Numbers refer to the object suffixes in this revision of the artist's file.
RUNNING_GEAR = {2, 3, 4, 6, 7, 8, 17, 18}
YOKE = {56, 57, 84}
BADGES = {1, 91, 92}
FRONT, REAR = -1.2255, 1.342
DRIVER = -.393
suede = finish(0x383b44, .78, ao=.88, tile=.18)
hide = finish(0x20242a, .57, tile=.328)
inset = finish(0xcd5014, .59, tile=.328)
finishes = {
    'Gloss-black': piano, 'Metal Rough': steel, 'Smooth Metal': metal,
    'Interior_black': hide, 'Rough-Rubber': rubber, 'Carbon Fiber': carbon,
    'Leather': inset, 'Black Leather': hide, 'velour_velvet': suede, 'Plastic': trim,
    'Chrome': chrome, 'Rough-Chr': metal, 'Diffuse': cut, 'Windows.001': glass,
    'Taillight_glass': lens, 'Headlight': lens, 'Lens': lens, 'White': ice,
    'red': lamp, 'Red Emission': lamp, 'back-light-tex': ruby, 'Wheel': steel,
    'Center Screen': navy, 'Right Screen': navy, 'Left Screen': navy,
}


@lru_cache(None)
def parts():
    with SOURCE.open('rb') as src:
        assert file_digest(src, 'sha256').hexdigest() == SHA256, 'Unexpected Revuelto revision'
    with bpy.data.libraries.load(str(SOURCE), link=False) as (src, dst):
        dst.objects = list(src.objects)
    result = {}
    for obj in dst.objects:
        bpy.context.scene.collection.objects.link(obj)
        if obj.type == 'MESH':
            result[int(obj.name.partition('.')[2] or '0')] = obj
            obj.hide_render = True
    assert set(result) == set(range(129))
    assert {i for i, o in result.items() if 'Tire02' in o.data.materials} == {17, 18}
    assert 'Windows.001' in result[124].data.materials
    return result


def vehicle_point(p, index):
    # The original driver is on +X, with the nose facing -Y. Mirror the
    # interior with the body so the instruments stay on the driver's side.
    a, b, h = p
    car = FRAMES[NAME]
    x = car.axle * (FRONT + REAR - 2*b) / (REAR - FRONT)
    x -= .211 * smooth((b - 1.55) / .585)
    x -= .022 * smooth((-b - 1.67) / .57)
    y, z = -a * 1.022, h * (car.roof / 1.094)
    if index == 126:
        y += copysign(.118 * smooth((abs(a)-.835)/.129), y)
    # The artist fitted a smaller front tyre. Ease the inner liner and
    # lip together around RivWay's equal rolling radii, leaving the bonnet
    # and the side shut lines beyond the arches untouched.
    dx, dz = x - copysign(car.axle, x), z - car.tyre
    r = hypot(dx, dz)
    if index == 94 and x > 0 and abs(y) < .83:
        # Recess the inner wall where the steered tyre sweeps inwards.
        y *= 1 - .293 * smooth((.83-abs(y))/.133) * smooth((.53-r)/.109)
        z += .038 * smooth((z-.48)/.128) * smooth((.83-abs(y))/.136)
    if r < .53 and abs(y) > .61:
        gap = .053 if x > 0 else .026
        delta = gap * smooth((.53-r)/.164) * smooth((abs(y)-.61)/.080)
        x += delta * dx / r
        z += delta * dz / r
    return V((x, y, z))


def evaluate(lod, ids):
    objects = parts()
    for i in ids:
        ob = objects[i]
        old = ob.modifiers.get('RivWay distance')
        if old:
            ob.modifiers.remove(old)
        for mod in ob.modifiers:
            if mod.type == 'SUBSURF':
                mod.levels = 1 if not lod and (i >= 93 or i in (4, 14, 36, 44, 52, 79)) else 0
        if lod and len(ob.data.polygons) > 15:
            mod = ob.modifiers.new('RivWay distance', 'DECIMATE')
            mod.ratio = (1., .41, .17, .061)[lod]
            if i in (93, 123, 124, 126):
                mod.ratio = (1., .83, .41, .19)[lod]
            mod.use_collapse_triangulate = True
    graph = bpy.context.evaluated_depsgraph_get()
    for i in ids:
        ob = objects[i].evaluated_get(graph)
        yield i, ob.data, ob.matrix_world


def append(m, mesh, matrix, i, paint=None, wheel=None):
    # Keep the positive half of the evaluated rear pair as a single local
    # wheel. The game's knuckles instance it on all four hubs, mirroring
    # the outboard face. Don't copy the artist's rotor or fixed brake.
    ids = {}
    if wheel:
        h, r = wheel
    for v in mesh.vertices:
        p = matrix @ v.co
        if wheel:
            if p.x < 0:
                continue
            axial = p.x - .973
            depth = min(axial*.44, -.0418 + (axial+.095)*1.14)
            q = V(((REAR-p.y)*r/.2775, h+.007+depth, (p.z-.356)*r/.2775))
        else:
            q = vehicle_point(p, i)
        ids[v.index] = len(m.vertices)
        m.vertices.append(q)
    reverse = (matrix.to_3x3().determinant() < 0) != (wheel is None)
    mesh.calc_loop_triangles()
    for tri in mesh.loop_triangles:
        if wheel:
            if tri.vertices[0] not in ids:
                continue
            mat = rim
        else:
            name = mesh.materials[tri.material_index].name
            mat = paint if name == 'The-Best-CarPiant-amj' else finishes[name]
        face = tuple(ids[k] for k in tri.vertices)
        if reverse:
            face = face[::-1]
        a, b, c = (m.vertices[k] for k in face)
        normal = (b-a).cross(c-a)
        if normal.length_squared < 1.e-16:
            continue
        # MikkTSpace rounds the smallest corner angles of residual
        # decimation slivers to zero. Cull only those on the distance
        # meshes and wheel barrel, preserving the near body surface.
        if wheel or m.lod:
            longest = max((a-b).length_squared,(b-c).length_squared,(c-a).length_squared)
            if normal.length < .00075 * longest:
                continue
        m.face(face, mat, smooth=True)


def mirror_inserts(m):
    # Fill the two open mirror casings at the rear lip. The silvered
    # surface is not a window and must stay independent of WindowTint.
    for side in (-1, 1):
        def point(t, scale, depth):
            x = .922 + .081 * scale * cos(t)
            z = .787 + .043 * scale * sin(t) * (1.-.13*cos(t))
            return vehicle_point((side*x, -.616+.334*(x-.922)+depth, z),126)
        ring = [tau*i/32 for i in range(32)]
        m.sheet([[point(t,s,d) for t in ring] for s,d in
                 ((1.03,-.013),(1.03,-.004),(.964,-.003),(.946,-.005))],
                piano,ring=True,out=-X)
        m.poly([point(t,.95,-.005) for t in ring],mirror,out=-X)


def chassis(c):
    m = c.m
    m.socket('DriverSeat', (-.082, DRIVER, .322))
    m.socket('Column', (.572, DRIVER, .666))
    with m.local((.791, DRIVER, .735), pitch=-.114):
        cluster(c)
    for sign, side in [(-1, 'L'), (1, 'R')]:
        m.socket('Head'+side, (2.044, sign*.734, .586))
        m.socket('Tail'+side, (-2.202, sign*.678, .804))
        m.socket('Exhaust'+side, (-2.414, sign*.133, .772))
    m.socket('Plate', (-2.327, 0, .429))
    m.box((-2.313, 0, .429), (.020, .513, .114), finish(0xe8e9e5,.376), .004)
    m.box((-2.288, 0, .429), (.058, .541, .137), rubber, .009)
    if c.middle:
        mirror_inserts(m)
        # A sealed bulkhead between the bucket seats and the engine bay.
        m.box((-.461,0,.518),(.042,1.36,.576),hide,.018)
        m.box((-.472,0,.887),(.020,1.17,.19),glass,.012)
        m.box((-.472,0,.981),(.031,1.18,.027),piano,.005)
        m.cylinder((.679, DRIVER, .665), .056, .169, trim, 24, X)
    if not c.near:
        return
    # Active needles use the same speed and RPM sockets as the rest of
    # the fleet. The passenger strip and console are independent readouts.
    with m.local((.819,.374,.711), pitch=-.19):
        m.box((0,0,0),(.012,.368,.044),piano,.004)
        m.sign((-.007,-.095,0),'V12   HYBRID',.013,led,.132,-pi/2)
        for j in range(22):
            m.box((-.008,.011+.007*j,0),(.002,.005,.016),
                  lime if j < 10 else red_light if j > 18 else steel)
    with m.local((.724,0,.613), pitch=.617):
        m.box((0,0,0),(.018,.174,.224),piano,.008)
        m.box((-.009,0,0),(.004,.155,.204),navy,.002)
        m.sign((-.012,0,.081),'DRIVE MODE',.011,led,.128,-pi/2,True)
        for j, text in enumerate(('CITTA','STRADA','SPORT','CORSA')):
            with m.local((-.013,0,.042-.034*j)):
                m.box((0,0,0),(.002,.134,.029),steel if j==2 else trim,.001)
                m.box((-.002,-.060,0),(.002,.002,.019),lime if j==2 else violet)
                m.sign((-.0026,0,0),text,.010,led,.082,-pi/2)
        m.sign((-.013,0,-.089),'E-MODE    |    V12',.008,led,.121,-pi/2)


def body(m):
    c = Coach(m, NAME)
    excluded = RUNNING_GEAR | YOKE | BADGES | {10, 30, 74}
    if m.lod:
        excluded |= {15, 35, 48, 49, 59, 60, 75, 81, 82, 86, 87, 104, 109, 116, 117}
    if m.lod >= 2:
        excluded |= set(range(19,93)) - {20, 43, 50, 51, 67, 88}
        excluded |= {0, 9, 12, 13, 98, 100, 101, 102, 103, 106, 107, 108, 119, 120, 121, 127}
    if m.lod == 3:
        excluded |= {20, 43, 50, 51, 67, 88, 94, 99, 105, 110, 111, 115, 125}
    for i, mesh, matrix in evaluate(m.lod, sorted(set(parts())-excluded)):
        append(m, mesh, matrix, i, c.paint)
    chassis(c)
    if m.lod >= 2:
        m.box((-1.239,0,.835),(.936,.866,.119),carbon,.04)
    if m.lod == 3:
        m.box((.04,0,.61),(1.32,1.45,.259),trim,.07)


def wheel(m):
    car = FRAMES[NAME]
    h = tyre_half(car)*.34/car.tyre
    r = .247
    bearing = h-.095
    m.socket('BrakeOuter', (.192, bearing, 0))
    tyre(m,h,r,NAME,21)
    disc(m,bearing,.192,True)
    for i, mesh, matrix in evaluate(m.lod,[4]):
        append(m,mesh,matrix,i,wheel=(h,r))
    if not m.lod:
        m.torus((0,h+.005,0),Y,r-.002,.0023,chrome,86,5)
        m.cylinder((0,h+.001,0),.029,.012,piano,32,Y,.002)
        m.torus((0,h+.008,0),Y,.026,.0017,metal,32,5)
