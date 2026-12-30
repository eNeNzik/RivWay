"""Individual longitudinal and transverse sections of the front-engine road cars.

See Docs/ReferenceRoad.md for the dimensional drawings and matching side views.
The two Widebody shells leave room for separate painted arch extensions.
"""
from loft import Section

PROFILES={
    'Challenger': Section(
        (1060,1079,1093,1053,1025,1004,976,930,865),
        (1018,1031,1041,1009,979,971,959,927,871),
        (95,60,29,36,40,36,28,56,102),
        (38,12,3,1,-3,0),38,.42,.812,106,(24,28,45,14)),
    'Charger': Section(
        (1026,1048,1066,1020,988,970,922,869,814),
        (994,1018,1036,988,953,943,932,888,826),
        (113,65,29,35,42,37,28,57,111),
        (53,18,5,0,-5,0),50,.345,.768,153,(54,51,54,21)),
    'M4': Section(
        (987,1024,1040,986,954,942,892,826,745),
        (958,997,1012,949,918,910,891,844,762),
        (89,40,1,20,33,22,8,37,98),
        (66,25,6,0,-4,0),62,.317,.742,163,(32,42,55,21)),
    'M5': Section(
        (1025,1046,1057,1015,991,967,913,872,807),
        (994,1011,1023,988,961,948,913,866,806),
        (74,38,4,10,15,12,5,31,84),
        (49,18,5,1,-2,0),46,.386,.784,141,(37,44,48,19)),
    'RS5': Section(
        (972,998,1011,980,949,930,861,822,776),
        (943,963,985,953,926,911,889,847,798),
        (77,41,2,12,21,15,4,32,81),
        (52,19,6,0,-4,0),43,.396,.802,145,(59,52,46,17)),
    'RS6': Section(
        (1054,1068,1040,1014,991,977,910,856,805),
        (1016,1036,1031,1004,981,968,937,893,819),
        (68,32,2,15,21,17,4,28,81),
        (47,23,7,0,-5,0),40,.449,.796,116,(28,49,43,12)),
    'Panamera': Section(
        (928,971,1014,959,921,899,814,729,638),
        (911,967,990,931,893,872,884,782,665),
        (107,57,1,19,32,24,9,43,112),
        (59,25,8,2,-1,0),76,.295,.613,211,(68,52,59,21)),
}

