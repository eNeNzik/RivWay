"""Pedestrian furniture, public space and sport under the viaducts."""
from math import sin,cos,pi,radians,tan,atan2,hypot
from kit import X,Y,Z,V,TAU,coat,civil,shade
from frontage import finish,BRICK,PRECAST,SCREED
from steelwork import bolt,flange

grit=finish(SCREED,coat(0xacaa9c,.813))
capping=finish(PRECAST,coat(0xd4cbbd,.743))
red=finish(BRICK,coat(0x9d6550,.777))
ink=civil(3,0x253339,.413,.489)
brass=civil(0,0xc58d54,.39,.878)
drift=civil(2,0xb47644,.57)
teal=civil(3,0x196767,.437,.278)
post=civil(0,0x6e8589,.393,.793)
steel=coat(0xb1ad9e,.341,.881)
sea=coat(0x144a5a,.617)
sand=coat(0xdba966,.609)
amber=coat(0xec9029,.373,.3)
pale=coat(0xded7c4,.385,.276)
stripe=coat(0xf2e7d3,.65)
gap=coat(0x545550,.834)
rubber=coat(0x1e1716,.816)
seat=coat(0x5d3827,.629)
stone=civil(1,0x8b8984,.821)
glass=coat(0x5a8794,.147,.596)
glow=coat(0xfbe2ad,.256,.109,1.324)
rivet=coat(0x9fa1a1,.342,.934)

def strip(m,x,y,z,d,l,paint,yaw=0.):
    with m.local((x,y,z),yaw):
        m.poly([(-d/2,-l/2,0.),(d/2,-l/2,0.),(d/2,l/2,0.),(-d/2,l/2,0.)],paint,Z)

def standard(m):
    lod=m.lod
    n=(20,10,6)[lod]
    m.cylinder((0,0,.078),.216,.165,ink,n,bevel=.013)
    m.lathe((0,0,0),Z,[(.141,.173),(.232,.173),(.287,.127),(.62,.123),(.741,.099),
             (1.113,.086),(5.862,.057),(6.733,.049)],ink,n,True)
    m.cylinder((0,0,1.091),.096,.153,brass,n)
    m.cylinder((0,0,6.112),.081,.061,brass,n)
    if not lod:
        for i in range(6):
            a=TAU*i/6
            bolt(m,(.186*cos(a),.186*sin(a),.168),Z,.013,rivet,nut=True)
        m.box((0,-.108,.453),(.121,.041,.232),post,.02)
        m.box((0,-.119,.463),(.101,.032,.203),ink,.014)
    for i in range(2):
        with m.local(yaw=i*pi,scale=(1,1,1 if i==0 else .727)):
            p=(0.,-.991,6.486)
            m.tube([(0,0,5.966),(0,-.203,6.231),(0,-.425,6.388),
                    (0,-.652,6.469),(0,-.962,6.474)],.047,post,n)
            m.box(p,(.344,.681,.125),ink,.058)
            m.box((0,-.986,6.427),(.294,.601,.041),glow,.016)
            if lod==0:
                for j in range(10):
                    m.box((0,-.73-j*.057,6.554),(.274,.014,.034),post)
                    m.box((0,-.733-j*.057,6.402),(.278,.009,.022),ink)
                m.cylinder((0,-.842,6.571),.041,.051,glass,10)
    if lod<2:
        for z in (2.40,4.18):
            m.cylinder((0,0,z),.094,.098,ink,n)
            m.cylinder((0,.395,z),.028,.89,steel,n,Y)
            m.cylinder((0,.86,z),.039,.083,brass,n,Y)
        # Cut-out sun motif, on both faces of a slightly bowed banner.
        m.box((0,.486,3.292),(.034,.664,1.811),teal)
        for side in (-1,1):
            with m.local(yaw=pi*.5*side,loc=(.02*side,.48,3.278)):
                m.cylinder((0,-.009,.431),.219,.012,amber,24,-Y)
                for j in range(3):
                    m.box((0,-.018,.298-j*.063),(.514,.011,.031),teal)
                for j in range(3):
                    m.beam((-.22,-.027,-.132-j*.084),(.217,-.027,.051-j*.084),.017,.034,pale)
                if not lod: m.sign((0,-.036,-.557),'BAY',.183,pale,.501,bold=True)

