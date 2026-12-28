"""Working lights, pile piers and mooring hardware for RivWay.
The origin is the shoreline at normal water level. Distances are metres.
"""
from math import pi,sin,cos
from random import Random
from kit import V,X,Y,Z,TAU,shade,civil
from steelwork import steel,silver,iron,dark,zinc,paint,white,bolt

concrete=civil(1,0x9d9a8f,.819,tile=2.812)
foot=civil(1,0x4a5653,.684,tile=1.879)
lime=civil(1,0xd5d4c6,.738,tile=2.539)
brick=civil(1,0xab352d,.789,tile=2.37)
seal=civil(1,0x3c443c,.841,tile=2.196)
plank=civil(2,0x8f7053,.773,tile=1.956)
oil=civil(2,0x71533d,.843,tile=2.021)
endgrain=civil(-2,0x86664a,.784,tile=2.012)
tar=civil(-2,0x392f27,.664,tile=2.321)
hemp=civil(2,0xb1986e,.753,tile=.874)
canvas=civil(3,0xe5e2d8,.776,.026,tile=1.63)
pine=civil(2,0xba9669,.682,tile=2.617)
larch=civil(2,0x634631,.847,tile=2.226)
ceramic=civil(3,0xede9dd,.403,.09,tile=1.302)
buoy=civil(3,0xf76816,.314,.128,.071,tile=1.51)
lacquer=civil(3,0xb72f1f,.397,.192,tile=1.273)
railing=civil(3,0x182a31,.394,.519,tile=2.213)
rubber=civil(0,0x222927,.864,.035,tile=.891)
glass=civil(0,0x173b49,.133,.617,.024,tile=1.662)
copper=civil(0,0xb57839,.317,.779,tile=1.57)
flame=civil(0,0xffdd9b,.19,.117,3.185)
prism=civil(0,0xffc971,.208,.17,1.264)
signal=civil(0,0xff3f21,.181,.107,2.052)
mint=civil(3,0x427e78,.409,.188,tile=1.878)
marine=civil(3,0x19445c,.394,.321,tile=1.612)
cell=civil(0,0x162f47,.212,.515,.016,tile=1.784)

def beacon_lamp(m,p,lit=flame):
    with m.local(p):
        n=(20,12,8)[min(m.lod,2)]
        m.cylinder((0,0,.059),.172,.121,railing,n,Z,.027)
        m.cylinder((0,0,.212),.123,.193,lit,n)
        m.cylinder((0,0,.332),.148,.061,railing,n,Z,.016)
        if m.lod: return
        m.lathe((0,0,.343),Z,[(0.,.191),(.031,.187),(.102,.041)],steel,16,True)
        for z in (.136,.176,.22,.266,.303):
            m.torus((0,0,z),Z,.121,.008,shade(lit,.857),16,5)
        for i in range(5):
            a=TAU*i/5.
            m.cylinder((.134*cos(a),.134*sin(a),.216),.009,.242,iron,6)

def lens(m):
    # Rotation axis is the pole through the lamp, independent of the cage.
    # A two-sided bull's eye, concentric annular prisms and framed mirrors.
    m.socket('Pivot',(0,0,0))
    n=(48,20,10)[m.lod]
    m.cylinder((0,0,0),.21,1.207,copper,n,Z,.016)
    m.cylinder((0,0,0),.307,.636,prism,n)
    for k in (-1,1):
        m.cylinder((0,0,.513*k),.469,.059,iron,n)
    if not m.lod:
        for j in range(5):
            m.torus((0,0,(j-2)*.121),Z,.298,.029,shade(prism,.739),32,6)
    for k in (-1,1):
        with m.local(yaw=0 if k>0 else pi):
            m.cylinder((.254,0,0),.496,.08,railing,n,X)
            m.cylinder((.302,0,0),.452,.061,prism,n,X)
            m.lathe((.327,0,0),X,[(0.,.214),(.061,.123),(.088,.067),(.091,.013)],flame,n,True)
            if m.lod>=2: continue
            for j in range(6):
                r=.179+.044*j
                m.lathe((.327,0,0),X,[(.001,r+.059),(.039,r+.052),(.027,r+.019),(.0,r+.011)],
                        prism if j%2 else flame,n)
            m.torus((.323,0,0),X,.468,.031,copper,n,6)
            for s in (-1,1):
                m.cylinder((.149,s*.437,0),.022,1.104,copper,8)
            if m.lod: continue
            for j in range(16):
                a=j*TAU/16
                m.cylinder((.359,.466*cos(a),.466*sin(a)),.012,.033,zinc,6,X)
    # The turntable fits inside both the daymark and lighthouse lantern.
    m.cylinder((0,0,-.651),.324,.164,steel,n,Z,.028)
    m.cylinder((0,0,.619),.217,.207,steel,n,Z,.017)

