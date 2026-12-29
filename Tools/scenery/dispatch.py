"""Cutaway of the deployed RW 415 mobile command unit, in metres.
The starboard work pod and aisle extend on runners. Keep the near side open
for the garage camera. The tyre contact plane stays at the studio socket.
"""
import sys
from math import sin, cos, pi
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
from studio import paint, alum, shadow, steel, zinc, rubber, ice, red, safety, beam
from kit import X, Y, Z, TAU, shade, export_variants

blue=paint(0x1347ab,.39,.17,.06)
ink=paint(0x101d33,.54,.16)
white=paint(0xeef4fa,.44,.09,.2)
shell=paint(0x91a4b2,.61,.19)
slate=paint(0x3a4859,.68,.07)
trim=paint(0x53677e,.48,.37)
floor=paint(0x28323c,.69,.15)
glass=paint(0x0b1827,.22,.28,.06)
gasket=paint(0x100f13,.77,.03)
edge=paint(0x6d8390,.29,.65)
citron=paint(0xe3f438,.35,.13,.34)
signal=paint(0x42c4ff,.27,.12,2.15)
notice=paint(0xff9734,.35,.08,1.64)
chalk=paint(0x9bbfda,.29,.14,.65)
lcd=paint(0x112743,.41,.08,.29)
grid=paint(0x1d4660,.51,.08,.21)
water=paint(0x376881,.48,.12,.46)
active=paint(0x2dfbc2,.3,.07,1.21)
tail=paint(0xf33725,.27,.14,1.32)


def deck(m):
    # Tapered edge channels, locks, recessed tie-down tracks and slide rails.
    # The camera pulls past the cutaway for the upgrade screen. Continue the
    # deployed floor through the bottom of that frustum. The recessed gaps
    # sit 1 mm higher than the shared studio's zero-height light blocker.
    m.box((0,-2.48,-.039),(11.94,10.67,.08),gasket)
    for i in range(11):
        x=(i-5)*1.08
        for j in range(-3,6):
            y=(j-3)*1.166+.021
            m.box((x,y,-.014),(1.075,1.162,.033),shade(floor,.94+.034*((i+2*j)%4)),.006)
        for s in (-1,1):
            for z in (-.437,.437):
                m.cylinder((x+z,1.299*s,.0015),.016,.004,edge,10)
    for s in (-1,1):
        for y in (1.398,2.514):
            m.box((0,s*y,.003),(11.28,.113,.007),shadow)
            for k in (-1,1):
                m.box((0,s*y+k*.052,.007),(11.28,.013,.012),zinc)
            for j in range(93):
                x=(j-46)*.12
                m.box((x,s*y,.006),(.077,.052,.005),gasket)
                m.box((x+.053,s*y,.009),(.021,.077,.01),edge)
        m.box((0,s*1.529,.004),(10.85,.034,.004),safety)
        for j in range(15):
            m.box(((j-7)*.7,s*1.617,.004),(.454,.012,.004),shell)
        for x in (-2.898,2.898):
            m.box((x,s*.814,.004),(.48,1.204,.01),shadow,.003)
            for j in range(14):
                m.box((x,s*.814+(j-6.5)*.081,.011),(.414,.031,.009),trim,.003)
            for j in range(4):
                m.box((x,s*1.329+(j-1.5)*.105,.017),(.259,.037,.007),safety,yaw=-s*.41)
            m.torus((x,s*1.402,.023),Z,.062,.012,steel,18,7)
    # The non-slip rubber aisle has alternating raised tread.
    for i in range(83):
        for j in range(4):
            m.box(((i-41)*.115,-1.816-j*.153,.0035),(.09,.022,.006),
                  slate,yaw=(1 if (i+j)%2 else -1)*.84)


def roof(m):
    m.box((.37,-.41,2.895),(10.7,6.18,.106),trim)
    for i in range(10):
        x=(i-4.5)*1.041+.303
        m.box((x,-.27,2.821),(1.026,5.767,.06),shell,.009)
        m.box((x+.516,-.27,2.771),(.058,5.771,.107),edge,.011)
        for s in (-1,1):
            m.beam((x+.516,s*2.646,2.472),(x+.516,s*2.224,2.8),.059,.092,zinc,.009)
            m.box((x,s*1.117,2.764),(.841,.214,.066),shadow,.011)
            m.box((x,s*1.117,2.728),(.787,.154,.018),ice,.005)
            for j in (-1,1):
                m.box((x+j*.306,s*1.117,2.714),(.021,.171,.016),trim)
    for s in (-1,1):
        m.box((.31,s*2.168,2.681),(10.45,.16,.129),ink,.018)
        m.box((.31,s*2.168,2.61),(10.45,.058,.017),signal)
    for i in range(5):
        x=-3.81+i*2.074
        m.box((x,0,2.762),(.721,.461,.074),slate,.019)
        for k in range(12):
            m.box((x+(k-5.5)*.053,0,2.721),(.027,.402,.034),shadow,pitch=.32)


