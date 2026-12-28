"""Short retaining panels and open trestles below inclined service plots.

A barrel on a steep hill may have 40 m of headroom at the far corner.
Use the same replaceable panels, shoes and steel ties down to that slope.
"""
from math import pi,sin
from random import Random
from kit import Y,Z,V,civil,shade
from steelwork import i_section,bolt
from bridgeworks import core,grout,lip,iron,black,alloy,mast,algae,mould

galvanized=civil(0,0x7f837d,.477,.648)
shale=(0x776957,0x8e8172,0x807767,0x706653,0x918774,0x5b574f,0x8a8172)

def stone(m):
    # 4 metre wide panel, facing out toward -Y. Overlap mortar beds
    # instead of stamping a paper-thin wall on rough ground.
    m.box((0,.096,-1.068),(4.076,.354,2.224),grout)
    if m.lod==2:
        m.box((0,-.081,-1.095),(4.04,.131,2.216),shade(core,.843))
        return
    r=Random(198)
    courses=(0,.268,.631,.93,1.363,1.577,1.976,2.187)
    for i,(a,b) in enumerate(zip(courses,courses[1:])):
        x=-2.014
        while x<2.:
            u=min(x+r.uniform(.531,1.061),2.01)
            if u+.303>2.: u=2.01
            patina=civil(1,r.choice(shale),.901,tile=r.uniform(1.12,2.23))
            if m.lod:
                m.box(((x+u)*.5,-.104,-(a+b)*.5),(u-x-.017,.108,b-a-.019),patina)
            else:
                chips=[r.uniform(.026,.069) for k in range(8)]
                edge=[(x+chips[0],-b),(u-chips[1],-b),(u,-b+chips[2]),(u,-a-chips[3]),
                      (u-chips[4],-a),(x+chips[5],-a),(x,-a-chips[6]),(x,-b+chips[7])]
                def row(scale,v,err):
                    return [V(((p-(x+u)/2)*scale+(x+u)/2,v+r.uniform(-err,err),
                              (q+(a+b)/2)*scale-(a+b)/2)) for p,q in edge]
                lip_y=-r.uniform(.116,.157)
                rim=row(.948,lip_y,.011)
                front=row(.834,lip_y-.024,.016)
                m.sheet([row(.977,-.065,.004),rim,front],patina,ring=True,smooth=False)
                middle=V(((x+u)/2,lip_y-.038,-(a+b)/2))
                for k in range(8):
                    m.poly([middle,front[k-1],front[k]],shade(patina,r.uniform(.936,1.065)),-Y)
                # Narrow weep slots on the bottom course.
                if i==4 and abs(x)<.745:
                    m.cylinder((x+.146,-.149,-1.498),.059,.173,galvanized,14,Y)
                    m.cylinder((x+.146,-.241,-1.498),.042,.022,black,14,Y)
            x=u
    for x in (-1.97,1.97):
        m.box((x,-.119,-1.07),(.074,.128,2.22),shade(core,.709))
    if m.lod: return
    # Creepers grow out of the joints between the stones. The stems
    # start on a mortar joint and the leaf roots follow the stem.
    for j in range(9):
        x=r.uniform(-1.781,1.781)
        h=r.choice(courses[:4])
        d=r.uniform(.246,1.124)
        path=[(x,-.058,-h)]
        for k in range(16):
            t=k/15
            p=V((x+.185*sin(7*t+j)*t,-.212-.052*t,-h-t*d))
            for s in (-1,1):
                u=V((r.uniform(.036,.102)*s,-r.uniform(.014,.091),-r.uniform(.034,.158)))
                v=V((u.z,0,-u.x))*.36
                q=p+.418*u
                tint=shade(algae,r.uniform(.792,1.239))
                m.poly([p,q+v,p+u,q-v],tint,-Y)
                m.poly([p,q+v,p+u,q-v],tint,Y)
            path.append(p)
        m.tube(path,.012,algae,5,False)