def float_mark(m):
    # Enamel spar and lifting eyes, reflector plates, solar charger, topmark.
    n=(48,24,12)[m.lod]
    m.lathe((0,0,0),Z,[(-1.154,.173),(-1.082,.292),(-.617,.414),(-.427,.698),
              (-.084,.994),(.116,1.056),(.248,1.02),(.35,.981),(.599,.772),(.704,.641)],
            lambda i,j: rubber if i<5 else lacquer if i<8 else buoy,n,True)
    m.cylinder((0,0,.747),.672,.132,buoy,n,Z,.014)
    m.cylinder((0,0,1.344),.229,1.151,lacquer,n,Z,.03)
    m.cylinder((0,0,1.631),.237,.254,white,n)
    m.lathe((0,0,0),Z,[(1.918,.326),(2.477,.066)],lacquer,n,True)
    m.cylinder((0,0,2.431),.089,.273,steel,n)
    beacon_lamp(m,(0,0,2.454),signal)
    if m.lod>1: return
    m.torus((0,0,.293),Z,.998,.051,buoy,n,8)
    m.torus((0,0,1.911),Z,.348,.026,lacquer,n,6)
    m.torus((0,0,-1.186),X,.182,.046,iron,18,6)
    for i in range(4):
        a=i*TAU/4.
        with m.local(yaw=a):
            m.torus((.514,0,.862),Y,.097,.024,zinc,16,6)
            m.box((.514,0,.821),(.279,.099,.073),iron,.017)
            m.beam((.451,0,.803),(.198,0,1.294),.043,.073,steel)
            m.box((.346,0,1.151),(.048,.266,.391),zinc,.009,pitch=-.446)
            m.box((.377,0,1.166),(.029,.23,.364),cell,pitch=-.446)
            if m.lod: continue
            m.box((.395,0,1.171),(.006,.006,.342),silver,pitch=-.446)
            for j in (-1,0,1):
                m.box((.396-.042*j,0,1.175+.09*j),(.007,.225,.004),silver,pitch=-.446)
            for d in (-1,1):
                bolt(m,(.523,d*.16,.811),Z,.019,zinc)
            m.box((.219,0,2.171),(.025,.043,.59),buoy,pitch=-.421)
    if not m.lod:
        for i in range(16):
            with m.local(yaw=(i+.5)*TAU/16):
                m.box((.621,0,.831),(.046,.051,.044),iron,.008)
                m.box((.946,0,.426),(.051,.169,.08),white,pitch=-.677)
        m.tube([(.262,0,1.099),(.254,.151,1.432),(.182,.17,1.814),
                (.142,.129,1.92)],.017,rubber,7)

