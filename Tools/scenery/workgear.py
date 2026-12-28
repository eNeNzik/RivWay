"""Reusable fittings for road maintenance, forestry and pastures.
All roots are in metres at the supporting surface. Fences span 6 m
and extend below the foot so successive runs can cross a slope."""
from functools import partial
from pathlib import Path
from random import Random
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
import cabins
from kit import X,Y,Z,V,pi,sin,cos,TAU,export_variants,coat,civil,shade
from streets import (iron,flange,wire,strap,zinc,alloy,tin,copper,rubber,
                     cream,amber,lamp,white,dark,yellow,orange,blue,green,
                     red,reflector,glass,sign,letter)
from wayfinding import cedar,timber,cast,sill,oxidised,rust,dust,oxide,screw_circle

husk=civil(-2,0x423127,.823,tile=1.33)
board=civil(2,0x6a5242,.841,tile=1.696)
spruce=civil(-2,0x877452,.795,tile=1.759)
mesh=coat(0xec6c1c,.563,0,.074)
safety=coat(0xc5851c,.47,.326)
plant=coat(0xe19c25,.397,.319)
soles=coat(0x14171c,.738)
ivory=coat(0xc7c2ac,.593)
black=coat(0x222429,.557)
hazard=coat(0xae2f22,.503)
oxideblue=coat(0x425664,.491,.391)
pneumatic=coat(0x212126,.683)
wetglass=coat(0x293d46,.304,.077)
led=coat(0xff991f,.21,.1,1.69)
plastic=coat(0xe6521b,.563)
# Spring screen, horse rail, wire fence, hinged ranch gate.
def panel(m,style):
    screen,rail,barbs,gate=[style==k for k in range(4)]
    width=.079 if screen else .106 if barbs else .204 if gate else .139
    r=Random(78+style)
    for i in ([-3.,3.] if gate else [-3.,0.,3.]):
        h=1.719 if screen else 1.455 if gate else 1.219 if barbs else 1.272
        h+=r.uniform(-.047,.04)
        with m.local((i,0,0)):
            finish=shade(spruce if screen or barbs else cedar,r.uniform(.89,1.115))
            m.box((0,0,(h-.471)*.5),(width,width,h+.471),finish,.027)
            m.box((0,0,h-.002),(width*.902,width*.902,.018),timber,.004)
            if gate:
                m.box((0,0,h),(.231,.232,.047),oxidised,.018)
            if not m.lod and not screen:
                for z in (.46,1.011):
                    for j in (-1,1):
                        m.cylinder((.006*j,-width*.5-.078,z+.041*j),.013,.043,tin,6,Y)
    if screen:
        # Open woven snow netting. Warped and sagging down to the
        # shoulder between ties. Use real holes even in the far model.
        nx,ny=((52,12),(32,8),(18,5))[m.lod]
        def at(u,v):
            drape=sin(TAU*u)**2
            return V((-3.+6.*u,-.054-.068*drape+.027*drape*sin(13.*u+v),
                      .169+1.393*v-.121*drape+.039*drape*sin(v*3.17+u*8.3)))
        for i in range(nx+1):
            a=i/nx
            m.beam(at(a,0),at(a,1),.009 if not m.lod else .015,(.021,.032,.049)[m.lod],mesh)
        for j in range(ny+1):
            v=j/ny
            w=(.033 if j==0 or j==ny else .021)*[1.,1.21,1.6][m.lod]
            for i in range(12):
                m.beam(at(i/12,v),at((i+1)/12,v),.015,w,mesh)
        for x in (-3.,0.,3.):
            for z in (.19,1.519):
                m.box((x,0,z),(.096,.151,.027),wire)
    elif barbs:
        for z in (.338,.629,.965):
            for a in (-1.5,1.5):
                m.tube([(a-1.51,-.062,z),(a,-.067,z-.059),(a+1.51,-.062,z)],
                       (.009,.014,.023)[m.lod],oxidised,(5,4,3)[m.lod])
                if not m.lod:
                    for j in range(7):
                        x=a+(j-3)*.393
                        top=z-.059+.039*abs(x-a)
                        m.beam((x-.031,-.083,top-.034),(x+.027,-.061,top+.034),.009,.014,iron)
                        m.beam((x-.014,-.042,top+.022),(x+.011,-.098,top-.031),.013,.009,rust)
    elif rail:
        for j,z in enumerate((.456,1.032)):
            m.box((0,-.102,z),(5.998,.083,.189),board if j else timber,.012)
            if not m.lod:
                for i in range(17):
                    x=r.uniform(-2.82,2.82)
                    m.box((x,-.144,z+r.uniform(-.064,.066)),
                        (r.uniform(.073,.329),.006,.008),husk,pitch=r.uniform(-.071,.072))
    else:
        for side in (-1,1):
            with m.local(scale=(side,1.,1.)):
                for z in (.173,.443,.718,1.018,1.272):
                    m.cylinder((1.463,0,z),.037,2.719,oxide,(10,7,5)[m.lod],X)
                for x in (.096,1.459,2.827):
                    m.cylinder((x,0,.712),.047,1.173,oxide,8)
                m.beam((.101,.03,1.256),(2.834,.03,.169),.047,.047,oxide)
                for z in (.171,1.213):
                    m.box((2.899,0,z),(.293,.154,.101),iron,.021)
                    m.cylinder((2.829,0,z),.048,.183,flange,8)
                m.box((.096,0,.836),(.108,.098,.173),flange,.014)
                m.cylinder((.12,0,.862),.021,.183,alloy,8,Y)
        m.box((0,-.087,.883),(.464,.051,.066),iron,.01)

