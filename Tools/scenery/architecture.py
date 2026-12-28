"""Service buildings and streetscape modules. The facade looks along -Y.
Each structure has a street socket, an embedded foundation and a separate
hand-authored silhouette LOD. Shared trim uses one instanced material.
"""
import math
import random
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import (X,Y,Z,V,pi,sin,cos,TAU,export_variants,coat,shade)

graphite=coat(0x232933,.38,.52)
iron=coat(0x434d53,.42,.72)
alloy=coat(0xb6c0c2,.3,.74)
white=coat(0xe3e5de,.43,.15)
concrete=coat(0xa29988,.86,0,0,.96, tile=1.9)
seam=coat(0x4e4e4a,.89,ao=.48)
rubber=coat(0x15181a,.73,ao=.61)
night=coat(0x0f1b20,.55,ao=.44)
glass=coat(0x274257,.135,.53,0,.9)
orange=coat(0xef5020,.35,.22,.21)
amber=coat(0xffac18,.37,.11,.08)
green=coat(0x078d78,.35,.14,.12)
ice=coat(0x6affcd,.18,.15,1.9)
blue=coat(0x174699,.26,.4,.22)
cobalt=coat(0x378fff,.15,.25,1.65)
led=coat(0xfff3d8,.17,.1,2.45)
red=coat(0xec2d16,.18,.29,1.8)
tin=coat(0x696e6c,.46,.4)
brick=coat(0x914c35,.86)
timber=coat(0x915f38,.79)

def trim(m,x,y,z,w,h,colour,width=.08,d=.11):
    for s in (-1,1):
        m.box((x+s*(w-width)/2,y,z),(width,d,h),colour)
        m.box((x,y,z+s*(h-width)/2),(w,d,width),colour)

def windows(m,x,y,z,w,h,n,frame=graphite,cross=True,light=0):
    step=w/n
    if m.lod>=2:
        m.box((x,y-.018,z),(w,.05,h),glass)
        return
    m.box((x,y-.015,z),(w,.052,h),night)
    for i in range(n):
        u=x-w/2+(i+.5)*step
        tint=shade(glass,.73+.46*(.5+.5*cos(i*4.1+x+z)))
        if light and (int(x+i*5+z*17)%5==1):
            tint=coat(0xac9c72,.23,.32,light)
        m.box((u,y-.049,z),(step-.054,.023,h-.061),tint)
        if not m.lod and w>3 and i%3!=1:
            for j in range(4):
                m.box((u,y-.067,z+h*(.42-j*.038)),(step-.064,.018,h*.022),
                      shade(tint,1.28))
        if i:
            m.box((u-step/2,y-.085,z),(.063,.10,h),frame)
    trim(m,x,y-.08,z,w,h,frame,.083)
    if cross:
        m.box((x,y-.118,z+h*.206),(w,.064,.063),frame)
    m.box((x,y-.126,z-h/2-.056),(w+.16,.29,.116),shade(frame,1.2))

def entrance(m,x,y,mat=iron):
    m.box((x,y-.064,1.32),(1.42,.16,2.64),night)
    trim(m,x,y-.15,1.32,1.4,2.66,mat,.081,.09)
    m.box((x,y-.115,1.30),(1.17,.045,2.42),glass)
    m.box((x,y-.183,.48),(1.29,.055,.64),mat)
    m.box((x,y-.225,1.08),(1.29,.059,.085),alloy)
    if not m.lod:
        m.tube([(x-.48,y-.166,.91),(x-.48,y-.268,.97),(x-.48,y-.268,1.53),(x-.48,y-.166,1.58)],.018,alloy)