def catch(m,x,y,z,w=.132):
    m.box((x,y,z),(w+.038,.026,.088),gasket,.008)
    m.box((x,y-.014,z+.017),(w,.033,.043),edge,.006)
    m.box((x,y-.033,z+.011),(w-.031,.018,.023),alum,.004)


def window(m,x,z,w,h):
    for delta,dep,mat in ((0.,-.046,slate),(.047,-.069,gasket),(.081,-.091,glass)):
        m.box((x,dep,z),(w-delta,.049,h-delta),mat,.017)
    m.box((x,-.117,z+h*.5-.092),(w-.139,.009,.029),water)
    for s in (-1,1):
        m.box((x+s*(w*.5-.075),-.114,z),(.019,.012,h-.176),trim)
        m.box((x,-.139,z+s*h*.47),(w-.114,.039,.026),zinc,.005)
    m.box((x-.083,-.123,z-h*.239),(.58*w,.008,.021),grid)
    m.box((x+.017,-.137,z-h*.46),(.224,.08,.038),shadow,.007)


def rear_doors(m):
    # Rotating the door in its own frame also keeps all lettering legible.
    with m.local((-4.61,0,0),yaw=pi/2):
        m.box((0,.043,1.417),(5.768,.117,2.838),slate,.016)
        for s in (-1,1):
            x=s*.722
            m.box((x,-.037,1.354),(1.431,.103,2.624),gasket,.018)
            m.box((x,-.091,1.354),(1.383,.056,2.566),shell,.019)
            m.box((x,-.124,1.101),(1.385,.013,.277),blue)
            m.box((x,-.128,.92),(1.385,.012,.034),citron)
            m.box((x,-.123,.391),(1.362,.028,.549),steel,.009)
            for i in range(5):
                m.box((x,-.141,.171+.102*i),(1.274,.017,.032),edge,.005)
            with m.local((0,-.114,0)):
                window(m,x,1.788,1.018,.564)
            m.sign((x,-.137,1.1),'POLICE' if s>0 else 'UNIT 04',.143,white,1.,bold=True)
            m.cylinder((s*.19,-.188,1.252),.026,2.339,alum,16)
            for z in (.237,.729,1.437,2.263):
                m.box((s*.19,-.165,z),(.12,.094,.072),trim,.009)
                m.cylinder((s*.19,-.192,z),.04,.097,zinc,12)
                m.box((1.428*s,-.12,z),(.221,.062,.164),edge,.012)
                m.cylinder((1.428*s,-.15,z),.033,.181,alum,12)
            m.box((s*.398,-.21,.745),(.466,.057,.063),ink,.013)
            m.box((s*.503,-.227,.745),(.209,.053,.059),safety,.009)
            m.box((s*2.08,-.069,1.352),(1.151,.162,2.633),trim,.038)
            for z in (.373,1.597):
                m.box((s*2.08,-.161,z),(1.091,.062,.593 if z<1 else 1.755),slate,.016)
                catch(m,s*2.08,-.205,z)
            for j in range(13):
                m.box((s*2.08,-.198,1.924+j*.033),(.712,.031,.014),shadow)
        m.box((0,-.175,2.497),(2.65,.079,.206),ink,.011)
        m.sign((0,-.221,2.491),'MOBILE COMMAND',.114,ice,1.941,bold=True)
        for x in (-1.17,1.17):
            m.box((x,-.226,2.497),(.114,.027,.087),tail,.007)
        m.box((0,-.213,.049),(2.821,.343,.083),shadow,.008)
        for i in range(18):
            m.box(((i-8.5)*.15,-.242,.093),(.061,.213,.009),safety,yaw=.43)