def logs(m):
    r=Random(14)
    n=(18,10,6)[m.lod]
    bark=0x423328
    for x in (-2.1,2.1):
        m.box((x,0,-.006),(.402,3.561,.386),husk,.041)
        for s in (-1.,1.):
            m.box((x,1.629*s,.578),(.16,.219,1.472),rust,.046,roll=s*-.126)
    for j in range(4):
        for i in range(6-j):
            y=(i-(5-j)*.5)*.476
            z=.401+j*.406
            h=r.uniform(5.776,6.313)
            dia=r.uniform(.231,.243)
            drift=r.uniform(-.171,.166)
            tone=shade(civil(2,bark,.947,tile=1.03),r.uniform(.76,1.292))
            with m.local((drift,y,z)):
                m.lathe((0,0,0),X,[(-h*.5,dia),(-h*.382,dia*.989),
                      (h*.141,dia*.968),(h*.5,dia*.896)],tone,n,True)
                wood=shade(0xcfa16b,r.uniform(.85,1.121))
                for side in (-1.,1.):
                    radius=dia*(.91 if side<0 else .814)
                    x=side*(h*.5+.002)
                    m.cylinder((x,0,0),radius,.009,wood,n,X)
                    if not m.lod:
                        m.cylinder((x+side*.006,-.003,.005),radius*.689,.009,shade(wood,.811),n,X)
                        for k in range(3):
                            m.torus((x+side*.012,0.,.009),X,radius*(.17+.204*k),.0023,board,14,4)
                        if j==0 or i==0:
                            m.box((x+side*.015,.018,.014),(.009,.182,.028),red,roll=.339)
                if not m.lod:
                    for k in range(10):
                        with m.local(roll=k*2.39996):
                            m.box((r.uniform(-1.461,1.439),0,dia*.963),
                                (r.uniform(.618,2.099),.022,.034),shade(tone,r.uniform(.57,1.39)),pitch=.008)

def jersey(m,stripes):
    # Shape follows a sloped precast barrier. The diagonal paint is
    # projected onto each angled face, including the short battered foot.
    cross=[(-.123,.338),(.161,.346),(.346,.204),(.778,.143),(.837,.093)]
    section=[(-w,z) for z,w in cross]+[(w,z) for z,w in cross[::-1]]
    m.sheet([[(x,y,z) for y,z in section] for x in (1.971,-1.971)],ivory,ring=True,cap=True,smooth=False)
    for side in (-1.,1.):
        with m.local(scale=(1,side,1)):
            for j,((z0,w0),(z1,w1)) in enumerate(zip(cross,cross[1:])):
                if j==3: continue
                for i in range(6):
                    x=-1.894+i*.607
                    def paint(z,w):
                        start=x+.606*z
                        return [(start,-w-.004,z),(start+.277,-w-.004,z)]
                    m.poly(paint(z0,w0)+paint(z1,w1)[::-1],black if stripes else hazard,-Y)
            m.box((1.516,-.162,.773),(.231,.046,.088),iron,.009)
            m.box((1.516,-.188,.774),(.187,.016,.064),reflector,.007)
            if not m.lod:
                for x in (-1.672,.117,1.672):
                    for z,w in ((.145,.337),(.673,.164)):
                        m.cylinder((x,-w,z),.027,.014,sill,9,Y)
                    m.box((x,-.342,.045),(.291,.046,.095),sill,.017)
        m.box((side*1.96,0.,.464),(.052,.232,.28),sill,.024)
        m.cylinder((side*1.988,0.,.502),.062,.022,iron,8,X)
        if m.lod<2:
            m.tube([(side*1.15-.084,0,.793),(side*1.15-.055,0,.91),
                    (side*1.15+.055,0,.91),(side*1.15+.084,0,.793)],.013,oxidised,6)
    m.box((0,0,.841),(3.922,.16,.019),yellow if stripes else ivory)
    # Intermittent tyre rub on the low skirts of the mould.
    if not m.lod:
        r=Random(91+int(stripes))
        for j in range(40):
            x=r.uniform(-1.875,1.875)
            z=r.uniform(.028,.151)
            m.box((x,-.351,z),(r.uniform(.03,.165),.003,.006),sill,pitch=r.uniform(-.124,.139))

def drum(m):
    n=(22,12,7)[m.lod]
    # Interlocking moulded orange traffic channelizer on a black rubber shoe.
    m.cylinder((0,0,.046),.352,.167,soles,8,bevel=.031)
    m.cylinder((0,0,.133),.318,.052,pneumatic,n)
    m.lathe((0,0,0),Z,[(.135,.276),(.207,.267),(.241,.281),(.276,.273),
            (.314,.259),(.879,.216),(.925,.227),(.97,.192)],plastic,n,True)
    for i in range(3):
        z=.294+i*.197
        w=.266-i*.015
        m.lathe((0,0,z),Z,[(0,w),(.113,w-.006)],white if i!=1 else orange,n)
        if not m.lod:
            m.cylinder((0,0,z-.014),w+.002,.018,plastic,n)
    m.box((0,0,.989),(.153,.298,.112),plastic,.039)
    m.box((0,0,1.076),(.106,.129,.091),iron,.021)
    m.cylinder((0,0,1.183),.092,.178,amber,n,bevel=.019)
    m.cylinder((0,0,1.276),.073,.027,iron,n)

def wheel(m,center,rad,width,side,heavy=False):
    n=(30,16,8)[m.lod]
    with m.local(center,scale=(rad,side*width,rad)):
        m.lathe((0,0,0),Y,[(-.484,.659),(-.489,.793),(-.446,.917),(-.344,.991),
                (-.261,1.),(.289,1.),(.381,.982),(.469,.897),(.497,.748),(.462,.604)],rubber,n,True)
        m.lathe((0,0,0),Y,[(.38,.59),(.509,.637),(.514,.522),(.425,.451),
                (.419,.314),(.509,.205)],tin if heavy else zinc,n,True)
        m.cylinder((0,.51,0),.209,.112,flange,n,Y)
        if not m.lod:
            for j in range(10 if heavy else 6):
                t=TAU*j/(10 if heavy else 6)
                m.cylinder((.289*cos(t),.49,.289*sin(t)),.038,.137,alloy,6,Y)
                m.cylinder((.414*cos(t+.211),.438,.414*sin(t+.211)),.05,.023,iron,7,Y)
            for j in range(n):
                for signum in (-1.,1.):
                    with m.local(pitch=(j+signum*.183)*TAU/n):
                        m.box((0,.179*signum,.993),(.085,.339,.03),soles,yaw=.224*signum)
            for r,y in ((.619,.509),(.766,.497),(.813,.497)):
                m.torus((0,y,0),Y,r,.017,alloy if r<.7 else soles,n,5)

