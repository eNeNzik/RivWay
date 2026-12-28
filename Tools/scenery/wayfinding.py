"""Cantilever direction signs, large roadside advertising and structures.
Road X points forward. The vehicle sees decreasing X on the sign face.
Distance conventions and roots are shared with Wayside.h.
"""
from functools import partial
from pathlib import Path
from random import Random
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import X,Y,Z,V,pi,sin,cos,TAU,export_variants,coat,civil,shade
from streets import (iron,flange,wire,strap,zinc,alloy,tin,copper,rubber,concrete,
                     cream,amber,lamp,lcd,white,dark,yellow,orange,blue,green,brown,
                     red,reflector,glass,sign,letter,graphic,octagon,stroke,tray)

cedar=civil(-2,0x67513a,.83,tile=2.43)
timber=civil(2,0x805f46,.767,tile=2.21)
cast=civil(1,0x8a8477,.84,tile=1.86)
sill=coat(0x534f49,.82)
oxidised=coat(0x574339,.693,.439)
rust=coat(0x854d32,.714,.302)
dust=coat(0x9f9383,.77)
oxide=coat(0x476355,.521,.35)
enamel=sign(0x086444,.052)
sand=sign(0xeac377,.02)
navy=sign(0x112736,.035)
teal=sign(0x428486,.04)
brass=sign(0xd6974a,.041)

def screw_circle(m,base,axis,n,r,cap=.031):
    if m.lod: return
    c=X if abs(axis.z)>.97 else Z
    for i in range(n):
        v=c*cos(TAU*i/n)+axis.cross(c)*sin(TAU*i/n)
        p=V(base)+v*r
        m.cylinder(p,.95*cap,cap,iron,6,axis)
        m.cylinder(p+axis*(cap*.51),cap*.611,.018,zinc,8,axis)