def daymark(m):
    n=(56,28,16)[m.lod]
    m.lathe((0,0,0),Z,[(-24.,3.894),(-1.682,3.729),(.197,3.609),(.487,3.618),
             (1.76,3.198),(2.55,2.733),(2.824,2.896),(3.027,2.893)],
             lambda i,j: foot if i<=2 else concrete,n,True)
    m.lathe((0,0,0),Z,[(3.009,2.284),(3.496,2.227),(6.038,1.88),(8.721,1.557),
             (11.469,1.226),(11.837,1.468)],lambda i,j:(seal,brick,lime,brick,railing)[i],n,True)
    m.socket('Lens',(0,0,12.834))
    m.cylinder((0,0,11.996),2.093,.319,steel,n,Z,.051)
    m.cylinder((0,0,12.181),.997,.121,railing,n)
    m.cylinder((0,0,13.559),1.173,.231,railing,n)
    m.lathe((0,0,0),Z,[(13.552,1.261),(13.673,1.316),(14.326,.575),(14.601,.136)],
            lacquer,n,True)
    m.cylinder((0,0,14.847),.061,1.167,zinc,10)
    m.ellipse((0,0,14.572),(.248,.248,.261),copper,14,7)
    m.ellipse((0,0,15.422),(.094,.094,.147),signal,10,6)
    # Seaward entry and portholes, radial landing and emergency ladder.
    with m.local((0,-2.053,4.173),roll=-.132):
        m.box((0,.011,0),(1.178,.293,2.176),concrete,.073)
        m.box((0,-.091,-.032),(1.001,.165,2.073),marine,.061)
        m.box((0,-.187,.276),(.713,.04,1.014),railing,.026)
        if m.lod<2:
            m.torus((0,-.228,.273),Y,.257,.031,copper,24,6)
            m.cylinder((0,-.221,.273),.242,.041,glass,24,Y)
            m.box((.29,-.222,-.166),(.173,.088,.061),copper,.015)
            m.box((0,-.067,1.122),(1.289,.507,.127),lime,.021)
            for side in (-1,1):
                m.cylinder((-.477,-.187,.727*side),.033,.224,steel,8)
    for i in range(10):
        with m.local(yaw=i*TAU/10):
            m.cylinder((.924,0,12.88),.04,1.312,railing,8)
            if m.lod>=2: continue
            m.cylinder((1.953,0,12.641),.039,1.07,railing,8)
            m.beam((1.282,0,11.373),(1.978,0,11.937),.176,.139,railing,.027)
            if not m.lod:
                m.beam((.93,0,12.211),(.741,.537,13.476),.023,.019,copper)
                m.beam((1.283,0,13.678),(.122,0,14.616),.039,.041,copper)
                m.tube([(2.291,0,3.011),(2.318,0,2.923),(2.327,0,2.671)],.031,iron,6)
    if m.lod>1: return
    for i in range(3):
        with m.local(yaw=.977+1.863*i):
            h=6.617+1.124*i
            d=1.81-.131*1.124*i
            m.cylinder((d,0,h),.374,.193,railing,20,X)
            m.cylinder((d+.106,0,h),.297,.04,glass,20,X)
            m.torus((d+.153,0,h),X,.319,.044,zinc,20,6)
            for j in (-1,0,1):
                m.box((d+.16,j*.121,h),(.037,.026,.536),steel)
    for h in (12.439,12.912,13.184): m.torus((0,0,h),Z,1.954,.037,railing,n,6)
    for z,r in ((2.806,2.88),(3.49,2.241),(5.966,1.915),(8.717,1.567),(11.438,1.243)):
        m.cylinder((0,0,z),r,.097,seal,n)
    for k in (-1,1):
        m.beam((2.574,k*.373,3.053),(1.542,k*.373,11.707),.057,.066,zinc)
        m.cylinder((-.391*k,-3.673,1.16),.044,4.761,zinc,10)
    for i in range(25):
        z=3.215+i*.342
        m.cylinder((2.57-.041*i,0,z),.027,.773,zinc,8,Y)
        if i%4==0:
            for d in (-1,1): m.box((2.399-.041*i,d*.368,z),(.377,.057,.083),iron)
    for i in range(10):
        m.cylinder((0,-3.677,.036+i*.342),.031,.79,zinc,8,X)
    for i in (0,1,2,3,5,6):
        with m.local(yaw=TAU*i/7.):
            m.box((3.454,0,.871),(.394,.539,2.293),rubber,.096,pitch=-.271)
            m.box((3.411,0,1.258),(.479,.643,.13),paint,pitch=-.271)
            m.torus((3.193,0,2.343),Y,.128,.033,zinc,14,6)
            m.box((3.117,0,2.26),(.327,.17,.148),railing,.023)
    if m.lod: return
    for k in (-1,1):
        m.beam((k*.391,-3.674,3.482),(k*.391,-2.826,3.482),.078,.083,zinc)
        m.box((k*.397,-3.41,2.979),(.121,.782,.232),steel)
    m.box((0,-3.114,3.008),(.982,1.279,.126),iron,.032)
    for i in range(15):
        m.box((0,-3.626+.076*i,3.082),(.917,.036,.024),zinc)
    for i in range(8):
        z=3.947+i*.919
        m.cylinder((0,0,z),2.171-.119*i*.919,.034,shade(footer(z),.693),n)
    for i in range(12):
        with m.local(yaw=i*TAU/12.):
            bolt(m,(1.996,0,11.881),-Z,.028)
            m.cylinder((2.662,0,2.979),.063,.186,zinc,8)
            m.box((2.776,0,1.89),(.896,.028,1.24),seal,pitch=-.498)