def trailer(m,flood):
    # Solar-powered flashing arrow / towable generator and telescoping lights.
    m.box((0,0,.446),(2.61,1.31,.239),iron,.042)
    m.box((0,0,.558),(2.58,1.287,.071),flange,.021)
    for a in (-1.,1.):
        m.beam((1.067,a*.575,.45),(2.52,0,.45),.105,.156,flange)
        wheel(m,(-.339,a*.767,.346),.347,.231,a)
        m.box((-.346,a*.76,.742),(.738,.297,.073),safety,.032)
        for b in (-1,1):
            m.box((-.346+.422*b,a*.76,.633),(.269,.294,.071),safety,pitch=b*.891)
            x,y=a*1.074,b*.716
            m.box((x,y,.317),(.097,.108,.777),flange)
            m.box((x,y,.018),(.252,.214,.128),soles,.024)
            m.box((x,y,.523),(.196,.184,.186),iron,.017)
            m.box((x,y,.734),(.037,.228,.039),zinc)
        m.box((-1.338,a*.511,.494),(.058,.178,.116),red,.036)
    m.cylinder((-.339,0,.344),.086,1.51,flange,9,Y)
    m.torus((2.561,0,.441),Z,.114,.039,iron,12,5)
    m.box((.267,0,.917),(1.479,1.202,.691),plant,.061)
    for face in (-1.,1.):
        m.box((.267,face*.606,.918),(1.261,.021,.565),safety,.017)
        m.box((.267,face*.618,.916),(1.207,.021,.513),plant,.012)
        m.box((.543,face*.633,.919),(.537,.033,.411),black,.012)
        if m.lod<2:
            for i in range(8):
                m.box((.543,face*.651,.755+.047*i),(.536,.053,.019),tin,roll=face*.33)
            m.box((-.231,face*.658,.974),(.124,.054,.081),rubber,.014)
    if flood:
        for j in range(3):
            m.cylinder((-.914,0,1.638+2.134*j),.108-.021*j,2.479,tin if j==0 else zinc,10)
            m.cylinder((-.914,0,2.739+2.134*j),.123-.017*j,.113,strap,8)
        m.box((-.914,0,7.059),(.119,2.172,.131),flange)
        for j in (-3,-1,1,3):
            with m.local((-.914,j*.284,7.204),yaw=j*.193,pitch=-.739):
                m.box((0,0,0),(.288,.542,.429),iron,.064)
                m.box((-.139,0,0),(.081,.49,.386),zinc,.046)
                m.box((-.179,0,0),(.036,.447,.347),lamp,.03)
                if not m.lod:
                    for i in range(4):
                        m.box((.143,.096*(i-1.5),0),(.087,.031,.301),strap)
        if m.lod<2:
            m.tube([(-.782,0,7.06),(-.701,.031,5.26),(-.858,.288,3.261),
                     (-.651,.36,1.06),(-.341,.24,.77)],.024,wire)
        return
    m.box((-.926,0,1.671),(.156,.151,2.432),zinc)
    m.box((-.917,0,2.361),(.213,2.288,1.259),safety,.064)
    m.box((-1.04,0,2.366),(.093,2.174,1.149),soles,.042)
    for i in range(-4,5):
        for j in range(-2,3):
            on=(j==0 or abs(j)==i+4)
            pos=(-1.094,i*.213,2.369+j*.213)
            if m.lod<2:
                m.cylinder(pos,.081,.033,pneumatic,10,X)
            if on:
                m.cylinder((-1.123,pos[1],pos[2]),.059,.035,led,(14,9,6)[m.lod],X)
    with m.local((-.792,0,3.211),pitch=.281):
        m.box((0,0,0),(.761,1.529,.079),alloy,.032)
        for i in range(3):
            for j in range(7):
                m.box(((i-1)*.229,(j-3)*.209,.047),(.218,.2,.022),oxideblue)

ASSETS=dict(
    SnowMesh=(partial(panel,style=0),3),PaddockFence=(partial(panel,style=1),3),
    RangeWire=(partial(panel,style=2),3),OrchardGate=(partial(panel,style=3),3),
    LogDeck=(logs,3),WorkStrip=(partial(jersey,stripes=False),3),
    HazardStrip=(partial(jersey,stripes=True),3),RoadDrum=(drum,3),
    ArrowTrailer=(partial(trailer,flood=False),3),LightTower=(partial(trailer,flood=True),3))


def cab_outline(m,x0,x1,r,z=0.):
    # A rolled leading edge and a narrower radius behind the doors.
    count=(6,3,1)[m.lod]
    rf=min(.267,.28*r)
    rb=.114
    return [(x+radius*cos(t),y+radius*sin(t),z)
            for x,y,radius,k in ((x1-rf,r-rf,rf,0),(x0+rb,r-rb,rb,1),
                                 (x0+rb,-r+rb,rb,2),(x1-rf,-r+rf,rf,3))
            for t in [pi*.5*(k+i/count) for i in range(count+1)]]

def lighthouse(m,p,r):
    # Amber warning light on a rubber shoe, separate stepped Fresnel rings.
    n=(20,10,8)[m.lod]
    with m.local(p):
        m.lathe((0,0,0),Z,[(0,r*1.17),(.053,r*1.16),(.068,r*.96),(.093,r*.94)],black,n,True)
        m.lathe((0,0,0),Z,[(.085,r),(.24,r*.91),(.263,r*.66),(.272,r*.16)],amber,n,True)
        if not m.lod:
            for z in (.095,.117,.14,.163,.186,.209):
                m.cylinder((0,0,z),r*(1.082-z*.52),.009,safety,n)

