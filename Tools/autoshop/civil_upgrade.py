"""Finishing pass for the traffic fleet in coach coordinates (metres).

The separate batch lets callers keep an already wrapped body and its sockets.
Geometry stays in existing material slots and follows the same section lattice.
"""
from copy import copy

from kit import Kit
from coach import (X, Y, Z, V, seq, mix, sin, pi, finish, shade, trim, rubber,
                   chrome, metal, steel, cut, piano, lamp, ruby, pearl)
from cabin import LEATHER, cloth, thread, door_return
from commuter import DOT
from panels import Panel
from resurface import wrap


# ADAS housing half-width, stop-light half-width and diode count, headliner,
# rear light reflector endpoints (bumper half-width and metres above road).
DETAILS = {
    'Corolla':  (.130, .218, 14, 0xb5b5af, (.645, .808), (.846, .829)),
    'Clio':     (.099, .189, 10, 0x908e91, (.501, .823), (.780, .850)),
    'Octavia':  (.122, .245, 17, 0xadaca5, (.470, .854), (.719, .876)),
    'Maverick': (.155, .296, 12, 0x898c8e, (.807, .963), (.887, .970)),
    'E450':     (.181, .247, 22, 0xc1b3a3, (.552, .782), (.796, .777)),
    'CRV':      (.146, .235, 16, 0xc9c4bc, (.574, .945), (.843, .955)),
    'Leaf':     (.151, .225, 14, 0xa1a6a9, (.413, .877), (.530, .885)),
    'Golf':     (.112, .199, 12, 0x909292, (.481, .812), (.610, .819)),
    'Soul':     (.103, .218, 15, 0x505056, (.609, .883), (.862, .898)),
    'ZAZ':      (0., 0., 0, 0xb39b7e, None, None),
}

optic = finish(0x194364, .092, .52)
soft_black = finish(0x13191e, .52, .09)
faceted = finish(0xa81221, .215, .336, .093)


def windscreens(c):
    """Printed mask and two recessed optical windows behind the mirror."""
    m = c.m
    width, span, count, *_ = DETAILS[c.name]
    if c.name == 'ZAZ':
        # The 968M uses a bright locking strip set into a wide rubber seal.
        for front in (True, False):
            normal = (X if front else -X) + Z * .68
            for side in (-1, 1):
                path = [c.screen_at(side*t, .019, front) for t in seq(10, 0., .921)]
                path += [c.screen_at(side*.971, q, front) for q in seq(11, .063, .938)]
                path += [c.screen_at(side*t, .981, front) for t in seq(10, .921, 0.)]
                m.tube([p+normal*.003 for p in path], .010, rubber, 6)
                if c.near:
                    m.tube([p+normal*.011 for p in path], .0033, chrome, 5)
        return

    normal = (X+Z).normalized()
    def pane(t, q, offset):
        return c.screen_at(t, q) - normal*offset

    # Follow the rake of the actual screen. The back of the housing doubles
    # as the mounting plate of the mirror, without covering the driver's view.
    levels = ((.796, .43), (.809, .52), (.922, .89), (.967, 1.))
    for depth, direction, finish_at in ((.005, normal, cut), (.031, -normal, trim)):
        m.sheet([[pane(width*u*r, q, depth) for u in seq(6, -1, 1)]
                 for q, r in levels], finish_at, direction)
    for sign in (-1, 1):
        m.sheet([[pane(sign*width*r, q, depth) for depth in (.005, .031)]
                 for q, r in levels], soft_black, Y*sign)
    m.sheet([[pane(width*u*.43, .796, d) for u in seq(6, -1, 1)]
             for d in (.005, .031)], trim, -Z)
    if c.near:
        for t, radius in ((-.21, .014), (.21, .009)):
            p = pane(width*t, .868, .004)
            m.cylinder(p, radius, .002, steel, 12, normal)
            m.cylinder(p+normal*.0015, radius*.74, .0015, optic, 12, normal)

    # Additional stop lamp. The original light bar remains the continuous
    # light guide. Fins separate the LEDs as on the injection-moulded insert.
    q = .907 if c.name == 'Maverick' else .901 if c.wagon else .111
    normal = (-X+Z*(.22 if c.wagon or c.name == 'Maverick' else 1.)).normalized()
    def stop(t, v, depth):
        return c.screen_at(t, q+v, False)+normal*depth
    surround = .362 if c.name == 'Maverick' else .262
    m.sheet([[stop(u, v, d) for u in seq(14, -surround, surround)]
             for v, d in ((-.035, .001), (-.023, .008), (.023, .008), (.035, .001))],
            lambda i, j: ruby if i == 1 else piano, normal)
    if c.near:
        for j in range(count):
            a, b = (mix(-span, span, (j+t)/count) for t in (.12, .88))
            m.sheet([[stop(u, v, .017) for u in (a, b)] for v in (-.011, .011)],
                    lamp, normal, smooth=False)
        # The printed heater in shell.canopy ends at these busbars.
        for side in (-1, 1):
            m.tube([c.screen_at(side*.93, t, False)+Z*.002 for t in seq(14, .063, .883)],
                   .0026, steel, 4)