def monitor(m,x,kind):
    # Projected incident map, unit list and radio traffic on independent panels.
    with m.local((x,2.396,1.477),yaw=(x+.722)*-.123):
        m.box((0,.143,0),(.072,.276,.316),edge,.014)
        m.box((0,.065,0),(.819,.117,.508),rubber,.018)
        m.box((0,.002,0),(.773,.017,.448),lcd,.005)
        m.box((.001,-.011,.193),(.766,.009,.052),blue)
        m.sign((.197,-.017,.195),('DISTRICT 04','PATROL GPS','DISPATCH')[kind],.026,
               white,.269,bold=True)
        m.box((-.351,-.013,.191),(.022,.014,.022),active)
        m.box((-.324,-.003,-.241),(.024,.009,.009),signal)
        if kind==2:
            for j in range(7):
                z=.127-j*.049
                m.box((0,-.013,z),(.696,.008,.042),grid if j%2 else ink)
                m.sign((.244,-.019,z),f'RW {415+j}',.021,chalk,.102)
                for i in range(4):
                    w=.031+.081*abs(sin(j*1.71+i*.79))
                    m.box((.105-i*.129,-.021,z),(w,.007,.01),chalk if i!=3 else (notice,active,signal)[j%3])
            return
        for i in range(10):
            m.box((-.336+i*.074,-.011,-.029),(.002,.006,.364),grid)
        for j in range(5):
            m.box((0,-.011,-.175+j*.069),(.73,.006,.002),grid)
        for j,pts in enumerate((
            [(-.341,-.19),(-.202,-.105),(-.158,.013),(-.069,.079),(.104,.058),(.287,.131)],
            [(-.349,.019),(-.184,.086),(-.013,.036),(.039,-.113),(.246,-.106),(.321,-.191)],
            [(-.267,-.198),(-.139,-.061),(-.06,-.067),(.175,.013),(.338,-.01)],
            [(-.302,.145),(-.081,-.098),(.135,-.132),(.271,.026),(.292,.069)])):
            pts=[(a, -.016-j*.005,b) for a,b in pts]
            for a,b in zip(pts,pts[1:]):
                m.beam(a,b,.004,.012 if j==1 else .006,(water,signal,chalk,grid)[j])
        for j in range(4):
            u=.29*sin(j*2.891+kind)
            v=-.032+.103*cos(j*1.917+kind*1.47)
            m.torus((u,-.043,v),Y,.024,.0028,white,14,5)
            m.cylinder((u,-.043,v),.011,.007,notice if j==2 else signal,12,Y)


def seat(m,x):
    with m.local((x,1.737,0),yaw=-.296):
        for j in range(5):
            a=TAU*j/5
            with m.local(yaw=a):
                m.beam((0,0,.144),(.261,0,.067),.035,.044,trim,.007)
                m.cylinder((.256,0,.04),.039,.033,gasket,10,Y)
        m.cylinder((0,0,.253),.049,.314,steel,20)
        m.cylinder((0,0,.243),.031,.45,alum,14)
        m.box((0,0,.447),(.496,.477,.106),ink,.039)
        m.box((0,.032,.503),(.491,.444,.062),slate,.021)
        for s in (-1,1):
            m.beam((.197*s,-.173,.361),(.197*s,-.31,1.027),.052,.058,shadow,.011)
            m.box((s*.266,0,.564),(.031,.052,.246),steel,.008)
            m.box((s*.266,0,.711),(.061,.272,.051),rubber,.014)
        m.box((0,-.243,.816),(.466,.105,.604),ink,.032,roll=.14)
        m.box((0,-.305,.867),(.396,.061,.431),slate,.018,roll=.14)
        m.sign((0,-.353,.891),'POLICE',.054,white,.288,bold=True)
        m.box((0,-.311,1.127),(.056,.062,.188),zinc)
        m.box((0,-.311,1.241),(.261,.147,.161),ink,.031)