def signal(m):
    lod=m.lod
    n=(22,12,7)[lod]
    m.cylinder((0,0,.081),.193,.181,ink,n,bevel=.018)
    m.cylinder((0,0,2.453),.076,4.695,post,n)
    m.cylinder((0,0,.383),.123,.521,ink,n)
    # The observer on the entering arm sees the light suspended over
    # that lane, with an additional pushbutton and crossing repeater.
    m.tube([(0,0,4.586),(0,.071,4.818),(0,.248,4.984),(0,.46,5.028),
            (0,2.975,5.028)],.068,ink,n)
    m.tube([(0,0,4.073),(0,1.147,5.019)],.039,post,n)
    m.box((0,2.696,5.684),(.276,.509,1.358),ink,.062)
    m.box((.143,2.696,5.684),(.031,.468,1.307),amber,.014)
    m.box((.166,2.696,5.684),(.034,.431,1.266),rubber)
    for i,tint in enumerate((0xfa2711,0xffa511,0x39ef99)):
        z=6.089-i*.402
        m.cylinder((.207,2.696,z),.173,.084,ink,n,X)
        m.cylinder((.248,2.696,z),.156,.023,glass,n,X)
        m.poly([(.262,2.696+.152*cos(j*TAU/n),z+.152*sin(j*TAU/n)) for j in range(n)],
               coat(tint,.151,.227,i+1,slot='TrafficLens'),X)
        if lod<2:
            profile=[[(x,2.696+r*cos(a*pi/n),z+r*sin(a*pi/n)) for a in range(n+1)]
                      for x,r in ((.218,.182),(.425,.191),(.426,.176),(.218,.164))]
            m.sheet(profile,ink,wrap=True)
            for j in (0,n):
                m.poly([p[j] for p in profile],ink,-Z)
    m.box((.128,0,1.263),(.172,.148,.236),amber,.029)
    m.cylinder((.219,0,1.253),.043,.037,ink,n,X)
    m.box((0,-.271,2.775),(.226,.492,.562),ink,.049)
    m.box((.121,-.271,2.775),(.041,.392,.437),rubber)
    if not lod:
        palm=coat(0xff6029,.32,.283,4,slot='TrafficLens')
        m.box((.149,-.28,2.757),(.028,.178,.133),palm,.012)
        for j in range(4):
            m.box((.159,-.345+.044*j,2.845),(.016,.033,.12-.018*abs(1-j)),palm,.008)
        m.beam((.156,-.201,2.746),(.155,-.14,2.815),.042,.027,palm)
        for z in (2.633,2.931,4.584):
            m.cylinder((0,0,z),.091,.064,ink,n)

def bench(m):
    lod=m.lod
    for s in (-1,1):
        with m.local((s*.764,0,0)):
            m.box((0,0,.058),(.216,.536,.117),post,.021)
            m.box((0,0,.236),(.106,.331,.363),ink,.033)
            m.box((0,0,.386),(.134,.614,.081),ink,.013)
            m.beam((0,.204,.314),(0,.343,.917),.091,.069,ink,.014)
            if lod==0:
                for y in (-.218,.218):
                    bolt(m,(0,y,.119),Z,.017,rivet,nut=True)
    if lod<2:
        for i in range(5):
            y=-.241+i*.118
            m.box((0,y,.448),(2.116,.109,.057),shade(drift,.883+.169*sin(i*6.89)),.013)
            if i<4:
                m.box((0,.249+i*.028,.531+.112*i),(2.116,.059,.105),drift,.009,roll=-.246)
            if not lod:
                for s in (-1,1):
                    m.cylinder((s*.76,y,.476),.011,.004,rivet,7)
        for x in (-.964,0,.964):
            m.tube([(x,-.168,.468),(x,-.207,.616),(x,-.178,.685),(x,-.116,.704),
                    (x,.202,.704),(x,.233,.647)],.023,post,9)
    else:
        m.box((0,0,.439),(2.116,.575,.064),drift)
        m.box((0,.319,.72),(2.116,.064,.452),drift,roll=-.227)

