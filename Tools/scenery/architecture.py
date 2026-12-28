"""Service buildings and streetscape modules. The facade looks along -Y.
Each structure has a street socket, an embedded foundation and a separate
hand-authored silhouette LOD. Shared trim uses one instanced material.
"""
import math
import random
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import (X,Y,Z,V,pi,sin,cos,TAU,export_variants,coat,shade,civil)
import frontage as wall
import shop_details as fit

graphite=coat(0x232933,.38,.52)
iron=coat(0x434d53,.42,.72)
alloy=coat(0xb6c0c2,.3,.74)
white=coat(0xe3e5de,.43,.15)
concrete=wall.finish(wall.PRECAST,coat(0xa29988,.86,0,0,.96))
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
brick=wall.finish(wall.BRICK,coat(0x914c35,.86))
timber=wall.finish(wall.BOARD,coat(0x915f38,.79))

def trim(m,x,y,z,w,h,colour,width=.08,d=.11):
    for s in (-1,1):
        m.box((x+s*(w-width)/2,y,z),(width,d,h),colour)
        m.box((x,y,z+s*(h-width)/2),(w,d,width),colour)

def windows(m,x,y,z,w,h,n,frame=graphite,cross=True,light=0,room=None):
    step=w/n
    m.box((x,y-.015,z),(w,.052,h),night)
    wall.panes(m,x,y-.064,z,w-.052,h-.059,n,room,dim=.951+light*.239)
    if m.lod>=2:
        if n>2:
            m.box((x,y-.102,z+h*.206),(w,.063,.063),frame)
        return
    for i in range(1,n):
        m.box((x-w/2+i*step,y-.085,z),(.063,.10,h),frame)
    trim(m,x,y-.08,z,w,h,frame,.083)
    if cross:
        m.box((x,y-.118,z+h*.206),(w,.064,.063),frame)
    m.box((x,y-.126,z-h/2-.056),(w+.16,.29,.116),shade(frame,1.2))
    wall.gasket(m,x,y,z,w,h,n,frame)

def entrance(m,x,y,mat=iron,pair=None):
    m.box((x,y-.064,1.32),(1.42,.16,2.64),night)
    trim(m,x,y-.15,1.32,1.4,2.66,mat,.081,.09)
    wall.panes(m,x,y-.166,1.333,1.191,2.444,1,getattr(m,'entry',None),sill=.118,pair=pair)
    m.box((x,y-.183,.48),(1.29,.055,.64),mat)
    m.box((x,y-.225,1.08),(1.29,.059,.085),alloy)
    if not m.lod:
        fit.closer(m,x,y)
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
                    # The lower rows now belong to the individual piers.
                    # Both fixing heads sit on this slab's own return.
                    for drop in (.201,.713):
                        m.cylinder((x+side*.173,y,top-drop),.049,.036,tin,9,axis=X)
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

def bollard(m,x,y,accent=amber,permanent=False):
    if m.lod:
        if not permanent: return
        m.cylinder((x,y,.663),.105,1.173,accent,8 if m.lod==1 else 6)
        m.cylinder((x,y,1.047),.111,.107,white,8 if m.lod==1 else 6)
        return
    m.box((x,y,.056),(.41,.41,.11),iron,.018)
    m.cylinder((x,y,.651),.104,1.13,accent,12,bevel=.024)
    for level in (.88,1.078):
        m.cylinder((x,y,level),.106,.094,rubber,12)
    m.cylinder((x,y,1.23),.104,.055,white,12,bevel=.02)

def shutter(m,x,y,w,h,num,accent):
    centre=h/2+.033
    m.box((x,y,centre),(w+.24,.088,h+.16),night)
    m.box((x,y-.049,centre),(w-.133,.05,h-.088),wall.finish(wall.SHUTTER,tin))
    if m.lod==2:
        return
    trim(m,x,y-.133,centre,w+.238,h+.238,graphite,.13,.19)
    m.box((x,y-.214,h+.086),(w+.58,.423,.422),iron,.02)
    m.box((x,y-.442,h+.118),(w*.74,.038,.087),led)
    m.box((x,y-.196,.081),(w,.158,.134),rubber)
    for side in (-1,1):
        m.box((x+side*(w*.5+.21),y-.101,h*.54),(.125,.236,h+.36),accent)
    if not m.lod:
        fit.jambs(m,x,y,w,h,accent)
        for k in range(1,21):
            level=h*k/21
            m.box((x,y-.09,level),(w-.151,.047,.029),graphite)
            m.box((x,y-.109,level-.022),(w-.143,.046,.015),alloy)
        m.sign((x,y-.146,1.134),f'{num:02d}',.85,white,w*.67,bold=True)
    windows(m,x,y-.135,h*.679,w-.29,.593,5,graphite,False,room=wall.BAY)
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

