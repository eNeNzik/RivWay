"""Matched seat upholstery, dashboard welts and centre armrests, in metres."""
from math import pi, sin
from cabin import LEATHER, cloth, harness, skin, thread as neutral_thread
from coach import TRACK, X, Y, Z, V, finish, shade, seq, steel, trim, carbon, bronze

# Insert, seam, trim, upholstery pattern. The colour of a car can change
# in the garage independently of the stitching and belts.
TRIM = {
    'Challenger': (0x50393a, 0xca6353, steel,  'rib'),
    'M4':         (0x303848, 0x6da3db, carbon, 'band'),
    'GT3':        (0x38383b, 0xe96233, carbon, 'check'),
    'RS5':        (0x643336, 0xda7f6e, steel,  'quilt'),
    'Stingray':   (0x442729, 0xe58f7f, carbon, 'band'),
    'Huayra':     (0xbb7949, 0xecd6b3, bronze, 'rib'),
    'F8':         (0x414043, 0xf4c33a, carbon, 'stripe'),
    'M750':       (0x273743, 0x68c4df, carbon, 'band'),
    'Chiron':     (0xbd7952, 0xf2cfa7, bronze, 'quilt'),
    'Charger':    (0x39404b, 0x9aa6b2, steel,  'rib'),
    'M5':         (0x80593f, 0xc7a383, steel,  'quilt'),
    'Panamera':   (0x453b39, 0xc4b4a3, bronze, 'rib'),
    'RS6':        (0x39393d, 0xd8655b, carbon, 'quilt'),
    'ZR1':        (0x423f41, 0xd49b47, carbon, 'stripe'),
    'Utopia':     (0x96735b, 0xe3cbb2, bronze, 'quilt'),
    'F812':       (0x38383d, 0xebbd49, carbon, 'band'),
    'Senna':      (0x424348, 0xff8334, carbon, 'stripe'),
    'Divo':       (0x253941, 0x72e3e0, carbon, 'band'),
    'STO':        (0x253643, 0xf98942, carbon, 'stripe'),
    'Corolla':    (0x565e68, 0xa3abb5, steel,  'rib'),
    'Clio':       (0x434555, 0xb29d8b, trim,   'band'),
    'Octavia':    (0x65605b, 0xbfae9d, steel,  'quilt'),
    'Maverick':   (0x647286, 0xe39c53, trim,   'stripe'),
    'E450':       (0xbc9276, 0xf0dbbf, bronze, 'quilt'),
    'CRV':        (0xc0b9ab, 0xe4dccd, steel,  'rib'),
    'Leaf':       (0x465967, 0x71b3d6, trim,   'stripe'),
    'Golf':       (0x454950, 0xb95d56, steel,  'check'),
    'Soul':       (0x413438, 0xdb7366, trim,   'band'),
    'ZAZ':        (0x80583c, 0xcfa97e, bronze, 'rib'),
}


def upholstery(c, insert, thread, pattern):
    # Retain the curved quads of cabin.insert. Use their actual points to
    # keep the perforations in register across changes of face normal.
    m = c.m
    sporty = c.name in TRACK + ('F8', 'M750', 'Stingray')
    bolster = finish(LEATHER[c.name], .621, .027, tile=.268)
    old = shade(cloth, 1.58) if sporty else shade(cloth, 1.49) if c.civil else shade(bolster, .82)
    thread_old = neutral_thread if c.civil or c.name in ('F812', 'GT3', 'Utopia') else finish(c.frame.tint, .43)
    # M_Coach reads the perforated fabric mask at roughness >= .8,
    # AO .69-.73. Bolsters use the dielectric hide normal instead.
    fabric = cloth._replace(rgb=insert, tile=.164)
    hide = bolster._replace(metal=0., rough=.574, tile=.212)
    if c.name == 'ZAZ':
        fabric = hide._replace(rgb=insert, rough=.542)
    piping = finish(thread, .595, tile=.14)
    strap = harness._replace(rgb=thread, rough=.755)
    old_edge = shade(harness, 1.441)
    center = .319 if c.name == 'ZAZ' else .373 if c.civil else .354
    z0 = .373 if c.civil else .302
    for i, (mat, smooth, uv, weights) in enumerate(m.data):
        if mat == bolster:
            mat = hide
        elif mat == old:
            pts = [m.vertices[j] for j in m.faces[i]]
            p = sum(pts, V()) / len(pts)
            # The back pad starts above the cushion at the lumbar joint.
            # Keep a single projection over each pad, including steep ribs.
            back = p.x < c.seat+.032 and p.z > z0+.088
            axis, origin = (2, z0) if back else (0, c.seat)
            uv = [((abs(q.y)-center)/fabric.tile, (q[axis]-origin)/fabric.tile) for q in pts]
            lateral = abs(abs(p.y)-center)
            row = int((p[axis]-origin)/.036)
            column = int(lateral/.034)
            level = 1. - .16*(lateral/.116)**2
            if pattern == 'check':
                level *= (1.06, .91, .79)[row % 2 + column % 2]
            elif pattern == 'quilt':
                level *= 1. + .052*sin((p[axis]-origin)*93.)*sin(lateral*76.)
            elif pattern == 'rib':
                level *= 1. + .037*sin((p[axis]-origin)*153.)
            stripe = (pattern == 'stripe' and lateral < .013 or
                      pattern == 'band' and .071 < lateral < .089 or
                      pattern == 'check' and .057 < lateral < .068)
            mat = shade(fabric._replace(rgb=thread) if stripe else fabric, .69 if stripe else level)
        elif mat == harness:
            mat = strap
        elif mat == old_edge:
            mat = shade(strap, 1.24)
        elif mat == thread_old:
            # This finish can occur on other body parts. Only dye piping
            # within the seat envelope, never the outer coachwork.
            p = m.vertices[m.faces[i][0]]
            if abs(abs(p.y)-center) > .245 or not -.2 < p.x-c.seat < .47:
                continue
            mat = piping
        else:
            continue
        m.data[i] = mat, smooth, uv, weights
    return hide, piping