def glazed_cab(m,length,width,h,caption,panes=False):
    # Continuous curved windshield with a swept brow. The operator's pod
    # has forward-raked glass and an overhead skylight for viewing the load.
    pod=width<2.
    a=length*.5
    half=width*.5
    lo=.253 if pod else .457
    hi=h-.164
    shift=.159 if pod else -.174
    def ring(z,offset=0.,nose=0.,inset=0.):
        return cab_outline(m,-a+offset*.2+inset,a+offset+nose-inset,half-inset,z)
    if panes:
        # Two pieces of automotive glass with compound corners and a
        # different tint over the doors. Local rings match the steelwork.
        k=(6,3,1)[m.lod]+1
        def profile(t):
            row=ring(lo+.003+(hi-lo+.02)*t,shift*t)
            return row[-k:]+row[:k]
        m.sheet([profile(0.),profile(.33),profile(.7),profile(1.)],cabins.front,smooth=True)
        for signum in (-1.,1.):
            def side_pane(t):
                z=lo+.003+(hi-lo+.02)*t
                return [(a+shift*t-min(.267,half*.28),signum*half,z),
                        (-a+.137+.2*shift*t,signum*half,z)]
            m.sheet([side_pane(0.),side_pane(1.)],cabins.smoke,Y*signum)
        if pod:
            m.box((.089,0,h+.066),(1.043,width-.251,.022),cabins.smoke)
        return
    cabins.cabin(m,length,width,h,pod)
    # Painted sill, stepped rubber seal, laminated window, frame and roof.
    m.sheet([ring(.012,inset=.07),ring(.069),ring(lo-.061),ring(lo-.013,inset=.026)],
            lambda i,j:(black,plant,safety)[i],ring=True,smooth=True,cap=True)
    m.sheet([ring(lo-.028,inset=.022),ring(lo+.018)],soles,ring=True,smooth=True,cap=True)
    m.sheet([ring(hi-.011,shift),ring(hi+.034,shift,.017)],soles,ring=True,smooth=True,cap=True)
    m.box((-a+.047+shift*.101,0,(lo+hi)*.5),(.111,width-.126,hi-lo+.029),safety,
          pitch=shift*.2/(hi-lo))
    m.box((-a-.026+shift*.106,0,(lo+hi)*.5),(.056,width*.675,hi-lo-.196),black,
          pitch=shift*.2/(hi-lo))
    if not m.lod:
        for i in range(6):
            m.box((-a-.074+shift*.128,0,lo+.257+.122*i),(.102,width*.631,.059),iron,pitch=-.286)
    for t in (.004,1.):
        border=ring(lo+t*(hi-lo),shift*t,inset=-.006)
        m.tube(border+border[:1],.026,rubber,7)
    m.sheet([ring(hi+.013,shift,.031,-.031),ring(h-.067,shift,.136,-.041),
             ring(h+.022,shift,.061,.023),ring(h+.044,shift,-.037,.079)],
            lambda i,j:(black,plant,safety)[i],ring=True,smooth=True,cap=True)
    if pod:
        m.box((.089,0,h+.046),(1.14,width-.194,.04),soles,.018)
        m.box((.089,0,h+.063),(1.043,width-.251,.015),wetglass)
        for k in range(6):
            m.box((-.396+.191*k,0,h+.116),(.031,width-.172,.048),tin)
    else:
        m.beam((a+.031,0,lo+.022),(a+shift+.035,0,hi-.011),.035,.038,iron)
        m.box((a+shift+.102,0,h-.083),(.078,width*.601,.112),black,.022)
        for k in range(-2,3):
            m.box((a+shift+.146,.263*k,h-.073),(.031,.142,.038),amber,.008)
        m.box((a+.013,0,.247),(.049,width*.69,.174),iron,.032)
        for k in range(3):
            m.box((a+.048,0,.195+.056*k),(.033,width*.67,.016),flange)
    # Door pillars return into the rolled corners. Put the latch, step rail
    # and mirror tubes on the outside, away from the opening.
    for side in (-1.,1.):
        with m.local(scale=(1,side,1)):
            x0,x1=-a+.171,a-min(.271,half*.28)
            for x in (x0,x1,.137-a*.294):
                u=shift if x==x1 else shift*.2
                m.beam((x,half+.006,lo-.032),(x+u,half+.006,hi+.033),.074,.087,
                       plant if x==x0 else iron,.018)
            m.box((-.021,half,lo*.513),(length-.34,.044,lo*.867),black,.019)
            m.box((-.021,half+.023,lo*.514),(length-.374,.041,lo*.792),safety,.024)
            m.box((x0+.157,half+.067,lo*.616),(.179,.071,.064),iron,.011)
            m.box((x0+.155,half+.114,lo*.643),(.143,.024,.023),alloy,.01)
            m.tube([(x0-.034,half+.01,lo+.099),(x0+.008,half+.099,lo+.141),
                    (x0+shift*.18,half+.109,hi-.199),(x0+shift*.184,half,hi-.129)],.022,zinc,7)
            if m.lod<2:
                m.tube([(a+shift-.274,half,h-.139),(a+shift-.19,half+.197,h-.139),
                        (a+.131,half+.28,h-.238),(a+.138,half+.296,h-.848)],.018,strap,7)
                m.box((a+.133,half+.296,h-.579),(.141,.241,.448),black,.062)
                m.box((a+.059,half+.296,h-.579),(.017,.175,.394),flange,.011)
                m.box((a+.133,half+.296,h-.916),(.12,.22,.201),black,.051)
                m.box((a+.072,half+.296,h-.917),(.021,.176,.166),tin,.012)
                if not pod or side==1:
                    y=0. if pod else half*.41
                    y0=y+.267
                    slope=shift/(hi-lo)
                    def blade(z,y):
                        return (a+.048+(z-lo)*slope,y,z)
                    m.cylinder(blade(lo+.045,y0),.034,.064,black,8,X)
                    m.beam(blade(lo+.07,y0),blade(lo+.42,y-.28),.024,.026,strap)
                    m.beam(blade(lo+.145,y-.471),blade(lo+.777,y+.035),.031,.028,rubber)
    if not m.lod:
        for y in (-.296,.296):
            m.cylinder((-.579,y,h+.071),.079,.134,tin,12)
        m.tube([(-.579,-.296,h+.115),(-.579,-.282,h+.207),
                (-.579,.291,h+.207),(-.579,.296,h+.117)],.026,alloy)
        if not pod:
            m.tube([(-.488,-.638,h+.011),(-.611,-.648,h+.815)],.014,iron,6)
    if caption:
        letter(m,.161,caption,.121,dark,width*.591,depth=-a-.012)