def rear_light(p):
    """One half of the rear lamp, including the horizontal boot trim."""
    from coach import lamp,ruby,piano,cut,refl,scarlet
    from lamps import housing,strip,clear,oxblood
    c=p.c
    n=c.name
    def line(points,r=.011,h=.04,mat=lamp):
        strip(p,points,r,h,mat)

    if n=='Challenger':
        # Two isolated racetracks, with the centre panel behind the lettering.
        p.patch([(0,.997),(.878,.997),(.961,.956),(.975,.805),
                 (.91,.768),(0,.768)],piano,.008,.115)
        contour=[(.192,.943),(.842,.947),(.923,.919),(.936,.827),
                 (.89,.81),(.209,.809),(.177,.842),(.174,.913)]
        p.patch(contour,oxblood,.014,.2)
        p.line([(.218,.928),(.838,.93),(.9,.917),(.916,.85),(.876,.829),
                (.221,.828),(.2,.847),(.198,.914)],.012,lamp,.034,True,.19)
        if c.middle:
            p.line([(.216,.876),(.834,.875),(.881,.874)],.016,clear,.026)
            p.line([(.558,.954),(.563,.806)],.005,cut,.05)
            p.line([(.596,.876),(.863,.876)],.008,ruby,.041)
        return .877
    if n=='Charger':
        # The lower light guide climbs over the registration recess.
        p.patch([(0,.944),(.62,.935),(.902,.91),(.977,.87),(.944,.751),
                 (.54,.748),(.374,.794),(0,.799)],piano,.009,.092,pivot=(.636,.838))
        path=[(0,.923),(.5,.918),(.797,.898),(.903,.879),(.941,.845),
              (.916,.78),(.828,.772),(.551,.775),(.451,.815),(.407,.822),(0,.822)]
        p.line(path,.021,oxblood,.022)
        line(path,.011,.043)
        if c.middle:
            line([(.551,.836),(.746,.841),(.889,.835)],.012,.029,clear)
            p.line([(.517,.928),(.539,.759)],.0045,cut,.057)
        return .835
    if n=='Panamera':
        p.patch([(0,.868),(.509,.862),(.931,.856),(.965,.828),(.9,.759),
                 (.615,.759),(.409,.799),(0,.801)],piano,.009,.075)
        line([(0,.852),(.436,.85),(.781,.84),(.933,.829)],.009,.027)
        line([(.478,.827),(.73,.818),(.9,.813),(.956,.826)],.008,.031)
        if c.middle:
            line([(.583,.803),(.736,.804),(.878,.803)],.007,.024,ruby)
            line([(.691,.783),(.899,.786)],.006,.026,refl)
            p.line([(.717,.859),(.732,.756)],.0036,cut,.046)
        return .822
    if n=='M4':
        # A single light blade widens over the swept outer corner.
        outline=[(.328,.798),(.386,.832),(.663,.824),(.846,.84),(.964,.819),
                 (.942,.749),(.816,.692),(.68,.691),(.559,.748),(.373,.759)]
        housing(p,outline,.116,True,pivot=(.681,.779))
        line([(.368,.794),(.551,.794),(.631,.765),(.73,.741),(.841,.749),(.924,.812)],.012)
        if c.middle:
            p.patch([(.773,.748),(.839,.761),(.89,.816),(.949,.814),
                     (.866,.736),(.781,.731)],lamp,.044,.11)
            line([(.416,.772),(.549,.766)],.006,.032,clear)
        return .786
    if n=='M5':
        housing(p,[(.36,.826),(.683,.854),(.842,.886),(.953,.875),
                   (.948,.738),(.679,.716),(.401,.732)],.103,True)
        line([(.387,.781),(.784,.787),(.843,.808),(.834,.844),(.73,.846)],.016)
        if c.middle:
            line([(.401,.751),(.763,.753)],.007,.031,clear)
            line([(.836,.794),(.941,.813)],.011,.04,ruby)
        return .807
    if n=='RS5':
        housing(p,[(.338,.819),(.397,.843),(.93,.859),(.968,.822),
                   (.941,.695),(.724,.699),(.443,.735)],.08,True)
        for j in range(3):
            u=.397+j*.103
            p.patch([(u,.806),(u+.066,.806),(u+.091,.779),(u+.026,.779)],lamp,.042)
        line([(.711,.79),(.843,.79),(.913,.829)],.015)
        line([(.849,.793),(.918,.732)],.014)
        if c.middle:
            line([(.45,.755),(.605,.755)],.008,.031,clear)
        return .794
    # Avant. Nine inclined blades under the horizontal crossbar.
    housing(p,[(.361,.82),(.459,.867),(.944,.88),(.942,.732),
               (.503,.739),(.414,.787)],.075,True)
    p.line([(0,.846),(.473,.846),(.899,.857)],.019,piano,.031)
    line([(.419,.822),(.944,.834)],.007)
    for j in range(9):
        u=.457+j*.051
        v=.81+.009*j/8
        line([(u,v),(u+.011,v-.027),(u+.031,v-.046)],.009)
    if c.near:
        line([(.441,.864),(.853,.873)],.003,.042,scarlet)
    return .813


