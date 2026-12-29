"""Italian body sections fitted to the axle pairs in Garage.h.

The rib and rocker offsets are estimates from the views in ReferenceItaly.md.
The game keeps a centred wheelbase even on the long-nosed F8.
"""
from loft import Section

PROFILES={
    # The BC's open tub falls away between two raised fenders.
    'Huayra':Section(
        (888,896,912,862,806,754,647,545,480),
        (864,892,910,835,765,788,846,741,534),
        (108,47,0,38,63,42,9,58,163),
        (54,23,8,0,-2,0),61,.265,.673,205,(34,24,44,16)),
    # The coupe carries a continuous convex shoulder into its teardrop canopy.
    'Utopia':Section(
        (839,865,889,846,792,742,640,571,543),
        (838,887,921,844,766,805,863,748,572),
        (138,58,1,45,80,47,10,49,168),
        (68,29,7,-2,-3,0),77,.227,.654,175,(27,29,66,21)),
    'F8':Section(
        (909,921,929,877,812,724,617,537,474),
        (908,917,917,828,758,763,813,672,504),
        (84,38,0,29,48,31,7,37,127),
        (44,20,8,1,-1,0),45,.303,.658,180,(23,33,46,15)),
    # Front engine, rearward glasshouse. The hood stands proud of the wings.
    'F812':Section(
        (922,936,951,943,900,841,770,611,541),
        (895,924,948,911,862,838,851,693,555),
        (99,40,0,22,41,32,10,49,142),
        (58,26,11,3,0,0),55,.365,.637,212,(33,48,61,13)),
    # Distinct, straighter sections, with short rolled edges at the shoulder.
    'Revuelto':Section(
        (846,865,909,878,837,761,612,489,414),
        (851,892,932,906,838,808,842,662,487),
        (112,42,0,36,68,36,8,46,131),
        (74,51,29,10,0,0),33,.402,.666,201,(26,29,43,10)),
    'STO':Section(
        (819,844,885,856,798,719,597,513,477),
        (828,870,902,873,797,752,792,626,492),
        (82,36,0,25,36,19,6,45,138),
        (58,34,17,4,0,0),32,.372,.689,186,(39,46,43,12))}

def shield(c,us,vs):
    """Coupe metal deck and two different engine-bay openings.

    The side rails land on the same end rows as the roof and backlight.
    Keep the closed far version when the engine bay is no longer legible.
    """
    from coach import X,Y,Z,seq,cut,carbon,trim,steel,piano,rubber,metal
    from panels import vent
    m=c.m
    def point(u,v):
        return c.screen_at(u,v,False)
    if c.name=='F812':
        m.sheet([[point(u,v) for u in us] for v in vs],c.paint,Z)
        if c.lod==3:
            return
        for k in (-1,1):
            m.tube([point(k*.84,v) for v in vs],.0047,cut,5)
            # Three pairs of swept vortex generators pressed into the panel.
            for v in (.174,.403,.632):
                rows=[]
                for t in seq(c.steps(16,9,5)):
                    q=v+.153*(1-t)**3-.054*t
                    u=k*(.254+.475*t)
                    height=.008+.032*(1-t**3)
                    rows.append([point(u,q+dv)+Z*(h*height) for dv,h in (
                        (-.017,-.09),(-.014,.89),(-.009,1.),(.004,.94),(.033,.13),(.038,-.08))])
                m.sheet(rows,lambda i,j:cut if j==0 else c.paint,Z)
                if c.middle:
                    m.tube([r[1] for r in rows],.004,carbon,5)
        return
    sto=c.name=='STO'
    if not c.middle:
        m.sheet([[point(u,v) for u in us] for v in vs],carbon,Z)
        return
    # The Revuelto exposes both V12 banks. The STO has staggered covers
    # on either side of the fin, with dark recesses between the blades.
    for k in (-1,1):
        def edge(v):
            return .645 if sto else .484+.218*v
        def rim(v):
            return point(k*edge(v),v)
        rows=[]
        for v in vs:
            b=rim(v)
            rows.append([b-Z*.082,b-Z*.015,b+Z*.004,
                         point(k*(edge(v)+.038),v)+Z*.013,
                         point(k*.864,v)+Z*(.042 if not sto else .013),point(k,v)])
        m.sheet(rows,lambda i,j:carbon if j<3 or sto else c.paint,
                lambda i,j:-Y*k if j<2 else Z,smooth=False)
        m.tube([r[2] for r in rows],.0068,piano,6)
        if sto:
            for j in range(5):
                rows=[]
                for u in seq(c.steps(17,9,5),.022,.663):
                    v=.055+j*.175-.035*u
                    rows.append([point(u*k,v+dv)+Z*h for dv,h in (
                        (0.,.014),(.024,.021),(.142,.001),(.156,-.011),(.175,-.021))])
                m.sheet(rows,lambda i,j:carbon if j<2 else vent,Z,smooth=False)
                m.tube([r[0] for r in rows],.006,trim,5)
        else:
            for v in (.091,.784):
                a=rim(v)-Z*.026
                b=point(0,1.-v)-Z*.042
                m.tube([a,b],.018,steel,8)
                m.cylinder(a,.024,.022,metal,10)
    for a,b in ((0.,.075),(.886,1.)):
        m.sheet([[point(u*(.66 if sto else .718),v) for u in us]
                 for v in seq(4,a,b)],carbon,Z)
    if not sto:
        m.sheet([[point(u,.904)-Z*d for u in us] for d in (0,.246)],rubber,-X)