def truck_detail(m):
    # Axle saddles, guards and access tread plates below the revolving deck.
    high=not m.lod
    for side in (-1.,1.):
        with m.local(scale=(1,side,1)):
            for x in (-3.891,-2.447,2.413,3.825):
                profile=[(.731*cos(.176+j*pi*.88/16),.731*sin(.176+j*pi*.88/16))
                         for j in range(17)]
                if high:
                    ring=[(x+dx, .621+dz) for dx,dz in profile]
                    inner=[(x+dx*.929,.621+dz*.929) for dx,dz in profile[::-1]]
                    m.sheet([[(xx,y,zz) for xx,zz in ring+inner] for y in (1.036,1.468)],
                            strap,ring=True,cap=True)
                    m.tube([(x+dx,1.464,.621+dz) for dx,dz in profile],.022,safety,7)
                m.box((x-.677,1.216,.631),(.052,.533,.911),rubber,.014)
                m.box((x-.705,1.216,.363),(.024,.489,.088),ivory,.006)
                if high:
                    for j in (-1.,0.,1.):
                        m.cylinder((x-.717,1.226+j*.17,.974),.023,.026,alloy,6,X)
            for a in (-1.,1.):
                # High visibility jacks, controls, leg safety catches and hoses.
                x=5.164*a
                m.cylinder((x,3.479,1.953),.246,.055,iron,16,bevel=.009)
                m.cylinder((x,3.479,2.044),.131,.169,safety,14,bevel=.031)
                m.cylinder((x,3.479,.354),.239,.094,alloy,16)
                m.cylinder((x,3.479,.618),.21,.096,iron,16)
                m.box((x,2.113,1.368),(.201,.721,.092),black,.019)
                m.tube([(x-.11,1.424,1.553),(x-.11,1.681,1.478),(x-.09,2.915,1.492),
                        (x,3.132,1.578),(x,3.366,1.993)],.031,wire,7)
                if high:
                    screw_circle(m,(x,3.479,1.997),Z,8,.206,.028)
                    screw_circle(m,(x,3.479,.272),Z,12,.369,.038)
                    m.tube([(x+.09,1.417,1.552),(x+.119,2.91,1.472),
                            (x+.18,3.247,1.272),(x+.203,3.444,.811)],.023,wire,7)
                    for j in range(8):
                        m.box((x+a*.286,1.683+j*.19,1.151),(.016,.096,.443),
                              white if j%2 else hazard,roll=-.259)
                    m.box((x+a*.282,2.828,1.17),(.037,.591,.241),red,.012)
                    for j in range(3):
                        m.box((x+a*.308,2.629+j*.189,1.174),(.019,.091,.227),white,roll=-.392)
            m.box((0.,1.197,.894),(3.091,.51,.826),strap,.081)
            for door in (-1.18,.992):
                m.box((door,1.462,.892),(.725,.096,.764),plant,.031)
                m.box((door,1.524,1.071),(.182,.066,.147),black,.016)
                m.box((door,1.57,1.079),(.126,.027,.023),alloy)
            for z in (.493,.805,1.117,1.439):
                m.box((-.176,1.548,z),(.994,.308,.059),flange,.013)
                if high:
                    for k in range(14):
                        m.box((-.618+.068*k,1.619,z+.03),(.025,.133,.009),iron)
            for x in (-.668,.317):
                m.box((x,1.604,.952),(.068,.169,1.114),safety,.021)
                m.tube([(x,1.386,1.436),(x,1.667,1.559),(x+.141,1.658,2.393),
                        (x+.146,1.341,2.461)],.028,alloy)
            for x in (-4.089,-3.416,-2.709,-1.908,1.884,2.689,3.415,4.098):
                m.box((x,1.41,1.471),(.174,.068,.103),strap,.018)
                m.box((x,1.451,1.474),(.137,.028,.067),amber,.012)
            # Side rails on tread plates and an access ladder to the winch.
            m.box((-3.063,1.441,2.494),(3.686,.57,.157),tin,.033)
            for i in range(5):
                m.cylinder((-4.709+.842*i,1.691,2.964),.027,1.026,safety,8)
            for h in (2.906,3.447):
                m.tube([(-4.81,1.691,h-.118),(-4.727,1.691,h),(-1.347,1.691,h),
                        (-1.271,1.691,h-.117)],.026,safety,8)
            if high:
                for k in range(42):
                    m.box((-4.846+.086*k,1.498,2.576),(.026,.447,.021),iron)
                for x in (-4.41,-3.708):
                    m.tube([(x,1.314,1.613),(x,1.749,1.649),(x,1.749,3.42),
                            (x,1.606,3.521),(x,1.304,3.523)],.026,zinc,7)
                for k in range(3):
                    m.cylinder((-4.066,1.757,1.852+k*.29),.031,.738,tin,9,X)
            # Hinged doors and vented power pack below the counterweight.
            for x in (-3.758,-2.917):
                m.box((x,1.305,3.008),(.776,.062,.519),plant,.032)
                m.box((x,1.349,3.104),(.116,.038,.047),iron)
            for a in (-1.,1.):
                for j in range(4):
                    m.cylinder((a*5.945,.782+j*.133,1.222),.035,.022,lamp if a>0 else red,8,X)
            m.box((5.879,1.07,1.529),(.053,.599,.139),black,.023)
            m.box((5.913,1.07,1.529),(.033,.48,.079),lamp,.015)
    # Recessed radiator and bolted towing eyes, with a legible plate.
    m.box((5.839,0,1.101),(.173,1.247,.628),black,.077)
    for i in range(6):
        m.box((5.942,0,.917+i*.079),(.08,1.114,.033),flange,.011)
    for s in (-1.,1.):
        m.torus((5.867,.867*s,.81),Y,.093,.031,hazard,13,6)
    with m.local((6.008,0,1.36),yaw=pi):
        m.box((0,0,0),(.054,.596,.157),ivory,.009)
        letter(m,0,'RW 406',.091,black,.517,depth=-.039)
    for j in range(2):
        x=-3.846+.221*j
        m.lathe((x,.769,3.363),Z,[(0,.111),(.114,.164),(.644,.164),(.739,.079),
                (1.381,.078),(1.4,.103),(1.414,.051),(1.148,.051)],iron,16)
        for z in (3.556,3.891):
            m.cylinder((x,.769,z),.171,.033,flange,12)
    if high:
        # Grooved winch, rotating ring teeth, slewing valves and oil lines.
        for j in range(20):
            m.torus((-3.917,-.31+.051*j,4.583),Y,.422,.022,wire,18,5)
        for s in (-1.,1.):
            m.cylinder((-3.917,.183+s*.581,4.583),.467,.07,safety,24,Y)
            m.cylinder((-3.917,.183+s*.631,4.583),.267,.073,iron,22,Y)
            screw_circle(m,(-3.917,.183+s*.68,4.583),Y*s,8,.217,.041)
            screw_circle(m,(-2.927,.151+s*1.326,4.439),Y*s,10,.269,.047)
        for j in range(84):
            with m.local((-.717,0,1.929),yaw=TAU*j/84):
                m.box((1.289,0,0),(.073,.055,.11),flange)
        for i in range(5):
            y=.941+i*.097
            m.tube([(-1.964,y,2.998),(-.439,y,3.459),(-.109,y,3.468),
                    (.191,y,3.21),(.264,y,2.592)],.031,wire,7)
            m.cylinder((-.334,y,3.461),.049,.117,alloy,8,X)