def rear(c):
    """Rear bumper sections by normalized half-width, lamp and outlet clearances."""
    from coach import X,V,seq,mix,curve,cut,steel,ruby,trim,piano,carbon
    from panels import Panel,vent
    from fascia import plate,outlets
    n=c.name
    m=c.m
    p=Panel(c,'tail')
    # Plate height, upper contour of the apron, centre strake offsets.
    plate_z,contour,fins={
        'Challenger':(.483,[(0,.357),(.351,.359),(.48,.413),(.83,.416),(1,.302)],()),
        'Charger':(.542,[(0,.407),(.395,.409),(.583,.386),(.831,.365),(1,.26)],(.244,)),
        'M4':(.693,[(0,.435),(.436,.444),(.583,.441),(.736,.416),(.838,.238),(1,.203)],(.079,.226,.556)),
        'M5':(.703,[(0,.385),(.432,.385),(.519,.427),(.877,.428),(1,.299)],(.137,.348)),
        'RS5':(.694,[(0,.409),(.43,.418),(.693,.463),(.855,.452),(1,.264)],(.129,.318)),
        'RS6':(.705,[(0,.416),(.409,.421),(.612,.53),(.874,.505),(1,.24)],()),
        'Panamera':(.578,[(0,.344),(.463,.367),(.578,.403),(.865,.402),(1,.32)],(.122,.328)),
    }[n]
    rows=[]
    for u in seq(c.steps(72,38,22,12),-.98,.98):
        z=curve(abs(u),contour)
        row=[p(u,mix(c.ground,z,t),bias) for t,bias in
             ((0,.01),(.21,.015),(.6,.019),(.91,.032),(.98,.031),(1,.002))]
        rows.append(row)
    m.sheet(rows,trim if n in ('Challenger','Charger') else carbon,-X)
    if c.middle:
        m.tube([r[-2] for r in rows],.007,piano,6)
    if n in ('RS6','M5','Panamera'):
        width={'M5':.436,'RS6':.534,'Panamera':.449}[n]
        inset=[(width*.84,contour[0][1]-.042),(width,.194),(-width,.194),
               (-width*.84,contour[0][1]-.042)]
        p.well(inset,.13,vent,piano,steel if n=='Panamera' else None,h=.033,depth=.013)
    for side in (-1,1):
        with m.local(scale=(1,side,1)):
            if n=='Charger':
                p.well([(.843,.584),(.978,.607),(.941,.423),(.895,.407)],
                       .163,vent,trim,h=.006,depth=.012)
            if n in ('M4','M5','RS6'):
                edge={'M4':.891,'M5':.924,'RS6':.932}[n]
                lean=.023 if n!='RS6' else -.055
                ends=[(edge,.272),(edge+lean,.512 if n!='RS6' else .438)]
                p.line(ends,.023,cut,.028)
                p.line(ends,.012,ruby,.048)
            else:
                z={'Challenger':.428,'Charger':.595,'RS5':.492,'Panamera':.464}[n]
                start=.474 if n=='Challenger' else .565
                p.patch([(start,z),(.849,z+.018),(.831,z+.05),(start+.021,z+.034)],
                        ruby,.022,.115,dome=.008)
            if not c.middle:
                continue
            if n in ('M4','M5','RS5','RS6','Panamera'):
                # Shut line turns below the plate then up to the lamp corner.
                y=plate_z-.145
                p.line([(0,y),(.367,y+.003),(.515,y+.021),(.58,y+.074),
                        (.634,.741)],.0038,cut,.005)
            elif n=='Challenger':
                p.line([(0,.748),(.931,.746),(.977,.791)],.003,cut,.004)
            for offset in fins:
                anchor=c.face(-1,offset,.231,.053)
                section=[(.211,-.076),(-.016,-.067),(-.019,.009),(.004,.076),(.222,.069)]
                m.sheet([[anchor+V((x,w,z)) for x,z in section] for w in (-.007,.007)],
                        carbon,ring=True,cap=True,smooth=False)
            if c.near:
                for u in (.421,.791):
                    m.cylinder(p(u,.527,.012),.01,.006,trim,12,-X)
                    m.cylinder(p(u,.527,.016),.007,.003,c.paint,12,-X)
    plate(c,plate_z)
    outlets(c)


def deck_lip(c):
    from coach import seq,V,carbon,piano
    # Span, chord, kick and forward curvature of each trailing edge.
    span,chord,kick,sweep,mat={
        'Challenger':(.937,.129,.079,.025,piano),
        'Charger':(.894,.156,.062,.074,piano),
        'M4':(.848,.117,.038,.054,carbon),
        'M5':(.821,.101,.023,.034,piano),
        'RS5':(.937,.133,.032,.041,carbon),
    }[c.name]
    rows=[]
    for t in seq(c.steps(48,30,16,10),-1,1):
        v=span*t
        high=kick*(1-.79*t**6)
        y=.05+sweep*t**4
        base=c.top(y-c.L,v)
        rows.append([base+V((u*chord,0,q*high)) for u,q in
                     ((1,-.12),(.61,.31),(.12,.893),(-.25,1),
                      (-.28,.849),(-.027,.08),(.034,-.38))])
    c.m.sheet(rows,mat,ring=True,cap=True)


