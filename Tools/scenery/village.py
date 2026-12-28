"""Small-scale domestic, commercial and rural details around RivWay."""
from math import sin,cos,pi,ceil
from random import Random
from kit import X,Y,Z,V,TAU,coat,civil,shade
from shop_details import chrome,steel,coal,dark,red,white,light,screen,vent,tray

sprout=coat(0x547038,.774)
terra=civil(1,0xa35937,.79)
brass=civil(0,0x926638,.535,.471)
umber=civil(2,0x674633,.742)

def bunch(m,x,y,z,rng,size,season):
    # Buds on stems with paired, folded leaves and individual flower heads.
    with m.local((x,y,z),scale=(size,size,size)):
        direction=rng.random()*TAU
        for k in range(5):
            a=direction+k*2.4
            d=V((cos(a),sin(a),0))
            side=d.cross(Z)
            base=V((0,0,0))
            centre=d*rng.uniform(.079,.176)+Z*rng.uniform(.133,.284)
            m.tube([base,centre*.51+Z*.041,centre],.0043,sprout,4)
            for j in range(3):
                u=Z.cross(side)*(.24+.249*j)+side*(1 if j%2 else -1)
                v=Z.cross(u)
                p=centre*(.207+.159*j)+Z*.024
                pts=[]
                for t in (0.,.21,.46,.716,.91,1.):
                    mid=p+u*(.159*t)+Z*(.083*sin(t*2.72)-.041*t)
                    w=.045*sin(.06+t*3.024)*(1.15-t*.306)
                    pts.append([mid-v*w,mid+Z*w*.31,mid+v*w])
                leaf=shade(sprout,rng.uniform(.691,1.219))
                m.sheet(pts,lambda i,q:shade(leaf,.831+.059*i+.043*q),Z)
            pigment=shade((red,white,coat(0xf2b853))[season%3],rng.uniform(.81,1.2))
            heading=sin(direction+2.4*k)
            f=V((.55*heading,-.657+.297*cos(direction+2.4*k),.742+.213*heading)).normalized()
            axis=f.cross(Z).normalized()
            b=f.cross(axis)
            pollen=coat(0xe1901e,.802)
            m.lathe(centre,f,[(-.008,.007),(.006,.014),(.011,.010),(.014,.003)],
                    pollen,8,True)
            count=6+season%3
            radius=.047+.006*season+.006*cos(k+direction)
            # Individually folded petals share the dark throat. A curled
            # outer edge catches the light along the drooping flower heads.
            for j in range(count):
                a=j*TAU/count+direction
                u=axis*cos(a)+b*sin(a)
                v=f.cross(u)
                rows=[]
                for t,w in ((.098,.061),(.532,.238),(.85,.224),(1.,.061)):
                    middle=centre+radius*(u*t+f*(.359*t-.124*t*t*t+.046*sin(3.*j)*t))
                    rim=middle+radius*f*w*.327
                    rows.append([rim-v*(radius*w),middle,rim+v*(radius*w)])
                m.sheet(rows,lambda i,q:shade(pigment,(.794+.106*i)*(1.+.054*cos(j+q))),f)
            if k%2:
                bud=centre*.56+side*.078+Z*.061
                m.tube([centre*.31,bud],.003,sprout,4)
                m.lathe(bud,f,[(-.01,.007),(.001,.014),(.021,.004)],shade(pigment,.727),7,True)

def herb_box(m,x,y,z,mat):
    m.box((x,y,z),(1.918,.339,.276),mat,.035)
    m.box((x,y,z+.139),(1.816,.297,.036),umber)
    m.box((x,y-.168,z+.081),(1.977,.048,.065),shade(mat,1.214))
    rng=Random(192+int(x*73+z*12))
    for k in range(8):
        bunch(m,x-.796+.228*k,y-.021,z+.112,rng,rng.uniform(.693,1.139),rng.randint(0,2))
    for s in (-1,1):
        m.box((x+s*.674,y-.188,z),(.049,.037,.284),steel)
        m.beam((x+s*.674,y-.104,z-.123),(x+s*.674,y+.273,z-.408),.063,.046,dark)