def headliner(c):
    m, s = c.m, c.style
    textile = finish(DETAILS[c.name][3], .807, tile=.191)
    # Recess the visors and hinge blocks under the existing roof lining.
    for sign in (-1, 1):
        outer = c.crown(s.brow-.139, sign*.77)
        inner = c.crown(s.brow-.139, sign*.165)
        a, b = (p-Z*.065 for p in (inner, outer))
        m.beam(a, b, .155, .024, textile, .008)
        if not c.near:
            continue
        for p in (a, b):
            m.box(p+Z*.018, (.037, .038, .043), trim, .006)
        if c.name != 'ZAZ':
            m.beam(a.lerp(b, .23)-Z*.014, a.lerp(b, .77)-Z*.014,
                   .102, .008, shade(textile, .75), .003)
            # Folded grab handles with two separate pivot pads.
            for x in (s.brow-.368, max(s.rear+.174, c.seat-.657)):
                path = [c.crown(x+dx, sign*.853)-Z*drop
                        for dx, drop in ((-.106, .037), (-.104, .063), (-.083, .079),
                                         (.083, .079), (.104, .063), (.106, .037))]
                m.tube(path, .012, textile, 7)
                for p in (path[0], path[-1]):
                    m.box(p-Z*.008, (.042, .043, .028), shade(textile, .72), .006)
    if not c.near:
        return
    p = c.crown(s.brow-.146, 0)-Z*.054
    if c.name == 'ZAZ':
        m.box(p, (.062, .108, .037), trim, .009)
        m.box(p-Z*.021, (.052, .091, .014), pearl, .005)
        return
    m.box(p, (.221, .183, .052), shade(textile, .68), .016)
    m.box(p-Z*.027, (.173, .154, .009), trim, .003)
    for sign in (-1, 1):
        light = p+V((-.028, sign*.044, -.033))
        m.cylinder(light, .029, .008, steel, 14)
        m.cylinder(light-Z*.004, .024, .005, pearl, 14)
        m.box(p+V((.039, sign*.032, -.034)), (.033, .052, .014), rubber, .004)