def slab(m,w,d,front=0,base=-3,top=0,mat=concrete):
    m.box((0,front+d*.5,(base+top)*.5),(w,d,top-base),mat,.038)
    # Battered retaining panels and an outside safety rail around the drop.
    for side in (-1,1):
        x=side*w*.5
        m.box((x,front+d*.5,top-.119),(.34,d,.372),shade(concrete,1.12),.025)
        m.box((x,front+d*.5,top-.414),(.226,d,.12),seam)
        if m.lod<2:
            for level in (.554,1.06):
                m.tube([(x,front+.312,top+level),(x,front+d-.068,top+level)],.036,iron,7)
            for j in range(int(d/2)+1):
                y=front+.312+(d-.38)*j/int(d/2)
                m.box((x,y,top+.516),(.079,.092,1.14),iron)
                m.box((x,y,(base+top)*.5),(.36,.298,top-base),shade(concrete,.814))
                if not m.lod:
                    m.box((x,y,top+.182),(.196,.206,.314),alloy,.024)
                    for b in range(3):
                        m.cylinder((x+side*.187,y,top-1.45-b*1.5),.059,.032,tin,7,axis=X)
            for j in range(1,int((top-base)/1.1)):
                m.box((x,front+d*.5,top-.588-j*1.08),(.076,d,.026),seam)
    if not m.lod:
        for i in range(1,int(w/2)):
            m.box((w*.5-i*2,front+d*.5,top+.005),(.019,d-.05,.011),seam)
        for i in range(1,int(d/2)):
            m.box((0,front+i*2,top+.006),(w-.03,.016,.012),seam)

def cornice(m,x,y,z,w,d,base,accent=None):
    m.box((x,y,z),(w,d,.29),base,.04)
    m.box((x,y,z+.183),(w+.17,d+.17,.09),iron,.018)
    if accent:
        m.box((x,y,z-.125),(w+.06,d+.06,.079),accent)
    if not m.lod:
        for a in (-1,1):
            m.box((x+a*(w-.38)/2,y,z+.35),(.25,d-.18,.25),base,.018)
            m.box((x,y+a*(d-.34)/2,z+.35),(w-.14,.22,.25),base,.018)

def rooftop(m,x,y,z):
    if m.lod==2:
        return
    for i in (-1,1):
        m.box((x+i*.98,y,z+.12),(.23,2.43,.25),iron)
    m.box((x,y,z+.802),(3.03,2.19,1.14),tin,.048)
    for i in (-1,1):
        m.box((x,y+i*1.105,z+.83),(2.71,.08,.76),graphite)
        if not m.lod:
            for k in range(9):
                m.box((x,y+i*1.152,z+.492+k*.083),(2.65,.059,.045),alloy,roll=.34)
        m.cylinder((x+i*.706,y,z+1.38),.573,.14,graphite,18)
        if m.lod:
            continue
        for n in range(1,5):
            m.torus((x+i*.706,y,z+1.457),Z,.124*n,.013,iron,24,4)
        for k in range(6):
            m.box((x+i*.706,y,z+1.46),(1.102,.019,.017),iron,yaw=pi*k/6)
        m.cylinder((x+i*.706,y,z+1.47),.117,.065,alloy)
    if not m.lod:
        for j in range(2):
            m.tube([(x+j*.38,y+1,z+1),(x+j*.38,y+1.61,z+1),
                    (x+j*.38,y+1.85,z+.76),(x+j*.38,y+1.85,z-.2)],.093,tin,10)

def bollard(m,x,y,accent=amber):
    if m.lod:
        return
    m.box((x,y,.056),(.41,.41,.11),iron,.018)
    m.cylinder((x,y,.651),.104,1.13,accent,12,bevel=.024)
    for level in (.88,1.078):
        m.cylinder((x,y,level),.106,.094,rubber,12)
    m.cylinder((x,y,1.23),.104,.055,white,12,bevel=.02)

def shutter(m,x,y,w,h,num,accent):
    centre=h/2+.033
    m.box((x,y,centre),(w+.24,.088,h+.16),night)
    m.box((x,y-.049,centre),(w-.133,.05,h-.088),tin)
    if m.lod==2:
        return
    trim(m,x,y-.133,centre,w+.238,h+.238,graphite,.13,.19)
    m.box((x,y-.214,h+.086),(w+.58,.423,.422),iron,.02)
    m.box((x,y-.442,h+.118),(w*.74,.038,.087),led)
    m.box((x,y-.196,.081),(w,.158,.134),rubber)
    for side in (-1,1):
        m.box((x+side*(w*.5+.21),y-.101,h*.54),(.125,.236,h+.36),accent)
    if not m.lod:
        for k in range(1,21):
            level=h*k/21
            m.box((x,y-.09,level),(w-.151,.047,.029),graphite)
            m.box((x,y-.109,level-.022),(w-.143,.046,.015),alloy)
        m.sign((x,y-.146,1.134),f'{num:02d}',.85,white,w*.67,bold=True)
    windows(m,x,y-.135,h*.679,w-.29,.593,5,graphite,False)
    for s in (-1,1):
        bollard(m,x+s*w*.47,y-.68)