def path_garden(m):
    rng=Random(192)
    for j in range(16):
        x=rng.uniform(-.641,.645)
        y=rng.uniform(-.474,.471)
        with m.local((x,y,.547),yaw=rng.random()*TAU):
            bunch(m,0,0,0,rng,rng.uniform(1.163,1.932),rng.choice([2,0,0,1]))
    for s in (-1,1):
        for t in (-1,1):
            m.box((s*.706,t*.557,.233),(.131,.128,.507),steel,.033)
            m.cylinder((s*.706,t*.63,.374),.023,.02,chrome,7,Y)

def chimney(m,x,y,z):
    m.box((x,y,z+.057),(1.051,.689,.096),steel)
    for s in (-1,1):
        u=x+.246*s
        m.cylinder((u,y,z+.208),.162,.264,terra,16)
        m.cylinder((u,y,z+.356),.184,.047,dark,18)
        for k in range(6):
            a=TAU*k/6
            m.box((u+.151*cos(a),y+.151*sin(a),z+.457),(.018,.023,.177),steel)
        m.lathe((u,y,z+.524),Z,[(0,.202),(.027,.219),(.173,.015)],dark,18,True)

def cottage(m,w,d,h,inn):
    if m.lod:return
    # A utility inlet, ceramic disconnects, cable drops, meter and wall tap.
    with m.local((-w*.5,-.233*d,.29),-pi/2):
        m.box((0,-.144,1.481),(.491,.218,.671),steel,.021)
        m.cylinder((0,-.286,1.557),.159,.153,chrome,17,Y)
        m.cylinder((0,-.372,1.557),.127,.034,white,17,Y)
        for i in range(5):
            m.box(((i-2)*.032,-.395,1.556),(.024,.016,.053),dark)
        for s in (-1,1):
            m.tube([(s*.144,-.17,-.061),(s*.144,-.176,1.384),(s*.146,-.131,h-.739),
                    (s*.157,-.511,h-.364)],.016,chrome)
        for j in range(6):
            m.box((0,-.152,.357+j*(h-.724)/6),(.364,.063,.036),steel)
        m.cylinder((.462,-.139,.53),.029,.281,brass,9,Y)
        m.cylinder((.462,-.256,.509),.028,.187,brass,10)
        m.torus((.462,-.256,.607),Z,.069,.013,red,13,6)
    # Hand-joined braces under the front gable.
    for side in (-1,1):
        for edge in (-1,1):
            x=side*(w*.5-.49)
            m.beam((x,edge*(d*.5+.12),h-.813),(x,edge*(d*.5+.381),h+.173),.144,.168,umber)
            m.cylinder((x,edge*(d*.5+.247),h-.641),.043,.053,chrome,6,Y)
    if inn:
        tray(m,[(-.431*w,.496*d,h-.956),(.11*w,.496*d,h-.956),(.398*w,.496*d,h-.956)])