def gantry(m,title,route):
    """Nine destinations. The drop brackets carry a double-skinned,
    lipped sign tray. A ladder leads to the walkway behind the sign.
    The bottommost lamp arm at road width is 6.8 m above the foot."""
    count=(18,10,7)[m.lod]
    m.box((0,0,-.067),(1.331,.937,1.259),cast,.048)
    m.box((0,0,.599),(1.235,.893,.105),flange,.017)
    m.lathe((0,0,0),Z,((.612,.331),(.967,.31),(9.684,.197),(9.804,.186)),zinc,count,True)
    for z,w in ((.669,.403),(1.05,.332),(4.67,.317),(8.31,.301),(9.58,.282)):
        m.cylinder((0,0,z),w,.089,iron,count)
        screw_circle(m,(0,0,z+.05),Z,10,w-.031)
    for x in (-.337,.337):
        for z in (8.38,9.53):
            m.cylinder((x,-5.35,z),.091,11.24,flange,count,Y)
        if m.lod<2:
            for k in range(10):
                m.beam((x,-.21-1.068*k,8.37+1.16*(k%2)),
                       (x,-1.278-1.068*k,9.53-1.16*(k%2)),.093,.073,zinc)
        m.beam((x*.35,0,5.642),(x,-3.41,8.386),.174,.164,iron,.024)
        m.beam((x*.35,0,8.947),(x,-.34,8.367),.13,.091,tin)
    m.box((0,-5.321,8.35),(.839,11.231,.058),strap)
    for z in (8.373,9.553):
        for j in range(10):
            m.box((0,-.197-1.185*j,z),(.857,.112,.126),flange)
    if m.lod<2:
        for x in (-.221,.221):
            m.cylinder((x,.339,5.652),.033,8.29,zinc,8)
        for j in range(28):
            m.cylinder((0,.339,1.677+j*.289),.018,.447,zinc,6,X)
        if not m.lod:
            for i in range(8):
                z=3.937+i*.73
                m.tube([(.387*cos(pi*j/16),.31+.527*sin(pi*j/16),z) for j in range(17)],.021,flange)
                for x in (-.214,.214):
                    m.box((x,.17,z),(.052,.348,.04),iron)
        for i in range(10):
            m.box((.409,-1.164*i,8.939),(.061,.05,1.19),iron)
    if not m.lod:
        # Anti-slip walkway grating, joint gussets and shielded lamp wiring.
        for y in (-.083,-2.291,-4.549,-6.981,-9.289,-10.849):
            for x in (-.337,.337):
                for z in (8.38,9.53):
                    m.cylinder((x,y,z),.127,.184,tin,14,Y)
            m.box((.213,y,8.274),(.987,.126,.171),iron,.017)
            m.box((.484,y,8.883),(.047,.054,1.292),zinc)
            m.tube([(.463,y,8.407),(.588,y,8.312),(.571,y,8.193),
                    (-.117,y,8.142),(-.245,y,8.381)],.017,wire,6)
        for j in range(56):
            m.box((.149,-.139-j*.193,8.393),(.689,.046,.051),zinc)
        for z in (8.862,9.471):
            m.cylinder((.483,-5.477,z),.022,10.846,flange,8,Y)
        for x in (-.344,.344):
            for k in range(10):
                y=-.21-1.068*k
                z=8.37+1.16*(k%2)
                m.cylinder((x,y,z),.171,.095,flange,8,X)
                for t in range(3):
                    m.cylinder((x*1.174,y+.113*cos(TAU*t/3),z+.113*sin(TAU*t/3)),.024,.041,alloy,6,X)
        m.box((-.352,0,2.111),(.217,.546,.752),flange,.021)
        m.box((-.467,0,2.1),(.036,.473,.691),tin,.009)
        m.box((-.489,.164,2.085),(.037,.041,.176),iron)
        m.tube([(-.312,0,2.48),(-.342,0,2.731),(-.237,0,6.817),
                (-.261,-.056,7.94),(-.397,-.396,8.153),(-.416,-2.89,8.152)],.019,wire,8)
        for y in (-4.12,-6.6,-9.08):
            m.tube([(-.261,y,8.094),(-.371,y-.167,7.253),(-.979,y-.176,6.94),
                    (-1.396,y-.071,6.971),(-1.719,y,7.071)],.019,wire,7)
    # Board centre 6.60 m inward. Keep the reflective white bead visible
    # around all four edges. The back has ribs, no misleading reverse text.
    with m.local((-.657,-6.60,8.48)):
        tray(m,(0,0,0),(.182,7.932,2.796),flange,.246)
        tray(m,(-.091,0,0),(.083,7.903,2.778),white,.223)
        tray(m,(-.131,0,0),(.062,7.765,2.639),enamel,.174)
        letter(m,.446,title,.711,white,7.163,depth=-.184)
        with m.local((-.151,0,-.591)):
            graphic(m,0,[(-.123,-.528),(.123,-.528),(.122,.037),(.42,.037),
                          (0,.545),(-.42,.037),(-.122,.037)],white,3)
            with m.local((0,-2.745,0)):
                shield=[(-.67,.307),(-.32,.426),(0,.357),(.32,.426),(.67,.307),
                        (.62,-.198),(0,-.498),(-.62,-.198)]
                graphic(m,0,shield,white)
                graphic(m,0,[(u*.9,v*.879) for u,v in shield],blue,1)
                letter(m,.018,route,.362,white,.895,depth=-.044)
        if m.lod<2:
            for z in (-1.229,-.236,.417,1.22):
                m.box((.142,0,z),(.109,7.759,.088),zinc)
            for y in (-3.699,-1.248,1.247,3.699):
                m.box((.212,y,0),(.157,.131,2.689),iron)
                if m.lod==0:
                    for z in (-1.274,1.274):
                        m.cylinder((-.167,y,z),.026,.019,alloy,8,X)
        if not m.lod:
            for s in (-1.,1.):
                for y in (-2.764,-.41,.41,2.764):
                    m.box((.137,y,1.316*s),(.082,1.462,.042),tin,.011)
                    m.cylinder((-.176,y,1.283*s),.021,.016,zinc,7,X)
                for z in (-1.054,-.739,-.066,.438,.971):
                    m.cylinder((-.168,s*3.791,z),.017,.017,tin,6,X)
            for j in range(17):
                m.box((.104,j*.461-3.679,0),(.039,.044,2.426),flange,.004)
        for y in (-2.48,0.,2.48):
            m.beam((.183,y,-1.119),(-1.088,y,-1.514),.076,.095,tin)
            m.box((-1.105,y,-1.447),(.297,1.482,.181),iron,.057,pitch=.31)
            m.box((-1.084,y,-1.365),(.206,1.355,.037),cream,.014,pitch=.31)
            if not m.lod:
                for j in range(8):
                    m.box((-1.136,y-.504+.144*j,-1.55),(.184,.071,.07),tin,pitch=.31)