def cab_panes(m):
    with m.local((4.759,0,1.721)):
        glazed_cab(m,1.981,2.684,1.693,'',True)
    with m.local((1.219,-.671,2.63)):
        glazed_cab(m,1.769,1.336,1.917,'',True)

def lift(m):
    """Four axle, road-going telescopic crane on four outriggers.
    The 26 m boom works along the road. Its reeving and unloaded hook
    stay off the traffic side, including when the whole vehicle turns."""
    n=(24,14,8)[m.lod]
    for x in (-3.891,-2.447,2.413,3.825):
        m.cylinder((x,0,.622),.179,2.583,iron,12,Y)
        m.cylinder((x,0,.622),.329,.486,strap,n,Y,bevel=.09)
        for side in (-1.,1.):
            wheel(m,(x,1.22*side,.621),.613,.477,side,True)
            m.box((x,1.216*side,1.279),(1.361,.546,.094),safety,.039)
    m.box((-.067,0,1.039),(11.687,1.975,.819),strap,.166)
    m.box((-.111,0,1.481),(11.799,2.803,.307),plant,.092)
    m.box((-.181,0,1.668),(11.646,2.821,.091),flange,.038)
    for side in (-1.,1.):
        for a in (-1.,1.):
            m.box((5.164*a,side*1.781,1.162),(.56,3.597,.462),iron,.033)
            m.box((5.164*a,side*2.811,1.116),(.376,1.667,.341),safety,.026)
            m.cylinder((5.164*a,side*3.479,.907),.178,1.789,tin,n)
            m.cylinder((5.164*a,side*3.479,1.346),.244,1.215,plant,n,bevel=.032)
            m.cylinder((5.164*a,side*3.479,.094),.447,.303,strap,n)
            m.box((5.164*a,side*3.479,-.046),(1.114,1.114,.286),board,.026)
            for j in range(4):
                m.box((5.164*a,side*3.479,1.217+.17*j),(.492,.479,.076),black)
            m.box((5.764*a,side*.984,1.116),(.211,.68,.355),black,.076)
            for k in (0,1):
                m.cylinder((5.874*a,side*(.864+.238*k),1.124),.092,.11,
                           cream if a==1 else red,n,X,bevel=.017)
        for i in range(5):
            m.box((-.479+(.266*i),side*1.389,.791+.101*i),(.091,.099,.642),
                  black,pitch=.531)
    with m.local((4.759,0,1.721)):
        glazed_cab(m,1.981,2.684,1.693,'R-470')
        m.sign((0,-1.405,.22),'RIVWAY',.118,dark,1.08,bold=True)
        for side in (-1.,1.):
            lighthouse(m,(.299,.919*side,1.722),.114)
    m.cylinder((-.717,0,1.859),1.288,.314,iron,n)
    m.cylinder((-.717,0,2.121),1.31,.27,safety,n)
    screw_circle(m,(-.717,0,2.267),Z,21,1.181,.066)
    m.box((-1.436,0,2.419),(6.681,2.601,.357),black,.081)
    with m.local((1.219,-.671,2.63)):
        glazed_cab(m,1.769,1.336,1.917,'MOBILE')
        lighthouse(m,(-.699,-.36,1.947),.097)
    m.box((-2.172,0,2.973),(4.778,2.421,.835),plant,.131)
    for side in (-1.,1.):
        m.box((-2.631,side*1.238,3.017),(2.941,.093,.597),safety,.046)
        m.box((-1.783,side*1.313,3.021),(.961,.078,.451),soles,.032)
        if m.lod<2:
            for i in range(13):
                m.box((-2.193+.067*i,side*1.361,3.014),(.026,.039,.407),flange,pitch=.12)
    for j in range(4):
        m.box((-4.321,0,3.597+.271*j),(1.316,2.901,.266),safety if j%2 else plant,.079)
        m.box((-4.951,0,3.597+.271*j),(.081,2.631,.135),black)
    for y in (-.807,1.081):
        m.beam((-3.484,y,2.573),(-2.924,y,4.518),.294,.618,plant,.081)
        m.beam((-1.217,y,2.797),(-2.917,y,4.462),.31,.493,safety)
    m.cylinder((-2.927,.151,4.439),.346,2.628,flange,n,Y,bevel=.037)
    m.cylinder((-3.917,.183,4.583),.412,1.177,strap,n,Y)
    m.cylinder((-3.917,.183,4.583),.364,1.289,safety,n,Y)
    if m.lod<2:
        truck_detail(m)
    # Piston attachment and lifting axis share actual hinge coordinates.
    pivot=V((-2.927,.151,4.439))
    angle=1.046
    axis=V((cos(angle),0,sin(angle)))
    down=V((sin(angle),0,-cos(angle)))
    a=V((.04,.208,3.178))
    b=pivot+axis*7.936+down*.621
    span=(b-a).length
    m.cylinder(a.lerp(b,.36),.253,.77*span,safety,n,b-a)
    m.cylinder(a.lerp(b,.876),.159,.291*span,alloy,n,b-a)
    m.cylinder(b,.203,1.21,strap,n,Y)
    if m.lod<2:
        for t in (.05,.094,.59,.68,.746):
            m.cylinder(a.lerp(b,t),.281,.093,iron if t<.68 else alloy,n,b-a)
        for s in (-1.,1.):
            m.tube([(-1.728,.63+s*.08,3.17),(.032,.763+s*.145,3.314),
                    a.lerp(b,.158)+Y*(s*.326),a.lerp(b,.65)+Y*(s*.295),
                    a.lerp(b,.695)+Y*(s*.241)],.029,wire,8)
    with m.local(pivot,pitch=-angle):
        for i in range(4):
            d=1.464-i*.194
            x0=i*6.185
            m.box((x0+3.463,0,0),(7.53,d*.79,d),plant if i==0 else safety,.093)
            m.box((x0+7.039,0,0),(.483,d*.829,d+.157),black,.033)
            if m.lod<2:
                for side in (-1.,1.):
                    m.box((x0+3.631,side*d*.387,0),(6.41,.052,d*.487),
                          plant if i%2 else safety,.027)
                    m.box((x0+6.874,side*d*.437,.027),(.328,.035,.188),red)
                    if not m.lod:
                        for z in (.387*d,-.387*d):
                            m.box((x0+3.59,side*d*.394,z),(6.317,.044,.051),safety,.013)
                        for x in (.572,6.971):
                            m.box((x0+x,side*d*.426,-.415*d),(.24,.067,.173),iron,.017)
                            for v in (-.08,.08):
                                m.cylinder((x0+x+v,side*d*.468,-.414*d),.029,.049,zinc,6,Y)
            if m.lod<2:
                m.cylinder((x0+6.957,0,d*.528),.069,d*.736,tin,10,Y)
                for k in range(3):
                    m.box((x0+6.85+.104*k,0,-d*.557),(.068,d*.813,.03),hazard)
        m.sign((3.789,-.607,.024),'RIVWAY   LIFT',.431,dark,5.32,bold=True)
        m.box((25.852,0,0),(.863,.834,1.402),plant,.093)
        for y in (-.33,.33):
            m.cylinder((26.329,y,0),.483,.243,iron,n,Y)
            m.cylinder((26.329,y,0),.36,.276,plant,n,Y)
        m.cylinder((26.329,0,0),.119,1.064,alloy,n,Y)
    head=pivot+axis*26.329
    for y in (-.249,.249):
        m.beam((-3.924,.151+y,4.948),head-down*.527+Y*y,.048,.048,strap)
        m.cylinder(head+V((.351,y,-3.93)),.033,7.951,wire,7)
    with m.local(head+V((.351,0,-7.959))):
        m.box((0,0,0),(.346,.785,.596),plant,.068)
        m.box((0,0,0),(.358,.792,.166),black)
        m.tube([(0,0,-.234),(0,0,-.443),(.134,0,-.534),(.17,0,-.819),
                (.036,0,-.946),(-.147,0,-.93),(-.261,0,-.694)],.067,iron,8)