def market(m,w,d,cafe):
    if m.lod: return
    if cafe:
        # Repeated cups and saucers, right on the terrace tables.
        for s in (-1,1):
            for j in (0,1):
                with m.local((s*(2.38+j*2.784),-d*.5-2.33,.756)):
                    for x in (-.227,.227):
                        m.cylinder((x,0,.011),.088,.016,white,18)
                        m.lathe((x,0,.047),Z,[(-.026,.043),(.059,.062),(.067,.064),(.062,.059),(-.017,.041)],white,16)
                        m.torus((x+.056,0,.069),Y,.035,.008,white,16,5)
                        m.cylinder((x,0,.089),.05,.006,umber,16)
                    m.cylinder((0,.166,.083),.034,.166,red,14)
                    m.cylinder((0,.166,.177),.017,.029,chrome)
    else:
        with m.local((7.471,-d*.5-2.596,0)):
            m.box((0,0,.693),(.918,.443,1.41),dark,.03)
            for k in range(3):
                m.box((0,-.161,.271+k*.357),(.851,.207,.267),shade(umber,1.182),roll=.291)
                for i in range(7):
                    x=(i-3)*.111
                    m.ellipse((x,-.201,.372+.357*k),(.059,.057,.056),[red,terra,sprout][k],9,5)
            m.box((0,-.231,1.309),(.784,.053,.219),white)
            m.sign((0,-.271,1.318),'LOCAL',.093,coal,.707,bold=True)
    # Sunshade spring hinges, front rail and sewn vertical braid.
    width=w*.5-1.82
    for s in (-1,1):
        x=s*(w*.25+.274)
        m.cylinder((x,-d*.5-.105,3.146),.073,width+.118,chrome,12,X)
        for k in (-1,1):
            u=x+width*.434*k
            a=V((u,-d*.5-.134,2.94))
            b=a+V((.467*k,-.673,-.103))
            c=V((u,-d*.5-1.424,2.672))
            m.beam(a,b,.053,.043,chrome)
            m.beam(b,c,.052,.044,chrome)
            m.cylinder(b,.055,.084,dark,13)
            m.cylinder(c,.037,.091,chrome,10,X)

def highrise(m,w,d,roof,gap,modern):
    if m.lod>=2:return
    x=w/2-gap-2.415
    y=d/2-gap-2.539
    # Parapet access with cross-braced roof plant and extraction stack.
    for s in (-1,1):
        if not m.lod:
            with m.local((s*x,-y,roof+.213)):
                m.box((0,0,.243),(2.367,2.112,.173),steel)
                for i in (-1,1):
                    m.box((i*.861,0,.113),(.167,1.867,.212),dark)
                m.cylinder((0,0,.831),.77,1.167,steel,22)
                for j in range(3):
                    m.cylinder((0,0,.76+j*.236),.786,.059,chrome,22)
                m.lathe((0,0,1.403),Z,[(0,.738),(.467,.534),(.511,.596),(.582,.593),
                        (.599,.504),(.296,.47)],dark,22)
                m.cylinder((0,0,1.694),.471,.041,coal,21)
                for k in range(7):
                    m.box((0,.122*(k-3),2.007),(.913-.036*(k-3)**2,.026,.024),chrome)
        for k in (-1,1):
            m.box((s*(w/2-gap-.37),k*y,roof+.641),(.231,.224,.841),steel)
            m.cylinder((s*(w/2-gap-.37),k*y,roof+1.102),.122,.233,red)
    if m.lod:return
    tray(m,[(-x,-y,roof+.561),(0.,-y,roof+.561),(x,-y,roof+.561)])
    # Lobby handrails, socket bolts and six downlights in the entrance.
    for s in (-1,1):
        for j in range(3):
            m.cylinder((s*(.618+1.073*j),-d*.5-2.376,2.982),.098,.063,chrome,13)
            m.cylinder((s*(.618+1.073*j),-d*.5-2.376,2.941),.079,.034,light,13)
        for k in range(12):
            a=k*TAU/12.
            m.cylinder((3.21*s+.245*cos(a),-d*.5-2.624+.245*sin(a),.097),.036,.157,steel,7)
        m.cylinder((s*3.21,-d*.5-2.624,.078),.294,.151,chrome,24)
    if modern:
        for j in (-1,1):
            with m.local((j*.38*w,d*.5,2.144),pi):
                vent(m,0,-.236,.365,2.341,.615)

def inn_numbers(m,x,y,z):
    m.box((x,y-.121,z),(.357,.128,.522),steel,.02)
    m.box((x,y-.191,z+.076),(.296,.025,.206),screen)
    for i in range(3):
        for j in range(3):
            m.box((x+(j-1)*.079,y-.207,z-.061-i*.062),(.039,.051,.033),chrome)

