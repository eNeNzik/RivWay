"""Greenhouse profiles relative to the stock axle midpoint.

Header dimensions in millimetres, side apertures in metres. The shoulders and physical roof crest
come from the chassis sections. Keep the same seam on both sides of
every pane at every level of detail.
"""
from math import sin, pi
from collections import namedtuple
from kit import V

# Half-width at rear header, peak and windscreen. Longitudinal sweep of
# the two headers, curvature of the lower screen edge, side-glass bow,
# camber of the roof, front rake coefficient, width of the painted post.
Profile=namedtuple('Profile','back peak front aft fore wrap bow drop rake post')
SHAPES={
    'GT3':        Profile(568,609,551, 45, 96,123,32,62,1.19,29),
    'Challenger': Profile(704,735,686, 39, 58, 77,15,54,1.08,32),
    'Charger':    Profile(618,708,656, 63, 82,101,25,66,1.15,34),
    'M4':         Profile(579,665,603, 82, 86,117,28,69,1.17,31),
    'M5':         Profile(670,719,671, 54, 73, 91,21,54,1.16,34),
    'RS5':        Profile(604,672,621, 68, 79,112,25,63,1.17,33),
    'RS6':        Profile(692,743,678, 34, 68,101,17,48,1.15,36),
    'Panamera':   Profile(576,675,617, 85, 97,132,32,77,1.21,30),
    'Stingray':   Profile(539,614,557, 44, 85,110,26,55,1.13,31),
    'ZR1':        Profile(560,639,568, 63, 91,86,27,57,1.12,30),
    'F8':         Profile(534,598,539, 62,110,96,34,69,1.17,28),
    'F812':       Profile(532,620,559, 74, 96,95,31,74,1.16,29),
    'Huayra':     Profile(507,581,481, 68,138,108,41,69,1.25,27),
    'Utopia':     Profile(488,570,495, 86,122,109,39,80,1.28,28),
    'STO':        Profile(531,587,548, 39, 83,96,19,54,1.07,31),
    'Revuelto':   Profile(557,622,541, 42, 86,109,20,51,1.08,31),
    'M750':       Profile(494,569,497, 81,120,114,38,74,1.21,27),
    'Senna':      Profile(481,558,503, 53,117,110,36,65,1.16,28),
    'Chiron':     Profile(558,640,579, 88,113,108,34,85,1.22,29),
    'Divo':       Profile(546,617,570, 70,105,100,31,67,1.17,30),
}


def foot(c,x,t):
    # A windshield wraps forward at the centre of the scuttle. Project it
    # onto the same body surface that the side-light gaskets land on.
    if x==c.style.screen:
        x+=SHAPES[c.name].wrap*.001*(1.-t*t)
    return c.top(x,t*c.belt)


def header_drop(c,front):
    # The driver-side hoop of the GT3 cage sits immediately behind
    # the rear header. Hold the backlight above its upper diagonal.
    return 30 if c.name=='GT3' and not front else c.section.roof[int(front)]


def crown(c,x,t):
    p,s=SHAPES[c.name],c.style
    a=(x-s.rear)/(s.brow-s.rear)
    q=2*a-1.
    end=p.front if q>0 else p.back
    width=p.peak+(end-p.peak)*q*q
    # The outside of the roof rolls into the rail, instead of meeting
    # the side window in a right angle. Keep a flat tangent at the crest.
    drop=header_drop(c,q>0)
    u=t*t
    height=c.frame.roof-.001*(drop*q*q+p.drop*(.52*u+.24*u*u+.24*u**5))
    sweep=(p.aft*(1.-a)-p.fore*a)*(.73*u+.27*u*u)
    return V((x+.001*sweep,t*.001*width,height))


def pane(c,t,q,front):
    p,s=SHAPES[c.name],c.style
    low=c.glass_foot(s.screen if front else s.tail,t)
    high=c.crown(s.brow if front else s.rear,t)
    v=low.lerp(high,q)
    lift=q*(1.-q)
    if not front and not c.long and c.name!='GT3':
        # Rear glazing must clear both engine banks and their bracing.
        bow=sin(pi*q)
        v.x-=bow*(.037-.014*abs(t))
        v.z+=bow*(.025 if c.sharp else .066)
        v.y+=t*bow*.011
        return v
    # Match the actual longitudinal derivative at each roof station,
    # including the shorter span at the rolled outer corners.
    rise=high.z-low.z
    u=t*t
    span=s.brow-s.rear-.001*(p.aft+p.fore)*(.73*u+.27*u*u)
    drop=header_drop(c,front)
    header=4*drop*.001*abs(high.x-low.x)/span
    bottom=rise*(p.rake if front else .84 if c.name in ('GT3','Panamera') else 1.11)
    v.z+=lift*((bottom-rise)*(1.-q)+(rise-min(1.22*rise,header))*q)
    v.y+=t*lift*.001*p.bow*2.25
    return v


# Rear corner of the side aperture. The glass wraps part-way into the
# buttress on the rounded coupes, rising toward the air inlet on the wedges.
# Edge, length of transition, lower/upper cuts, belt rise, sill height.
LIGHTS={
    'Stingray': (-.635,.334,.146,.457,.162,.047),
    'ZR1':      (-1.042,.455,.164,.522,.137,.059),
    'F8':       (-.696,.337,.146,.534,.131,.049),
    'F812':     (-1.214,.411,.106,.543,.154,.055),
    'Revuelto': (-.551,.457,.243,.354,.187,.045),
    'STO':      (-.483,.409,.193,.435,.191,.046),
    'Utopia':   (-.559,.279,.065,.249,.078,.057),
    'M750':     (-.681,.417,.209,.466,.128,.052),
    'Senna':    (-.452,.266,.128,.283,.163,.042),
    'Chiron':   (-.799,.358,.137,.366,.113,.056),
    'Divo':     (-.679,.306,.221,.416,.142,.064),
}