def console(m):
    m.box((-.724,2.357,.841),(3.373,.723,.087),ink,.023)
    m.box((-.724,2.351,.894),(3.382,.701,.024),steel,.007)
    m.box((-.724,1.995,.836),(3.213,.019,.014),signal)
    for x in (-2.024,.572):
        m.box((x,2.381,.42),(.661,.592,.811),slate,.023)
        for i in range(3):
            z=.182+i*.244
            m.box((x,2.074,z),(.626,.057,.226),trim,.009)
            catch(m,x,2.038,z+.028)
    for i in range(3):
        monitor(m,-1.591+i*.868,i)
    for x in (-1.218,-.306):
        m.box((x,2.178,.926),(.432,.152,.033),shadow,.006)
        for i in range(15):
            for j in range(5):
                m.box((x+(i-7)*.027,2.178+(j-2)*.027,.949),
                      (.023,.019,.014),trim if j else zinc)
        m.ellipse((x-.304,2.185,.931),(.043,.068,.037),gasket,14,6)
    # Radios with coiled handsets, aerials and directory lights.
    for i in range(2):
        x=.565-i*2.576
        m.box((x,2.284,1.016),(.271,.223,.206),rubber,.015)
        m.box((x,2.17,1.023),(.166,.019,.059),grid)
        m.sign((x,2.155,1.021),'CH 04',.037,active,.163)
        for s in (-1,1):
            m.cylinder((x+s*.105,2.156,1.023),.023,.044,edge,10,Y)
        m.cylinder((x+.08,2.321,1.245),.009,.324,ink,8)
        m.tube([(x+.125,2.153,.986),(x+.19,2.054,.976),(x+.213,1.993,.949),
                (x+.159,1.912,.833),(x+.151,1.906,.667),(x+.11,1.936,.629),
                (x+.072,1.977,.689),(x+.066,1.984,.72)],.009,shadow)
        m.box((x+.071,1.951,.75),(.078,.071,.123),gasket,.018)
        for j in range(4):
            m.box((x+.071,1.914,.745+j*.011),(.055,.006,.005),steel)
    seat(m,-1.069)
    for i in range(3):
        m.cylinder((.65-i*.134,2.55,.995),.043,.173,(blue,ice,red)[i],14)
        m.torus((.65-i*.134,2.55,1.083),Z,.046,.006,alum,14,7)


def rack(m,x,label):
    with m.local((x,2.348,0)):
        m.box((0,0,1.169),(.764,.588,2.338),ink,.028)
        m.box((0,-.304,1.232),(.699,.061,2.037),gasket,.011)
        m.box((0,-.341,2.141),(.621,.029,.144),blue)
        m.sign((0,-.361,2.145),label,.067,white,.492,bold=True)
        for s in (-1,1):
            m.box((s*.332,-.331,1.221),(.022,.015,2.063),edge)
        for j in range(10):
            z=.402+.165*j
            m.box((0,-.336,z),(.616,.061,.152),slate if j%3==0 else shadow,.006)
            m.box((.112,-.374,z),(.226,.021,.099),grid if j%3==0 else ink)
            for i in range(9):
                m.box((.205-i*.024,-.39,z),(.011,.013,.05),edge if j%3 else signal)
            for i in range(4):
                m.cylinder((-.092-i*.046,-.373,z+.022),.009,.021,
                           (active,notice,signal,steel)[(i+j)%4],8,Y)
                m.box((-.092-i*.046,-.375,z-.029),(.019,.022,.021),trim)
            for s in (-1,1):
                m.box((s*.276,-.383,z),(.029,.066,.102),steel,.009)
        for i in range(3):
            m.tube([(.236+i*.024,-.346,1.974),(.25+i*.02,-.432,1.922),
                    (.347+i*.011,-.45,1.801),(.344+i*.015,-.464,1.213+i*.034),
                    (.315,-.449,1.131+i*.077),(.22,-.367,1.132+i*.077)],.008,
                   (blue,safety,ink)[i],7)

def siding(m):
    m.box((.43,2.76,1.424),(10.378,.172,2.85),slate)
    for j in range(11):
        x=-4.18+j*.907
        m.box((x,2.657,1.396),(.895,.073,2.75),shell,.023)
        m.box((x,2.606,.452),(.895,.046,.84),trim,.014)
        m.box((x,2.583,1.145),(.897,.023,.363),blue)
        m.box((x,2.587,.916),(.897,.022,.043),citron)
        m.box((x,2.522,2.301),(.881,.279,.587),slate,.017)
        m.box((x,2.372,2.301),(.846,.05,.548),steel,.007)
        catch(m,x,2.33,2.193)
        m.box((x,2.398,1.985),(.808,.129,.019),ice)
        for s in (-1,1):
            m.cylinder((x+.331*s,2.325,2.511),.012,.113,alum,10,X)
            for z in (.198,.783,1.435,1.875):
                m.cylinder((x+s*.405,2.579,z),.011,.041,edge,8,Y)
    for x in (-3.998,1.789,2.846,3.903,4.96):
        with m.local((0,2.588,0)):
            window(m,x,1.638,.87,.508)
    m.sign((2.721,2.551,1.148),'POLICE',.214,white,1.421,bold=True)
    m.sign((-3.983,2.557,1.133),'112',.199,white,.515,bold=True)
    for j in range(6):
        x=4.083+j*.153
        m.box((x,2.56,1.146),(.105,.012,.323),white if j%2 else citron,pitch=.443)
    m.box((-.699,2.272,2.247),(3.148,.178,.387),ink,.035)
    m.box((-.699,2.174,2.247),(3.065,.031,.327),blue,.009)
    m.sign((-.677,2.145,2.241),'POLICE',.213,white,1.249,bold=True)
    m.sign((-1.764,2.144,2.239),'UNIT  04',.086,ice,.681,bold=True)
    m.sign((.395,2.144,2.239),'RW 415',.089,ice,.642,bold=True)
    m.box((-.699,2.184,2.026),(3.066,.082,.017),signal)
    for x in (-1.351,-.034):
        m.box((x,2.145,2.243),(.013,.016,.161),chalk)