def upholstery(c):
    m = c.m
    leather = finish(LEATHER[c.name], .57, tile=.172)
    seam = shade(thread, .76) if c.name != 'Soul' else finish(0xba443d, .64)
    if c.name == 'ZAZ':
        # Bright manual window winders on the short front door cards.
        for sign in (-1, 1):
            p = door_return(c, sign, c.glass_foot(.162, sign))[5]-Y*(sign*.022)
            m.cylinder(p, .03, .061, trim, 12, Y)
            p -= Y*(sign*.034)
            q = p+V((.071, 0, .028))
            m.beam(p, q, .016, .016, chrome, .004)
            m.cylinder(q-Y*(sign*.016), .017, .044, rubber, 12, Y)
        return

    # Centre head restraint and steel guide posts. Match the existing bench.
    x = c.back-.649
    m.box((x, 0, .946), (.154, .216, .144), leather, .034, pitch=-.113)
    if not c.near:
        return
    for sign in (-1, 1):
        m.cylinder((x, sign*.064, .879), .008, .102, chrome, 8)
        # A seam and a return around the rear face of the front headrest.
        high = .373+(c.frame.roof-.521)*.929
        p = V((c.seat-.225, sign*.373, high))
        path = [p+V((.002, y, z)) for y, z in
                ((-.095, -.054), (-.107, -.039), (-.107, .039), (-.095, .054),
                 (.095, .054), (.107, .039), (.107, -.039), (.095, -.054), (-.095, -.054))]
        m.tube([v-X*.0027 for v in path], .0018, seam, 5)

        # Follow the door card's inward step above the wheel arch.
        rows = []
        for t in seq(12):
            station = mix(max(c.door_end+.159, c.post-.661), c.post-.092, t)
            edge = door_return(c, sign, c.glass_foot(station, sign))
            a = edge[3].lerp(edge[4], .26)-Y*(sign*.004)
            width = (.064+.022*sin(pi*t))*sign
            rows.append([a, a-Y*width-Z*.021, a-Y*width-Z*.076, a-Z*.112])
        m.sheet(rows, leather, -Y*sign+Z*.61)
        m.tube([r[1] for r in rows], .003, seam, 5)
        m.tube([rows[i][1]+Z*d for i, d in
                ((5, .004), (6, .039), (9, .063), (10, .037), (11, .004))],
               .012, metal, 7)
        # Rear seat piping and the split-fold armrest.
        m.tube([(x+.076, sign*.116, .877), (x+.137, sign*.116, .621),
                (x+.158, sign*.116, .544)], .004, rubber, 5)
    m.box((x+.108, 0, .735), (.051, .211, .282), leather, .016, pitch=-.228)
    m.box((x+.109, 0, .846), (.031, .069, .033), cloth, .005)


def boot(c):
    m, s, n = c.m, c.style, c.name
    tail = Panel(c, 'tail')
    if n in ('Corolla', 'E450', 'ZAZ'):
        # From the backlight drain to the tail panel, then around the plate.
        width, lip, low = {'Corolla': (.674, .021, .492), 'E450': (.646, .014, .504),
                           'ZAZ': (.721, .007, .721)}[n]
        for k in (-1, 1):
            path = [c.top(mix(s.tail, -c.L, t),
                          k*mix(c.belt-.068, width, t), .0025)
                    for t in seq(18 if c.near else 9)]
            m.tube(path, .0032, cut, 5)
            if n != 'ZAZ':
                tail.line([(k*width, path[-1].z), (k*.635, .889), (k*.571, .735),
                           (k*.523, low+.037), (k*.46, low), (0., low)], .0033, cut, .006)
        # Hemmed trailing edge with narrowing ends and a rounded return.
        rows = []
        for u in seq(c.steps(32, 18, 10), -1, 1):
            height = lip*(1.-.92*u**4)
            row = [c.top(-c.L+d, u*(width-.014), height*r+.001)
                   for d, r in ((.118, -.36), (.074, .18), (.026, .88),
                                (.013, 1.), (.004, .77), (.002, -.21))]
            rows.append(row)
        m.sheet(rows, c.paint, Z-X*.28)
        if c.near:
            for k in (-1, 1):
                if n == 'ZAZ':
                    p = tail(k*.342, .786, .007)
                    m.box(p, (.018, .092, .025), chrome, .007)
                    m.cylinder(p-X*.006, .009, .097, steel, 9, Y)
                else:
                    # Oval speaker grilles follow the slope of the shelf.
                    x = max(s.tail+.166, -c.L+.416)
                    h = min(s.hip-.057, c.height(x, .856)-.053)
                    p = V((x, k*.431, h+.006))
                    m.lathe(p, Z, [(-.015, .074), (.002, .081), (.009, .076)],
                            trim, 16, True, oval=1.39, radial=X)
                    for i in range(-4, 5):
                        m.box(p+V((i*.013, 0, .010)),
                              (.005, .187-.005*i*i, .003), cut)
    elif n == 'Maverick':
        # Pressed ribs on the cab roof have gently radiused ends.
        for j in range(-2, 3):
            rows = []
            for t in seq(16):
                x = mix(s.rear+.059, s.brow-.246, t)
                end = min(1., 9*t, 9*(1.-t))
                rows.append([c.crown(x, j*.316+u*.046)+Z*(d*end-.002)
                             for u, d in ((-1, 0), (-.83, .008), (-.52, .013),
                                          (.52, .013), (.83, .008), (1, 0))])
            m.sheet(rows, c.paint, Z)
        if c.near:
            for k in (-1, 1):
                # Bed wall accessory rails with hand wheels and cargo cleats.
                m.box((-1.786, k*.675, 1.012), (.954, .041, .058), steel, .006)
                m.box((-1.786, k*.652, 1.012), (.898, .009, .019), cut, .003)
                for x in (-2.113, -1.482):
                    m.box((x, k*.639, 1.012), (.089, .028, .071), trim, .009)
                    m.cylinder((x, k*.617, 1.012), .026, .032, rubber, 12, Y)
                    m.cylinder((x, k*.6, 1.012), .009, .004, chrome, 8, Y)
    else:
        # Hatch glass perimeter returns into the lid, below the upper spoiler.
        # Leave room for the vertical lamps of the Soul and CR-V.
        margin = {'Clio': .917, 'Octavia': .927, 'CRV': .834, 'Soul': .817,
                  'Leaf': .893, 'Golf': .936}[n]
        for k in (-1, 1):
            normal = (-X+Z*.48).normalized()
            rows = []
            for t in seq(c.steps(18, 10, 6), .034, .947):
                inner = margin-.042*(1.-t)**6-.019*t**7
                rows.append([c.screen_at(k*u, t, False)+normal*.005
                             for u in (inner, mix(inner, .944, .23), .948)])
            m.sheet(rows, lambda i, j: rubber if not j else piano, normal)
            if c.near:
                m.tube([r[0] for r in rows], .0037, trim, 5)