def bin_case(m):
    n=(24,14,8)[m.lod]
    m.cylinder((0,0,.476),.274,.928,ink,n,bevel=.046)
    m.cylinder((0,0,.779),.296,.071,brass,n)
    m.cylinder((0,0,.924),.29,.106,post,n)
    m.cylinder((0,0,.973),.191,.017,rubber,n)
    if m.lod!=0:return
    for i in range(18):
        with m.local(yaw=i*TAU/18):
            m.box((.271,0,.422),(.021,.072,.619),shade(drift,1+.146*cos(i*5.77)),.009)
    for v in (.16,.672):
        m.torus((0,0,v),Z,.277,.016,post,28,6)

def forecourt(m):
    # Nominal block 59 x 58 m, paired 5.5 m verges. A small setback leaves
    # a planting strip behind the sidewalk and a level route to the steps.
    m.box((0,0,-.136),(39.,39.,.272),grit,.061)
    for j in range(4):
        with m.local(yaw=j*pi/2):
            strip(m,0,17.579,.006,35.161,.173,sea)
            strip(m,0,17.292,.007,34.681,.089,sand)
            strip(m,0,18.621,.007,37.24,.159,gap)
            if m.lod==2:continue
            for k in range(-9,10):
                strip(m,1.976*k,18.361,.012,.019,2.232,gap)
                if k%2==0:
                    m.cylinder((1.976*k,18.948,.013),.163,.019,ink,10)
                    m.cylinder((1.976*k,18.948,.027),.11,.009,glow,10)
            for x in (-13.55,13.55):
                with m.local((x,17.052,0)):
                    bench(m)
            with m.local((15.031,17.085,0)):bin_case(m)
            for x in (-15.64,15.64):
                strip(m,x,15.674,.004,1.465,1.483,ink)
                if not m.lod:
                    for k in range(-5,6):
                        strip(m,x+.118*k,15.674,.009,.053,1.392,post)
                    for t in (-1,1):
                        strip(m,x,15.674+t*.481,.012,1.392,.054,rivet)

def concourse(m):
    m.box((0,0,-.117),(4.,4.,.234),grit)
    for side in (-1,1):
        strip(m,1.744*side,0,.007,.092,4.,sea)
        strip(m,1.483*side,0,.007,.028,4.,sand)
    if not m.lod:
        for j in range(-1,2):strip(m,0,1.116*j,.004,4.,.019,gap)

def pergola(m):
    m.box((0,0,-.115),(14.44,8.972,.261),grit,.041)
    m.box((0,.15,.047),(13.221,7.692,.119),red,.031)
    for j in range(4):
        with m.local((5.277 if j%2 else -5.277,2.966 if j&2 else -2.966,.104)):
            m.box((0,0,.129),(.661,.678,.284),stone,.033)
            m.box((0,0,1.638),(.351,.331,3.151),ink,.041)
            m.box((0,0,3.083),(.497,.517,.162),brass,.015)
            m.beam((0,0,2.338),(.945 if not j%2 else -.945,0,3.216),.136,.131,post)
            if not m.lod:
                for a in (-1,1):
                    for b in (-1,1):
                        bolt(m,(a*.232,b*.241,.287),Z,.023,rivet,nut=True)
            if j%2:
                with m.local((.922,-.161,0)):bin_case(m)
    for x in (-4.764,4.764):
        with m.local((x,0,.106),yaw=-pi/2 if x>0 else pi/2):
            bench(m)
    for s in (-1,1):
        m.box((0,2.966*s,3.336),(12.813,.231,.283),ink,.03)
        m.box((0,2.967*s,3.21),(9.967,.119,.038),glow)
        for x in (-2.879,0,2.879):
            with m.local((x,2.883*s,.106),yaw=0 if s>0 else pi):
                bench(m)
    for i in range(-20,21,1 if m.lod<2 else 2):
        m.box((i*.32,0,3.583),(.154,7.654,.243),shade(drift,.94+.126*sin(i*3.651)),.015,roll=.023*sin(i*.171))
        if not m.lod:
            for y in (-2.934,2.934):m.cylinder((i*.32,y,3.708),.035,.032,rivet,6)
    if m.lod<2:
        for x in (-2.21,.013,2.212):
            m.box((x,0,.429),(1.817,.925,.649),stone,.057)
            m.box((x,0,.781),(2.079,1.172,.104),drift,.033)
            for s in (-1,1):
                m.box((x,s*.836,.299),(1.916,.319,.397),ink,.062)
                m.box((x,s*.836,.528),(2.058,.416,.094),drift,.032)