def jumpseats(m):
    for j in range(3):
        x=2.158+j*.628
        m.box((x,2.324,.256),(.617,.619,.394),ink,.018)
        m.box((x,2.014,.278),(.567,.042,.3),steel,.011)
        catch(m,x,1.98,.291)
        m.box((x,2.265,.482),(.582,.59,.126),shadow,.039)
        m.box((x,2.498,.793),(.586,.122,.539),shadow,.034,roll=-.079)
        m.box((x,2.473,1.128),(.358,.153,.139),slate,.026)
        for s in (-1,1):
            m.beam((x+s*.154,2.392,.978),(x+s*.217,2.341,.477),.069,.033,ink)
            m.box((x+s*.209,2.294,.549),(.08,.059,.064),red,.011)


def equipment(m):
    # Latching transport cases and a first aid cabinet.
    m.box((-3.991,2.413,.487),(.919,.524,.902),white,.041)
    m.box((-3.991,2.146,.487),(.851,.052,.862),shell,.015)
    for w,h in ((.122,.397),(.4,.122)):
        m.box((-3.991,2.101,.512),(w,.036,h),red,.007)
    for j in range(3):
        x=-4.083 if j!=2 else 4.679
        z=.229 if j!=1 else .623
        y=1.351 if j!=2 else 2.037
        with m.local((x,y,z),yaw=.048 if j==1 else 0):
            m.box((0,0,0),(.854,.526,.386),ink,.029)
            m.box((0,0,.109),(.87,.539,.034),edge,.009)
            m.sign((0,-.267,-.023),('COMMS','RESCUE','POWER')[j],.057,white,.449,bold=True)
            for s in (-1,1):
                catch(m,s*.31,-.275,.093,.061)
                for t in (-1,1):
                    m.box((s*.39,t*.229,0),(.098,.098,.403),rubber,.018)
                    m.box((s*.39,t*.229,.144),(.11,.112,.077),zinc,.019)
    for x in (-3.826,4.446):
        y=-1.702 if x<0 else 1.62
        m.cylinder((x,y,.377),.13,.633,red,24,Z,.037)
        m.cylinder((x,y,.717),.047,.12,steel,14)
        m.cylinder((x,y,.35),.134,.154,white,24)
        m.box((x,y,.786),(.23,.064,.039),ink,.009)
        m.tube([(x,y,.744),(x+.121,y,.735),(x+.178,y,.634),
                (x+.18,y,.412),(x+.168,y,.161)],.017,rubber,10)
        for z in (.131,.481):
            m.cylinder((x,y,z),.136,.035,slate,20)


def dispatch(m):
    deck(m)
    roof(m)
    rear_doors(m)
    siding(m)
    rack(m,-2.941,'RADIO')
    rack(m,1.363,'NETWORK')
    console(m)
    jumpseats(m)
    equipment(m)
    # Forward bulkhead towards the tractor. Removed side panel is camera-facing.
    with m.local((5.483,.753,0),yaw=-pi/2):
        m.box((0,0,1.42),(3.913,.177,2.846),slate,.021)
        m.box((0,-.093,1.204),(1.38,.123,2.339),steel,.029)
        m.box((0,-.17,1.205),(1.333,.043,2.271),shell,.013)
        with m.local((0,-.188,0)):
            window(m,0,1.742,.914,.493)
        m.box((0,-.2,1.099),(1.319,.02,.288),blue)
        m.sign((0,-.217,1.098),'CAB ACCESS',.095,white,.77,bold=True)
        catch(m,-.51,-.229,.85)
        for s in (-1,1):
            m.box((s*1.235,-.092,1.197),(.932,.12,2.354),trim,.036)
            for i in range(3):
                m.box((s*1.235,-.175,.452+.741*i),(.846,.067,.697),slate,.016)
                catch(m,s*1.235,-.221,.654+.741*i)


if __name__=='__main__':
    export_variants('Studio',{'CommandPost':(dispatch,1)})