def footer(z):
    return lime if 6.04<z<8.7 else brick

def lifebuoy(m,p,yaw=0.,radius=.37):
    """Fitted straps on a hollow ring and four grab ropes facing local -Y."""
    with m.local(p,yaw=yaw,scale=(radius,)*3):
        n=(40,24,12)[m.lod]
        m.torus((0,0,0),Y,1.,.244,buoy,n,12 if m.lod==0 else 6)
        for j in range(4):
            a=(j+.5)*TAU/4.
            with m.local(pitch=a):
                if m.lod:
                    m.box((1.,0,0),(.514,.504,.433),canvas)
                    continue
                m.lathe((.988,0,0),Z,[(-.217,.263),(-.197,.270),(.197,.270),(.217,.263)],canvas,14,True)
                m.torus((1.248,0,0),Z,.107,.043,ceramic,14,6)
                rope=[(1.274+.321*sin(i*pi/8),-.122*sin(pi*i/8),0.) for i in range(9)]
                m.tube([(r*cos(i*pi/16),y,r*sin(i*pi/16)) for i,(r,y,z) in enumerate(rope)],.041,hemp,6)

def hawser(m,p,r=.35,layers=6,finish=hemp):
    with m.local(p):
        if m.lod:
            m.cylinder((0,0,.026*layers),r+.037,.052*layers,finish,10)
            return
        ring=[]
        n=24
        for i in range(n*layers+1):
            a=i*TAU/n
            d=r+.022*cos(a*2+.57)+.014*sin(.197*i)
            ring.append((d*cos(a),d*sin(a),.028+.053*i/n))
        m.tube(ring,.029,finish,6)
        m.tube([ring[0],(r+.037,-.197,.031),(r+.026,-r,.031),(.041,-1.554*r,.031),
                (-.47*r,-1.851*r,.029),(-1.233*r,-1.75*r,.029)],.028,finish,6)

def cleat(m,p,sz=1.,yaw=0.,painted=steel):
    with m.local(p,yaw=yaw,scale=(sz,)*3):
        m.box((0,0,.039),(.649,.346,.081),iron,.023)
        if m.lod>=2: return
        for side in (-1,1):
            m.cylinder((side*.139,0,.161),.083,.226,painted,10)
            if not m.lod:
                for k in (-1,1):
                    bolt(m,(.252*side,.112*k,.078),Z,.016,zinc)
        m.tube([(-.412,0,.303),(-.259,0,.254),(.259,0,.254),(.412,0,.303)],
               [.058,.089,.089,.058],painted,8)