def downpipe(m,x,y,height):
    if m.lod:
        return
    m.tube([(x,y-.34,.04),(x,y-.34,.44),(x,y-.139,.71),(x,y-.139,height-.36),
            (x,y-.393,height-.19),(x,y-.393,height)],.073,tin,10)
    for k in (1.,height*.59,height-.64):
        m.cylinder((x,y-.139,k),.089,.066,alloy,10)

def cabinet(m,x,y):
    if m.lod:
        return
    m.box((x,y-.258,.937),(1.146,.52,1.796),iron,.035)
    for side in (-1,1):
        u=x+side*.284
        m.box((u,y-.521,.903),(.544,.052,1.633),tin,.01)
        m.box((u-.185*side,y-.567,1.003),(.035,.047,.22),alloy)
        for j in range(6):
            m.box((u,y-.561,.25+.052*j),(.411,.031,.018),rubber)
        m.tube([(u,y-.188,1.735),(u,y-.188,2.1),(u,y-.09,2.264),(u,y,2.264)],.028,iron)

def sconce(m,x,y,z):
    if m.lod:
        return
    m.box((x,y-.078,z),(.386,.178,.25),iron,.032)
    m.box((x,y-.236,z+.013),(.63,.18,.363),graphite,.034,roll=.58)
    m.box((x,y-.303,z-.032),(.55,.068,.274),led,.023,roll=.58)

def truss(m,x1,x2,y,z,rise,count,mat):
    m.box(((x1+x2)*.5,y,z), (x2-x1,.11,.132),mat)
    m.box(((x1+x2)*.5,y,z+rise),(x2-x1,.127,.106),mat)
    if not m.lod:
        for i in range(count):
            a=x1+(x2-x1)*i/count
            b=x1+(x2-x1)*(i+1)/count
            m.beam((a,y,z+rise*(i%2)),(b,y,z+rise*(1-i%2)),.057,.076,mat)

def wheel_stack(m,x,y,count=3):
    if m.lod:
        return
    for i in range(count):
        p=V((x+.027*sin(i*12),y+.044*cos(i*5),.178+i*.339))
        m.lathe(p,Z,[(-.161,.239),(-.16,.325),(-.125,.374),(.125,.374),(.161,.325),
                      (.161,.239),(-.161,.239)],rubber,20)
        for j in (-1,0,1):
            m.cylinder(p+Z*(j*.081),.378,.023,night,20,bevel=0)
        if i==count-1:
            m.cylinder(p+Z*.107,.229,.073,night,20)

def gantry(m,x,y,z,w,word,accent,symbol='slash'):
    m.box((x,y,z),(w,.414,1.48),graphite,.069)
    m.box((x,y-.221,z-.646),(w-.166,.041,.066),accent)
    if m.lod>1:
        return
    m.sign((x-.689,y-.248,z+.03),word,.678,white,w-2.3,bold=True)
    cx=x+w/2-1.001
    if symbol=='cross':
        for a,b in ((.295,.94),(.94,.295)):
            m.box((cx,y-.254,z), (a,.108,b),accent,.012)
    elif symbol=='shield':
        shield=[(-.505,.368),(0,.547),(.505,.368),(.46,-.088),(.274,-.35),(0,-.58),
                (-.274,-.35),(-.46,-.088)]
        for scale,tint,off in ((1.,white,.228),(.845,blue,.249)):
            m.poly([(cx+scale*u,y-off,z+scale*v) for u,v in shield],tint,-Y)
        for i in range(5):
            m.beam((cx+.25*sin(i*TAU/5),y-.26,z+.235*cos(i*TAU/5)),
                   (cx+.25*sin((i+2)*TAU/5),y-.26,z+.235*cos((i+2)*TAU/5)),.041,.06,white)
    else:
        for i in range(3):
            m.box((cx+(i-1)*.326,y-.236,z),(.214,.072,.903),accent,pitch=.31)