def petal(c,k,base):
    from coach import X,Y,Z,V,seq,bezier,steel,carbon,piano,mirror,metal,scarlet
    m=c.m
    bc=c.open
    tip=V((base.x+(.309 if bc else .137),k*(c.W+.046),base.z+(.221 if bc else .173)))
    # Approach the pod along its inboard edge. Curling a 29 mm tube back
    # past the tip pinched the inside of the last bend on the roadster.
    elbow=(.019,-.146*k,.053) if bc else (.08,-.131*k,.074)
    path=bezier(base-Z*.014,base+V((.02,k*.152,.196)),tip+V(elbow),
                tip+V((.029,-.048*k,.029)),c.steps(22,11,6))
    m.tube(path,[.018+.011*(2*v-1)**2 for v in seq(len(path)-1)],
           c.paint if bc else carbon,c.steps(10,7,5))
    if c.middle:
        m.tube([p+Z*.018 for p in path[2:-1]],.0045,scarlet if bc else metal,5)
    start=len(m.vertices)
    with m.local(tip,yaw=-.229*k):
        n=c.steps(26,14,9)
        m.lathe((0,0,0),X,[(-.056,.094),(-.051,.103),(-.029,.108),
                (.024,.091),(.073,.044),(.091,.008)],carbon if bc else c.paint,n,
                oval=.538,radial=Y)
        m.lathe((0,0,0),X,[(-.056,.094),(-.055,.084)],piano,n,oval=.538,radial=Y)
        m.lathe((0,0,0),X,[(-.059,.004),(-.055,.084)],mirror,n,True,.541,radial=Y)
        m.cylinder((.09,0,0),.008,.006,steel,8,X)
    return start


def rectangular_outlet(c,pos):
    """812 exhaust shroud with two hidden pipes and a rolled rectangular lip."""
    from coach import X,Y,Z,perimeter,metal,steel,cut
    from fascia import pipe
    profile=perimeter([(-.139,-.047),(-.126,.061),(.133,.067),(.126,-.059)],
                      1,.124 if c.middle else 0.)
    rows=[]
    for x,scale in ((.137,.89),(.022,1.),(.006,1.),(0,.953),(.004,.876),(.073,.826)):
        rows.append([pos+X*x+scale*(Y*p.x+Z*p.y) for p in profile])
    c.m.sheet(rows,lambda i,j:steel if i<2 else metal if i<4 else cut,
              ring=True,smooth=False)
    c.m.poly(rows[-1],cut,-X)
    if c.middle:
        for v in (-.058,.058):
            pipe(c,pos+Y*v+X*.035,.047,.914,hot=True)