def stores(m,culvert):
    # Packs of hollow culverts or precast I beams. Dunnage separates
    # each tier. The inside of each tube is visible at both ends.
    n=(28,14,9)[m.lod]
    for i in range(3):
        z=.067+i*(1.037 if culvert else .939)
        for x in (-2.746,2.746):
            m.box((x,0,z),(.269,3.932,.181),husk,.019)
        if culvert:
            for k in range(4-i):
                y=(k-(3-i)*.5)*.932
                with m.local((.111*cos(i+2*k),y,z+.532)):
                    profile=[(-3.564,.322),(-3.564,.423),(-3.514,.451),(-3.224,.451),
                             (-3.107,.404),(3.291,.404),(3.307,.375),(3.544,.375),
                             (3.556,.293)]
                    m.lathe((0,0,0),X,profile,cast,n)
                    m.lathe((0,0,0),X,[(3.556,.293),(-3.564,.322)],sill,n)
                    m.lathe((0,0,0),X,[(-3.478,.454),(-3.391,.454)],oxide,n)
                    if m.lod<2:
                        for x in (-2.746,2.746):
                            for side in (-1.,1.):
                                m.box((x,.338*side,-.336),(.244,.193,.194),board,roll=side*.61)
        else:
            for k in range(4):
                y=(k-1.5)*.887
                with m.local((.071*cos(1.4*i+k),y,z+.092)):
                    # Straight-webbed girders with an overhanging top flange.
                    section=[(-.341,0),(-.357,.117),(-.099,.266),(-.099,.461),
                             (-.397,.604),(-.421,.749),(.421,.749),(.397,.604),
                             (.099,.461),(.099,.266),(.357,.117),(.341,0)]
                    m.sheet([[(x,p,q) for p,q in section] for x in (4.45,-4.45)],
                            cast,smooth=False,ring=True,cap=True)
                    if m.lod<2:
                        for side in (-1.,1.):
                            for q in (-.248,.248):
                                m.cylinder((side*4.466,q,.088),.035,.05,rust,8,X)
                            m.box((4.453*side,0,.631),(.028,.229,.093),
                                hazard if not i else oxide)
                        for x in (-3.176,-1.921,1.916,3.176):
                            m.tube([(x-.07,0,.716),(x-.066,0,.846),(x+.066,0,.846),
                                    (x+.07,0,.716)],.013,oxidised,7)
    if culvert:
        for x in (-2.45,2.45):
            for side in (-1.,1.):
                m.beam((x,side*1.899,.087),(x,side*.804,2.976),.056,.016,safety)
            m.box((x,0,2.977),(.061,1.63,.02),safety)


