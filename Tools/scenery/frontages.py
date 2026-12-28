"""Roadside entrances. Metres, +Y into the garden or loading yard.

Only the moving parts have a gap under them. The brick posts, actuator
and pivot legs extend below the threshold, including on a cross slope.
All three distance levels keep the same leading face and clear width.
"""
from math import sin, cos, pi, sqrt
from kit import X, Y, Z, coat, civil, shade
from steelwork import (slab, dark, silver, iron, steel, seam, zinc, orange,
                       wood, upright, white, chalk, bolt)

cedar = civil(-2, 0x957259, .841, tile=1.706)
fir = civil(2, 0x85583b, .786, tile=1.332)
mortar = civil(1, 0x827d76, .926)
block = coat(0xbfb298, .862, slot='Crag', tile=1.49)
bronze = civil(0, 0xb78652, .394, .66)
oxide = civil(3, 0xb63922, .529, .139, tile=1.54)
ochre = civil(3, 0xf2a52c, .479, .263)
signal = civil(3, 0xf44127, .237, .19, .302)
lamp = civil(0, 0xffc281, .22, .125, .595)


def strap(m, x, z, sign, length, tone):
    """Cast hinge, raised strap, pivot cap and two countersunk fasteners."""
    m.box((x-sign*length*.46, -.061, z), (length, .024, .068), tone, .005)
    m.cylinder((x, -.039, z), .034, .184, tone, 8 if m.lod else 16, Z, .003)
    if m.lod:
        return
    for d in (-.087, .087):
        m.cylinder((x, -.039, z+d), .039, .022, silver, 16, Z, .003)
    for d in (.228, .838):
        bolt(m, (x-sign*length*d, -.073, z), -Y, .0106, zinc, button=True)
    m.cylinder((x, -.039, z), .0355, .013, seam, 16)


def catch(m, z, brass=False):
    tone = bronze if brass else zinc
    m.box((0, -.062, z), (.248, .029, .047), tone, .005)
    if m.lod:
        return
    for s in (-1, 1):
        m.box((s*.072, -.076, z), (.034, .032, .083), iron, .005)
        bolt(m, (s*.072, -.092, z), -Y, .008, tone, button=True)
    m.tube([(.014,-.084,z-.042),(.014,-.084,z+.009),(.01,-.084,z+.019),
            (-.011,-.084,z+.018),(-.017,-.084,z+.009),(-.017,-.084,z-.042)],
           .006, silver, 10)
    m.box((-.001,-.086,z-.05),(.048,.026,.053), bronze, .005)
    m.cylinder((-.001,-.101,z-.05), .004, .006, seam, 12, Y)


def masonry(m, sign, elegant):
    x=sign*1.080
    top=1.403 if elegant else 1.284
    m.box((x, .099, (top-.312)/2), (.301, .323, top+.312), mortar)
    m.box((x, .099, .121), (.322, .352, .47), slab, .01)
    m.box((x, .098, top+.019), (.323, .354, .103), block, .014)
    if m.lod<2:
        height=(top-.363)/7
        for i in range(7):
            z=.363+height*(i+.5)
            tint=shade(block, .836+.114*cos(i*9.41+sign))
            m.box((x,.099,z),(.311,.347,height-.007),tint,.006)
        m.box((x,.099,top-.06),(.312,.343,.046),seam,.004)
    if not elegant:
        return
    m.box((x,.092,top+.113),(.144,.144,.094),iron,.012)
    m.box((x,.092,top+.221),(.122,.122,.187),lamp,.007)
    m.box((x,.092,top+.331),(.189,.189,.043),iron,.009)
    if m.lod<2:
        m.lathe((x,.092,top),Z,[(.342,.131),(.399,.049),(.41,.027)],iron,4,True,
                smooth=False,phase=pi*.25)
        for a in (-1,1):
            for b in (-1,1):
                m.box((x+a*.061,.092+b*.061,top+.223),(.014,.014,.198),dark,.003)
        if not m.lod:
            m.lathe((x,.092,top),Z,[(.402,.024),(.429,.03),(.452,.014),(.471,.004)],bronze,12,True)


def garden(m, elegant=False):
    """Forged hotel gate with scrolls or a pair of arched cedar wicket doors."""
    for s in (-1,1):
        masonry(m,s,elegant)
        for z in (.396,1.082):
            m.box((s*.464,.006,z),(.921,.124,.082),iron if elegant else fir,.009)
        if elegant:
            for i in range(7):
                x=s*(.067+i*.129)
                h=1.27+.161*cos(x*3.26)
                m.cylinder((x,.002,(h+.279)/2),.017,h-.279,iron,6 if m.lod else 12,Z)
                if m.lod<2:
                    m.lathe((x,.002,h),Z,[(-.041,.026),(.007,.024),(.035,.044),
                            (.123,.004)],bronze,6,True,smooth=False)
                    m.cylinder((x,.002,.512),.029,.074,bronze,10)
                    if not m.lod:
                        for z in (.502,.534,1.153):
                            m.cylinder((x,.002,z),.032,.012,dark,12,Z,.002)
                        for k in (-1,1):
                            loop=[]
                            for j in range(18):
                                a=j*pi*.089
                                loop.append((x+s*.058*(1.-cos(a)),.002,.742+k*.224*sin(a)))
                            m.tube(loop,.009,iron,7)
            m.tube([(s*(.014+i*.062),.002,1.224+.159*cos((.014+i*.062)*3.26))
                    for i in range(16)], .028, iron, 6 if m.lod else 12)
        else:
            for i in range(8):
                x=s*(i+.5)*.114
                h=1.097+.198*sqrt(max(0.,1.-(x/.941)**2))
                m.box((x,.018,(h+.311)/2),(.108,.083,h-.311),
                      shade(cedar,.865+.126*cos(s*.98+i*37.)),.005)
                if not m.lod:
                    m.box((x,.018,h+.005),(.11,.088,.011),wood,.003)
                    for z in (.396,1.082):
                        bolt(m,(x,-.057,z),-Y,.0067,dark,button=True)
            m.beam((s*.868,.071,.449),(s*.064,.071,1.037),.047,.094,fir,.006)
        if m.lod<2:
            for z in (.396,1.082):
                strap(m,s*.931,z,s,.311,iron)
    if elegant:
        m.box((0,-.028,.846),(.203,.057,.143),iron,.006)
    catch(m,.846 if elegant else 1.078,True)