def rear(c):
    from coach import X,seq,mix,carbon,cut,piano,steel,metal,scarlet,ruby,finish
    from panels import Panel,oval,vent,mesh
    from fascia import balance,plate,outlets
    n,m=c.name,c.m
    p=Panel(c,'tail')
    # Bottom edge of the rear bumper, sampled on each car's own surface.
    # Normalised breadth and diffuser height in metres.
    profiles={
        'F8':((0,.301),(.32,.31),(.491,.44),(.702,.451),(.855,.424),(.979,.221)),
        'F812':((0,.379),(.24,.369),(.42,.294),(.578,.261),(.782,.25),(.97,.214)),
        'STO':((0,.527),(.371,.542),(.574,.491),(.762,.282),(.949,.223)),
        'Revuelto':((0,.552),(.358,.55),(.45,.4),(.76,.381),(.962,.223)),
        'Utopia':((0,.298),(.223,.302),(.478,.356),(.61,.492),(.846,.411),(.961,.323)),
        'Huayra':((0,.294),(.412,.296),(.482,.43),(.788,.448),(.973,.388))}
    strakes={'F8':(.123,.292,.455),'F812':(.096,.263,.427,.836),
             'STO':(.292,.431,.623),'Revuelto':(.288,.453,.669),
             'Utopia':(.142,.312,.495),'Huayra':(.096,.235,.377,.715)}
    plate_z={'F8':.462,'F812':.502,'Huayra':.413,'Utopia':.385,'Revuelto':.417,'STO':.358}
    guide=profiles[n]
    if n=='F8':
        p.patch(balance([(.224,.847),(.869,.901),(.961,.733),(.81,.661),
                         (.386,.638),(.252,.671)]),piano,.006,.139)
        p.well(balance([(.203,.906),(.482,.912),(.379,.864),(.193,.86)]),.181,cut,carbon)
    elif n in ('STO','Revuelto'):
        p.well(balance([(.353,.778),(.924,.723),(.919,.519),(.562,.467),(.343,.51)]),
               .041,vent,carbon,h=.007,depth=.012)
    elif n=='F812':
        p.patch(balance([(.253,.848),(.865,.881),(.921,.798),
                         (.724,.732),(.402,.756),(.313,.799)]),piano,.006,.121)
    else:
        h=.702 if c.open else .673
        p.well(oval(0,h,.224,.172,c.steps(39,23,15,10)),0.,vent,piano,steel,h=.008,depth=.024)
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            rows=[]
            for a,b in zip(guide,guide[1:]):
                for t in seq(c.steps(7,4,3,2))[:-1]:
                    u=mix(a[0],b[0],t)
                    top=mix(a[1],b[1],t)
                    rows.append([p(u,mix(c.ground+.009,top,q),.008+.028*(1-q)**2)
                                 for q in seq(c.steps(7,4,2,2))])
            m.sheet(rows,carbon,-X)
            if c.middle:
                rim=[row[-1]-X*.008 for row in rows]
                m.tube(rim,.016 if n=='STO' else .008,
                       finish(0xf87417,.317,.119) if n=='STO' else scarlet if c.open else piano,6)
            if n=='F8':
                port=[(.375,.354),(.553,.591),(.888,.639),(.931,.498),(.854,.326)]
                p.well(port,.163,vent,carbon,h=.011,depth=.017)
                p.line([(.432,.381),(.611,.413),(.918,.462)],.012,ruby,.036)
            elif n=='F812':
                port=[(.637,.433),(.71,.671),(.937,.728),(.927,.458)]
                p.well(port,.117,vent,carbon,h=.007,depth=.012)
                p.slats(port,4,False,piano,.016,.005)
            elif n=='Utopia':
                p.well(oval(.745,.654,.148,.188,c.steps(37,22,13,9)),
                       0,cut,carbon,metal,h=.007,depth=.014)
                p.well([(.217,.753),(.557,.84),(.633,.739),(.531,.501),(.284,.489)],
                       .264,vent,piano,h=.008,depth=.019)
                if c.middle:
                    p.line([(.192,.611),(.448,.65),(.595,.698)],.013,metal,.037)
            elif n=='Huayra':
                p.well([(.229,.628),(.462,.691),(.571,.558),(.918,.486),
                        (.877,.391),(.503,.388),(.326,.474)],.17,vent,carbon,h=.008,depth=.02)
                p.patch([(.543,.793),(.811,.865),(.929,.749),(.895,.581),(.633,.614)],
                        carbon,.006,.26)
                p.line([(.432,.387),(.439,.455),(.931,.497)],.009,scarlet,.03)
            elif n=='Revuelto':
                p.well([(.26,.636),(.761,.627),(.914,.511),(.484,.414),(.302,.54)],
                       .034,mesh,carbon,h=.022,depth=.011)
                p.line([(.239,.572),(.475,.419),(.902,.49)],.025,c.paint,.044)
            else:
                p.line([(.535,.511),(.925,.478)],.021,c.paint,.03)
                if c.middle:
                    p.line([(.577,.493),(.947,.455)],.012,ruby,.048)
            if c.middle:
                for w in strakes[n]:
                    x=c.face(-1,w,.247,.048).x
                    top=.279 if w<.33 else .337 if n!='Utopia' else .412
                    z=c.ground-.018
                    path=[(x+.277,z+.003),(x-.011,z),(x-.061,z+.047),
                          (x-.021,top-.051),(x+.029,top),(x+.299,top-.04)]
                    m.sheet([[(a,w+d,b) for a,b in path] for d in (-.007,.007)],
                            carbon,ring=True,cap=True,smooth=False)
                    if c.near:
                        m.tube([(a,w,b) for a,b in path[1:5]],.0048,steel,6)
    plate(c,plate_z[n])
    outlets(c)