def pile(m):
    # 4 m cast lift. Segment rings avoid stretching a single set of
    # seams and bolt heads over the entire height of a ravine.
    mould(m,0,0,-2.,1.044,1.042,4.061,.166,shade(core,.864),(5,2,1)[m.lod])
    if m.lod==2: return
    mould(m,0,0,-.056,1.083,1.083,.088,.158,shade(grout,1.217),2)
    for i in range(4):
        with m.local(yaw=i*pi*.5):
            m.box((0,-.526,-2.056),(.221,.031,3.91),shade(core,.778))
            if m.lod: continue
            m.box((0,-.528,-.265),(.547,.054,.283),mast,.014)
            m.box((0,-.584,-.27),(.271,.088,.186),iron,.017)
            for s in (-1,1):
                for z in (-.176,-.35):
                    bolt(m,(s*.21,-.557,z),-Y,.022,nut=True)
                for z in (-.832,-2.142,-3.513):
                    m.cylinder((s*.256,-.524,z),.024,.028,grout,8,Y)
                    m.cylinder((s*.256,-.543,z),.012,.022,alloy,7,Y)

def bearing(m):
    # Cast-in footing keyed to the lowest point below its footprint.
    mould(m,0,0,-.168,1.951,1.956,1.153,.142,shade(core,.798),2)
    mould(m,0,0,.454,1.463,1.467,.279,.098,core,2)
    m.box((0,0,.606),(1.242,1.242,.092),iron,.019)
    if m.lod==2: return
    for i in range(4):
        with m.local(yaw=i*pi*.5):
            m.box((0,-.55,.765),(.758,.088,.428),galvanized,.018)
            if not m.lod:
                for j in (-1,0,1):
                    bolt(m,(j*.241,-.597,.881),-Y,.033,nut=True)
                    bolt(m,(j*.241,-.657,.598),Z,.033,nut=True)
            m.box((0,-.915,.374),(1.429,.112,.069),shade(grout,1.334))

def girder(m):
    # Six-metre field module between adjacent bearing seats.
    m.box((0,0,-.279),(6.077,.578,.564),shade(core,.957))
    m.box((0,0,-.569),(6.085,.667,.097),grout)
    if m.lod==2: return
    for x in (-2.717,2.717):
        m.box((x,0,-.452),(.462,.748,.391),mast,.025)
        m.box((x,0,-.646),(.533,.785,.074),iron,.013)
    for side in (-1,1):
        m.box((0,.313*side,-.211),(6.05,.079,.044),lip)
        if m.lod: continue
        for j in range(9):
            m.cylinder(((j-4)*.584,.298*side,-.332),.025,.021,grout,8,Y)
        for x in (-2.717,2.717):
            for k in (-1,1):
                bolt(m,(x+k*.122,side*.377,-.451),side*Y,.031,nut=True)

def brace(m):
    # X bracing across a 6 x 4 m bay. Start and end are recessed into
    # the 1.04 m uprights, even at the non-standard width of the last bay.
    for s in (-1,1):
        a=(-2.694,.073*s,-2.+1.801*s)
        b=(2.694,.073*s,-2.-1.801*s)
        if m.lod==2:
            m.beam(a,b,.102,.173,mast)
            continue
        i_section(m,a,b,.112,.177,.042,.019,mast)
        m.box((0,0,-2.+1.817*s),(5.366,.114,.141),iron)
        for end in (a,b):
            m.box(end,(.433,.174,.44),galvanized,.031)
            if not m.lod:
                for k in (-1,1):
                    for z in (-1,1):
                        for side in (-1,1):
                            bolt(m,V(end)+V((k*.119,side*.097,.123*z)),side*Y,.022,nut=True)
    m.box((0,0,-2.),(.321,.286,.321),iron,.026)
    if not m.lod:
        for s in (-1,1):
            bolt(m,(0,.148*s,-2.),Y*s,.042,nut=True)

UNITS={'CutStone':(stone,3),'ServicePile':(pile,3),'BasePlate':(bearing,3),
       'ServiceBeam':(girder,3),'WindBrace':(brace,3)}