DIRECTIONS=[
    ('Lake','Lake Luna','L3'),('Cape','West Cape','A1'),('Pass','Snake Pass','R6'),
    ('Highway','North Highway','M1'),('Harbour','Harbour Dam','A4'),('Valley','Stone Valley','A7'),
    ('Forest','Old Forest','F5'),('Canyon','Red Canyon','C4'),('Town','Rivway City','A2')]
ASSETS={'Overhead'+key:(partial(gantry,title=name,route=num),3) for key,name,num in DIRECTIONS}


def travel_poster(m,theme):
    # The artwork is cut as vector outlines, not a baked screenshot.
    m.box((0,0,0),(.172,11.62,4.326),flange,.058)
    m.box((-.128,0,0),(.116,11.521,4.214),sand if theme==0 else white,.035)
    with m.local((-.168,0,0)):
        graphic(m,0,[(-5.629,-1.98),(5.629,-1.98),(5.629,1.98),(-5.629,1.98)],
                (navy,teal,red)[theme])
        if theme<2:
            # Two mountain ranges silhouetted across a low sun and lake.
            with m.local((0,3.313,.443)):
                graphic(m,0,octagon(36,1.109),sand if not theme else brass,1)
            far=[(-5.629,-.52),(-4.833,-.487),(-3.96,-.712),(-1.103,-.427),
                 (.723,-.419),(1.461,.043),(1.929,.344),(2.713,.83),
                 (3.716,.169),(4.947,.936),(5.629,.72),(5.629,-1.98),(-5.629,-1.98)]
            graphic(m,0,far,teal if not theme else navy,2)
            graphic(m,0,[(1.976,.377),(2.713,.83),(3.222,.501),(2.733,.626),(2.659,.46),(2.42,.527)],white,3)
            graphic(m,0,[(.849,-1.603),(2.239,-.597),(3.018,-.314),(4.123,.363),
                    (4.648,.131),(5.629,.019),(5.629,-1.98),(.849,-1.98)],navy if not theme else green,4)
            for i in range(9):
                y=1.761+i*.414
                h=.576+.367*sin(i*2.563)
                z=-.637+.113*i
                graphic(m,0,[(y-h*.44,z-h),(y,z+h),(y+h*.44,z-h)],navy,5)
            for i in range(3):
                offset=i*.323
                graphic(m,-1.658+.27*i,[(1.997+offset,0),(4.217-offset,-.066),
                        (4.696+offset,.034),(2.679+offset,.059)],sand,7)
            letter(m,.689,'NORTHSTAR' if not theme else 'LUNA',1.026,white,6.133,-1.984,-.058)
            letter(m,-1.143,'MOUNTAIN LODGE' if not theme else 'SAILING CLUB',
                   .425,white,5.916,-1.846,-.069)
            graphic(m,-.163,[(-5.049,-.044),(.964,-.044),(.964,.044),(-5.049,.044)],brass,7)
        else:
            for j in range(3):
                y=-5.421+.569*j
                graphic(m,0,[(y,-1.98),(y+.269,-1.98),(y+1.909,1.98),(y+1.64,1.98)],sand,1)
            letter(m,.609,'APEX',1.624,white,5.974,.923,-.049)
            letter(m,-1.123,'PERFORMANCE TYRES',.469,white,7.094,.927,-.053)
            for i in range(3):
                y=3.483+i*.398
                graphic(m,.625,[(y,-.795),(y+.158,-.795),(y+.749,.795),(y+.586,.795)],navy,2)