def workshop(m):
    # A repurposed machine shed. Clerestory, service annex and separate
    # entrance stay legible from both directions on the highway.
    slab(m,27.2,21.5,base=-6.6)
    with m.local((0,6.15,.03)):
        m.box((2.85,6.59,3.08),(19.34,13.12,6.16),graphite)
        m.box((2.85,6.53,.575),(19.57,13.25,1.17),seam)
        m.box((2.85,6.53,5.7),(19.73,13.39,.42),orange)
        for j in range(3):
            x=(j-1)*6.12+2.97
            shutter(m,x,-.205,5.11,4.12,3-j,orange)
            windows(m,x,-.151,5.081,5.17,.564,7,iron,False)
            if not m.lod:
                for side in (-1,1):
                    for k in range(2):
                        u=x+side*(2.91+.095*k)
                        m.box((u,-.187,2.915),(.044,.215,5.52),iron)
            for s in (-1,1):
                m.box((x+s*2.58,-3.13,.021),(.121,5.1,.021),shade(white,.82))
            sconce(m,x+2.855,-.21,4.19)
        for side in (-1,1):
            with m.local((2.85+side*9.72,6.6,0),side*pi/2):
                windows(m,0,-.02,4.406,11.48,1.47,12,iron)
                if not m.lod:
                    for k in range(39):
                        m.box((-.5*12.64+k*.33,-.062,2.251),(.062,.094,2.08),shade(tin,.9))
                    cabinet(m,3.895,-.13)
                    downpipe(m,-5.86,-.09,6.12)
        for s in (-1,1):
            m.box((2.85,6.56+s*3.45,7.01),(20.38,7.38,.264),tin,.036,roll=-s*.293)
            m.box((2.85,6.56+s*6.99,5.985),(20.43,.152,.223),iron)
            if not m.lod:
                for j in range(30):
                    m.box((12.72-.681*j,6.56+s*3.45,7.175),(.077,7.28,.097),iron,roll=-s*.293)
            m.poly([(2.85+s*9.635,y,z) for y,z in ((.0,6.),(13.14,6.),(6.55,8.05))],
                   iron,X*s)
        # Sawtooth crown, continuous flashing and pitched skylight.
        m.box((2.85,6.55,8.096),(20.29,.425,.204),graphite,.045)
        m.box((2.85,6.74,8.295),(16.65,2.963,1.465),iron)
        m.box((2.85,6.75,9.08),(17.34,3.603,.214),tin,.05,roll=.047)
        windows(m,2.85,5.19,8.512,16.15,.85,21,graphite,False,.26)
        truss(m,-6.6,12.1,-.461,5.825,.676,32,iron)
        gantry(m,3.,-.691,6.57,10.3,'RIVWAY',orange)
        for side in (-1,1):
            downpipe(m,2.85+side*9.51,-.201,6.12)
        # The old brick office sits proud of the metalwork.
        m.box((-9.61,4.19,2.559),(5.776,11.82,5.118),brick)
        if not m.lod:
            for j in range(20):
                m.box((-9.63,-1.721,.24*j+.161),(5.74,.032,.02),shade(brick,.57))
                for k in range(9):
                    m.box((-12.22+.594*k+.273*(j%2),-1.722,.24*j+.279),(.016,.031,.217),shade(brick,.61))
        windows(m,-10.61,-1.766,2.09,3.017,2.062,3,iron,True,.34)
        windows(m,-9.615,-1.75,4.133,5.055,.8,6,iron,False)
        entrance(m,-7.981,-1.75)
        cornice(m,-9.615,4.19,5.13,6.148,12.35,graphite,orange)
        m.box((-9.61,-2.151,3.55),(5.9,1.343,.16),iron,.026)
        m.box((-9.61,-2.823,3.532),(5.915,.052,.129),orange)
        rooftop(m,-9.35,3.,5.36)
        for j in (0,1):
            x=-10.45+j*1.46
            m.cylinder((x,7.5,7.21+j*.412),.293,4.19+j*.824,iron,14)
            for z in (5.658,8.61+j*.824,9.153+j*.824):
                m.cylinder((x,7.5,z),.361,.125,tin,14)
            m.lathe((x,7.5,9.56+j*.824),Z,[(-.127,.44),(.078,.08)],graphite,12,True)
        if not m.lod:
            with m.local((-12.553,4.12,0),-pi/2):
                windows(m,0,0,2.1,9.97,1.91,10,graphite)
                downpipe(m,5.65,0,5.)
            for x,y,n in ((-11.6,-2.89,4),(-10.62,-2.811,2),(12.02,-2.,3),(12.08,-2.89,2)):
                wheel_stack(m,x,y,n)
            cabinet(m,-6.313,-.401)
            m.sign((-9.35,-1.885,4.12),'SERVICE',.341,led,4.5)
            for i in range(-2,3):
                m.box((i*4,-5.722,.024),(3.93,.341,.03),rubber)
                for j in range(26):
                    m.box((i*4-1.835+j*.147,-5.73,.05),(.045,.35,.024),iron)
    # Double-sided projecting marker, with clear frontage at the doors.
    m.box((-12.25,1.61,3.684),(.362,.488,7.37),iron,.04)
    m.box((-12.25,1.61,6.947),(.659,2.37,2.22),graphite,.086)
    for s in (-1,1):
        for j in range(3):
            m.box((-12.25+s*.348,1.61+(j-1)*.52,6.982),(.096,.322,1.56),orange,roll=s*.318)
    for x in (-12.779,-11.62,12.35):
        bollard(m,x,.654,orange)