def workshop(m):
    import barn
    barn.workshop(m)

def precinct(m):
    import command_post
    command_post.precinct(m)

def cabglass(m):
    import command_post
    command_post.cabglass(m)

def dispenser(m,x,y,idx):
    # Lower access hatch and a perforated intake with a lock plate.
    m.box((x,y-.323,.831),(1.322,.029,.406),tin,.018)
    m.box((x,y-.342,.824),(1.281,.012,.381),white,.008)
    for j in range(9):
        m.box((x-.42,y-.354,.727+j*.026),(.287,.018,.012),iron)
    for k in (-1,1):
        for z in (.681,.969):
            m.cylinder((x+k*.6,y-.355,z),.012,.014,alloy,8,Y)
        m.box((x+k*.757,y-.01,1.17),(.024,.517,1.137),graphite,.009)
        m.box((x+k*.761,y+.241,1.24),(.029,.056,1.257),tin)
        for z in (.684,1.132,1.628):
            m.cylinder((x+k*.784,y+.19,z),.021,.035,alloy,8,X)
        # Compression ring along the lower kick plate.
        m.box((x,y+k*.351,.293),(1.499,.036,.067),tin,.012)
        m.box((x,y+k*.353,.314),(1.472,.042,.012),rubber)
    m.box((x+.432,y-.363,.838),(.087,.025,.128),tin,.011)
    m.cylinder((x+.432,y-.38,.84),.026,.011,graphite,16,Y)
    m.box((x+.432,y-.39,.84),(.006,.012,.03),alloy)
    m.box((x,y-.035,2.127),(1.501,.736,.053),iron,.015)
    m.box((x,y-.289,2.105),(1.172,.131,.022),led,.007)
    # Separate receipt slot, numeric keypad and non-reflective rubber keys.
    m.box((x-.388,y-.407,1.843),(.227,.015,.136),night)
    m.sign((x-.388,y-.424,1.846),'OK',.041,ice,.093)
    for col in range(3):
        for row in range(3):
            tone=amber if row==0 and col==2 else white if row==1 else tin
            m.box((x-.443+col*.056,y-.407,1.563+row*.051),(.042,.021,.034),tone,.004)
    m.box((x-.386,y-.41,1.718),(.253,.033,.031),graphite,.008)
    m.box((x-.385,y-.427,1.714),(.192,.009,.011),rubber)
    m.box((x+.19,y-.409,1.801),(.656,.01,.249),night)
    m.sign((x+.025,y-.421,1.866),'RON',.038,white,.126)
    m.sign((x+.294,y-.423,1.804),'98.0',.128,ice,.37)
    for k in range(5):
        m.box((x-.066+.037*k,y-.421,1.756),(.022,.011,.018+.009*k),ice)
    for i,c in enumerate((amber,ice,led)):
        t=x-.064+i*.219
        m.box((t,y-.401,1.573),(.177,.042,.082),tin,.013)
        m.box((t,y-.429,1.573),(.158,.022,.061),graphite,.006)
        m.box((t,y-.443,1.607),(.146,.012,.012),c)
        m.sign((t,y-.444,1.566),('95','98','EV')[i],.041,white,.091)
    # Fuel grade tag on the fascia and enamel number in the centre.
    m.sign((x,y-.361,1.221),'0'+str(idx),.219,white,.45,bold=True)
    for k in (-1,1):
        m.box((x+k*.461,y-.33,1.211),(.143,.025,.17),white,.014)
        m.cylinder((x+k*.461,y-.353,1.228),.058,.019,amber if k<0 else green,16,Y)
        m.sign((x+k*.461,y-.368,1.229),'95' if k<0 else '98',.052,white,.092)

