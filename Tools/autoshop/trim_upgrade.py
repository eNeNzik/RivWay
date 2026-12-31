"""Aero details authored in Coach space, before bumper and section fitting.

All dimensions are metres. Reuse the body paint, carbon and grille finishes
so paint changes and material batching still work on the added surfaces.
"""
from math import cos

from coach import X, Y, Z, V, seq, mix, smooth, sin, pi, carbon, cut, piano, steel, metal
from panels import Panel, vent


def _inlet(c, section, rim):
    """Swept walls, dark floor and rounded overhanging lip of a flush duct.

    section(t, u) follows the local skin from the tapered entry towards
    the throat. The opening stays in the local panel's tangent plane.
    """
    rows=[]
    for t in seq(c.steps(16,9,5)):
        lip=.006+.019*smooth(t)
        rows.append([section(t,u)+Z*h for u,h in (
            (-1.12,-.004),(-1.,lip),(-.90,lip),(-.83,.005),
            (0.,.005),(.83,.005),(.90,lip),(1.,lip),(1.12,-.004))])
    def surface(i,j):
        if j in (2,5):
            return cut
        return vent if j in (3,4) else rim
    c.m.sheet(rows,surface,Z,smooth=False)
    cap=[]
    for u in seq(c.steps(12,8,4),-1,1):
        height=.026+.011*(1.-u*u)
        a=section(1.,u)
        cap.append([a+V((x,0,h)) for x,h in (
            (.006,.002),(.006,height-.006),(.003,height),
            (-.009,height+.002),(-.048,height*.48),(-.079,-.009))])
    c.m.sheet(cap,lambda i,j: cut if j==0 else rim,
              lambda i,j: X if j==0 else Z,smooth=False)
    for end,axis in ((cap[0],-Y),(cap[-1],Y)):
        c.m.poly(end,rim,axis)
    if c.near:
        c.m.tube([r[2] for r in cap],.0028,piano,5)


def _f8(c):
    # Dynamic intakes in the shoulders either side of the blown spoiler.
    deck=Panel(c,'deck')
    def section(t,u):
        center=.601+.049*t
        return deck(.407-.203*t+.019*u,center+u*(.026+.085*smooth(t)))
    _inlet(c,section,c.paint)
    if not c.middle:
        return
    # The outside turning vane forms a rolled edge across the door scoop.
    # Follow its ridge back to the arch instead of using a straight tube.
    side=Panel(c,'side')
    rows=[]
    start=-c.a+c.arch+.018
    for t in seq(c.steps(22,12,5)):
        x=start+.083+.537*t
        z=.823+.019*sin(pi*t)-.062*t
        reach=.008+.046*sin(pi*t)**.8
        rows.append([side(x,z+v,reach*d) for v,d in (
            (-.021,.24),(-.011,.96),(.001,1.),(.013,.75),(.021,.18))])
    c.m.sheet(rows,lambda i,j: carbon if j==0 else c.paint,Y)
    if c.near:
        c.m.tube([r[1] for r in rows],.003,piano,6)


def _sto(c):
    # Diverging NACA channel over each rear arch, outside the engine cover.
    def section(t,u):
        x=-.866-.535*t+.029*u
        center=.819+.044*t
        return c.top(x,center+u*(.014+.059*smooth(t)),.002*c.lod)
    _inlet(c,section,carbon)
    if not c.middle:
        return
    # Indexed angle plate under the second element of the adjustable wing.
    # Mount coordinates match the spar and end plate in aero.spoiler.
    m=c.m
    pivot=V((-c.L+.245+.122,.825,1.142))
    base=pivot+V((.021,0,-.037))
    m.cylinder(base,.044,.006,carbon,22,Y)
    m.cylinder(base+Y*.004,.019,.009,steel,16,Y,.002)
    if c.near:
        m.cylinder(base+Y*.009,.009,.006,metal,6,Y)
        for a in (-.71,0,.71):
            pin=base+V((.032*sin(a),.004,.032*cos(a)))
            m.cylinder(pin,.005,.005,metal if a==0 else cut,9,Y)