def instruments(c,dash,h):
    from coach import X,seq,pi,cos,sin,chrome,metal,steel,piano,cut,pearl,scarlet
    m=c.m
    with m.local((dash-.146,0,h-.155),pitch=.15):
        m.box((0,0,-.002),(.057,.304,.131),metal,.018)
        m.box((.004,0,-.113),(.057,.229,.103),steel,.021)
        for count,dz,r in ((4,.021,.032),(3,-.106,.027)):
            for j in range(count):
                y=(j-(count-1)/2)*.071
                m.cylinder((-.031,y,dz),r,.016,cut,24,X)
                m.torus((-.04,y,dz),X,r,.0026,chrome,24,6)
                for a in seq(11,-.22*pi,1.22*pi):
                    m.box((-.04,y+.79*r*cos(a),dz+.79*r*sin(a)),(.001,.004,.0014),pearl,roll=a)
                a=.207+.329*j
                m.tube([(-.041,y,dz),(-.041,y+r*.691*cos(a),dz+r*.691*sin(a))],
                       [.002,.0007],pearl,6)
        for j in range(-3,4):
            m.cylinder((-.036,.037*j,-.036),.011,.033,piano if j else scarlet,12,X,.0018)
            if j:
                m.box((-.052,.037*j,-.031),(.013,.004,.011),metal,.0012)


