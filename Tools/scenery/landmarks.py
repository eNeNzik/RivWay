"""Lake cable fans and the tied arch of the upper flyover.

All mounts read the same surveyed profile table as Structures::Landmarks.
The long cables and ribs use shared rings instead of overlapping segments.
The repeating damper assembly has its own unscaled LOD and rotates as a unit.
"""
from math import atan2
from kit import V,X,Y,Z,ROOT,civil,shade,sin,cos,pi,TAU
from steelwork import bolt,flange,i_section,steel,iron,dark,silver,zinc,slab,seam,paint,white,red

def profile(key):
    for raw in (ROOT/'Source'/'RivWay'/'LandmarkProfiles.inl').read_text().splitlines():
        if raw.startswith(key+'('):
            yield tuple(float(v) for v in raw.split('(',1)[1][:-1].split(','))

FAN=list(profile('RIV_STAY'))
RUN,CENTRE,WIDTH,RISE=next(profile('RIV_ARCH'))
assert len(FAN)==12
casing=civil(3,0x215668,.39,.414,tile=1.6)
edge=civil(3,0x457382,.411,.274,tile=2.26)
strand=civil(3,0xe5e2d3,.48,.159,.015,tile=1.88)
buff=civil(1,0xbcb9ab,.813,tile=3.77)
splash=civil(1,0x595e54,.831,tile=3.411)
fender=civil(0,0x171c20,.751,.047,tile=1.18)
beacon=civil(0,0xff2709,.26,.162,3.16)
road_light=civil(0,0xffc171,.26,.188,1.332)
ochre=civil(3,0xce652d,.419,.237,tile=3.12)
flash=civil(3,0xe69539,.438,.195,tile=1.97)
rust=civil(3,0x9c4220,.476,.358,tile=2.34)
navy=civil(3,0x243c4b,.402,.318,tile=3.12)
chrome=civil(0,0xd5dedc,.182,.864,tile=1.3)

def warning(m,p):
    # Aviation warning lamp, pedestal, skirt, lens and lightning cage.
    with m.local(p):
        m.cylinder((0,0,.263),.135,.594,steel,10)
        m.cylinder((0,0,.538),.296,.132,iron,12)
        m.cylinder((0,0,.747),.221,.312,beacon,16)
        if m.lod: return
        m.cylinder((0,0,.932),.273,.064,zinc,16,Z,.017)
        for i in range(5):
            a=TAU*i/5.
            m.cylinder((.246*cos(a),.246*sin(a),.767),.0134,.33,iron,6)
        for i in range(3):
            m.cylinder((0,0,.655+i*.083),.227,.023,shade(beacon,.8),16)

def rail(m,start,end,count,high=1.139):
    if m.lod>1: return
    a,b=V(start),V(end)
    for i in range(count+1):
        q=a.lerp(b,i/count)
        m.cylinder(q+Z*(high*.49),.033,high,zinc,6)
        if not m.lod:
            m.box(q,(.147,.137,.055),dark)
            m.cylinder(q+Z*.112,.045,.168,steel,8)
    for h in (.5,1.):
        m.tube([a+Z*(high*h),b+Z*(high*h)],.032 if h<.6 else .046,zinc,8)