def mast(m,x,y,z):
    for i in range(3):
        a=i*TAU/3
        p=V((x+cos(a)*.542,y+sin(a)*.542,z))
        b=V((x+cos(a+TAU/3)*.542,y+sin(a+TAU/3)*.542,z))
        m.tube([p,p+10.5*Z],.061,alloy,6)
        for t in range(9):
            if not m.lod:
                m.beam(p+t*Z,b+(t+1)*Z,.041,.041,iron)
                m.beam(b+t*Z,p+(t+1)*Z,.041,.041,iron)
            if m.lod<2:
                m.beam(p+t*Z,b+t*Z,.066,.07,alloy)
        m.box(p+Z*9.57+V((cos(a),sin(a),0))*.093,(.173,.46,1.547),white,.046,yaw=a)
    m.cylinder((x,y,z+11.),.063,4.94,tin)
    m.cylinder((x,y,z+13.57),.127,.24,red)
    m.lathe((x,y-.77,z+6.95),unit_for_dish,[(0,.129),(.261,.624),(.47,.991),(.512,.99),(.30,.62),(.13,.139)],white,24,True)

unit_for_dish=V((.09,-.91,.411)).normalized()

def precinct(m):
    slab(m,32.2,22.32,base=-7.12)
    with m.local((0,6.,.033)):
        m.box((0,7.13,2.782),(28.24,14.26,5.56),shade(concrete,1.28))
        m.box((0,7.04,.42),(28.47,14.46,.824),iron)
        m.box((0,7.135,4.98),(28.47,14.61,.721),blue)
        m.box((-4.32,7.88,7.39),(19.572,12.623,4.38),iron)
        m.box((-4.32,7.831,6.33),(19.91,12.87,1.562),white)
        m.box((-4.396,7.448,9.27),(20.172,13.916,.348),white,.053)
        for i in range(2):
            shutter(m,4.205+i*6.265,-.171,5.081,4.016,2-i,blue)
        # Recessed entrance in front of the dispatch office.
        m.box((-2.122,1.22,3.135),(6.018,5.,6.336),graphite)
        windows(m,-9.553,0,2.617,7.744,2.84,7,iron,True,.27)
        windows(m,-4.322,1.441,8.105,18.78,2.002,18,graphite,False,.29)
        entrance(m,-2.887,-1.398)
        entrance(m,-1.367,-1.398)
        for s in (-1,1):
            x=-2.12+2.53*s
            m.box((x,-1.411,3.411),(.826,1.011,6.71),white,.04)
            m.box((x,-1.957,2.758),(.225,.102,5.21),blue)
            bollard(m,x,-2.683,graphite)
            with m.local((-4.32+s*9.835,7.854,0),s*pi/2):
                windows(m,0,-.03,8.14,11.984,1.92,12,iron,False)
            with m.local((s*14.134,7.14,0),s*pi/2):
                windows(m,0,-.06,3.193,12.462,1.813,12,iron)
                cabinet(m,2.145,-.115)
                downpipe(m,-6.695,-.025,5.39)
        m.box((-2.12,-2.603,3.935),(6.809,2.7,.281),white,.065)
        m.box((-2.12,-2.537,3.786),(6.856,2.901,.127),cobalt,.021)
        gantry(m,-2.12,-2.045,5.62,7.5,'POLICE',cobalt,'shield')
        if not m.lod:
            for i in range(7):
                m.box((-4.705+i*.856,-1.45,3.154),(.738,.136,.817),glass)
            for i in range(16):
                m.box((-13.662+i*1.196,1.064,8.082),(.091,.811,2.294),alloy,yaw=-.34)
            for i in range(13):
                m.box((1.7+i*.952,-.262,5.119),(.523,.067,.302),white)
                m.box((2.178+i*.952,-.262,4.827),(.456,.067,.274),white)
            for x in (-13.4,-5.78,1.615,7.34,13.44):
                sconce(m,x,-.119,4.41)
                bollard(m,x,-2.827,blue)
            for x in (-4.32,.211):
                m.cylinder((x,-2.807,1.852),.103,3.782,alloy)
        cornice(m,-4.398,7.56,9.595,20.82,14.091,graphite,cobalt)
        rooftop(m,1,5.,9.826)
        rooftop(m,-4.22,7.4,9.826)
        mast(m,-10.87,8.7,9.778)
        cornice(m,9.75,7.042,5.584,9.82,14.926,graphite,cobalt)
        for x in (-11.28,-7.92,9.4):
            m.box((x,-3.105,.019),(.148,5.41,.018),white)
    m.box((14.384,2.196,2.59),(.975,3.088,5.18),iron,.081)
    for s in (-1,1):
        with m.local((14.384+s*.549,2.196,2.862),s*pi/2):
            m.box((0,0,0),(2.894,.167,4.333),blue)
            if m.lod<2:
                m.sign((0,-.119,.172),'POLICE',.436,white,2.484,bold=True)
                for z in (-.655,1.687):
                    m.box((0,-.092,z),(2.8,.098,.092),cobalt)
            m.box((0,-.11,-1.505),(.694,.105,.143),cobalt)
    m.cylinder((-14.9,1.67,5.55),.069,11.1,alloy)
    m.box((-14.9,1.64,10.211),(.125,1.329,1.635),blue,.034)
    m.box((-14.9,1.61,9.513),(.141,1.312,.132),white)