def reflectors(c):
    """Small faceted return optics recessed under the existing outer lens."""
    tail = Panel(c, 'tail')
    a, b = DETAILS[c.name][-2:]
    for sign in (-1, 1):
        if c.name == 'ZAZ':
            for u in (.495, .897):
                for z in (.548, .666):
                    p = tail(sign*u, z, .025)
                    c.m.cylinder(p, .005, .004, metal, 8, X)
                    c.m.box(p-X*.002, (.002, .006, .0017), cut)
            continue
        for i in range(9):
            sections = []
            for v, depth in ((.04, .017), (.48, .022), (.94, .017)):
                t = (i+v)/9
                u, h = sign*mix(a[0], b[0], t), mix(a[1], b[1], t)
                sections.append([tail(u, h+d, depth) for d in (-.009, .009)])
            c.m.sheet(sections, lambda i, j: faceted if i else ruby, -X, smooth=False)


def bumper_returns(c):
    """Continue commuter.bumper's shut lines into the lamp and lower lip."""
    if c.name == 'ZAZ':
        return
    rear_height = {'Corolla': .803, 'Clio': .824, 'Octavia': .851, 'Maverick': .921,
                   'E450': .791, 'CRV': .926, 'Leaf': .868, 'Golf': .795, 'Soul': .879}
    for sign, height in ((1, DOT[c.name][1]+.019), (-1, rear_height[c.name])):
        x = sign*(c.L-.266)
        end = sign*(c.L-(.143 if c.name == 'Maverick' else .207))
        v = min(.968, (height-c.ground)/(c.height(end, 1)-c.ground))
        for side in (-1, 1):
            lower = [c.side(x-sign*.044*t, t, side, .006) for t in seq(3, 0., .093)]
            top = [c.side(mix(x-sign*.044*.589, end, t*t),
                          mix(.589, v, t), side, .006) for t in seq(9)]
            c.m.tube(lower, .0029, rubber, 5)
            c.m.tube(top, .0029, rubber, 5)


def enhance(c, wrapped=True):
    """Append details after fleet.body. Earlier callers can use wrapped=False."""
    if not c.civil or not c.middle:
        return
    target = c.m
    batch = copy(c)
    batch.m = m = Kit(c.lod)
    windscreens(batch)
    headliner(batch)
    upholstery(batch)
    boot(batch)
    if c.near:
        reflectors(batch)
        bumper_returns(batch)
    if wrapped:
        wrap(batch)
    start = len(target.vertices)
    target.vertices.extend(m.vertices)
    target.faces.extend(tuple(start+i for i in face) for face in m.faces)
    target.data.extend(m.data)