def feed(m,x,y,s):
    # Draw the hose from both end ferrules. The low, weighted loop hangs
    # back from the guarded face of the dispenser.
    ledge=x+s*.693
    tint=amber if s<0 else green
    m.box((ledge,y-.364,1.65),(.166,.199,.635),graphite,.026)
    m.box((ledge,y-.442,1.654),(.123,.047,.476),rubber,.017)
    m.box((ledge,y-.464,1.793),(.106,.081,.186),tint,.026,pitch=s*.124)
    m.tube([(ledge,y-.467,1.855),(ledge+s*.008,y-.422,1.946),
            (ledge+s*.028,y-.327,1.998)],.027,alloy,10)
    m.cylinder((ledge,y-.485,1.816),.034,.038,white,14,Y)
    m.beam((ledge,y-.461,1.723),(ledge+s*.046,y-.461,1.533),.077,.079,tint,.016)
    m.tube([(ledge,y-.487,1.731),(ledge-s*.072,y-.489,1.694),
            (ledge-s*.036,y-.472,1.553),(ledge+s*.042,y-.477,1.539)],.012,iron,8)
    m.cylinder((ledge+s*.023,y-.483,1.699),.011,.03,alloy,8,Y)
    u=ledge+s*.044
    m.cylinder((u,y-.456,1.491),.037,.122,alloy,14,Z,.008)
    for z in (1.446,1.509):
        m.cylinder((u,y-.456,z),.043,.022,iron,10)
    p0=V((u,y-.456,1.432))
    p1=V((x+s*1.124,y-.211,.721))
    p2=V((x+s*1.039,y-.059,2.137))
    def spline(a,b,c,d,n):
        return [a*(1-t)**3+b*(3*t*(1-t)**2)+c*(3*(1-t)*t**2)+d*t**3 for t in (k/n for k in range(n))]
    path=spline(p0,p0+V((s*.018,.03,-.304)),p1-V((s*.28,.027,.0)),p1,12)
    path+=spline(p1,p1+V((s*.339,.046,.0)),p2+V((s*.114,-.058,-.592)),p2,16)
    path+=spline(p2,p2+V((s*-.021,.014,.123)),V((x+s*.908,y,2.241)),V((x+s*.812,y,2.241)),8)
    path.append(V((x+s*.802,y,2.241)))
    m.tube(path,.029,rubber,10)
    for j in (1,2,3,26,27,29,31):
        axis=(path[j+1]-path[j-1]).normalized()
        m.cylinder(path[j],.035,.033,iron if j<27 else alloy,10,axis,.005)

def pump(m,x,y,idx,green,ice):
    m.box((x,y,.34),(1.62,.714,.47),graphite,.05)
    m.box((x,y,1.322),(1.481,.621,1.72),white,.036)
    m.box((x,y,1.22),(1.496,.637,.439),green)
    m.box((x,y,2.251),(1.657,.794,.239),graphite,.066)
    m.box((x,y,2.371),(1.597,.742,.079),ice,.022)
    m.box((x,y-.336,1.775),(1.268,.094,.55),rubber,.024)
    m.box((x+.19,y-.391,1.807),(.678,.028,.274),night)
    m.box((x-.386,y-.391,1.838),(.278,.03,.221),tin)
    if m.lod:
        for s in (-1,1):
            m.box((x+s*.693,y-.364,1.65),(.166,.199,.635),graphite)
            m.box((x+s*.693,y-.464,1.71),(.121,.071,.341),amber if s<0 else green)
            if m.lod==1:
                m.tube([(x+s*.693,y-.417,1.527),(x+s*.966,y-.3,.856),(x+s*1.117,y-.255,.766),
                        (x+s*1.221,y-.142,.956),(x+s*1.061,y,2.126),(x+s*.821,y,2.241)],
                       .033,rubber,6)
        return
    dispenser(m,x,y,idx)
    for s in (-1,1):
        feed(m,x,y,s)

def pump_island(m,y):
    # Preserve the rectangular footprint at sill height. Set back the
    # chamfered concrete under the metal nosing and rubber impact strip.
    m.box((0,y,.126),(16.593,1.013,.368),concrete,.081)
    m.box((0,y,.162),(16.6,1.02,.099),seam)
    if m.lod>=2: return
    for s in (-1,1):
        # Segmented edge protector, countersunk fixings and hazard tabs.
        m.box((s*8.27,y,.212),(.06,1.02,.129),iron,.009)
        for k in range(-3,4):
            m.box((s*8.303,y+k*.154,.217),(.009,.112,.069),amber if k%2 else white)
        for i in range(10):
            x=(i-4.5)*1.66
            m.box((x,y+s*.4875,.206),(1.654,.045,.053),tin,.006)
            m.box((x,y+s*.4795,.246),(1.651,.024,.022),amber if i%2 else white)
            if m.lod: continue
            for j in (-1,1):
                m.cylinder((x+j*.739,y+s*.5105,.205),.013,.008,iron,8,Y)
            m.box((x,y+s*.3895,.308),(1.653,.086,.011),shade(concrete,1.16))
            if i:
                m.box((x-.83,y,.308),(.011,.839,.009),seam)

def fuel(m):
    import station
    station.service(m)

SITES={'Workshop':(workshop,3),'Precinct':(precinct,3),'Fuel':(fuel,3)}
PANES={'CommandGlass':(cabglass,1)}
if __name__=='__main__':
    only=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ()
    export_variants('Sites',SITES,only)
    export_variants('Panes',PANES,only)