def hoarding(m,theme):
    n=(18,10,7)[m.lod]
    m.box((0,0,-.327),(1.682,1.682,1.691),cast,.049)
    m.cylinder((0,0,.511),.769,.113,iron,n)
    m.cylinder((0,0,4.113),.487,7.183,tin,n)
    for z in (1.531,5.682):
        m.cylinder((0,0,z),.507,.167,flange,n)
    screw_circle(m,(0,0,.575),Z,10,.659,.061)
    for z in (6.584,9.715):
        m.box((0,0,z),(.663,11.44,.247),iron,.023)
    for k in range(-2,3):
        y=2.387*k
        m.box((0,y,8.214),(.74,.157,4.223),flange)
        if m.lod<2:
            for side in (-1.,1.):
                m.beam((0,y,6.139),(side*1.64,y,6.139),.086,.126,iron)
                m.box((side*1.636,y,6.223),(.422,1.185,.149),strap,.026,pitch=-side*.491)
                m.box((side*1.596,y,6.289),(.329,1.056,.053),cream,.021,pitch=-side*.491)
    for side in (-1.,1.):
        m.beam((0,0,4.524),(0,side*3.371,6.584),.168,.195,flange)
        with m.local((-.473*side,0,8.494),yaw=0 if side>0 else pi):
            travel_poster(m,theme)
    if not m.lod:
        for x in (-.239,.239):
            m.box((x,.593,4.127),(.047,.052,6.34),alloy)
            for z in (1.629,4.224,6.219):
                m.box((x,.49,z),(.093,.273,.058),strap)
        for k in range(19):
            m.cylinder((0,.611,1.239+k*.301),.022,.482,flange,7,X)
        for k in range(7):
            m.tube([(.421*cos(pi*j/16),.613+.609*sin(pi*j/16),3.393+.581*k)
                    for j in range(17)],.024,flange,7)
    m.box((0,0,6.104),(1.857,11.387,.062),sill)
    if not m.lod:
        for side in (-1.,1.):
            for j in range(34):
                y=-5.606+j*.339
                m.box((.93*side,y,6.138),(.828,.067,.049),flange)
                if not j%3:
                    m.cylinder((.665*side,y,10.543),.023,.076,zinc,8,X)
                    m.cylinder((.665*side,y,6.428),.023,.076,zinc,8,X)
            for y in (-4.774,-2.387,0,2.387,4.774):
                m.tube([(0,y+.118,6.417),(.839*side,y+.432,6.009),
                        (1.634*side,y+.297,6.071),(1.628*side,y,6.228)],.019,wire,7)
                for i in range(8):
                    m.box((1.659*side,y+i*.126-.44,6.124),(.273,.041,.064),
                          flange,pitch=-side*.491)
            for j in range(12):
                m.box((.567*side,j*.892-4.907,10.661),(.176,.744,.033),tin,.012)
            for x in (-.414,.414):
                m.box((x,side*5.827,8.453),(.13,.069,4.401),zinc,.017)
            for j in range(5):
                m.box((0,5.811*side,6.328+j*1.039),(.841,.117,.094),flange)
            m.tube([(.203*side,.357,.311),(.172*side,.513,.442),(.172*side,.523,2.13),
                    (.262*side,.531,2.38)],.027,rust,8)
        m.box((-.511,0,2.291),(.222,.662,.697),flange,.031)
        m.box((-.634,0,2.296),(.059,.629,.623),alloy,.019)

ASSETS.update({
    'LodgePoster':(partial(hoarding,theme=0),3),
    'LakePoster':(partial(hoarding,theme=1),3),
    'TyrePoster':(partial(hoarding,theme=2),3),
})