def bolts(m,radius,height,count,tint=chrome,scale=1.):
    for i in range(count):
        a=TAU*i/count
        d=V((sin(a),cos(a),0.))
        p=d*radius+Z*height
        m.cylinder(p,.037*scale,.063*scale,tint,7,d)

def tank(m,h):
    if m.lod:return
    for k in range(6):
        bolts(m,5.681,h+.42+k*1.416,74)
    for i in range(20):
        angle=TAU*i/20
        with m.local(yaw=angle):
            m.beam((0,.722,h+10.024),(0,5.976,h+7.723),.076,.063,chrome)
            m.box((0,5.508,h+3.979),(.072,.077,7.127),steel)
    for s in (-1,1):
        m.cylinder((s*.371,-2.547,h+2.21),.178,14.71,steel,12)
        m.tube([(s*.371,-2.54,h-3.177),(s*.371,-1.857,h-3.981),(s*.371,-1.122,h-3.981),
                (s*.371,-.841,h-4.223),(s*.371,-.841,.094)],.146,chrome,12)
        for k in range(6):
            m.cylinder((s*.371,-.841,1.367+1.786*k),.177,.066,steel)
    for j in range(10):
        m.tube([(.486*cos(k*pi/12),-7.217-.563*sin(k*pi/12),2.37+j*1.417)
                for k in range(13)],.029,steel,6)
    for i in range(1,6):
        m.cylinder((.486*cos(i*pi/6),-7.217-.563*sin(i*pi/6),8.742),.013,12.786,chrome,6)

def light_tower(m):
    if m.lod:return
    for j in range(18):
        with m.local(yaw=j*TAU/18):
            m.tube([(0,.249,35.29),(0,1.217,34.662),(0,2.183,33.716),
                    (0,3.317,33.049)],.034,brass,6)
            for z in (28.127,29.611,32.271):
                r=4.36 if z<29 else 2.568
                m.cylinder((0,r,z),.043,.127,chrome,6,Y)
    for i in range(36):
        with m.local(yaw=i*TAU/36):
            m.box((0,3.451,28.558),(.044,1.826,.052),steel)
    m.tube([(0,3.137,25.93),(0,3.69,27.641),(0,4.109,27.746),
            (0,4.114,30.63),(0,4.42,31.21),(0,5.955,31.211)],.061,steel)
    m.cylinder((0,5.843,31.083),.071,.241,chrome)
    m.cylinder((0,5.843,30.764),.012,.461,coal)
    m.torus((0,5.843,30.5),X,.089,.029,dark,13,6)

def mill(m):
    if m.lod:return
    for h,r in ((.57,2.93),(2.14,2.488),(17.18,2.198),(39.49,1.742),(63.76,1.476)):
        bolts(m,r,h,54,steel,.84)
    for s in (-1,1):
        m.box((s*.986,2.873,67.843),(.933,.951,.126),steel)
        for j in range(8):
            m.box((s*.986,2.447+.117*j,67.944),(.853,.059,.131),chrome,roll=.231)
        m.cylinder((s*.967,.77,68.332),.024,2.241,chrome)
        m.tube([(s*.967,.77,69.389),(s*.967,.998,69.477),(s*.967,1.487,69.478)],.039,dark)
        for k in (0,1,2):
            m.tube([(s*.967,1.439,69.478),(s*.967+.293*cos(k*2.094),1.441+.293*sin(k*2.094),69.48)],
                   .011,steel,6)
            m.ellipse((s*.967+.286*cos(k*2.094),1.442+.286*sin(k*2.094),69.478),(.059,.059,.048),dark)
    m.cylinder((0,0,.504),2.924,.219,steel,46)
    for j in range(36):
        a=TAU*j/36
        m.cylinder((2.824*cos(a),2.824*sin(a),.677),.046,.172,chrome,6)