def fishbox(m,p,colour,sz=1.,lid=True,yaw=0.):
    with m.local(p,yaw=yaw,scale=(sz,)*3):
        m.box((0,0,.329),(.824,.885,.654),colour,.037)
        m.box((0,0,.692),(.893,.938,.096),zinc if lid else colour,.023)
        if m.lod>=2: return
        for s in (-1,1):
            for k in (-1,1):
                m.box((s*.397,k*.426,.332),(.081,.082,.666),shade(colour,.744),.012)
            m.box((.414*s,0,.534),(.024,.34,.109),rubber,.009)
            m.box((.441*s,0,.571),(.037,.347,.044),steel,.009)
            for j in range(3):
                m.box((0,.447*s,.171+.172*j),(.814,.032,.052),shade(colour,.827),.009)
            if not m.lod:
                m.box((0,s*.465,.433),(.264,.033,.159),ceramic,.004)
                for i in range(5):
                    m.box((-.086+i*.026,s*.486,.434),(.013,.012,.126),railing)
                m.box((s*.262,0,.741),(.043,.891,.016),rubber)
                for j in range(2):
                    m.box((s*.262,.477*(2*j-1),.641),(.048,.023,.191),rubber)

def fender(m,p,k):
    with m.local(p):
        if m.lod:
            m.torus((0,0,0),Y,.437,.127,rubber,16,6)
        else:
            m.lathe((0,0,0),Y,[(-.151,.295),(-.17,.349),(-.164,.474),(-.133,.542),(-.094,.568),
                       (.091,.568),(.133,.542),(.163,.474),(.174,.361),(.151,.295),
                       (.114,.283),(-.112,.283),(-.151,.295)],rubber,32)
            m.torus((0,.174*k,0),Y,.438,.013,shade(rubber,1.241),28,5)
            for i in range(14):
                with m.local(pitch=i*TAU/14):
                    m.box((.564,0,0),(.027,.252,.117),rubber,yaw=.16*(-1)**i)
            for i in range(9):
                a=pi*.5 if i%2 else 0
                with m.local((0,-k*i*.031,.532+i*.073),yaw=a):
                    m.torus((0,0,0),Y,.05,.014,zinc,9,5,.734)
        m.beam((0,-.311*k,1.256),(0,0,.542),.046,.05,hemp)