def reservoir(m):
    # Weathered stave tank on four splayed, braced legs. The pile feet
    # extend below zero for inclines. Upright tank and level water line.
    n=(52,28,14)[m.lod]
    for i in range(4):
        with m.local(yaw=i*pi*.5):
            m.box((2.634,2.634,-.593),(.96,.96,2.291),cast,.068)
            m.box((2.634,2.634,.618),(.759,.759,.186),oxidised,.034)
            m.beam((2.654,2.654,.556),(1.975,1.975,10.462),.462,.462,cedar,.054)
            for z,y in ((1.,2.62),(5.387,2.325),(10.125,2.)):
                m.box((0,y+.228,z),(2*y+.784,.19,.353),timber,.032)
                for side in (-1,1):
                    m.cylinder((y*side,y+.343,z),.068,.169,oxidised,6,Y)
            for ax,az,bx,bz in ((2.62,1.,2.325,5.387),(2.325,5.387,2.,10.125)):
                for side in (-1,1):
                    offset=.241*side
                    m.beam((ax*side,ax+offset,az),(-bx*side,bx+offset,bz),.112,.182,
                           timber if i%2 else oxidised,.027)
            m.beam((0,2.14,10.148),(0,3.628,10.696),.258,.214,timber)
    m.cylinder((0,0,10.649),3.762,.294,timber,n)
    m.cylinder((0,0,10.757),3.766,.119,oxidised,n)
    m.cylinder((0,0,13.31),2.731,5.099,cedar,n)
    if m.lod<2:
        r=Random(315)
        for k in range(n):
            with m.local(yaw=TAU*k/n):
                m.box((2.735,0,13.362),(.077,2*2.75*sin(pi/n)*.996,5.067),
                      civil(-2,shade(0x92704d,r.uniform(.72,1.14)).rgb,.839,tile=2.39),.013)
            m.beam((3.62*cos(TAU*k/n),3.62*sin(TAU*k/n),11.791),
                   (3.62*cos(TAU*(k+1)/n),3.62*sin(TAU*(k+1)/n),11.791),.069,.067,oxidised)
            if k%4==0:
                m.box((3.62*cos(TAU*k/n),3.62*sin(TAU*k/n),11.317),
                      (.061,.061,1.04),oxidised)
    for z in (10.974,11.444,11.966,12.564,13.357,14.248,15.519):
        m.cylinder((0,0,z),2.811,.112,oxidised,n)
        if not m.lod:
            for a in (0,2.09,4.18):
                with m.local(yaw=a):
                    m.box((2.846,0,z),(.12,.478,.192),tin,.024)
                    for y in (-.178,.178):
                        m.cylinder((2.941,y,z),.046,.095,iron,6,X)
    m.lathe((0,0,15.831),Z,((-.147,3.054),(0,3.095),(1.519,.387)),rust,n,True)
    m.cylinder((0,0,17.477),.313,.39,sill,14)
    m.lathe((0,0,17.66),Z,((-.103,.491),(.062,.456),(.207,.048)),tin,n,True)
    if not m.lod:
        for k in range(24):
            with m.local(yaw=TAU*k/24.):
                m.beam((3.084,0,15.85),(.369,0,17.366),.046,.046,oxidised)
    m.tube([(2.217,-.629,-1.391),(2.217,-.629,4.411),
            (1.799,-.629,4.887),(1.799,-.629,11.062)],.213,oxide,n)
    for z in (1.314,3.29,4.287):
        m.cylinder((2.217,-.629,z),.314,.146,rust,n)
    if m.lod<2:
        m.cylinder((2.731,-.629,1.933),.093,.684,rust,9,X)
        m.torus((3.064,-.629,1.933),X,.28,.03,red,20,5)
        for a in (0,pi/3,2*pi/3):
            m.beam((3.064,-.629-.282*cos(a),1.933-.282*sin(a)),
                   (3.064,-.629+.282*cos(a),1.933+.282*sin(a)),.037,.038,iron)
        for x in (-.319,.319):
            m.cylinder((x,-3.806,5.348),.061,12.717,oxidised,9)
        for k in range(37):
            m.cylinder((0,-3.808,.243+k*.31),.028,.689,oxidised,7,X)
        for z in (2.,6.,10.):
            m.beam((-.289,-3.821,z),(-1.832,-2.401,z),.101,.108,rust)