def pump(m,x,y,idx):
    m.box((x,y,.34),(1.62,.714,.47),graphite,.078)
    m.box((x,y,1.322),(1.481,.621,1.72),white,.036)
    m.box((x,y,1.22),(1.496,.637,.439),green)
    m.box((x,y,2.251),(1.657,.794,.239),graphite,.066)
    m.box((x,y,2.371),(1.597,.742,.079),ice,.022)
    if m.lod:
        return
    m.box((x,y-.336,1.775),(1.268,.094,.55),rubber,.024)
    m.box((x+.19,y-.391,1.807),(.678,.028,.274),night)
    m.box((x-.386,y-.391,1.838),(.278,.03,.221),tin)
    m.sign((x+.197,y-.411,1.797),'98.0',.126,ice,.58)
    m.sign((x,y-.361,1.221),'0'+str(idx),.222,white,.456,bold=True)
    for s in (-1,1):
        ledge=x+s*.693
        m.box((ledge,y-.364,1.65),(.166,.199,.635),graphite,.026)
        m.box((ledge,y-.408,1.66),(.087,.112,.291),amber if s<0 else green,.027,pitch=s*.169)
        m.tube([(ledge,y-.417,1.527),(x+s*.965,y-.3,.856),(x+s*1.117,y-.255,.766),
                (x+s*1.221,y-.142,.956),(x+s*1.061,y,2.126),(x+s*.821,y,2.241)],
               .033,rubber,8)
    for j in range(3):
        m.box((x-.282+j*.25,y-.404,1.585),(.159,.041,.049),amber if j==1 else green)