def cabin(m):
    # Transportable site office with shutters, conduit and access steps.
    m.box((0,0,1.59),(6.422,2.714,2.885),oxideblue,.046)
    frame=shade(oxideblue,1.152)
    for x in (-2.916,-.079,2.913):
        m.box((x,0,-.03),(.561,2.519,.773),cast,.022)
    for x in (-3.147,3.147):
        for y in (-1.313,1.313):
            m.box((x,y,1.561),(.196,.187,2.913),flange,.026)
            for z in (.208,2.981):
                m.box((x,y,z),(.296,.267,.156),tin,.012)
    for side in (-1.,1.):
        with m.local(scale=(1,side,1)):
            for z in (.211,2.94):
                m.box((0,-1.391,z),(6.517,.142,.196),tin,.015)
            if not m.lod:
                for i in range(-18,19):
                    m.box((i*.166,-1.366,1.523),(.057,.054,2.597),frame,.012)
            for x in (-2.239,-.49):
                m.box((x,-1.431,1.842),(1.347,.16,1.17),ivory,.037)
                m.box((x,-1.519,1.839),(1.214,.053,1.047),wetglass,.014)
                m.box((x,-1.561,1.86),(.051,.061,1.112),ivory)
                m.box((x,-1.559,1.264),(1.454,.289,.053),zinc)
                if m.lod<2:
                    for j in range(7):
                        m.box((x,-1.588,1.576+j*.116),(1.327,.073,.021),flange)
                    m.box((x,-1.573,2.486),(1.399,.277,.128),black)
            m.box((1.86,-1.409,1.428),(1.198,.13,2.275),zinc,.023)
            m.box((1.86,-1.483,1.421),(1.091,.128,2.156),oxideblue,.031)
            m.box((1.86,-1.568,1.876),(.721,.113,.756),wetglass,.022)
            m.box((1.477,-1.603,1.303),(.21,.08,.048),alloy,.014)
            m.box((1.86,-1.623,2.713),(1.527,.495,.101),iron,.021)
            m.box((1.86,-1.652,2.649),(.817,.109,.044),cream)
            for d in range(2):
                m.box((1.861,-1.714-.283*d,.052-.078*d),(1.343,.326,.537-.169*d),cast,.021)
            if not m.lod:
                m.tube([(.736,-1.44,.21),(.736,-1.44,2.736),(1.524,-1.44,2.736)],.026,zinc)
                m.box((.739,-1.509,1.48),(.37,.262,.639),tin,.026)
                # Breaker box, emergency cut-off, hinges and safety notices.
                m.box((.739,-1.646,1.481),(.329,.037,.567),zinc,.011)
                m.box((.743,-1.677,1.516),(.224,.052,.268),yellow,.022)
                m.cylinder((.743,-1.725,1.516),.075,.084,red,13,Y,bevel=.014)
                m.box((.739,-1.438,2.138),(.424,.079,.454),ivory,.021)
                m.box((.739,-1.492,2.316),(.394,.043,.081),hazard)
                m.sign((.74,-1.525,2.31),'DANGER',.049,white,.353,bold=True)
                m.sign((.74,-1.503,2.185),'HIGH',.068,dark,.341,bold=True)
                m.sign((.74,-1.503,2.077),'VOLTAGE',.066,dark,.359,bold=True)
                for z in (.567,1.331,2.382):
                    m.cylinder((2.404,-1.548,z),.028,.166,iron,9)
                    m.box((2.356,-1.55,z),(.113,.03,.089),tin,.009)
                for k in range(13):
                    m.box((1.86,-1.542,.59+k*.038),(.681,.041,.021),tin,pitch=.018)
                for s in (-1.,1.):
                    x=1.861+.687*s
                    m.tube([(x,-1.516,.267),(x,-1.576,1.235),(x,-1.593,1.297),
                            (x,-1.664,1.319),(x,-2.092,1.124),(x,-2.137,1.052),
                            (x,-2.137,-.212)],.029,safety,9)
                    m.tube([(x,-1.531,.794),(x,-2.137,.607)],.022,flange,8)
                m.tube([(-3.198,-1.389,3.054),(-3.198,-1.629,2.894),
                        (-3.198,-1.629,.543),(-3.198,-1.717,.431),(-3.198,-1.862,.431)],.065,tin)
                for z in (.78,1.94,2.49):
                    m.cylinder((-3.198,-1.629,z),.081,.047,flange,10)
                    m.box((-3.198,-1.471,z),(.049,.237,.039),iron)
                m.cylinder((0,-1.528,3.016),.067,6.622,zinc,9,X)
                # Projection over the windows: standing seams and outriggers.
                for x in (-2.906,-1.336,.204):
                    m.beam((x,-1.404,2.425),(x,-1.968,2.672),.046,.062,tin,.009)
                m.box((-1.36,-1.731,2.783),(3.267,.729,.075),flange,.017,roll=.197)
                for k in range(19):
                    m.box((-2.92+.172*k,-1.727,2.819),(.037,.726,.047),zinc,roll=.197)
                m.box((-1.359,-2.074,2.684),(3.288,.074,.127),ivory,.019)
    m.box((0,0,3.071),(6.816,3.079,.194),ivory,.044)
    for x in (-2.147,1.186):
        m.box((x,0,3.522),(1.037,.896,.75),ivory,.042)
        m.cylinder((x,0,3.904),.349,.043,soles,14)
        if not m.lod:
            for side in (-1.,1.):
                m.box((x,side*.456,3.491),(.89,.063,.546),black,.021)
                for j in range(11):
                    m.box((x,side*.495,3.256+j*.046),(.875,.079,.026),tin,roll=side*.319)
            m.cylinder((x,0,3.949),.088,.082,flange,12)
            for j in range(1,6):
                m.torus((x,0,3.95),Z,.069*j,.008,zinc,23,5)
            for k in range(4):
                m.box((x,0,3.935),(.711,.027,.023),zinc,yaw=k*pi/4)
    for side in (-1,1):
        with m.local(yaw=0 if side>0 else pi):
            if not m.lod:
                for k in range(-7,8):
                    m.box((-3.212,k*.166,1.583),(.034,.055,2.565),frame)
                for z in (.921,2.563):
                    m.box((-3.249,0,z),(.176,2.288,.161),tin,.016)
                    for y in (-.937,.937):
                        m.cylinder((-3.326,y,z),.029,.056,alloy,6,X)
                for y in (-1.292,1.292):
                    m.torus((-3.139,y,3.225),X,.097,.034,oxidised,15,6)
            m.box((-3.236,0,1.849),(.098,2.464,.79),sign(0x1b2c3a),.04)
            letter(m,1.86,'ROAD CREW',.259,white,2.174,depth=-3.301)
            m.box((-3.247,0,.593),(.084,2.474,.197),safety)
            for i in range(6):
                m.box((-3.298,-.963+i*.386,.589),(.028,.209,.222),black,roll=.531)

ASSETS.update({
    'MobileCrane':(lift,3),'BeamStore':(partial(stores,culvert=False),3),
    'PipeStore':(partial(stores,culvert=True),3),'WorkCabin':(cabin,3)
})

PANES={'CraneGlass':(cab_panes,3)}

if __name__=='__main__':
    selection=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ()
    export_variants('Roadside',ASSETS,selection)
    if not selection or 'CraneGlass' in selection or 'MobileCrane' in selection:
        export_variants('Panes',PANES)