def jetty(m):
    near=not m.lod
    mid=m.lod<2
    r=Random(972)
    m.socket('NetShed',(15.88,0,1.371))
    m.socket('Skiff',(12.37,3.641,0))
    m.socket('Berth',(18.22,-5.524,0))
    # Independent piles extend under the deepest allowable reef. Bottom
    # courses are tarred and encrusted up to the tide's high-water line.
    for j in range(9):
        x=-3.71+j*3.638
        for k in (-1,1):
            y=k*2.11
            n=(20,10,6)[m.lod]
            m.lathe((x,y,0),Z,[(-26.6,.181),(-2.4,.239),(-.306,.254),(.253,.255),(.614,.247),
                        (.757,.241),(.859,.237),(2.394,.231),(2.419,.223)],
                    lambda i,u: tar if i<3 else seal if i<5 else endgrain,n,True)
            m.cylinder((x,y,2.42),.266,.127,zinc,n,Z,.026 if near else 0)
            if mid:
                for z in (1.075,1.741,2.167):
                    m.cylinder((x,y,z),.251,.093,steel,n)
                if j%2==0:
                    fender(m,(x,y+k*.351,.721),k)
                if j<8:
                    m.beam((x,y,-1.62),(x+3.638,y,1.178),.168,.218,oil)
                    m.beam((x,y,1.178),(x+3.638,y,-1.62),.164,.217,oil)
                    if j<4:
                        line=[(x+t*3.638,y,2.164-.297*sin(pi*t)) for t in (i/12 for i in range(13))]
                        m.tube(line,.037,hemp,7)
                if near:
                    m.torus((x,y,2.381),Z,.253,.021,zinc,18,5)
                    for i in range(3):
                        a=TAU*(i+.31*j)/3.
                        bolt(m,(x+.213*cos(a),y+.213*sin(a),2.475),Z,.019,silver)
                    for z in (1.075,2.162):
                        bolt(m,(x,y+k*.249,z),Y*k,.026,zinc)
                    for i in range(11):
                        a=r.uniform(0,TAU)
                        m.ellipse((x+.236*cos(a),y+.239*sin(a),r.uniform(.196,.621)),
                                  (.051,.044,.061),shade(lime,r.uniform(.441,.681)),6,4)
            if j in (4,8):
                m.cylinder((x,y,3.59),.076,2.34,railing,9)
                m.cylinder((x,y,2.582),.121,.207,steel,9)
                m.cylinder((x,y,4.652),.183,.117,steel,9)
                beacon_lamp(m,(x,y,4.701))
                if near:
                    m.tube([(x+.096,y,2.476),(x+.074,y,4.201),(x+.106,y,4.593)],.019,rubber,6)
        m.box((x,0,.741),(.328,4.839,.326),oil,.027)
        if near:
            for k in (-1,1):
                m.box((x,2.423*k,.741),(.337,.039,.337),iron,.016)
                for i in (-1,1): bolt(m,(x,2.447*k,.741+.083*i),Y*k,.024,zinc)
    for y in (-1.67,0.,1.67):
        m.box((10.85,y,1.045),(30.09,.261,.319),plank,.029)
    for side in (-1,1):
        m.box((10.85,side*2.08,1.243),(30.103,.126,.254),pine,.017)
        for x in (7.433,12.87,19.591,24.31): cleat(m,(x,side*1.822,1.371),.816)
    if near:
        for i in range(105):
            x=-4.061+.287*i
            w=r.uniform(.27,.281)
            m.box((x,0,1.287),(w,r.uniform(4.103,4.157),.168),shade(plank,r.uniform(.817,1.134)),.012)
            for s in (-1,0,1):
                m.cylinder((x+.044*(1-2*(i%2)),s*1.673,1.373),.023,.011,iron,6)
            if i%3:
                end=1.817 if i%2 else -1.817
                m.box((x-.057,end,1.371),(.009,r.uniform(.127,.396),.003),oil,yaw=.079)
    else:
        m.box((10.851,0,1.287),(30.11,4.113,.168),plank)
    for i in range(4):
        fishbox(m,(19.881+i*.923,-1.192,1.371),mint if i==2 else marine, .943, i%2, .04*(-1)**i)
    if not mid: return
    hawser(m,(23.76,.612,1.371))
    hawser(m,(3.913,1.194,1.371),.27,4)
    m.box((.877,2.006,2.208),(1.114,.07,1.419),marine,.053)
    for x in (.376,1.379): m.cylinder((x,2.006,1.984),.039,1.376,steel,8)
    lifebuoy(m,(.877,1.875,2.227))
    if near:
        for i in range(3):
            # Three colourful markers hung off the fixed lifeline.
            x=6.114+i*.222
            z=2.164-.297*sin(pi*((x+3.71)/3.638%1.))-.371
            m.tube([(x,-2.11,z+.37),(x,-2.233,z+.327),(x,-2.291,z+.092)],.016,hemp,6)
            m.lathe((x,-2.291,z),Z,[(-.127,.054),(-.081,.096),(.093,.095),(.134,.049)],
                    (ceramic,paint,buoy)[i],12,True)
        for x in (5.221,5.946):
            m.tube([(x,-2.35,-1.11),(x,-2.35,1.669),(x,-2.261,1.791),(x,-2.081,1.794),
                    (x,-1.949,1.698),(x,-1.949,1.347)],.041,zinc,8)
        for j in range(9):
            m.cylinder((5.583,-2.35,-.92+j*.302),.029,.749,zinc,8,X)
        for x in (23.49,24.074,24.657):
            m.cylinder((x,-1.291,1.78),.273,.811,mint,16,Z,.063)
            for z in (1.46,1.774,2.08):
                m.torus((x,-1.291,z),Z,.263,.022,iron,16,6)
            m.cylinder((x+.129,-1.248,2.209),.049,.071,steel,10)

