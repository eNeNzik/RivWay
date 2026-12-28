"""RivWay road tunnels. Walls, ventilation and two portal cross sections.

Every dimension uses metres. A gate faces -X. Origin lies on the road
centreline at pavement height. Wide sections preserve the scale of doors,
tiles, ceiling fixtures, hand rails and safety equipment.
"""
from functools import partial
from kit import V,X,Y,Z,pi,TAU,sin,cos,civil,shade
from steelwork import zinc,silver,iron,steel,dark,orange,paint,white,bolt,scupper
from landmarks import rail

concrete=civil(1,0xaba89e,.854,tile=2.68)
marble=civil(1,0xd3d0c0,.751,tile=3.16)
plinth=civil(1,0x585d59,.923,tile=2.47)
stain=civil(1,0x31373b,.887,tile=1.83)
chalk=civil(3,0xeae7db,.392,.06,.036,tile=1.39)
alabaster=civil(3,0xd5d9d2,.38,.04,.024,tile=1.42)
blue=civil(3,0x205269,.34,.176,tile=2.38)
graphite=civil(0,0x1e262c,.461,.322,tile=2.09)
tin=civil(0,0x87969f,.354,.605,tile=1.67)
pipe=civil(3,0x9f3723,.42,.241,tile=1.36)
orange_red=civil(3,0xde3b18,.327,.148,.127,tile=1.194)
black=civil(0,0x090f12,.747,.129,tile=1.81)
lamp=civil(0,0xffe9c3,.216,.087,3.216)
led=civil(0,0xf0f9ff,.129,.128,1.371)
stop=civil(0,0xff2b17,.151,.103,3.421)
go=civil(0,0x51ffae,.182,.087,3.214)
green=civil(3,0x076953,.446,.137,.114,tile=1.318)
gold=civil(3,0xe6a42d,.389,.181,.093,tile=1.234)

navy=civil(3,0x17313c,.405,.218,tile=1.4)