def fuel(m):
    # Local origin is exactly the pump trigger. The through lane extends
    # from -4.4 to +4.4, including the clear span underneath the canopy.
    slab(m,24.32,12.88,5.116,base=-8.,top=.112)
    m.box((0,11.644,2.31),(20.258,9.794,4.412),graphite)
    cornice(m,0,11.647,4.562,20.988,10.437,white,ice)
    m.box((0,6.641,3.793),(20.544,.337,.72),green,.033)
    entrance(m,-.838,6.664)
    entrance(m,.738,6.664)
    windows(m,0,6.675,3.061,3.117,.674,3,iron,False)
    for s in (-1,1):
        windows(m,s*5.894,6.64,1.961,7.484,2.779,6,iron,False,.47)
        downpipe(m,s*9.776,6.472,4.611)
        with m.local((s*10.137,11.674,0),s*pi/2):
            windows(m,0,0,2.018,7.024,2.337,6,iron,True,.29)
            cabinet(m,3.456,-.089)
        # Clearance under the lintel is 5 m. The divider and outside pumps
        # sit behind the service road edge lines on both sides of the bay.
        y=s*5.157
        m.box((0,y,.126),(16.6,.859,.368),concrete,.094)
        for x in (-6.771,6.771):
            m.box((x,y,2.744),(.71,.529,5.338),white,.073)
            m.box((x,y,1.16),(.739,.55,1.778),graphite,.038)
            m.box((x,y,3.998),(.765,.59,1.548),green,.034)
            for zz in (3.29,4.712):
                m.box((x,y,zz),(.792,.618,.085),ice)
            m.beam((x,y,4.11),(x,y-s*1.172,5.258),.176,.34,iron)
        for i in (-1,1):
            # Recess the projecting nozzle within the kerb. The plinth
            # defines the car-facing side up to the top of the dispenser.
            with m.local((i*3.432,y+s*.052,.132),0 if s>0 else pi):
                pump(m,0,0,(1 if s>0 else 3)+(i>0))
            for b in (-1,1):
                bollard(m,i*3.432+b*1.51,y,green)
        m.box((0,y,5.538),(19.322,.47,.812),green,.052)
        m.box((0,y+s*.238,5.34),(19.262,.14,.112),ice,.032)
    # High visibility end bands with chamfered fascia and repair cross.
    m.box((0,0,5.529),(19.42,11.677,.731),white,.243)
    m.box((0,0,5.185),(19.351,11.498,.188),iron,.073)
    m.box((0,0,5.956),(19.606,11.786,.157),graphite,.067)
    for s in (-1,1):
        with m.local((s*9.688,0,5.54),s*pi/2):
            m.box((0,-.053,0),(11.33,.134,.571),green,.037)
            m.box((0,-.122,-.233),(11.25,.096,.116),ice)
            gantry(m,0,-.135,.29,7.435,'REPAIR',ice,'cross')
        m.box((0,s*3.039,5.061),(17.79,.325,.119),led,.019)
        if not m.lod:
            for j in range(7):
                m.box((-8.37+j*2.79,0,5.061),(.093,10.96,.086),tin)
                for i in (-1,1):
                    m.cylinder((-8.37+j*2.79,i*1.477,4.986),.188,.092,white,10)
                    m.cylinder((-8.37+j*2.79,i*1.477,4.93),.156,.021,led,10)
    rooftop(m,-5.92,12.722,4.781)
    if not m.lod:
        m.sign((0,6.417,3.819),'RIVWAY   /   PARTS',.415,white,9.44,bold=True)
        wheel_stack(m,9.31,5.858,3)
        wheel_stack(m,8.472,5.861,4)
        cabinet(m,-9.424,6.588)
        for j in range(4):
            m.box((j*4.5-6.75,1.655,6.113),(4.23,3.78,.098),glass,.018,roll=.051)
            for k in range(9):
                m.box((j*4.5-8.74+k*.495,1.655,6.177),(.022,3.78,.024),alloy,roll=.051)
    with m.local((11.93,7.62,.098)):
        m.box((0,0,3.967),(.79,2.07,7.956),graphite,.092)
        m.box((0,0,7.496),(.838,2.884,3.026),green,.119)
        for s in (-1,1):
            with m.local((s*.444,0,7.494),s*pi/2):
                for u,v in ((.61,1.946),(1.946,.61)):
                    m.box((0,0,0),(u,.107,v),ice,.034)
                if m.lod<2:
                    for i,word in enumerate(('98','95','EV')):
                        m.box((0,.011,-2.28-i*.872),(1.93,.095,.769),night)
                        m.sign((0,-.057,-2.27-i*.872),word,.45,ice,1.49)

SITES={'Workshop':(workshop,3),'Precinct':(precinct,3),'Fuel':(fuel,3)}
if __name__=='__main__':
    export_variants('Sites',SITES,sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ())