def lattice(m):
    # Climbable tapered tower. Each foot and its cross-frames form one
    # part, the cables use a separate instance between adjacent sockets.
    tiers=[(.584,3.136),(4.261,2.491),(7.941,1.898),(11.297,1.527),
           (14.362,1.177),(17.596,1.067),(20.211,1.),(22.61,.983),
           (25.991,.797),(28.751,.674),(31.631,.387),(33.849,.139)]
    for k in range(4):
        with m.local(yaw=k*pi*.5):
            m.box((3.136,3.136,-.771),(.992,.992,2.881),cast,.066)
            m.box((3.136,3.136,.731),(.907,.907,.144),iron,.033)
            if not m.lod:
                for x in (-.326,.326):
                    for y in (-.326,.326):
                        m.cylinder((3.136+x,3.136+y,.853),.073,.169,zinc,6)
            for j,((z1,r1),(z2,r2)) in enumerate(zip(tiers,tiers[1:])):
                width=.178-.01*j
                m.beam((r1,r1,z1),(r2,r2,z2),width,width,flange,.019)
                m.beam((-r1,r1,z1),(r1,r1,z1),width,.113,zinc)
                for a in (-1,1):
                    m.beam((r1*a,r1,z1),(-r2*a,r2,z2),.074,.084,tin)
                    if m.lod<2 and j<8:
                        m.beam((r1*a,r1,z1),(0,r1,z1+.025),.073,.073,iron)
                        m.beam((0,r1,z1),(r2*a*.49,(r1+r2)*.5,(z2+z1)*.5),.073,.063,flange)
                if not m.lod:
                    m.box((r1-.013,r1+.033,z1),(.314,.063,.474),zinc,.027)
                    for zz in (-.163,.163):
                        m.cylinder((r1,r1+.089,z1+zz),.032,.035,iron,6,Y)
    # Toward the road and away, three phases hang beneath porcelain.
    for h,w in ((20.211,5.879),(25.991,6.727),(31.631,5.162)):
        for signum in (-1,1):
            with m.local(scale=(1,signum,1)):
                for s in (-1,1):
                    m.beam((s*.682,0,h),(s*.183,w,h),.163,.163,flange)
                    m.beam((s*.682,0,h+2.068),(s*.183,w,h),.141,.134,zinc)
                    if m.lod<2:
                        for j in range(4):
                            x=s*(.682-.499*(j+1)/5)
                            y=w*(j+1)/5
                            step=w/5*(-1 if j%2 else 1)
                            m.beam((x,y,h),(x-.499*s*step/w,y+step,h+2.068*(1.-(y+step)/w)),
                                   .106,.084,flange)
                m.box((0,w,h),(.697,.491,.173),iron)
                m.cylinder((0,w,h-.714),.076,1.522,wire,8)
                if m.lod<2:
                    for t in range(10):
                        m.cylinder((0,w,h-.236-.107*t),.172,.069,oxide,10)
                m.box((0,w,h-1.411),(.388,.191,.209),copper,.034)

def span(m):
    n=(32,16,8)[m.lod]
    m.tube([(-70.+140*i/n,0.,-15.6*i*(n-i)/n**2)
            for i in range(n+1)],(.047,.058,.073)[m.lod],wire,(7,5,3)[m.lod],False)

ASSETS.update({
    'StaveTank':(reservoir,3),
    'Pylon':(lattice,3),
    'LineSpan':(span,3),
})

if __name__=='__main__':
    export_variants('Roadside',ASSETS,sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ())