def basketball(m):
    court=finish(SCREED,coat(0x226469,.781),tile=3.71)
    paint=finish(SCREED,coat(0xcc7047,.763),tile=3.317)
    m.box((0,0,-.211),(31.456,18.546,.462),stone,.082)
    strip(m,0,0,.026,31.273,18.278,paint)
    strip(m,0,0,.031,28.,15.,court)
    n=(72,38,22)[m.lod]
    def arc(x,y,r,first,last):
        m.sheet([[(x+cos(a)*k,y+sin(a)*k,.061) for k in (r-.037,r+.037)] for a in
                 [first+(last-first)*i/n for i in range(n+1)]],stripe,Z,False)
    arc(0,0,1.8,0,TAU)
    strip(m,0,0,.057,.069,15.,stripe)
    for end in (0,pi):
        with m.local(yaw=end):
            strip(m,0,7.5,.052,28.,.071,stripe)
            strip(m,14.,0,.05,.071,15.,stripe)
            strip(m,11.097,0,.037,5.689,4.89,paint)
            arc(8.2,0.,1.8,0.,TAU)
            strip(m,8.2,0,.046,.071,4.942,stripe)
            for s in (-1,1):
                strip(m,11.1,2.445*s,.044,5.78,.068,stripe)
                strip(m,13.3,6.75*s,.043,1.394,.075,stripe)
                if not m.lod:
                    for i in range(4):
                        strip(m,9.466+i*.915,s*2.548,.052,.054,.222,stripe)
            arc(12.605,0.,6.75,pi/2,3*pi/2)
            arc(12.605,0.,1.31,pi/2,3*pi/2)
            m.box((14.884,0,.477),(.811,.923,.905),ink,.15)
            m.box((14.896,0,2.194),(.227,.268,2.864),post,.037)
            m.box((13.82,0,3.578),(2.309,.142,.149),post,.029)
            m.beam((14.897,0,2.231),(13.137,0,3.544),.12,.143,steel)
            m.box((12.784,0,3.516),(.079,1.87,1.121),pale,.017)
            m.box((12.731,0,3.516),(.046,1.742,.992),glass)
            m.box((12.704,0,3.32),(.023,.601,.481),pale)
            m.box((12.691,0,3.32),(.019,.521,.4),sea)
            m.box((12.594,0,3.053),(.231,.145,.132),amber)
            m.torus((12.276,0,3.072),Z,.231,.021,amber,24,6)
            if m.lod==2:continue
            for i in range(12):
                for s in (-1,1):
                    path=[]
                    for j in range(5):
                        a=(i+s*.433*j)*TAU/12.
                        r=.231-j*.029
                        path.append((12.276+r*cos(a),r*sin(a),3.073-j*.108))
                    m.tube(path,.0053,white_rope,5)
            for x in (-10,-5,0,5,10):
                m.box((x,9.011,1.372),(.119,.121,2.7),ink,.012)
            for z in (.278,.612,1.197,2.636):
                m.box((0,9.011,z),(20.,.056,.059),post)
            if m.lod==0:
                for k in range(-63,64):
                    m.box((k*.156,9.01,1.45),(.013,.011,2.39),ink)
        with m.local(yaw=end):
            with m.local((0,8.241,.029)):bench(m)
white_rope=coat(0xb9b29a,.863)

MODELS={'CivicLamp':(standard,3),'CivicLight':(signal,3),'CivicPodium':(forecourt,3),
        'CivicPath':(concourse,2),'CivicShelter':(pergola,3),'CivicCourt':(basketball,3)}
