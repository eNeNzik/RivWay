"""Small, replaceable fittings for service plots and civic buildings."""
from math import cos,sin,pi
from kit import V,X,Y,Z,TAU,civil,coat,shade
from frontage import finish,SCREED,SHUTTER

steel=civil(0,0x5e6971,.42,.61)
chrome=civil(0,0xb7bec1,.29,.68)
dark=civil(3,0x1e252b,.465,.227)
white=civil(3,0xd5d5cf,.416,.143)
red=civil(3,0xd13e2c,.446,.341)
coal=coat(0x11181f,.745,ao=.64)
jade=civil(3,0x008373,.314,.188)
blue=civil(3,0x2959a3,.388,.245)
mustard=civil(3,0xf6ac29,.344,.23)
green=coat(0x67fba1,.451,.125,1.12)
light=coat(0xffefc4,.334,0,1.46)
screen=coat(0x234858,.188,.412,.064)
cell=coat(0x2a3c58,.154,.44)

def closer(m,x,y):
    # Scissor closer with arm, pivot and sleeve on the lock side.
    m.box((x+.325,y-.243,2.408),(.371,.139,.089),steel,.021)
    m.cylinder((x+.373,y-.236,2.488),.031,.116,chrome)
    m.beam((x+.373,y-.236,2.53),(x+.144,y-.44,2.528),.028,.026,chrome)
    m.beam((x+.144,y-.44,2.552),(x-.098,y-.214,2.56),.034,.03,dark)
    m.cylinder((x+.144,y-.44,2.54),.032,.071,chrome)
    for z in (.332,1.223,2.257):
        m.cylinder((x+.632,y-.211,z),.024,.131,chrome)
        m.cylinder((x+.632,y-.211,z),.026,.015,dark)
    m.cylinder((x-.443,y-.255,1.073),.029,.018,steel,13,Y)
    m.box((x-.443,y-.269,1.074),(.006,.017,.029),coal)

def jambs(m,x,y,w,h,accent):
    for s in (-1,1):
        u=x+s*(w/2+.066)
        for k in range(8):
            z=.304+k*(h-.695)/7
            m.box((u,y-.236,z),(.109,.037,.165),steel,.009)
            for j in (-1,1):
                m.cylinder((u,y-.261,z+j*.036),.017,.025,chrome,6,Y)
            m.box((u-s*.233,y-.142,z),(.122,.041,.043),steel)
        # Photoelectric beam send and receive housings.
        m.box((u,y-.367,.324),(.117,.228,.125),mustard,.017)
        m.cylinder((u-s*.069,y-.447,.324),.036,.035,screen,13,X)
        m.cylinder((u,y-.488,.324),.012,.021,green,8,Y)
        m.tube([(u,y-.313,.318),(u+s*.089,y-.317,.483),(u+s*.102,y-.309,h-.203),
                (u+s*.081,y-.343,h+.063)],.014,coal,7)
    m.box((x-w*.347,y-.164,1.217),(.199,.046,.274),dark,.016)
    for j in range(3):
        m.cylinder((x-w*.347,y-.207,1.144+j*.076),.024,.047,(red,chrome,green)[j],13,Y)
    m.tube([(x-.348,y-.159,.335),(x-.321,y-.227,.288),(x+.321,y-.227,.288),
            (x+.348,y-.159,.335)],.026,chrome)
    for k in range(12):
        m.box((x+(k-5.5)*w/12,y-.422,h+.093),(w/12-.039,.041,.152),accent)
        m.box((x+(k-5.5)*w/12,y-.449,h+.085),(w/12-.075,.021,.099),light)

def reel(m,x,y,z,paint=red):
    m.box((x,y-.095,z),(.36,.185,.692),steel,.019)
    m.cylinder((x,y-.286,z),.184,.289,dark,25,Y)
    for t in range(7):
        m.torus((x,y-.18-.031*t,z),Y,.202,.016,coal,26,6)
    for t in (.163,.401):
        m.cylinder((x,y-t,z),.268,.027,paint,32,Y)
        m.torus((x,y-t,z),Y,.254,.024,chrome,26,6)
    m.cylinder((x,y-.429,z),.083,.071,chrome,17,Y)
    m.cylinder((x,y-.472,z),.041,.026,steel,6,Y)
    for j in range(6):
        a=j*pi/3
        m.cylinder((x+.159*cos(a),y-.421,z+.159*sin(a)),.042,.017,dark,11,Y)
    m.tube([(x+.217,y-.326,z),(x+.229,y-.256,z-.666),(x+.197,y-.199,z-.826),
            (x+.124,y-.214,z-.898),(x-.157,y-.224,z-.899),(x-.28,y-.22,z-.791),
            (x-.315,y-.228,z-.465)],.017,coal,8)
    m.box((x-.315,y-.226,z-.442),(.124,.131,.039),steel)
    m.box((x-.315,y-.226,z-.348),(.048,.088,.226),mustard,.012)
    m.cylinder((x-.315,y-.226,z-.226),.019,.113,chrome)

