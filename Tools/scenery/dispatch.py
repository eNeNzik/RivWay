"""Dark cutaway of the mobile police post. Measurements are in metres.
Keep the near wall open to the garage camera as it follows the vehicle.
"""
from math import pi, cos, sin
from pathlib import Path
import sys
sys.path.insert(0, str(Path(__file__).resolve().parent))
from studio import paint
from kit import Y, Z, export_variants

# Negative UV2.x selects the matte lining, window or floor in M_Studio.
# No emissive signs or lamps. The only light motif is the blue glass.
def lining(colour):
    return paint(colour, .88, 0., -1.)

wall = lining(0x253345)
post = lining(0x304157)
rib = lining(0x34465c)
ceiling = lining(0x1a2332)
edge = lining(0x455c72)
seal = lining(0x0c121d)
panel = lining(0x202d40)
blue = lining(0x144889)
pane = paint(0x387bc2, .65, 0., -2.)
deck = paint(0x263141, .91, 0., -3.)


def port(m, x, z, w, h):
    # Concentric rounded frames. Set the glass back in the rubber gasket.
    # The inside lip masks the edges of the soft vertical gradient.
    def loop(inset, y):
        radius = .131-inset
        a, b = w*.5-.131, h*.5-.131
        return [(x+sx*a+radius*cos(t), y, z+sz*b+radius*sin(t))
                for j,(sx,sz) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1)))
                for t in ((j+i/6)*pi*.5 for i in range(7))]
    frames=[(0., .002),(.009, -.026),(.028, -.043),(.052, -.049),
            (.073, -.046),(.084, -.032),(.093, -.018)]
    mats=[panel,post,edge,seal,seal,rib]
    m.sheet([loop(a,b) for a,b in frames],lambda i,j:mats[i],ring=True)
    # In a y-facing panel, +X cross +Z points into the vehicle.
    rim=loop(.093,-.018)
    m.poly(rim,pane,-Y,uv=[(.5+(u-x)/(w-.186),.5-(v-z)/(h-.186)) for u,_,v in rim])


def corner(m, length, high=False):
    # The wall turns under the roof and into the floor like a folded liner.
    h, sign=(2.779,-1) if high else (.008,1)
    radius=.257 if high else .166
    rows=[]
    for i in range(10):
        a=pi*.5*i/9
        y=-radius*(1-cos(a))
        z=h+sign*radius*(1-sin(a))
        rows.append([(-length*.5,y,z),(length*.5,y,z)])
    m.sheet(rows,panel,-Y+Z*sign)


def side(m):
    with m.local((.405,2.657,0)):
        m.box((0,.068,1.414),(10.08,.136,2.84),wall)
        corner(m,10.08)
        corner(m,10.08,True)
        for i in range(5):
            x=(i-2)*1.935
            with m.local((x,-.018,0)):
                m.box((0,.003,1.384),(1.885,.03,2.492),post,.012)
                m.box((0,-.015,.683),(1.822,.026,.914),panel,.013)
                m.box((0,-.033,1.112),(1.818,.01,.062),blue)
                # A few recessed side windows, separated by broad dark panels.
                if i in (0,1,3,4):
                    with m.local((0,-.015,0)):
                        port(m,0.,1.805,1.378,.602)
                else:
                    m.box((0,-.022,1.826),(1.679,.035,1.141),wall,.014)
        for i in range(6):
            x=(i-2.5)*1.935
            m.box((x,-.059,1.391),(.115,.147,2.673),rib,.025)
            m.beam((x,-.067,2.411),(x,-.392,2.739),.106,.104,rib,.015)


def rear(m):
    with m.local((-4.645,-.09,0),yaw=pi/2):
        m.box((0,.072,1.411),(5.636,.15,2.841),wall)
        for k in (-1,1):
            x=k*.785
            m.box((x,-.032,1.389),(1.557,.083,2.617),seal,.018)
            m.box((x,-.073,1.389),(1.486,.066,2.533),post,.023)
            m.box((x,-.111,.681),(1.331,.048,.93),panel,.022)
            m.box((x,-.138,1.111),(1.328,.013,.06),blue)
            with m.local((0,-.107,0)):
                port(m,x,1.805,1.084,.655)
            m.box((1.61*k,-.067,1.395),(.123,.172,2.727),rib,.023)
            m.box((.148*k,-.125,.962),(.148,.071,.042),seal,.01)
            m.box((k*2.16,-.045,1.411),(.92,.121,2.629),panel,.025)


def dispatch(m):
    # Extend the deck past the camera crop. Its top is at +1 mm over the
    # outer studio shell and coincides with the contact patch in the image.
    m.box((.04,-2.64,-.04),(12.74,10.83,.082),deck)
    m.box((.397,-.258,2.842),(10.139,5.978,.126),ceiling)
    side(m)
    rear(m)
    for i in range(6):
        x=.405+(i-2.5)*1.935
        m.box((x,-.302,2.766),(.115,5.33,.104),post,.021)
    with m.local((5.429,.826,0),yaw=-pi/2):
        m.box((0,.09,1.42),(3.794,.194,2.852),wall)
        m.box((0,-.032,1.319),(1.57,.131,2.549),seal,.025)
        m.box((0,-.104,1.312),(1.488,.066,2.423),post,.017)
        with m.local((0,-.141,0)):
            port(m,0.,1.805,1.072,.594)
        m.box((0,-.148,1.109),(1.418,.026,.053),blue)


if __name__=='__main__':
    export_variants('Studio',{'CommandPost':(dispatch,1)})