def selector(c,x,z):
    from coach import Y,Z,V,pi,metal,chrome,steel,cut,scarlet,bronze,carbon,piano,pearl
    m=c.m
    if c.name in ('Utopia','Huayra'):
        # Exposed pivots, linkage and a milled gate around the shift lever.
        with m.local((x-.044,0,z+.039)):
            m.box((0,0,0),(.253,.143,.034),metal if c.open else steel,.016)
            m.box((0,0,.018),(.151,.088,.007),cut,.003)
            for k in (-1,1):
                m.beam((-.084,.045*k,.018),(.013,.042*k,.084),.012,.023,metal,.004)
                m.beam((.093,.045*k,.018),(.013,.042*k,.084),.012,.021,metal,.003)
                m.cylinder((.014,.047*k,.084),.017,.012,chrome,12,Y)
                m.cylinder((.014,.054*k,.084),.008,.005,piano,6,Y)
                m.cylinder((-.102,k*.049,.018),.006,.005,steel,6,Z)
            m.cylinder((.014,0,.084),.013,.094,steel,16,Y)
            tip=V((-.024,0,.228))
            m.tube([(.029,0,.021),(.014,0,.084),tip],[.013,.012,.009],chrome,13)
            m.ellipse(tip,(.026,.026,.038),bronze if c.open else metal,18,10)
            m.torus(tip,Z,.026,.002,chrome,18,5)
    elif c.name in ('F8','F812'):
        with m.local((x-.027,0,z+.042),pitch=-.211):
            m.box((0,0,0),(.272,.105,.044),carbon,.012)
            for i,label in enumerate(('R','AUTO','PS')):
                u=.078*(1-i)
                m.cylinder((u,0,.023),.028,.022,piano,24,Z,.003)
                m.torus((u,0,.029),Z,.029,.0022,chrome,24,5)
                with m.local((u,0,.035),pitch=pi/2):
                    m.sign((0,0,0),label,.009,pearl,.039,-pi/2)
    else:
        with m.local((x+.009,0,z+.074),pitch=-.295):
            m.box((0,0,0),(.299,.171,.071),carbon,.018)
            m.cylinder((.037,0,.041),.032,.016,cut,16,Z)
            m.cylinder((.037,0,.053),.026,.01,metal,16,Z)
            # Aircraft-style flip cover and the slim reverse paddle.
            m.box((.084,0,.073),(.073,.081,.015),scarlet,.007,pitch=-.935)
            m.cylinder((.061,0,.046),.008,.103,piano,13,Y)
            m.box((-.067,0,.051),(.048,.105,.019),metal,.005,pitch=.41)
            m.box((-.072,0,.063),(.018,.087,.003),piano,.001,pitch=.41)
            for k in (-1,1):
                m.box((.016,k*.065,.042),(.07,.016,.015),steel,.003)


def detail(c):
    from coach import X,Z,V,seq,carbon,cut,scarlet,steel,piano
    from panels import Panel,vent
    m,n=c.m,c.name
    if n=='Huayra':
        # Raised air collector between the rear fairings, aft of the windblock.
        rows=[]
        for v in seq(c.steps(22,12,6)):
            x=c.back-.077-v*1.006
            w=.129-.037*v
            high=.006+.286*(1.-v)**1.26
            rows.append([c.top(x,u*w/c.width(x))+Z*(high*(1.-u**4)**.46-.006)
                         for u in seq(c.steps(18,10,6),-1,1)])
        m.sheet(rows,carbon,Z)
        m.sheet([rows[0],[V((p.x,p.y,c.style.hip-.012)) for p in rows[0]]],vent,X)
        m.tube(rows[0],.011,c.paint,7)
        if c.middle:
            for k in (-1,1):
                m.tube([r[len(r)//2+2*k] for r in rows],.006,scarlet,6)
    if n=='F8' and c.middle:
        # Three transverse extraction slots in the clear engine cover.
        for v in (.272,.466,.658):
            rows=[]
            for u in seq(c.steps(25,14,7),-.587,.587):
                rows.append([c.screen_at(u,v+q-.062*u*u,False)+Z*h
                             for q,h in ((-.008,.006),(.003,.014),(.043,.013),(.052,.008))])
            m.sheet(rows,lambda i,j:cut if j==1 else piano,Z,smooth=False)
            m.tube([r[1] for r in rows],.004,steel,5)
    if n=='F812' and c.lod<3:
        side=Panel(c,'side')
        for k in (-1,1):
            with m.local(scale=(1,k,1)):
                for j in range(3):
                    x=-c.a-c.arch-.039
                    v=.284+j*.161
                    side.well([(x,v),(x-.329,v+.119),(x-.31,v+.151),(x-.013,v+.039)],
                              .176,cut,carbon,h=.005,depth=.009)
