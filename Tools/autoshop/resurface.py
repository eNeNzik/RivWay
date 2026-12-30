"""Wrap the multi-part coachwork onto the measured sections of a new car.

Coordinates are in metres, relative to the axle midpoint. The same lattice
drives all LODs, panel edges, glass and light sockets. Do not skin the
wheel assemblies, brake carriers or dash onto a static GLB.
"""
from functools import lru_cache
import json
import numpy as np
from kit import ROOT,V

SECTIONS=ROOT/'Art/Vehicles/Sections'
# Position of the longitudinal spine and inclusive angular range of the skin.
SPINE=.32
ANGLE=120
STEPS=48
RAYS=24

# Civilian greenhouse control points in mm. The offsets refer to the top
# of each pillar, not its foot. Positive X is forward. Rear drop starts
# aft of the B pillar, so it never costs the driver headroom.
#                 A-x  C-x  C-drop  C-inset  A-inset  nose-z  chin-in
GLASSHOUSE={
    'Corolla':    (-39,  84,    50,      44,       28,    -23,      33),
    'Clio':       (-65, 152,    78,      61,       35,    -55,      54),
    'Octavia':    (-34, -34,    15,      13,       12,    -15,      19),
    'Maverick':   ( 42, -11,     8,      -5,       -8,     14,      12),
    'E450':       (-91,  48,    35,      31,       16,     -9,      30),
    'CRV':        ( 29, -57,     8,      12,        5,      8,      46),
    'Leaf':       ( 68,  37,    42,      21,        6,    -62,      66),
    'Golf':       (-42, -62,     6,       4,       11,    -12,      24),
    'Soul':       ( 81, -89,    -4,     -21,      -14,     -6,      15),
    'ZAZ':        ( 22,  36,    20,       3,        1,    -10,       5),
}


def ease(a):
    a=np.clip(a,0,1)
    return a*a*(3-2*a)


@lru_cache(None)
def lattice(name):
    data=json.loads((SECTIONS/(name+'.json')).read_text(encoding='utf-8'))
    offsets=np.asarray(data['offset_mm'],dtype=float)*.001
    assert offsets.shape==(STEPS+1,RAYS+1) and np.isfinite(offsets).all()
    # Mirror about the crown for a horizontal tangent at the centreline.
    return np.pad(offsets,((1,2),(1,2)),mode='reflect')


def blend(grid,x,a):
    # Tensor product cubic B-spline. No faceted transitions at cell borders.
    def basis(v):
        i=np.floor(v).astype(int)
        t=v-i
        s=1-t
        return i,(s**3,4-6*t*t+3*t**3,4-6*s*s+3*s**3,t**3)
    i,wx=basis(x)
    j,wa=basis(a)
    return sum(u*sum(w*grid[i+p,j+q] for q,w in enumerate(wa))
               for p,u in enumerate(wx))/36


def wrap(c):
    m=c.m
    grid=lattice(c.name)
    h=c.frame.roof
    # Include attachments in the same continuous deformation. Calipers and
    # wheels use Axle0..3 verbatim. The cabin rig remains in chassis space.
    moving=[s for s in m.sockets if s.startswith(('Head','Tail','Exhaust','Plate','Beacon'))]
    pts=np.empty((len(m.vertices)+len(moving),3))
    pts[:len(m.vertices)]=m.vertices
    if moving:
        pts[len(m.vertices):]=np.asarray([m.sockets[s] for s in moving])*.01
    x,y,z=pts.T
    side=np.abs(y)/c.W
    up=(z-h*SPINE)/(h*(1-SPINE))
    angle=np.arctan2(side,up)
    u=np.clip(.5+.5*x/c.L,0,1)
    a=np.minimum(np.degrees(angle)/ANGLE,1)
    offset=blend(grid,STEPS*u,RAYS*a)
    # Blend out below the rockers, inside the cabin and at wheel cutouts.
    # A raised opening can take the new shoulder but not a baked tyre.
    influence=ease((np.hypot(side,up)-.47)/.45)*ease((z-c.ground)/.24)
    axle=np.abs(np.abs(x)-c.a)
    clearance=np.hypot(axle,np.maximum(z-c.r,0))-c.arch
    influence*=1-ease((side-.45)/.32)*(1-ease((clearance-.006)/.233))
    influence*=1-ease((np.abs(x)/c.L-.81)/.19)
    # Leave the gimbal, instruments and driver's headroom unchanged.
    cabin=ease((x-c.style.tail)/.39)*ease((c.style.screen-x)/.39)
    influence*=1-cabin*(1-ease((side-.44)/.34))*(1-ease((z/h-.76)/.20))
    # A donor's welded-on spoiler, roof scoop or aerial must not distort
    # a separately mounted airfoil. Hold the roof peak at homologated height.
    influence*=1-ease((-x-c.a+.04)/.53)*ease((z/h-.71)/.11)
    influence*=1-.82*ease((z/h-.85)/.14)
    dr=offset*influence
    dy=dr*np.sin(angle)
    dz=dr*np.cos(angle)
    # Round the 911's sail panel into the rear deck. The leading edge of
    # the side window stays anchored to the foot of the A pillar.
    if c.name=='GT3':
        deck=ease((-x-.25)/1.08)*ease((x+2.02)/.69)
        dz+=.051*deck*ease((z-.67)/.40)
        dy+=.025*deck*ease((side-.45)/.34)*ease((z-.63)/.28)
    # The plan-view radius and underturn of each bumper are independent
    # of the donor's grilles, spoilers and moulded-on number plate.
    corner=ease((np.abs(x)-c.a-c.arch)/(c.L-c.a-c.arch))
    shoulder=ease((side-.39)/.61)
    roll=ease((.48-z)/.39)
    if c.civil:
        # Shape the screen, rails, quarter light, hatch and roof spoiler
        # as one surface. Do not shear the sill, wheels or head restraints.
        ax,cx,drop,taper,rake,hood,chin=np.array(GLASSHOUSE[c.name])*.001
        roof=ease((z-c.style.hip)/(h-c.style.hip-.045))
        frame=roof*ease((np.hypot(side,up)-.62)/.28)
        rear=ease((c.post-x)/(c.post-c.style.rear))
        front=ease((x-c.post)/(c.style.brow-c.post))
        dz-=drop*rear*frame
        dy-=(taper*rear+rake*front)*frame*side
        # The bonnet falls away from the scuttle while the wing above
        # the tyre keeps its original clearance. Roll the valance under
        # the nose, leaving the central bumper contact surface in place.
        bonnet=ease((x-c.style.screen)/(c.L-c.style.screen))
        dz+=hood*bonnet*ease((z-.34)/.43)*(1-.69*ease((side-.55)/.43))
        x+=(cx*rear+ax*front)*frame-chin*roll*corner*(x>0)
    depth=(.059 if c.name in ('GT3','Panamera','Leaf','M750','Utopia') else
           .024 if c.name in ('Maverick','Soul','ZAZ','Charger','Challenger') else .042)
    x-=np.sign(x)*corner*shoulder*depth*(.72+.28*roll)
    dy-=corner*side*depth*(.27+.54*roll)
    y+=np.sign(y)*dy
    z+=dz
    m.vertices=[V(p) for p in pts[:len(m.vertices)]]
    for name,p in zip(moving,pts[len(m.vertices):]):
        m.sockets[name]=np.round(100*p,4).tolist()