def extinguisher(m,x,y):
    m.box((x,y-.135,1.081),(.547,.298,1.035),red,.023)
    m.box((x,y-.281,1.093),(.487,.051,.986),coal)
    m.lathe((x,y-.327,.686),Z,[(0,.091),(.036,.114),(.58,.114),(.614,.094),(.638,.063),(.655,.038)],red,18,True)
    m.cylinder((x,y-.327,1.082),.116,.187,white,18)
    m.cylinder((x,y-.327,1.346),.041,.084,chrome)
    m.cylinder((x+.031,y-.392,1.359),.042,.061,white,16,Y)
    m.tube([(x+.064,y-.327,1.35),(x+.153,y-.326,1.289),(x+.166,y-.327,.848)],.019,dark)
    m.beam((x-.118,y-.31,1.382),(x+.081,y-.297,1.398),.042,.026,coal)
    m.sign((x,y-.409,1.551),'FIRE',.064,white,.356,bold=True)

def vent(m,x,y,z,w,h,paint=steel):
    m.box((x,y-.041,z),(w+.153,.126,h+.152),paint,.021)
    m.box((x,y-.119,z),(w,.044,h),coal)
    if m.lod: return
    n=max(4,round(h/.086))
    for j in range(n):
        m.box((x,y-.153,z+((j+.5)/n-.5)*h),(w-.015,.123,.034),chrome,roll=.38)
    for s in (-1,1):
        for t in (-1,1):
            m.cylinder((x+s*(w*.5+.029),y-.106,z+t*(h*.5+.031)),.011,.019,chrome,6,Y)

def panels(m,x,y,z,width,height,paint,number):
    for i in range(number):
        u=x+width*((i+.5)/number-.5)
        m.box((u,y-.038,z),(width/number-.021,.091,height),shade(paint,.933+.089*sin(i*8.713)))
        for s in (-1,1):
            m.box((u+s*(width/number*.5-.064),y-.092,z),(.017,.033,height-.054),chrome)

def tray(m,path):
    # A weatherproof cable ladder supporting parallel conduit runs.
    for i in range(4):
        m.tube([V(p)+V((0,.076*i,0)) for p in path],.028,steel if i%2 else coal,7)
    for p,q in zip(path,path[1:]):
        d=V(q)-V(p)
        n=1+int(d.length/1.54)
        for j in range(n):
            m.box(V(p)+d*((j+.5)/n)+V((0,.114,-.064)),(.081,.447,.068),chrome)

def solar(m):
    # Rigid array elevated above the crown. The previous lower frame cut
    # through the cap at the lower end of the pitch.
    for j in range(4):
        x=j*4.5-6.75
        for k in (-1,1):
            for s in (-1,1):
                h=.169+.096*k
                m.box((x+1.637*s,1.655+k*1.668,6.01+h*.5),(.102,.102,h+.084),steel)
        with m.local((x,1.655,6.207),roll=.057):
            m.box((0,0,0),(4.241,3.781,.067),chrome,.014)
            m.box((0,0,.041),(4.188,3.728,.037),coal)
            for u in range(9):
                for v in range(8):
                    p=(u-4)*.462
                    q=(v-3.5)*.461
                    m.box((p,q,.067),(.453,.45,.018),shade(cell,.89+.217*cos(u*13.75+v*1.29)))
                    for side in (-1,1):
                        m.box((p+side*.126,q,.079),(.006,.446,.009),chrome)
            for s in (-1,1):
                m.box((0,s*1.871,.076),(4.198,.023,.033),chrome)
                m.box((s*2.093,0,.076),(.023,3.77,.033),chrome)
    tray(m,[(-9.14,-.664,6.137),(-2.,-.664,6.137),(2.,-.664,6.137),(9.14,-.664,6.137)])

def vending(m,x,y):
    m.box((x,y,.987),(1.033,.786,1.902),dark,.051)
    m.box((x,y-.414,1.265),(.923,.052,1.252),jade,.019)
    m.box((x+.087,y-.456,1.216),(.647,.027,.812),coal)
    m.box((x,y-.437,.465),(.732,.08,.252),steel,.024)
    m.box((x,y-.486,.459),(.665,.045,.189),coal)
    m.sign((x,y-.474,1.767),'WATER',.118,white,.785,bold=True)
    for j in range(3):
        z=.837+j*.261
        m.box((x+.087,y-.478,z),(.637,.047,.024),light)
        for k in range(5):
            a=x+.087+(k-2)*.122
            m.cylinder((a,y-.486,z+.112),.039,.192,(blue,red,jade)[(j+k)%3],12)
            m.cylinder((a,y-.486,z+.115),.041,.055,white,12)
    m.box((x-.333,y-.445,1.39),(.115,.052,.121),screen)
    for k in range(3):
        m.box((x-.333,y-.474,1.213-.045*k),(.078,.04,.028),chrome)