def stay_damper(m):
    # Local +X follows the cable. Piston eyes, segmented jacket and two
    # longitudinal rods stay concentric through the full fan of inclinations.
    m.socket('Toe',(0,0,0))
    m.socket('Guide',(3.845,0,0))
    n=(32,16,8)[m.lod]
    m.lathe((0,0,0),X,[(-.251,.274),(.189,.267),(.347,.228),(.81,.211),
        (1.188,.184),(3.555,.176),(3.896,.139)],casing,n,True)
    m.cylinder((.306,0,0),.329,.12,zinc,n,X,.02)
    m.cylinder((2.851,0,0),.217,.137,paint,n,X,.017)
    if m.lod>=2: return
    flange(m,(.564,0,0),X,.304,.161,steel,10)
    flange(m,(2.377,0,0),X,.267,.119,steel,8)
    for x,r,w,mat in ((.674,.229,.062,fender),(.94,.231,.074,silver),
                      (1.099,.214,.1,iron),(1.918,.204,.056,zinc),(2.691,.209,.055,iron),
                      (3.418,.192,.163,silver),(3.562,.193,.066,fender)):
        m.cylinder((x,0,0),r,w,mat,n,X,.008)
    for s in (-1,1):
        with m.local(scale=(1,s,1)):
            # External piston and the two pinned fork ends.
            for x in (.845,2.173):
                m.box((x,.253,0),(.139,.239,.154),edge,.018)
                m.cylinder((x,.321,0),.083,.219,iron,12,Z,.009)
                if not m.lod:
                    for v in (-1,1): bolt(m,(x,.321,v*.11),v*Z,.039,nut=True)
            m.cylinder((1.561,.319,0),.039,1.219,chrome,n//2,X)
            m.cylinder((1.218,.319,0),.076,.681,edge,n//2,X,.011)
            for x in (.989,1.473):
                m.cylinder((x,.319,0),.083,.034,silver,n//2,X)
            if m.lod: continue
            m.tube([(.941,.31,.035),(1.003,.31,.103),(1.247,.291,.12),
                    (1.557,.247,.112),(1.843,.189,.097),(1.933,.139,.083)],.013,fender,8)
            m.box((1.515,.185,0),(.414,.011,.117),silver,.004)
            for i in range(8):
                m.box((1.381+i*.039,.191,0),(.011,.003,.067 if i%3 else .044),dark)
    if not m.lod:
        for i in range(6):
            m.torus((3.643+.048*i,0,0),X,.165-.0049*i,.017,fender,24,6)

def fan_line(m,t):
    x,y,z,hx,hy,hz,sag=t
    base=V((x,y,z))
    head=V((hx,hy,hz))
    axis=(base-head).normalized()
    n=(16,8,4)[m.lod]
    m.tube([base.lerp(head,i/n)-Z*(sag*i/n*(1-i/n)) for i in range(n+1)],
           (.106,.123,.16)[m.lod],strand,(10,6,4)[m.lod])
    # Pair of welded outriggers straddles a small diaphragm and replaces
    # the slab edge directly below the cable socket.
    m.box((x,7.367,-1.066),(1.927,2.834,1.239),navy,.146)
    m.box((x,y,-.46),(1.516,1.226,2.048),casing,.134)
    m.box((x,y,.464),(1.217,.91,.252),slab,.052)
    if m.lod>1: return
    for side in (-1,1):
        m.beam((x+side*.617,6.221,-2.731),(x+side*.617,8.611,-1.302),
               .122,.261,iron)
        m.box((x+side*.765,y,-.47),(.069,1.339,1.74),edge)
    m.box((x,8.864,.26),(.669,.214,.244),iron,.024)
    m.box((x,8.972,.245),(.549,.027,.143),road_light)
    # Saddle with an annular retaining lip on the outside of the tower.
    m.box((2.283,hy,hz),(.267,1.122,1.335),casing,.097)
    m.lathe(head,axis,[(-.328,.403),(.439,.364),(.865,.221),(1.497,.136)],steel,
            14 if not m.lod else 8,True)
    if m.lod: return
    m.cylinder(head+axis*.446,.382,.119,zinc,16,axis,.011)
    m.cylinder(head+axis*1.122,.214,.227,edge,16,axis,.026)
    m.cylinder((x,y,.56),.396,.147,steel,12,Z,.027)
    for k in (-1,1):
        for w in (-1,1):
            m.cylinder((x+.465*k,8.842,-.748+.584*w),.068,.086,zinc,6,Y)
        m.box((x+.467*k,8.842,-.674),(.177,.077,1.57),edge)
        m.box((2.427,hy+k*.432,hz),(.062,.151,1.16),zinc)
    for z0 in (-.867,-.428,-.026):
        m.box((x,8.851,z0),(.627,.142,.101),edge)

def leg(m):
    def cross(z,y,a,b,r):
        return [(x,y+v,z) for x,v in ((a-r,-b),(a,-b+r),(a,b-r),(a-r,b),
               (-a+r,b),(-a,b-r),(-a,-b+r),(-a+r,-b))]
    def section(h):
        if h<.03: return h,10.796,3.091,2.356,.419
        if h<=24.63:
            t=h/24.63
            return h,10.796+.783*t,2.66-.356*t,2.207-.245*t,.332
        return h,11.579-(h-24.63)*.056,2.304,1.962,.332
    # Plumb below the road, splayed to the knee, then inclined inward.
    levels=[-19.16,-14.42,-9.611,-4.138,-.134,.173,4.58,8.47,12.46,
            16.57,20.82,24.63]+[24.63+4.231*i for i in range(1,14)]
    if m.lod==2: levels=[-19.16,-.134,.173,24.63,79.63]
    m.sheet([cross(*section(h)) for h in levels],
            lambda i,j: shade(slab if levels[i]<.03 else buff, (.984,1.,.963,1.043)[i%4]),
            smooth=False,ring=True,cap=True)
    if not m.lod:
        for h in levels[1:-1]:
            if h<.18: continue
            z,y,a,b,r=section(h)
            m.sheet([cross(z+d,y,a+.016,b+.016,r+.01) for d in (-.02,.021)],
                    shade(slab,.733),smooth=False,ring=True)
        for k in (-1,1):
            for z in (1.18,3.148,7.443,10.491,14.622,17.581,23.727):
                h,y,x,b,r=section(z)
                for v in (-1,1):
                    m.cylinder((x*k,y+v*(b-.523),h),.064,.053,dark,10,X)
                    m.cylinder(((x+.031)*k,y+v*(b-.523),h),.039,.014,slab,10,X)
    # Vertical edge reveals run continuously across the cast lift joints.
    for k in (-1,1):
        for low,high in ((.174,24.63),(24.63,79.30)):
            lower,upper=section(low),section(high)
            for d,r,mat in ((0.,1.47,casing),(-.781,.093,edge),(.781,.093,edge)):
                if m.lod>=2 and d: continue
                # Face strips are defined on the two inclined planes.
                with m.local(scale=(k,1,1)):
                    m.sheet([[(u[2]+dx,u[1]+d+j*r*.5,u[0]) for dx,j in
                        ((-.073,-1),(.062,-1),(.062,1),(-.073,1))]
                        for u in (lower,upper)],mat,smooth=False,ring=True,cap=True)
    m.box((0,10.954,4.67),(5.677,4.735,1.239),casing,.171)
    m.box((0,10.954,4.938),(5.72,4.766,.221),paint,.078)
    if m.lod<2:
        for k in (-1,1):
            m.box((k*2.887,10.958,4.502),(.153,2.097,.542),iron,.043)
            m.box((k*2.973,10.957,4.562),(.081,1.906,.282),road_light)
            for i in range(6):
                m.box((k*3.017,10.24+.288*i,4.568),(.034,.021,.356),iron)
            i_section(m,(k*1.766,13.087,8.716),(k*1.766,15.101,10.694),
                      .208,.241,.064,.041,navy)
            m.box((k*2.621,13.532,10.571),(.148,3.465,.331),edge)
        m.box((0,13.916,10.823),(5.633,2.739,.205),steel)
        rail(m,(-2.63,15.156,10.924),(2.63,15.156,10.924),5)
        for k in (-1,1):
            rail(m,(2.63*k,13.071,10.924),(2.63*k,15.161,10.924),2)
        m.box((0,13.427,12.076),(1.14,.394,2.311),iron,.072)
        m.box((0,13.639,12.096),(.994,.086,2.159),edge,.033)
        m.box((0,13.696,12.571),(.524,.053,.476),dark,.023)
        m.box((-.304,13.728,11.857),(.212,.086,.055),silver)
    m.box((0,8.508,79.384),(4.901,4.388,1.857),casing,.27)
    m.box((0,8.508,79.884),(5.069,4.422,.23),paint,.067)
    warning(m,(0,8.508,80.254))
    if not m.lod:
        rail(m,(-2.14,10.535,80.278),(2.14,10.535,80.278),4)
        rail(m,(-2.14,6.44,80.278),(2.14,6.44,80.278),4)
        for d in (-1,1):
            rail(m,(2.14*d,6.44,80.278),(2.14*d,10.53,80.278),4)

def caisson(m):
    m.box((0,9.921,-33.32),(12.44,7.81,38.78),splash,.74)
    m.box((0,9.921,-18.892),(14.931,9.712,3.623),slab,.512)
    m.box((0,9.921,-18.427),(15.017,9.781,.642),splash,.221)
    m.box((0,9.921,-17.352),(15.223,9.808,.41),buff,.184)
    for i in range(7):
        x=-5.754+i*1.918
        m.box((x,14.868,-17.838),(.747,.627,2.439),fender,.172)
        if m.lod: continue
        for k in (-1,1):
            m.box((x+k*.18,15.191,-17.831),(.093,.083,2.14),dark,.027)
            m.box((x,15.183,-17.719+k*.596),(.798,.143,.101),iron,.031)
        m.box((x,14.887,-16.624),(.563,.463,.094),paint)
    if m.lod>1: return
    for k in (-1,1):
        for j in (0,1,2):
            y=7.639+j*2.184
            m.box((k*7.589,y,-17.831),(.697,.9,2.545),fender,.154)
            m.box((k*7.613,y,-16.584),(.522,.582,.107),paint)
            if not m.lod:
                m.box((k*7.901,y,-17.161),(.061,.478,.196),white)
                m.torus((k*7.401,y,-16.277),Y,.105,.026,zinc,16,6)
                m.box((k*7.392,y,-16.417),(.302,.251,.133),steel)
        # Navigation lights above the water line.
        m.cylinder((k*6.385,6.188,-16.156),.121,2.128,steel,8)
        m.cylinder((k*6.385,6.188,-15.112),.29,.361,beacon,12)
        m.cylinder((k*6.385,6.188,-14.902),.31,.087,iron,12)

def tower(m):
    for side in (-1,1):
        with m.local(scale=(1,side,1)):
            caisson(m)
            leg(m)
            for k in (-1,1):
                with m.local(scale=(k,1,1)):
                    for t in FAN: fan_line(m,t)
            m.beam((0,6.34,22.184),(0,10.58,29.246),3.584,1.542,slab,.166)
            m.beam((0,6.71,19.735),(0,10.71,14.473),3.805,1.258,slab,.132)
            if m.lod<2:
                for k in (-1,1):
                    m.beam((k*1.913,6.872,19.741),(k*1.913,9.753,15.831),.111,.499,edge)
                    m.beam((k*1.797,6.562,22.411),(k*1.797,9.372,27.121),.113,.534,edge)
    for z,l,w,d,mat in ((21.,4.947,23.,2.948,buff),(20.194,5.123,23.2,.568,casing),
                        (77.,4.159,18.,2.171,buff),(76.16,4.279,18.,.371,paint),
                        (-4.12,6.643,22.79,2.167,slab),(-14.161,5.415,18.819,2.881,slab)):
        m.box((0,0,z),(l,w,d),mat,.146)
    if m.lod<2:
        for k in (-1,1):
            m.sign((2.493*k,0,21.445),'LAKE  LUNA',1.15,casing,11.28,yaw=k*pi/2,bold=True)
            m.box((k*2.532,0,22.152),(.166,18.444,.112),steel)
            for y in (-5.955,-2.19,2.19,5.955):
                m.box((k*2.738,y,20.244),(.394,1.439,.377),iron,.047)
                m.box((k*2.911,y,20.383),(.274,1.287,.106),road_light,pitch=k*.564)
                if not m.lod:
                    for j in (-1,1):
                        m.box((k*2.81,y+j*.691,20.374),(.483,.086,.301),steel)
            if m.lod: continue
            for y in (-8.87,-6.,6.,8.87):
                m.box((k*2.487,y,21.507),(.033,.041,1.17),shade(slab,.797))
            for y in (-8.321,8.321):
                m.box((k*2.499,y,21.478),(.105,1.524,1.224),casing,.068)
                m.box((k*2.566,y,21.478),(.067,1.27,.959),buff,.031)
                m.beam((k*2.608,y-.483,21.234),(k*2.608,y,21.791),.052,.107,edge)
                m.beam((k*2.608,y,21.791),(k*2.608,y+.483,21.234),.052,.107,edge)
                for w in (-1,1):
                    m.box((k*2.605,y+.197*w,21.323),(.048,.079,.416),edge)
    m.socket('Deck',(0,0,0))

def rib(x):
    u=1.-(x/RUN)**2
    return V((x,WIDTH-2.39*u,.694+RISE*u))

def bow_ring(x,extra=0.):
    # Swept trapezoidal welded box. The thin top and bottom plates overhang
    # their webs a little. Both sides bank inward by the same amount.
    slope=-2.*RISE*x/(RUN*RUN)
    d=V((-slope,0,1)).normalized()
    c=rib(x)
    a=.585+extra
    b=.859+.283*(x/RUN)**2+extra
    return [c+Y*u+d*v for u,v in ((-a,-b),(a,-b),(a,-b+.115),(a-.111,-b+.115),
            (a-.109,b-.116),(a,b-.116),(a,b),(-a,b),(-a,b-.116),(-a+.109,b-.116),
            (-a+.111,-b+.115),(-a,-b+.115))]

def hanger(m,x):
    q=rib(x)
    for s in (-1,1):
        a=V((x+s*.217,WIDTH,.498))
        b=q+X*(s*.217)
        line=(b-a).normalized()
        m.tube([a,b],(.083,.11,.136)[m.lod],strand,8 if not m.lod else 5)
        if m.lod>1: continue
        m.cylinder(a+line*.753,.158,1.522,navy,12,line,.022)
        m.cylinder(a+line*1.47,.197,.153,zinc,12,line,.011)
        m.cylinder(b-line*1.404,.152,1.368,navy,10,line,.037)
        if not m.lod:
            for d in (.21,.39,1.069,1.611):
                m.cylinder(a+line*d,.174,.081,silver if d<1.2 else iron,10,line,.011)
            m.box((x+s*.321,WIDTH-.416,.474),(.211,.088,1.105),edge)
    m.box((x,WIDTH,.293),(1.082,.826,1.329),navy,.082)
    m.box((x,WIDTH,.873),(1.183,.903,.168),flash,.058)
    if m.lod: return
    m.box((x,WIDTH,.997),(.962,.777,.163),steel,.041)
    for sign in (-1,1):
        m.cylinder((x,WIDTH+sign*.403,.347),.243,.193,steel,12,Y,.026)
        m.cylinder((x,WIDTH+sign*.49,.347),.179,.083,zinc,12,Y)
    m.box((x,WIDTH-.517,.737),(.632,.116,.21),road_light)
    for z in (.268,.547,.823):
        m.cylinder((x-.506,WIDTH-.431,z),.041,.057,zinc,6,Y)
        m.cylinder((x+.506,WIDTH-.431,z),.041,.057,zinc,6,Y)

def arch_seat(m):
    # The centre of the cantilever sits over the seat of the outer column.
    # The outboard end turns into the base of the tied rib.
    m.box((RUN,23.069,-3.972),(3.091,11.974,1.214),slab,.142)
    m.beam((RUN,21.19,-5.865),(RUN,28.819,-4.039),2.466,1.323,slab,.161)
    m.box((RUN,WIDTH,-2.937),(2.839,2.045,.979),steel,.073)
    m.box((RUN,WIDTH,-2.328),(3.104,2.211,.371),navy,.033)
    m.box((RUN,WIDTH,-.704),(4.203,2.013,2.733),ochre,.189)
    m.cylinder((RUN,WIDTH,-.237),.759,2.251,navy,24,Y)
    if m.lod>1: return
    for s in (-1,1):
        m.cylinder((RUN,WIDTH+1.169*s,-.237),.578,.14,steel,24,Y,.029)
        m.cylinder((RUN,WIDTH+1.241*s,-.237),.392,.127,flash,24,Y,.056)
        m.box((RUN+1.69*s,WIDTH,-.622),(.206,2.223,2.879),rust)
        if m.lod: continue
        for i in range(8):
            a=TAU*i/8.
            bolt(m,(RUN+.458*cos(a),WIDTH+1.241*s,-.237+.458*sin(a)),Y*s,.052)
        for y in (25.214,26.345,27.155,27.965,28.775):
            m.box((RUN+1.552*s,y,-4.041),(.029,.023,1.081),seam)
    if not m.lod:
        for i in range(4):
            m.box((RUN,WIDTH,-2.721-i*.167),(2.894,2.077,.047),iron)
    m.box((RUN+1.544,WIDTH,.763),(.831,1.623,.235),steel,.049)
    warning(m,(RUN+1.544,WIDTH,.849))

def sky_arch(m):
    for side in (-1,1):
        with m.local(scale=(1,side,1)):
            n=(96,48,24)[m.lod]
            m.sheet([bow_ring(RUN*(2.*i/n-1.)) for i in range(n+1)],
                    lambda i,j: flash if j in (0,6) else rust if j in (2,4,8,10) else ochre,
                    ring=True,smooth=False)
            # Lower tie, stiffener plates and maintenance walkway.
            m.box((0,WIDTH,-1.124),(2*RUN,1.204,1.967),navy)
            for z in (-2.101,-.181):
                m.box((0,WIDTH,z),(2*RUN,1.434,.155),rust)
            m.box((0,26.947,-.414),(2*RUN,1.811,.213),steel)
            if not m.lod:
                for y in (26.47,26.73,27.,27.27,27.54):
                    m.box((0,y,-.301),(2*RUN,.041,.026),iron)
            for k in (-1,1):
                with m.local(scale=(k,1,1)):
                    arch_seat(m)
                    m.socket('Seat%d%d'%(side,k),(RUN,CENTRE,0))
            for i in range(-7,8):
                x=i*RUN/8.
                c=rib(x)
                hanger(m,x)
                # Pair of cross-girders carry the hanger force into the deck.
                i_section(m,(x,22.417,-1.279),(x,WIDTH,-1.279),.846,1.384,.224,.135,navy)
                m.box((x,WIDTH,-1.302),(.179,1.593,1.453),ochre)
                if m.lod>=2: continue
                pitch=atan2(2.*RISE*x,RUN*RUN)
                with m.local(c,pitch=pitch):
                    m.box((0,0,0),(.317,1.306,1.827+.6*(i/8.)**2),rust)
                    if not m.lod:
                        for k in (-1,1):
                            m.box((0,k*.651,0),(.898,.097,1.411),ochre,.026)
                            for b in (-1,1):
                                for j in range(4):
                                    m.cylinder((b*.32,k*.713,.517-j*.344),.051,.073,zinc,6,Y)
                if not m.lod:
                    for shift in (-3.083,-1.541,1.541,3.083):
                        m.box((x+shift,WIDTH,-1.116),(.079,1.433,1.832),edge)
                    m.box((x,WIDTH-.922,-.088),(.658,.343,.336),navy)
                    m.box((x,WIDTH-.921,.086),(.537,.233,.07),road_light)
            if m.lod<2:
                rail(m,(-RUN+2.348,27.391,-.209),(RUN-2.348,27.391,-.209),64)
                warning(m,(0,WIDTH-2.39,31.156))
    # Bowstrings lean slightly inward. Warren-style bracing stays entirely
    # above the luminaires on both decks, including at the first bay.
    for i in range(-4,5,2):
        q=rib(i*RUN/8.)
        p=V((q.x,-q.y,q.z))
        i_section(m,p,q,.725,1.273,.183,.109,ochre)
        if m.lod<2:
            for side in (-1,1):
                with m.local(scale=(1,side,1)):
                    m.beam((q.x,q.y-3.819,q.z-.382),(q.x,q.y-.814,q.z-2.726),
                           .543,.551,rust)
                    m.box((q.x,q.y-.808,q.z-1.494),(.739,.617,3.058),ochre,.076)
                    for f in (.312,.547,.783):
                        m.box((q.x,q.y*f,q.z),(.945,.186,1.367),rust)
        if i==4: continue
        left=rib((i+1)*RUN/8.)
        end=rib((i+2)*RUN/8.)
        for sign in (-1,1):
            m.tube([(q.x,q.y*sign,q.z),(left.x,0,left.z),(end.x,-end.y*sign,end.z)],
                   .263 if m.lod else .231,flash,10 if not m.lod else 6)
        m.box((left.x,0,left.z),(1.667,2.098,.612),rust,.173)
        # The cross at the crown exposes the diagonal pins from below.
        if not m.lod:
            for x in (-.548,.548):
                for y in (-.811,.811):
                    bolt(m,(left.x+x,y,left.z-.312),-Z,.083)

LANDMARKS={'LunaPylon':(tower,3),'StayDamper':(stay_damper,3),'SkyArch':(sky_arch,3)}