def detail(c):
    """Model-specific shut lines, pressed door blades and cabin fittings."""
    from coach import V,X,Y,bezier,pi,cos,sin,finish,trim,cut,piano,metal,chrome,scarlet
    from panels import Panel
    if not c.middle:
        return
    n=c.name
    m=c.m
    if n=='Panamera':
        # Tri-section spoiler cassette stowed flush in the liftback.
        p=Panel(c,'deck')
        p.line([(.076,-.702),(.258,-.672),(.316,-.623),(.316,.623),
                (.258,.672),(.076,.702)],.0038,piano,.004,True,.092)
        for k in (-1,1):
            p.line([(.075,k*.392),(.315,k*.374)],.003,cut,.006)
    if n in ('Charger','M4','RS5','RS6'):
        # Taper the lower door pressing away from both wheel openings.
        # The return beneath the feature line is a shallow, rolled surface.
        a,b,u,v,rise={
            'Charger':(-.995,.557,.21,.23,.695),
            'M4':(-.864,.704,.14,.182,.22),
            'RS5':(-.838,.741,.144,.16,.177),
            'RS6':(-.916,.821,.124,.161,.192),
        }[n]
        path=bezier((a,u),(b-.02,u),(b+.14,v),(b+.18,rise),c.steps(31,18,9))
        if n=='Charger':
            path+=bezier(path[-1],(.74,.824),(.414,.878),(-.983,.963),c.steps(29,16,8))[1:]
        for side in (-1,1):
            blade=[]
            for i,(x,t) in enumerate(path):
                strength=sin(i*pi/(len(path)-1))
                dx,dt=path[min(i+1,len(path)-1)]-path[max(i-1,0)]
                span=(dx*dx+dt*dt)**.5
                blade.append([c.side(x-dt*w/span,t+dx*w/span,side,.001+height*strength)
                             for w,height in ((-.035,-.002),(-.014,.007),(0,.009),(.01,.008),(.05,-.003))])
            m.sheet(blade,c.paint,Y*side)
    if not c.near:
        return
    s=c.style
    dash=min(s.screen-.172,c.seat+.834)
    h=min(s.cowl-.064,c.height(dash+.177,0)-.033)
    # The driver's instrument collision and live needle pivots stay intact.
    # Passenger trim sits between the centre stack and the outer register.
    if n=='Panamera':
        # Sport Chrono clock on its pod above the centre vents.
        origin=V((dash-.036,0,h+.061))
        m.ellipse(origin+V((.032,0,-.017)),(.086,.082,.073),trim,24,10)
        m.cylinder(origin-X*.038,.052,.043,cut,36,X)
        m.torus(origin-X*.059,X,.051,.0034,chrome,36,7)
        for i in range(12):
            t=pi*i/6
            m.box(origin+V((-.06,.042*cos(t),.042*sin(t))),(.002,.01,.002),metal,roll=t)
        m.tube([origin+V((-.062,-.011,-.006)),origin+V((-.062,.029,.015))],.0017,scarlet,6)
    else:
        from cabin import led
        shade={'M4':0x18222d,'M5':0x40362f,'RS5':0x28292a,'RS6':0x171822,
               'Challenger':0x33282a,'Charger':0x212931}[n]
        with m.local((dash-.133,.341,h-.08)):
            m.box((0,0,0),(.015,.297,.061),finish(shade,.37,.21),.007)
            if n in ('Challenger','Charger'):
                m.sign((-.009,0,0),'392  HEMI',.022,chrome,.159,-pi/2,True)
            else:
                m.sign((-.009,.074,.003),n,.018,metal,.062,-pi/2,True)
                m.box((-.009,0,-.022),(.003,.286,.003),led)
                if n in ('RS5','RS6'):
                    for j in range(4):
                        m.box((-.009,-.068+j*.022,.007),(.003,.019,.025),piano,.001)
                else:
                    for j,col in enumerate((0x1388e9,0x152864,0xc32e35)):
                        m.box((-.009,.016+j*.009,.006),(.003,.008,.019),finish(col),roll=-.287)