def hut(m):
    # Weatherboard net loft. The sill bears on the outer decking and
    # the stand seam roof slopes from the ridge to the copper gutters.
    near=not m.lod
    mid=m.lod<2
    cladding=civil(2,0x9b4735,.743,tile=1.911)
    roof=civil(0,0x395159,.441,.531,tile=2.094)
    edge=civil(-2,0xe7dcb9,.657,tile=1.842)
    frame=civil(2,0xe2d5af,.718,tile=1.863)
    m.box((0,0,.121),(4.123,3.633,.242),larch,.026)
    m.box((0,0,1.32),(3.952,3.411,2.21),shade(cladding,.811))
    for s in (-1,1):
        m.poly([(1.975*s,-1.707,2.4),(1.975*s,1.707,2.4),(1.975*s,0,3.57)],cladding,X*s)
        m.box((0,s*.998,2.966),(4.681,2.341,.153),roof,roll=-.531*s)
        m.box((0,s*1.985,2.318),(4.693,.124,.183),frame)
        m.box((0,s*1.713,.278),(4.143,.124,.129),frame)
        m.box((s*2.054,0,.278),(.121,3.449,.129),frame)
        for k in (-1,1):
            m.box((s*1.981,k*1.708,1.367),(.161,.154,2.342),edge,.014)
            m.beam((s*2.356,0,3.601),(s*2.356,k*2.041,2.353),.116,.196,frame,.013)
        if mid:
            for j in range(15):
                z=.407+.149*j
                a=shade(cladding,1+.057*cos(3.77*j+1.1*s))
                m.box((0,s*1.715,z),(3.944,.057,.152),a,.007,roll=.129*s)
                m.box((s*1.982,0,z),(.065,3.38,.152),a,.007,pitch=-.129*s)
            for j in range(6):
                m.box((s*1.977,0,2.643+.138*j),(.082,2.958-.444*j,.151),
                      shade(cladding,.964+.101*cos(j*3.77)),.005,pitch=-.116*s)
            for j in range(15):
                m.beam((-2.288+j*.327,0,3.651),(-2.288+j*.327,s*2.016,2.472),.031,.053,steel)
            # Gutters, hooked ends, stands, downpipes, copper clips.
            m.cylinder((0,s*2.094,2.322),.079,4.678,copper,12,X)
            m.tube([(1.755,s*2.091,2.325),(1.755,s*2.082,2.124),
                    (1.755,s*1.842,1.913),(1.755,s*1.833,.392),
                    (1.755,s*1.912,.299),(1.755,s*2.124,.259)],.054,copper,9)
            if near:
                for x in (-2.056,-.99,0,1.018,2.091):
                    m.torus((x,2.094*s,2.322),X,.079,.014,dark,12,6)
                for h in (.626,1.735):
                    m.box((1.755,s*1.767,h),(.21,.066,.071),iron,.013)
                    m.torus((1.755,1.833*s,h),Z,.056,.011,iron,14,5)
                for x in (-2.125,-1.991,1.999,2.134):
                    m.box((x,1.849*s,2.278),(.083,.391,.087),oil)
                for j in range(6):
                    m.box((2.055*s,0,2.638+j*.069),(.082,.457,.057),frame,pitch=-.421*s)
        m.box((.239,s*1.789,1.548),(1.576,.151,1.031),frame,.013)
        m.box((.239,s*1.877,1.548),(1.441,.038,.881),glass,.009)
        if mid:
            for x in (-.035,.466): m.box((x,s*1.914,1.548),(.046,.043,.894),edge)
            m.box((.239,s*1.915,1.548),(1.451,.046,.043),edge)
            m.box((.239,s*1.832,1.031),(1.718,.274,.073),frame,.007)
            m.box((.239,s*1.821,2.072),(1.714,.257,.089),roof,.018)
            for k in (-1,1):
                x=.239+.991*k
                m.box((x,1.794*s,1.546),(.35,.059,.981),marine,.012)
                for j in range(7):
                    m.box((x,1.83*s,1.164+.131*j),(.292,.037,.087),mint,roll=.218*s)
    m.cylinder((0,0,3.573),.119,4.901,roof,12,X)
    # Two leaf doors, a row of clerestory lights and hand forged hasps.
    m.box((-2.052,0,1.38),(.124,1.611,2.257),frame)
    for s in (-1,1):
        m.box((-2.137,s*.351,1.295),(.127,.689,2.116),marine)
        if mid:
            for j in range(5):
                m.box((-2.203,s*(.078+j*.137),1.295),(.036,.131,2.107),shade(mint,1+.075*sin(j*3.5)),.007)
            m.box((-2.233,s*.346,1.856),(.066,.552,.612),frame,.013)
            m.box((-2.267,s*.346,1.856),(.037,.431,.527),glass)
            m.box((-2.294,s*.346,1.856),(.038,.027,.542),edge)
            m.beam((-2.23,.654*s,.459),(-2.23,.059*s,1.391),.041,.116,mint)
            for z in (.425,1.434,2.196):
                m.box((-2.242,s*.568,z),(.053,.436,.066),iron,.011)
                m.cylinder((-2.26,.704*s,z),.041,.137,zinc,10)
                if near:
                    for u in (.409,.547): bolt(m,(-2.271,s*u,z),-X,.017,silver)
    m.box((-2.288,0,1.187),(.081,.351,.091),railing,.012)
    m.box((-2.349,.074,1.116),(.079,.107,.116),copper,.017)
    m.box((-2.243,0,.132),(.391,1.637,.253),plank,.013)
    m.box((-2.274,0,.212),(.401,1.664,.081),oil,.017)
    m.box((1.113,.621,3.633),(.429,.343,1.437),brick,.037)
    m.box((1.113,.621,4.321),(.593,.483,.111),zinc,.019)
    m.cylinder((1.113,.621,4.477),.138,.261,iron,12)
    m.lathe((1.113,.621,4.57),Z,[(0,.223),(.052,.217),(.147,.067)],steel,14,True)
    if not mid: return
    for j in range(5):
        m.box((1.113,.621,3.627+.122*j),(.44,.353,.021),seal)
    m.box((-2.187,0,2.447),(.286,2.141,.094),frame,.021)
    m.box((-2.084,0,2.793),(.128,1.63,.503),marine,.035)
    m.box((-2.166,0,2.793),(.053,1.528,.413),railing,.026)
    if near:
        m.sign((-2.203,0,2.806),'NET LOFT',.233,ceramic,1.397,-pi*.5,True)
    m.tube([(-2.06,0,3.229),(-2.251,0,3.229),(-2.331,0,3.141),(-2.331,0,3.049)],.033,steel,7)
    m.ellipse((-2.331,0,3.067),(.094,.094,.117),flame,10,6)
    m.lathe((-2.331,0,3.093),Z,[(0,.217),(.053,.207),(.122,.074)],roof,16,True)
    # Cork floats strung on worn nets on the sheltered rear wall.
    for i in range(3):
        x=2.132+i*.079
        m.box((x,0,2.236),(.139,2.949,.123),larch)
        for j in range(15):
            y=-1.356+j*.188
            end=.574+.338*cos(j*.29)+.061*i
            m.tube([(x,y,2.271),(x+.042,y+.057,1.812),(x-.024,y+.039,1.217),
                    (x+.038,y,end)],.009,hemp,5)
            if i==2 and j%2==0:
                m.ellipse((x+.05,y,2.015),(.073,.074,.119),buoy if j%3 else canvas,10,6)
        if near:
            for j in range(8):
                m.tube([(x,-1.354+.188*q,2.162-.138*j+.172*cos(q*.29))
                        for q in range(15)],.009,hemp,5)
    lifebuoy(m,(2.414,.717,1.449),pi*.5,.311)

WHARF={'FishingPier':(jetty,3),'NetShed':(hut,3),'Daymark':(daymark,3),
       'ChannelBuoy':(float_mark,3),'BeaconLens':(lens,3)}