def return_ring(m,y,x,width,offset,depth,tone,*,n=60):
    # Closed elliptic return with true vertical haunches down to the plinth.
    n=max(16,n//(m.lod+1))
    def edge(delta,x):
        ry=y+offset+delta
        rz=5.6+offset+delta
        return [(x,ry,-1.72)]+[(x,ry*cos(i*pi/n),3.9+rz*sin(i*pi/n))
              for i in range(n+1)]+[(x,-ry,-1.72)]
    a=x-depth*.5
    b=x+depth*.5
    p,q,r,t=edge(0,a),edge(width,a),edge(width,b),edge(0,b)
    m.sheet([p,q],tone,-X,smooth=False)
    m.sheet([r,t],tone,X,smooth=False)
    def normal(i,j):
        a=pi*min(n,max(0,j-.5))/n
        return V((0,cos(a),sin(a)))
    m.sheet([t,p],tone,lambda i,j:-normal(i,j))
    m.sheet([q,r],tone,normal)
    for i in (0,-1):
        m.poly((p[i],t[i],r[i],q[i]),tone,-Z)

def downlight(m,side):
    # Portal lane-control enclosure with a matrix of individual LED lenses.
    m.box((0,0,0),(.412,1.316,1.232),iron,.067)
    m.box((-.187,0,0),(.136,1.223,1.142),black,.032)
    m.box((-.131,0,.653),(.677,1.432,.081),graphite,.023)
    m.box((.118,0,1.058),(.142,.144,1.229),steel)
    if not m.lod:
        for s in (-1,1):
            m.box((-.247,s*.636,0),(.228,.042,1.263),steel,.011)
            for k in (-1,1): bolt(m,(-.221,s*.581,k*.521),-X,.023,zinc)
        for i in range(17):
            y=(i-8)
            for j in range(17):
                z=j-8
                arrow=abs(y)<=1 and -6<=z<=7 or abs(z+7-abs(y))<1.65 and abs(y)<=7
                on=arrow if side>0 else abs(abs(y)-abs(z))<=1 and abs(y)<=7 and abs(z)<=7
                tone=(go if side>0 else stop) if on else dark
                m.cylinder((-.265,.061*y,.061*z),.025,.029,tone,8 if on else 4,X)
    elif side>0:
        m.box((-.279,0,.033),(.044,.139,.84),go)
        for k in (-1,1):
            m.beam((-.281,0,-.418),(-.281,k*.416,.001),.115,.105,go)
    else:
        for k in (-1,1):
            m.beam((-.281,-.416*k,-.424),(-.281,.416*k,.424),.117,.124,stop)

def wing(m,y):
    # Plan-view splay. The coping, weeps and partly buried heel follow it.
    with m.local((-.917,y+5.16,0),pi*.7716):
        m.box((3.196,0,3.129),(7.774,.859,13.722),concrete,.117)
        m.box((3.196,0,10.173),(7.932,1.141,.542),marble,.063)
        m.box((3.186,0,9.814),(7.854,.911,.114),dark)
        m.box((3.17,0,.164),(7.997,1.198,1.494),plinth,.103)
        for x in (.419,2.491,4.564,6.638):
            m.box((x,.429,5.274),(.047,.043,9.128),stain)
            if not m.lod:
                for z in (1.372,4.834):
                    m.cylinder((x+.416,.477,z),.131,.176,iron,12,Y)
                    m.cylinder((x+.416,.571,z),.09,.018,black,12,Y)
                for z in (2.317,5.928,9.112):
                    m.cylinder((x+.178,.448,z),.067,.047,stain,8,Y)
        if m.lod<2:
            for z in (3.632,6.688):
                m.box((3.189,.428,z),(7.694,.031,.042),stain)
            rail(m,(.491,.327,10.477),(6.801,.327,10.477),6)

def face_details(m,y,s):
    outer=y+5.677
    m.box((0,y+3.654,5.057),(3.137,4.098,19.371),concrete,.103)
    m.box((-.087,outer-.28,4.138),(3.641,.761,20.937),marble,.118)
    m.box((-.201,y+2.807,.189),(3.506,5.416,1.606),plinth,.068)
    m.box((-1.912,y+5.376,6.772),(.088,.457,13.694),blue)
    wing(m,y)
    # Each side of the bore has its own sacrificial hazard marking.
    m.box((-1.84,y+.193,1.39),(.963,.621,2.934),paint,.066)
    m.box((-2.332,y+.18,1.452),(.032,.549,2.743),gold)
    if m.lod<2:
        for j in range(6):
            m.box((-2.356,y+.18,.324+j*.443),(.022,.603,.191),graphite,roll=pi*.124)
        m.box((-2.354,y+.18,2.616),(.043,.478,.136),white)
        m.cylinder((-1.884,y+.183,2.952),.173,.149,iron,12)
        m.cylinder((-1.884,y+.183,3.119),.156,.275,orange,16)
        for k in range(2):
            m.cylinder((-1.884,y+.183,3.048+k*.136),.169,.033,zinc,16)
    for w in (2.474,3.871):
        m.box((-1.571,y+w,7.467),(.047,.049,13.519),stain)
    for h in (2.616,5.705,8.779,11.812):
        m.box((-1.572,y+3.471,h),(.045,3.794,.045),stain)
    if m.lod>1: return
    m.box((-1.653,y+3.119,4.188),(.273,1.492,2.018),iron,.042)
    m.box((-1.813,y+3.119,4.188),(.073,1.413,1.943),white,.022)
    m.box((-1.866,y+3.119,4.188),(.055,1.33,1.859),green,.033)
    with m.local((-1.905,y+3.119,4.592),scale=(1,s,1)):
        m.sign((0,0,0),'SOS',.389,led,1.13,-pi/2,True)
    for w,h in ((.661,.191),(.191,.661)):
        m.box((-1.916,y+3.117,3.837),(.037,w,h),led)
    # Drainage run with the shoe turned toward a catch basin.
    m.tube([(-1.604,y+4.373,14.211),(-1.838,y+4.373,13.898),
            (-1.838,y+4.373,1.357),(-1.927,y+4.373,1.151),
            (-2.184,y+4.373,1.095)],.121,iron,10)
    scupper_y=y+2.961
    with m.local((-1.961,scupper_y,.529),-pi/2):
        scupper(m,0,0,0,.84,.266)
    if m.lod: return
    for j in range(9):
        h=1.544+j*1.442
        m.box((-1.725,y+4.373,h),(.38,.462,.103),steel,.014)
        m.cylinder((-1.84,y+4.373,h+.052),.141,.112,zinc,12)
        for k in (-1,1):
            bolt(m,(-1.912,y+4.373+.186*k,h),-X,.023)
    for k in range(4):
        for j in range(7):
            m.cylinder((-1.568,y+2.162+k*.558,1.418+j*1.855),.043,.058,plinth,8,X)

def gate(m,y):
    # Infill behind the raised masonry rings. Flat pieces are split at
    # the crown, avoiding zero-area faces at the arch spring points.
    n=(56,32,18)[m.lod]
    for x in (-1.417,1.086):
        upper=[(x,(y+1.804)*cos(i*pi/n),14.696) for i in range(n+1)]
        lower=[(x,(y+1.804)*cos(i*pi/n),3.9+7.214*sin(i*pi/n)) for i in range(n+1)]
        m.sheet([lower,upper],concrete,X if x>0 else -X,smooth=False)
    for side in (-1,1):
        with m.local(scale=(1,side,1)):
            face_details(m,y,side)
        count=2 if y>10 else 1
        for j in range(count):
            with m.local((-1.131,side*(j+.641)*(y-1.9)/count,7.42)):
                downlight(m,side)
    m.box((0,0,14.813),(3.891,y*2+11.831,.582),marble,.116)
    m.box((-1.913,0,14.611),(.137,y*2+11.646,.114),blue)
    m.box((-1.476,0,11.851),(.169,y*2+10.627,.073),stain)
    # One board per named tunnel, bolted onto this neutral backplate.
    m.box((-1.678,0,13.139),(.559,17.334,1.884),iron,.101)
    m.box((-1.989,0,13.147),(.117,17.118,1.682),tin,.029)
    m.socket('Name',(-2.029,0,13.148))
    for x,r,d,w,mat in ((-.39,-.104,3.277,1.983,stain),(-1.84,-.023,.873,.258,marble),
                       (-2.199,.241,.192,.141,blue),(-1.978,.414,.883,.294,marble),
                       (-1.96,.721,.341,.146,black),(-1.873,.892,.849,.724,marble),
                       (-1.446,1.663,.611,.167,plinth)):
        return_ring(m,y,x,w,r,d,mat)
    if m.lod>1: return
    rail(m,(-1.317,-y-5.244,15.119),(-1.317,y+5.244,15.119),26 if y<10 else 33)
    for h in (12.023,13.176,14.223):
        for k in (-1,1):
            m.box((-1.409,k*(y+9.479)*.5,h),(.056,y-7.836,.037),stain)
    for spot in (-7.062,-3.536,0,3.536,7.062):
        m.beam((-1.517,spot,14.289),(-2.834,spot,14.527),.143,.104,iron)
        m.box((-2.853,spot,14.384),(.427,1.264,.173),tin,.044,pitch=-.272)
        m.box((-2.829,spot,14.287),(.313,1.116,.057),lamp,pitch=-.272)
        if not m.lod:
            for k in (-1,1):
                m.box((-2.795,spot+k*.59,14.423),(.312,.059,.301),iron,.016)
            for i in range(6):
                m.box((-2.841,spot+(i-2.5)*.164,14.502),(.351,.069,.11),steel,pitch=-.272)
    # Segment joints run radially across the inner and outer precast courses.
    count=32 if y>10 else 24
    for i in range(1,count):
        theta=i*pi/count
        for a,b,x in ((.429,.692,-2.427),(.904,1.626,-2.304)):
            m.beam((x,(y+a)*cos(theta),3.9+(5.6+a)*sin(theta)),
                   (x,(y+b)*cos(theta),3.9+(5.6+b)*sin(theta)),.027,.027,plinth)
        if not m.lod and i%2:
            for d in (1.022,1.462):
                m.cylinder((-2.309,(y+d)*cos(theta),3.9+(5.6+d)*sin(theta)),.039,.036,plinth,8,X)

def plate(m,index,name):
    m.box((0,0,0),(.117,16.941,1.553),blue,.041)
    m.box((-.066,-7.285,0),(.029,1.819,1.353),marble,.012)
    m.box((-.071,7.619,0),(.029,.918,1.356),navy)
    m.sign((-.083,-7.283,.002),'T%02d'%index,.562,blue,1.542,-pi/2,True)
    m.sign((-.069,.266,.013),name,.829,led,11.478,-pi/2,True)
    for d in (-1,1):
        m.box((-.069,0,.703*d),(.021,16.749,.031),white)
        m.beam((-.101,7.266,d*.289),(-.101,7.601,d*.417),.051,.077,led)
        m.beam((-.101,7.601,d*.417),(-.101,7.931,d*.289),.051,.077,led)
    if m.lod: return
    for y in (-8.341,-6.238,-3.445,0,3.445,6.238,8.347):
        for d in (-1,1): bolt(m,(-.059,y,.621*d),-X,.028)

def light_bar(m,loc,angle):
    with m.local(loc,roll=angle):
        m.box((0,0,.203),(12.693,.23,.297),iron)
        for x in (-1.982,1.982):
            m.box((x,0,.053),(3.869,.51,.214),steel,.034)
            m.box((x,0,-.053),(3.841,.448,.061),black)
            m.box((x,0,-.084),(3.764,.392,.06),lamp)
            if m.lod: continue
            for d in (-1,1):
                m.box((x,d*.212,-.074),(3.764,.027,.123),zinc)
            for k in range(6):
                m.box((x+(k-2.5)*.632,0,-.105),(.034,.534,.128),iron)
            for k in range(2):
                m.box((x,(k-.5)*.198,-.116),(3.76,.011,.019),tin)
        if m.lod>1: return
        for x in (-4.49,-1.684,1.684,4.49):
            m.box((x,0,.636),(.13,.111,.772),iron)
            m.box((x,0,.444),(.201,.544,.062),zinc)
            if not m.lod:
                for k in (-1,1): bolt(m,(x,k*.227,.414),-Z,.022)

def wall(m):
    # Centre of the tiled wall lies 46 cm inside the reinforced shell.
    m.box((0,.111,1.298),(12.78,.203,3.904),plinth)
    m.box((0,-.021,.312),(12.453,.151,1.474),stain)
    if not m.lod:
        for j in range(7):
            for i in range(20):
                z=1.157+j*.294
                value=(i*73+j*131+3*i*j)%11
                tint=alabaster if j!=5 else blue
                m.box(((i-9.5)*.6,-.019,z),(.589,.07,.283),shade(tint,.963+.0069*value))
    else:
        m.box((0,-.019,2.04),(12.217,.071,2.071),alabaster)
        m.box((0,-.058,2.627),(12.278,.019,.296),blue)
    for z,h,mat in ((.576,.081,gold),(.887,.127,blue),(2.434,.038,orange),(2.841,.039,zinc)):
        m.box((0,-.093,z),(12.184,.093,h),mat)
    # The expansion joint and lamp are at one end of each short run.
    m.box((-5.973,-.061,2.032),(.155,.122,2.173),iron)
    m.box((0,-.078,3.143),(12.699,.377,.147),steel)
    m.box((0,-.074,3.271),(12.69,.516,.136),graphite)
    if m.lod>1: return
    for z,mat,r in ((3.604,pipe,.107),(3.907,steel,.079),(4.133,dark,.088)):
        m.cylinder((0,-.086,z),r,12.68,mat,12 if not m.lod else 6,X)
        if not m.lod:
            for x in (-3.22,3.22):
                m.cylinder((x,-.086,z),r*1.39,.072,zinc,12,X)
                m.cylinder((x+.069,-.086,z),r*1.093,.079,graphite,12,X)
    for x in (-4.532,-1.538,1.538,4.532):
        m.box((x,-.102,3.839),(.147,.327,1.209),iron)
        m.box((x,-.088,1.332),(.219,.096,.368),iron,.021)
        m.box((x,-.149,1.327),(.167,.044,.301),lamp,.011)
        if m.lod: continue
        for z in (3.617,3.901,4.107):
            m.box((x,-.276,z),(.313,.066,.072),zinc,.013)
            for k in (-1,1): bolt(m,(x+k*.117,-.31,z),-Y,.018,steel)
        for z in (1.175,1.344,1.518):
            m.box((x,-.177,z),(.224,.037,.022),steel)
        m.box((x,-.125,1.599),(.229,.191,.053),graphite)
        scupper(m,x,-.102,.268,.592,.198,6)
    if not m.lod:
        for x in (-5.872,0,5.872):
            m.box((x,-.396,3.272),(.101,.204,.217),iron)
            m.box((x,-.511,3.261),(.179,.037,.059),white)
        for y in (-.279,.051): m.cylinder((0,y,3.424),.024,12.514,zinc,8,X)

def lining(m,y):
    for side in (-1,1):
        with m.local(scale=(1,side,1)):
            with m.local((0,y-.46,0)): wall(m)
            light_bar(m,(0,y*.588,7.646),.306 if y<10. else .223)
            # Inner runs carry low-voltage wiring and small detectors.
            if m.lod<2:
                m.cylinder((0,2.531,9.041),.091,12.527,iron,8,X)
                m.cylinder((0,2.744,9.051),.056,12.528,tin,8,X)
                for x in (-4.442,0,4.442):
                    m.box((x,2.644,9.211),(.098,.581,.569),graphite)
    return_ring(m,y,-5.93,.292,-.189,.232,stain,n=48)
    if m.lod<2:
        return_ring(m,y,-5.939,.103,-.229,.089,steel,n=48)

def refuge(m):
    # Pillar-mounted help point and fire cabinet. Face points towards -Y.
    m.box((0,.049,1.922),(1.896,.202,1.999),iron,.042)
    m.box((0,-.041,1.924),(1.862,.113,1.93),marble,.036)
    m.box((0,-.126,2.643),(1.793,.087,.457),green,.028)
    m.sign((0,-.184,2.642),'SOS',.328,led,.954,0,True)
    for x in (-.694,.694):
        for w,h in ((.274,.068),(.068,.274)):
            m.box((x,-.176,2.633),(w,.039,h),led)
    m.box((.374,-.112,1.697),(.884,.121,1.274),pipe,.031)
    m.box((.376,-.184,1.694),(.817,.082,1.194),orange_red,.037)
    m.box((-.443,-.126,1.835),(.691,.139,.982),gold,.046)
    if m.lod>1: return
    m.box((.429,-.217,1.754),(.477,.066,.902),black,.03)
    m.cylinder((.458,-.27,1.712),.104,.53,pipe,16,Z,.033)
    m.cylinder((.458,-.272,1.641),.107,.208,white,16)
    m.cylinder((.458,-.27,2.),.034,.096,zinc,12)
    m.box((.512,-.271,2.052),(.156,.036,.033),iron)
    m.tube([(.453,-.27,2.029),(.314,-.268,2.029),(.266,-.268,1.951),
            (.284,-.27,1.506)],.016,iron,8)
    m.box((-.47,-.213,1.824),(.391,.079,.677),graphite,.037)
    m.box((-.44,-.249,1.897),(.198,.054,.221),led)
    m.box((-.667,-.278,1.851),(.097,.076,.521),black,.033)
    for z in (1.588,2.114):
        m.box((-.667,-.308,z),(.162,.131,.133),dark,.029)
    if m.lod: return
    for i in range(3):
        for j in range(3):
            m.box((-.54+j*.073,-.262,1.608+i*.066),(.051,.037,.039),silver,.009)
    for z in (1.279,1.982):
        m.cylinder((.806,-.268,z),.034,.168,silver,10,Z)
        for x in (-.829,.85): bolt(m,(x,-.1,z+.273),-Y,.016)
    m.cylinder((.081,-.256,1.759),.029,.244,zinc)
    for z in (1.646,1.875):
        m.cylinder((.081,-.231,z),.026,.086,tin,12,Y)
    m.box((0,-.148,2.979),(2.071,.382,.079),iron,.022)
    m.box((0,-.238,2.921),(1.872,.119,.053),lamp)
    for s in (-1,1):
        m.box((s*.991,-.044,2.476),(.187,.143,.714),graphite,.017)
        m.box((s*.991,-.134,2.467),(.101,.053,.581),led)

def ventilation(m):
    # Reverse-flow twin jet fans. Duct and guard stay fixed.
    for side in (-1,1):
        with m.local((0,side*1.72,7.853)):
            m.socket('Fan'+('L' if side<0 else 'R'),(0,0,0))
            n=(40,20,12)[m.lod]
            m.cylinder((0,0,0),.633,3.44,tin,n,X)
            for k in (-1,1):
                with m.local(scale=(k,1,1)):
                    # Rolled lip with a dark recess for the spinning impeller.
                    m.lathe((0,0,0),X,[(1.653,.636),(2.046,.673),(2.131,.649),
                           (2.154,.613),(2.123,.57)],zinc,n)
                    m.lathe((0,0,0),X,[(2.123,.57),(2.04,.545),(1.701,.54)],iron,n)
                    m.cylinder((1.733,0,0),.55,.049,black,n,X)
                    m.cylinder((1.868,0,0),.118,.296,steel,n,X)
                    m.cylinder((2.011,0,0),.092,.107,zinc,16,X,.039)
                    for x in (.752,1.541):
                        m.cylinder((x,0,0),.676,.131,graphite,n,X)
                    m.box((1.536,0,.853),(.241,.257,1.411),iron)
                    m.box((1.537,0,1.444),(.419,.961,.151),steel)
                    if m.lod>1: continue
                    for d in (-1,1):
                        m.beam((1.539,.454*d,.467),(1.539,.313*d,1.437),.097,.113,zinc)
                        m.box((1.533,d*.512,.508),(.212,.188,.127),iron)
                    for i in range(7):
                        a=i*TAU/7.
                        m.beam((2.08,.076*cos(a),.076*sin(a)),
                               (2.089,.584*cos(a),.584*sin(a)),.022,.021,dark)
                    m.torus((2.084,0,0),X,.353,.014,steel,28,5)
                    if m.lod: continue
                    m.torus((2.086,0,0),X,.483,.009,steel,36,5)
                    m.torus((2.082,0,0),X,.134,.014,zinc,24,5)
                    for i in range(14):
                        a=(i+.37)*TAU/14
                        bolt(m,(2.147,.617*cos(a),.617*sin(a)),X,.013,silver,phase=a)
                    for i in range(6):
                        a=(i+.56)*TAU/6
                        v=V((0,cos(a),sin(a)))
                        bolt(m,X*1.541+v*.676,v,.024,nut=True)
            if not m.lod:
                m.box((.21,0,-.647),(.861,.427,.048),graphite,.009)
                m.box((.24,0,-.672),(.767,.351,.023),chalk)
                for i in range(7):
                    m.box((.157+(i-3)*.068,0,-.686),(.017,.17,.0093),iron)
                m.tube([(.611,.317,.549),(.641,.423,.724),(.741,.493,.931),
                        (1.317,.488,1.053),(1.538,.377,1.228)],.039,black,8)

def rotor(m):
    # Individual swept aerofoils mounted at either end of the same shaft.
    for k in (-1,1):
        with m.local((k*1.917,0,0),scale=(k,1,1)):
            m.cylinder((0,0,0),.168,.138,steel,24 if not m.lod else 12,X,.023)
            for i in range(9):
                with m.local(roll=i*TAU/9):
                    if m.lod:
                        m.beam((0,.117,-.03),(0,.471,.174),.054,.137,zinc)
                        continue
                    path=[]
                    for j in range(8):
                        t=j/7.
                        r=.124+.391*t
                        a=.492*t*t
                        d=V((0,cos(a),sin(a)))
                        lateral=X.cross(d)
                        h=.073-.036*t
                        w=.047+.043*t
                        path.append([d*r+lateral*(w*u)+X*(v*h) for u,v in
                                     ((-.84,-.88),(-1,-.81),(-.4,.02),(.414,.702),(.943,.891),
                                      (1.,.761),(.436,.471),(-.373,-.193))])
                    m.sheet([ring[::-1] for ring in path],shade(silver,1.061 if i%3 else .91),ring=True,cap=True)
    m.socket('Shaft',(0,0,0))

NAMES=('NORTH FORK','EAST RIDGE','SOUTH SHORE','SNAKE PASS','LUNA CREST','WEST CAPE')
TUNNELS={'TunnelGate':(partial(gate,y=8.9),3),'TunnelGateWide':(partial(gate,y=12.9),3),
         'TunnelRib':(partial(lining,y=8.9),3),'TunnelWideRib':(partial(lining,y=12.9),3),
         'TunnelFan':(ventilation,3),'TunnelRotor':(rotor,2),'TunnelHelp':(refuge,3)}
for i,name in enumerate(NAMES,1):
    TUNNELS['TunnelPlate'+str(i)]=(partial(plate,index=i,name=name),2)