def stitch(m, path, across, thread):
    # Two triangles per stitch on the two-sided Coach slot.
    for a, b in zip(path, path[1:]):
        count = max(1, round((b-a).length/.007))
        for j in range(count):
            lo = a.lerp(b, (j+.1)/count)
            hi = a.lerp(b, (j+.79)/count)
            m.poly([lo-across, hi-across, hi+across, lo+across], thread)


def dash_trim(c, hide, thread, edging):
    m = c.m
    # Follow the upper roll of cabin.dashboard at its existing stations.
    # Leave the instrument binnacle and the defroster area clear.
    dash = min(c.style.screen-.172, c.seat+.834)
    h = min(c.style.cowl-.064, c.height(dash+.177, 0)-.033)
    width = c.width(dash)*c.belt
    rows = []
    for t in seq(c.steps(43, 18, 9), -1, 1):
        y = width*t
        if not .139 < y < width*.92:
            continue
        z = h+.037*sin(t*pi*.723)**2
        top = V((dash-.094, y, z-.004))
        low = V((dash-.127, y, z-.051))
        rows.append([top.lerp(low, s)-X*.002 for s in (.04, .68, .82, .88)])
    if len(rows) < 2:
        return
    m.sheet(rows, lambda i,j: (hide, edging, trim)[j], -X)
    if c.near:
        stitch(m, [r[0].lerp(r[1], .72)-X*.001 for r in rows], (X+Z)*.00059, thread)
    if not c.near or c.name == 'ZAZ':
        return
    # Passenger glove compartment, inset pull with satin catch.
    w = min(.39, width*.81-.19)
    with m.local((dash-.11, .19+w*.5, h-.218)):
        m.box((.001, 0, 0), (.019, w, .111), trim, .008)
        m.box((-.005, 0, 0), (.014, w-.008, .102), shade(hide, .72), .006)
        m.box((-.014, 0, .028), (.007, .101, .025), skin, .003)
        m.box((-.018, 0, .033), (.009, .082, .011), edging, .003)


def armrest(c, hide, thread, edging):
    # Padded lid behind the two cupholders, tucked between the seat shells.
    m = c.m
    height = .469 if c.civil else .422
    with m.local((c.seat-.014, 0, height+.033)):
        m.box((0, 0, .002), (.244, .179, .025), trim, .008)
        rows = []
        for x, w, z in [(-.119, .062, .016), (-.109, .078, .031), (-.087, .086, .04),
                         (.071, .086, .035), (.102, .081, .028), (.119, .067, .014)]:
            rows.append([V((x, w*u, z*(1-.53*u**4))) for u in seq(10, -1, 1)])
        m.sheet(rows, hide, Z)
        for j in (0, -1):
            edge = [row[j] for row in rows]
            m.sheet([edge, [V((p.x, p.y, 0)) for p in edge]], hide, -Y if j == 0 else Y)
            if c.near:
                stitch(m, [row[1 if j == 0 else -2]+Z*.001 for row in rows], Y*.00081, thread)
        if c.near:
            m.box((.121, 0, .007), (.009, .068, .013), edging, .003)


def enhance(c):
    if not c.middle or c.name not in TRIM:
        return
    insert, thread, edging, pattern = TRIM[c.name]
    hide, piping = upholstery(c, insert, thread, pattern)
    dash_trim(c, hide, piping, edging)
    if c.name != 'ZAZ':
        armrest(c, hide, piping, edging)