def pasture(m):
    """Weathered bolted stock gate with a shallow V brace and drop pin."""
    for s in (-1,1):
        x=2.551*s
        m.box((x,.099,.528),(.309,.351,1.721),upright,.017)
        m.box((x,.098,1.41),(.32,.363,.062),zinc,.011)
        m.box((x,.084,.123),(.319,.323,.426),slab,.017)
        for z in (.407,.72,1.061):
            m.box((1.223*s,-.008,z),(2.43,.113,.134),shade(wood,.919+z*.111),.008)
        m.beam((2.348*s,.086,.401),(.113*s,.086,1.075),.067,.124,wood,.007)
        for d in (.082,1.227,2.353):
            m.box((d*s,.063,.763),(.12,.091,.879),cedar,.009)
            if not m.lod:
                for z in (.407,.72,1.061):
                    bolt(m,(d*s,-.065,z),-Y,.014,zinc,nut=True)
        m.box((x,-.081,1.202),(.171,.026,.103),white,.008)
        if m.lod<2:
            for z in (.407,1.061):
                strap(m,2.414*s,z,s,.517,steel)
            m.box((x,-.094,1.202),(.136,.009,.068),signal,.003)
            m.box((x,.09,.316),(.319,.349,.056),steel,.005)
    if m.lod<2:
        m.cylinder((.084,-.048,.603),.021,.832,steel,12)
        for h in (.381,.879):
            m.box((.084,-.061,h),(.077,.042,.04),zinc,.007)
    catch(m,1.063)


def toll(m):
    """Counterweighted barrier with a keyed cabinet and cushioned receiver."""
    m.box((-2.456,.156,.553),(.482,.438,1.471),ochre,.046)
    m.box((-2.455,.154,.144),(.51,.461,.376),dark,.018)
    m.box((-2.456,.156,1.274),(.496,.449,.125),iron,.022)
    m.box((2.589,.045,.393),(.236,.213,1.139),ochre,.019)
    m.box((2.589,.045,.169),(.246,.241,.361),steel,.017)
    m.box((2.589,.045,.851),(.238,.251,.114),dark,.012)
    m.box((0,-.013,.984),(5.398,.104,.178),chalk,.017)
    m.box((.103,-.009,.893),(5.126,.084,.037),dark,.007)
    for j in range(9):
        x=-2.131+j*.559
        m.box((x,-.066,.984),(.31,.009,.168),oxide)
        if not m.lod:
            m.box((x,-.072,.984),(.227,.006,.094),signal,.003)
    m.cylinder((-2.48,-.019,.984),.158,.131,iron,8 if m.lod else 20,Y,.009)
    m.cylinder((-2.48,-.091,.984),.076,.041,zinc,8 if m.lod else 20,Y,.006)
    m.cylinder((-2.456,.149,1.387),.064,.133,orange,9 if m.lod else 18,Z,.016)
    if m.lod==2:
        return
    m.box((-2.456,-.069,.617),(.417,.024,.501),seam,.012)
    m.box((-2.456,-.083,.617),(.389,.017,.461),shade(ochre,.965),.007)
    m.box((-2.452,.148,1.338),(.162,.173,.052),steel,.012)
    for x in (-2.665,2.666):
        m.box((x,-.014,.984),(.052,.117,.186),iron,.004)
    for z in (.474,.565,.686):
        m.box((2.589,-.062,z),(.219,.022,.05),iron,.003)
    for x in (-1.67,0.,1.673):
        m.box((x,-.069,1.016),(.049,.008,.022),white,.002)
    if m.lod:
        return
    m.cylinder((-2.579,-.103,.749),.024,.027,silver,14,Y,.004)
    m.box((-2.579,-.119,.749),(.004,.004,.03),iron)
    for j in range(5):
        m.box((-2.456,-.098,.469+j*.029),(.184,.011,.012),dark,.003)
        m.box((-2.456,-.104,.477+j*.029),(.198,.014,.008),ochre,.003)
    for j in range(8):
        a=j*pi*.25
        bolt(m,(-2.48+.122*cos(a),-.086,.984+.122*sin(a)),-Y,.011,zinc)
    for s in (-1,1):
        for i in (-1,1):
            bolt(m,(-2.455+.212*s,.154+.204*i,.334),Z,.014,zinc,nut=True)
    for z in (.439,.792):
        m.cylinder((-2.245,-.085,z),.016,.113,silver,12,Z,.003)
    m.box((2.589,.115,.948),(.188,.029,.212),iron,.008)


ENTRANCES={
    'GardenGate':(garden,3),
    'LodgeGate':(lambda mesh:garden(mesh,True),3),
    'StockGate':(pasture,3),
    'YardBarrier':(toll,3),
}