def garage(m):
    if m.lod>=2: return
    # Back and side of the road garage seen as the player drives past.
    with m.local((2.85,19.329,0),pi):
        for k in (-1,0,1):
            vent(m,k*5.66,0.,4.411,3.075,.988)
        if not m.lod:
            panels(m,1.161,0,1.851,13.475,3.087,steel,13)
            reel(m,-7.45,0,1.371)
            tray(m,[(-9.381,-.237,3.62),(2.541,-.237,3.62),(9.47,-.237,3.62)])
    if m.lod: return
    for i in (-1,1):
        with m.local((2.85+i*9.782,12.74,0),i*pi/2):
            vent(m,-2.746,-.194,1.227,2.363,.872)
    reel(m,11.812,5.421,2.127)
    extinguisher(m,-6.923,4.343)
    with m.local((-8.126,4.238,0)):
        m.box((0,-.303,.06),(1.412,.416,.068),coal)
    for j in range(3):
        x=2.97+(j-1)*6.12
        for s in (-1,1):
            for n in range(7):
                m.box((x+s*2.646,1.23+.451*n,.059),(.297,.128,.012),mustard,yaw=s*.373)
    # Flashing shoes and straps above the lean-to.
    for k in (-1,1):
        for j in range(23):
            x=-6.659+j*.866
            m.box((x,12.712+k*6.961,6.151),(.062,.295,.116),steel,roll=-k*.292)
            m.cylinder((x,12.712+k*7.121,6.097),.021,.052,chrome,6,Y)
    with m.local((-9.62,10.316,5.331)):
        tray(m,[(-2.318,.712,.214),(1.676,.712,.214),(2.242,.712,.618)])

def police(m):
    if m.lod>=2: return
    with m.local((0,20.312,0),pi):
        for x in (-9.,-3.,3.,9.):
            vent(m,x,0.,3.56,3.212,1.326)
        if not m.lod:
            panels(m,0,.012,1.325,26.83,1.487,blue,25)
            tray(m,[(-12.971,-.226,2.261),(0,-.226,2.261),(12.971,-.226,2.261)])
    if m.lod: return
    # Dispatch transceiver, card reader and shielded overhead entrance.
    for i in range(8):
        m.box((-4.904+i*.797,3.424,3.707),(.719,2.387,.027),steel)
        m.cylinder((-4.904+i*.797,3.424,3.668),.075,.061,light,12)
    m.box((-4.667,3.912,1.284),(.217,.115,.379),dark,.029)
    m.box((-4.667,3.847,1.338),(.173,.014,.147),screen)
    m.box((-4.667,3.826,1.21),(.158,.033,.042),green)
    for j in range(12):
        m.box((-13.42+j*.793,7.221,6.727),(.756,.069,1.188),white)
    for x in (-6.96,-12.236):
        with m.local((x,12.63,9.827)):
            m.cylinder((0,0,.443),.108,.891,chrome)
            m.lathe((0,0,.967),V((.07,.36,.931)),[(-.152,.153),(.117,.872),(.213,.948),(.247,.952),
                     (.176,.855),(-.044,.113)],white,27,True)
            for i in range(3):
                a=i*TAU/3.
                m.beam((.862*sin(a),.861*cos(a),1.099),(.084,.212,1.732),.031,.032,steel)
            m.cylinder((.084,.212,1.762),.087,.286,blue)
    tray(m,[(-11.741,13.921,10.043),(-4.2,13.921,10.043),(3.671,13.921,10.043)])
    for x in (-12.416,-6.011):
        m.box((x,5.383,.633),(.491,.451,1.167),blue,.038)
        m.box((x,5.119,.825),(.374,.123,.181),coal)
        m.cylinder((x,5.384,1.239),.218,.046,chrome,23)

def service(m):
    if m.lod>=2: return
    with m.local((0,16.612,.135),pi):
        for x in (-6.725,0,6.725):
            vent(m,x,0,2.813,3.571,1.186)
        if not m.lod: panels(m,0,0,1.057,19.65,1.781,dark,22)
    for s in (-1,1):
        with m.local((s*10.14,8.038,.125),s*pi/2):
            vent(m,.11,-.196,3.971,1.612,.552)
    if m.lod: return
    vending(m,-7.993,5.947)
    reel(m,2.043,6.483,1.257,jade)
    extinguisher(m,-2.185,6.379)
    with m.local((10.911,13.026,.146),pi/2):
        panels(m,0,.321,1.196,4.52,2.161,steel,7)
    for u in (-8.365,-5.58,-2.79,0,2.79,5.58,8.365):
        for i in (-1,1):
            m.torus((u,i*1.477,4.947),Z,.178,.016,chrome,22,6)
            for j in range(6):
                a=TAU*j/6
                m.cylinder((u+.185*sin(a),i*1.477+.185*cos(a),4.929),.009,.02,steel,6)
    for y in (-5.137,5.137):
        tray(m,[(-9.513,y,5.061),(-4.68,y,5.061),(4.68,y,5.061),(9.56,y,5.061)])