def _divo(c):
    # Bifurcated roof inlet ends at the centre fin. Keep the forward half
    # of the roof clear for the police light bar and its mounting feet.
    def section(t,u):
        spread=.023+.096*smooth(t)
        return c.crown(-.294-.367*t,.037+(1.+u)*spread)
    _inlet(c,section,carbon)
    if not c.middle:
        return
    # Faceted cooling vanes beneath the lit 3D blades. They become taller
    # and project further towards the lower outer corners of the grille.
    tail=Panel(c,'tail')
    count=16 if c.near else 9
    for i in range(count):
        t=(i+.5)/count
        u=.406+.47*t
        # Stay above the diagonal painted blade at the lower grille edge.
        low=.552+.046*t
        high=.647-.004*t
        width=.163/count
        rows=[]
        for v in seq(c.steps(5,3,2)):
            s=u+.016*(1.-v)**2
            h=mix(low,high,v)
            depth=.019+(.013+.012*t)*sin(pi*v)**.72
            rows.append([tail(s+width*w,h,d) for w,d in (
                (-1.,.013),(-.24,depth),(.35,depth+.002),(1.,.013))])
        c.m.sheet(rows,lambda i,j: steel if j==1 else carbon,-X,smooth=False)


def _blade(c,stations,section):
    # A closed airfoil with a painted upper skin and carbon underside.
    # Span runs along local +Y. Each profile starts at the leading edge.
    rows=[]
    for t in stations:
        p,chord,rise,thickness=section(t)
        rows.append([p+V((-q*chord,0,q*rise+h*thickness)) for q,h in (
            (0.,0.),(.041,-.32),(.21,-.43),(.68,-.28),(.996,-.12),
            (1.,.18),(.78,.38),(.39,.61),(.116,.52),(.022,.29))])
    c.m.sheet(rows,lambda i,j: carbon if j<4 else c.paint,ring=True,cap=True)
    if c.middle:
        c.m.tube([row[4] for row in rows],.0038,piano,5)


def _panamera(c):
    # Fixed driving pose of the Turbo S three-part spoiler, extending
    # outside the liftback cassette. Preserve the shut lines below it.
    m=c.m
    z=c.top(-c.L+.205,0).z+.087
    def profile(t):
        sweep=abs(t)**3
        p=V((-c.L+.297+.057*sweep,.793*t,z-.023*sweep))
        return p,.231-.078*sweep,.046-.018*sweep,.026-.006*sweep
    _blade(c,seq(c.steps(22,12,6),-.532,.532),profile)
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            _blade(c,seq(c.steps(13,7,4),.537,1.),profile)
            a=c.top(-c.L+.208,.333,-.002)
            # Seat the hinge inside the foil with its shaft below the skin.
            b=V((a.x,a.y,z+.009))
            m.beam(a,b,.043,.068,carbon,.006)
            if c.middle:
                m.box(a+Z*.006,(.147,.066,.021),piano,.006)
                m.box(b-Z*.008,(.089,.065,.016),steel,.004)
                if c.near:
                    m.cylinder(b-Z*.024,.012,.069,metal,12,Y)


def _utopia(c):
    # The two independent flaps are suspended over oval recesses in the
    # engine lid. The centre gap clears the high-mounted exhaust cluster.
    deck=Panel(c,'deck')
    def profile(t):
        taper=(2*t-1)**2
        w=.186+.532*t
        p=deck(.248+.064*t-.036*taper,w,.026+.027*sin(pi*t))
        return p,.202-.111*taper,.034-.018*taper,.024-.009*taper
    rows=[]
    for t in seq(c.steps(21,12,7)):
        chord=profile(t)[1]
        w=.186+.532*t
        u=.248+.064*t-.036*(2*t-1)**2
        rows.append([deck(u-chord*q,w,.006) for q in (-.044,.23,.51,.83,1.03)])
    c.m.sheet(rows,vent,Z)
    _blade(c,seq(c.steps(24,13,7)),profile)
    for t in (.156,.846):
        p,chord,rise,thickness=profile(t)
        b=p+V((-.36*chord,0,.36*rise-.24*thickness))
        a=b+V((.016,0,-.087))
        c.m.beam(a,b,.022,.047,carbon,.003)
        if c.middle:
            c.m.cylinder(b-Z*.009,.011,.031,metal,12,Y)


_DETAILS={'F8':_f8,'STO':_sto,'Divo':_divo,'Utopia':_utopia}


def enhance(c):
    """Attach model-specific trim before fit_ends and wrap, with no rig edits."""
    if c.lod==3:
        return
    if c.name=='Panamera':
        _panamera(c)
    elif c.name in _DETAILS:
        for side in (-1,1):
            with c.m.local(scale=(1,side,1)):
                _DETAILS[c.name](c)
