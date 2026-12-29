"""992.1 GT3 PDK. Distances relative to the midpoint of the wheelbase."""
from loft import Section

PROFILES={'GT3': Section(
    (813,849,893,862,838,819,713,562,481),
    (867,886,894,844,807,794,824,701,478),
    (95,42,0,26,41,31,12,46,124),
    (39,15,4,0,-1,0),58,.29,.672,211,(53,45,57,17))}


def rear(c):
    from coach import X,Y,Z,V,seq,mix,smooth,carbon,trim,cut,piano,ruby,refl,steel,lamp
    from panels import Panel,mesh
    from fascia import plate,outlets
    m=c.m
    p=Panel(c,'tail')
    # Continuous upper valance and two shallow reflector pockets. The
    # centre exhausts sit between the diffuser strakes, under the number.
    rows=[]
    for u in seq(c.steps(54,32,16,10),-1,1):
        rise=.052*smooth((abs(u)-.52)/.28)
        high=.326+rise
        rows.append([p(u,mix(c.ground,high,q),.017+.021*q) for q in seq(c.steps(7,4,3,2))])
    m.sheet(rows,carbon,-X)
    if c.middle:
        m.tube([r[-1] for r in rows],.009,piano,6)
    for sign in (-1,1):
        with m.local(scale=(1,sign,1)):
            pocket=[(.61,.414),(.887,.439),(.947,.519),(.949,.379),(.56,.341)]
            p.well(pocket,.114,cut,trim,h=.006,depth=.01,pivot=(.823,.407))
            p.line([(.618,.388),(.85,.403),(.928,.411)],.013,ruby,.027)
            if c.middle:
                p.line([(.646,.395),(.878,.409)],.003,refl,.038)
                p.line([(.47,.561),(.804,.548),(.995,.576)],.0031,cut,.005)
                for u in (.393,.773):
                    m.cylinder(p(u,.519,.011),.012,.008,trim,12,X)
                    m.cylinder(p(u,.519,.016),.009,.003,c.paint,12,X)
                for y in (.202,.374,.616):
                    base=c.face(-1,y,.243,.052)
                    outline=[(.38,-.116),(.022,-.121),(-.014,-.107),(-.028,.029),
                             (.004,.062),(.146,.085),(.402,.071)]
                    m.sheet([[base+V((x,dy,z)) for x,z in outline] for dy in (-.006,.006)],
                            carbon,ring=True,cap=True,smooth=False)
                if c.near:
                    p.line([(.222,.279),(.48,.295),(.808,.313)],.005,steel,.048)
    plate(c,.458)
    outlets(c)
    if c.near:
        m.sign(p(0,.594,.027),'GT3',.042,piano,.128,-1.570796,True)


def wing(c):
    from coach import V,seq,Y,piano,carbon,steel,cut,lamp
    from aero import airfoil
    from panels import Panel
    m=c.m
    center=V((-2.029,0,1.035))
    airfoil(c,center,.803,.246,.074,.019,c.paint)
    # Vertical intake vanes span the cowl between the window and ducktail.
    deck=Panel(c,'deck')
    deck.patch([(.188,-.564),(.469,-.538),(.575,-.424),
                (.575,.424),(.469,.538),(.188,.564)],cut,.006,.18)
    if c.middle:
        for i in range(-12,13):
            y=i*.0425
            path=[deck(t,y,.016) for t in seq(9,.21,.563-.083*(i/12)**4)]
            m.sheet([[v+V((0,d,h)) for d,h in ((-.009,-.014),(-.006,.006),(.006,.006),(.009,-.014))]
                     for v in path],piano,ring=True,cap=True)
        for y in (-.016,.016):
            deck.line([(.24,y),(.527,y)],.009,lamp,.026)
    lip=[]
    for t in seq(c.steps(44,26,16),-1,1):
        p=deck(.121,.928*t)
        lift=.051*(1-t**4)
        lip.append([p+V((x,0,z)) for x,z in ((.116,-.021),(.056,lift*.41),(-.025,lift),
                                         (-.089,lift+.004),(-.094,lift-.008),(-.052,-.035))])
    m.sheet(lip,c.paint,ring=True,cap=True)
    for s in (-1,1):
        with m.local(scale=(1,s,1)):
            # Reverse-mounted struts wrap over the leading edge of the foil.
            foot=deck(.303,.44,.012)
            b=center+V((.015,foot.y,.005))
            m.box(foot,(.224,.052,.035),piano,.008)
            # Keep both ends seated on the lid and foil at every LOD.
            path=[(foot.x-b.x-.094,foot.z-b.z),(foot.x-b.x+.073,foot.z-b.z),
                  (.172,-.064),(.176,.009),(.14,.045),(.014,.05),(-.011,.009),
                  (.02,.007),(.058,.028),(.121,.023),(.143,-.008),(.137,-.055)]
            m.sheet([[b+V((x,dy,z)) for x,z in path] for dy in (-.012,.012)],
                    carbon,ring=True,cap=True,smooth=False)
            end=center+V((.074,.803,.019))
            contour=[(-.146,.038),(-.121,.064),(.054,.038),(.132,.007),
                     (.118,-.039),(.076,-.086),(-.124,-.042)]
            m.sheet([[end+V((x,dy,z)) for x,z in contour] for dy in (-.009,.008)],
                    piano,ring=True,cap=True,smooth=False)
            if c.near:
                for x,z in ((.154,-.004),(.073,.036),(.023,.035)):
                    m.cylinder(b+V((x,.014,z)),.0065,.008,steel,8,Y)
                for x in (-.083,.068):
                    m.cylinder(end+V((x,.009,.009)),.006,.005,steel,8,Y)
