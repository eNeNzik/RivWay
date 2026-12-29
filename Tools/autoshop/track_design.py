"""Corvette, McLaren and Bugatti body sections and fittings.

See Docs/ReferenceTrack.md for the reference views. Heights exclude aero
devices and engine covers. Sections use the game's axle datum throughout.
"""
from loft import Section

PROFILES={
    # The C8's rear arches swell into the deck. The C7's front wheels
    # flank a much longer bonnet capped by the separate LT5 shroud.
    'Stingray': Section(
        (951,961,940,904,851,796,688,568,489),
        (944,958,952,913,837,810,851,692,508),
        (77,32,0,26,56,37,12,53,141),
        (39,17,7,2,0,0),39,.353,.686,161,(48,33,38,12)),
    'ZR1': Section(
        (916,947,960,913,880,841,756,636,545),
        (923,960,970,908,856,839,846,705,550),
        (97,38,1,24,41,26,9,48,139),
        (28,11,5,1,-1,0),45,.316,.663,184,(66,39,45,9)),
    # Broad sweep on the coupe. The Senna has a lower centre, squarer
    # fender peaks and a pronounced wedge before the front splitter.
    'M750': Section(
        (879,916,932,888,836,799,724,596,501),
        (873,908,945,917,832,824,854,704,499),
        (128,67,1,31,65,39,9,64,159),
        (43,17,7,1,-2,0),69,.248,.667,201,(33,28,51,20)),
    'Senna': Section(
        (823,850,883,886,833,768,632,562,496),
        (822,861,931,881,801,788,827,671,495),
        (132,65,2,30,52,37,10,48,131),
        (21,11,4,1,0,0),41,.303,.656,154,(52,42,49,9)),
    # The longtail tapers continuously behind the wheel. Divo carries its
    # wider upper haunch further aft and has a flatter outer shoulder.
    'Chiron': Section(
        (807,844,936,864,819,784,724,674,601),
        (809,884,977,909,826,807,857,748,633),
        (113,58,0,21,39,25,7,48,153),
        (54,27,9,0,-2,0),83,.284,.673,141,(45,48,71,24)),
    'Divo': Section(
        (864,894,944,904,824,786,710,597,521),
        (861,922,978,923,819,812,852,687,536),
        (85,32,0,22,46,36,8,58,172),
        (32,12,5,0,-1,0),56,.117,.401,182,(40,38,48,12)),
}

def lamp_pair(c,side):
    """Build one half of the rear light pack. The pivot ignores LOD lift."""
    from coach import lamp,ruby,piano,chrome,bezier,seq
    from lamps import housing,strip,clear,bulbs
    from panels import Panel
    n,m=c.name,c.m
    p=Panel(c,'tail')
    if n=='Stingray':
        # C8 open chevrons. Separate smoked chambers under the shelf.
        h=.764
        for j in range(2):
            u=.412+j*.276
            z=h+.024*j
            outline=[(u,z+.043),(u+.241,z+.069),(u+.282,z+.021),
                     (u+.236,z-.048),(u+.01,z-.067),(u+.047,z-.006)]
            housing(p,outline,.162,True)
            strip(p,[(u+.019,z-.055),(u+.223,z-.032),(u+.257,z+.018),
                     (u+.233,z+.055)],.012,.045,lamp)
            if c.middle:
                strip(p,[(u+.061,z+.009),(u+.184,z+.024)],.011,.04,clear)
                bulbs(p,(u+.072,z+.008),(u+.182,z+.022),6,.004,.051,chrome)
    elif n=='ZR1':
        h=.759
        p.patch([(.359,.828),(.919,.842),(.959,.804),(.932,.685),(.391,.662)],piano,.008,.084)
        for u in (.393,.669):
            path=[(u,h+.04),(u+.025,h+.072),(u+.239,h+.069),
                  (u+.227,h-.012),(u+.158,h-.064),(u+.031,h-.053)]
            housing(p,path,.153,True)
            rim=p.path(path,True,.155)
            m.sheet([[p(u+.116+(x-u-.116)*r,h+(y-h)*s,d) for x,y in rim]
                     for r,s,d in ((.966,.918,.033),(.908,.828,.046),
                                   (.794,.534,.047),(.751,.449,.036))],lamp,p.axis,ring=True)
            if c.middle:
                p.line([(u+.064,h+.017),(u+.165,h+.02)],.009,clear,.041)
    elif n=='Divo':
        # Faceted vanes radiate towards the flanks. Black gaps between
        # rows keep the matrix visible when the brake circuit is live.
        h=.708
        if c.middle:
            count=15 if c.near else 10
            for j,t in enumerate(seq(count-1)):
                for row in (-1,0,1):
                    u=.39+.54*t-.019*abs(row)
                    z=h+.017*t*t+row*(.032+.015*t)
                    span=.243/count
                    depth=.044+.023*(1-t)+.006*row
                    edge=[(u-span,z-.009),(u-.002,z+.011),(u+span,z+.012),
                          (u+.006,z-.012)]
                    m.sheet([[p(x,y,d) for x,y in edge] for d in (.014,depth)],
                            ruby,ring=True,smooth=False)
                    m.poly([p(x,y,depth) for x,y in edge],lamp if (j+row)%4 else ruby,p.axis)
        else:
            p.line([(.37,.706),(.677,.721),(.944,.737)],.026,lamp,.043)
    else:
        if n=='Chiron':
            h=.691
            guide=[(0,h),(.436,h+.003),(.842,h+.002),(.955,h-.006)]
        elif n=='Senna':
            h=.701
            guide=[(.233,.698),(.562,h),(.916,.708)]
        else:
            h=.695
            guide=bezier((.363,.704),(.631,.738),(.834,.735),(.948,.659),c.steps(21,12,6))
        p.line(guide,.021,piano,.031)
        strip(p,guide,.0105,.054,lamp)
        if n=='Senna':
            bulbs(p,(.292,.699),(.866,.706),19,.004,.062,lamp)
        if n=='M750' and c.middle:
            strip(p,[(.521,.689),(.76,.685),(.891,.653)],.004,.044,ruby)
    m.socket('TailR' if side>0 else 'TailL',c.face(-1,.761*p.w,h,.058))


def rear(c):
    from coach import X,Y,V,carbon,cut,piano,steel,trim,ruby,seq,mix,smooth
    from panels import Panel,mesh,vent,oval
    from fascia import plate,outlets,pipe,balance
    n,m=c.name,c.m
    p=Panel(c,'tail')
    # Plate centre, lower break at centre/edge and lateral strake positions.
    tag,low,high,fins={
        'Stingray':(.592,.405,.453,(.165,.481)),
        'ZR1':(.461,.579,.606,(.279,.697)),
        'Senna':(.393,.529,.548,(.17,.34,.52,.694,.823)),
        'M750':(.436,.542,.264,(.31,.556)),
        'Chiron':(.546,.444,.421,(.227,.453)),
        'Divo':(.458,.387,.542,(.318,.574,.773))}[n]
    rows=[]
    for u in seq(c.steps(54,32,18,10),-1,1):
        h=mix(low,high,smooth((abs(u)-.39)/.56))
        rows.append([p(u,mix(c.ground,h,t),d) for t,d in
                     ((0,.02),(.32,.029),(.701,.015),(.909,.017),(.98,.027),(1,.022))])
    m.sheet(rows,lambda i,j: carbon if j<4 else piano,-X)
    if n in ('M750','Senna'):
        grille=balance([(.273,.752),(.809,.758),(.958,.72),(.907,.589),
                        (.728,.568),(.312,.602)] if n=='M750' else
                       [(.653,.73),(.966,.739),(.937,.558),(.823,.535),(.424,.541)])
        p.well(grille,.117,mesh,carbon,h=.009,depth=.012)
    if n in ('Divo','Chiron'):
        grille=balance([(.668,.767),(.972,.751),(.922,.477),(.644,.422),(.324,.433)]
                       if n=='Chiron' else [(.592,.787),(.971,.782),(.949,.614),(.453,.579)])
        p.well(grille,.092,mesh,piano,h=.011,depth=.013)
    for side in (-1,1):
        with m.local(scale=(1,side,1)):
            if n=='Stingray':
                duct=[(.781,.676),(.972,.682),(.963,.464),(.695,.499)]
                p.well(duct,.126,vent,piano,h=.009,depth=.009)
                p.slats(duct,4,False,steel,.018,.0042)
                p.line([(.386,.43),(.731,.452),(.962,.473)],.009,c.paint,.028)
                # Square rolled C8 tips in a common trapezoidal recess.
                p.well([(.597,.351),(.942,.366),(.935,.197),(.669,.187)],
                       .1,cut,steel,h=.028,depth=.015)
                pos=c.face(-1,.693,.273,.094)
                for offset in (-.058,.058):
                    pipe(c,pos+Y*offset,.057,.869,points=4)
                m.socket('ExhaustR' if side>0 else 'ExhaustL',pos)
            elif n=='ZR1':
                g=[(.778,.574),(.921,.604),(.977,.308),(.879,.294)]
                p.well(g,.093,vent,piano,h=.029,depth=.008)
                p.slats(g,8,False,trim,.038,.006)
                p.line([(.45,.559),(.756,.54)],.009,ruby,.033)
            elif n in ('Senna','M750'):
                # Exhaust plenum remains behind the tips on both decks.
                y=.061 if n=='M750' else .055
                z=.667 if n=='M750' else .748
                if side>0:
                    p.well(oval(0,z,.176,.079,c.steps(30,18,12,8)),0.,cut,piano,steel,h=.022,depth=.021)
                pos=c.face(-1,y,z,.084)
                pipe(c,pos,.055,.927,hot=True)
                m.socket('ExhaustR' if side>0 else 'ExhaustL',pos)
                p.line([(.498,.405),(.745,.419)],.009,ruby,.039)
                if n=='M750':
                    p.well([(.843,.434),(.957,.484),(.93,.327),(.827,.341)],.213,vent,carbon)
                else:
                    p.line([(.411,.332),(.761,.336),(.967,.393)],.012,steel,.047)
            elif n=='Chiron':
                p.well(oval(.77,.346,.11,.178,c.steps(25,14,9,7)),0.,vent,carbon,h=.029,depth=.011)
                p.line([(.837,.423),(.949,.424)],.009,ruby,.035)
            else:
                blade=[(.46,.542),(.959,.593),(.916,.447),(.672,.434)]
                p.patch(blade,c.paint,.038,.153,dome=.011)
                p.line([(.397,.388),(.613,.426),(.919,.437)],.017,piano,.048)
            if not c.middle:
                continue
            for y in fins:
                x=c.face(-1,y,.26,.066).x
                z=.246 if n=='Stingray' else .32 if n=='Senna' else .302
                base=c.ground-.019
                blade=[(.38,base+.023),(.091,base),(-.039,base+.026),
                       (-.051,z-.044),(.107,z),(.344,z-.062)]
                rows=[[V((x+u,y+d,h)) for u,h in blade] for d in (-.008,.008)]
                m.sheet(rows,carbon,ring=True,cap=True,smooth=False)
                if c.near:
                    m.tube(rows[1][1:5],.0036,steel,5)
    plate(c,tag)
    if n in ('Chiron','Divo','ZR1'):
        outlets(c)


def flank(c,s):
    """Coolant duct entrances, lips and door cutbacks in side coordinates."""
    from coach import V,Y,Z,piano,carbon,chrome,smoke,steel,cut,bezier,seq,mix,sin,pi
    from panels import vent,mesh
    from vents import vane
    n,m=c.name,c.m
    if n=='Stingray':
        # Raised boomerang blade twists from the belt to the duct throat.
        path=[(-.047,.969),(-.556,.818),(-.784,.548),(-.6,.344)]
        s.well([(-.29,.871),(-.541,.771),(-.733,.549),(-.567,.416),
                (-.603,.548)],.106,vent,piano,h=.009,depth=.013,pivot=(-.651,.572))
        edge=[(-.061,.958),(-.536,.74),(-.631,.546),(-.547,.356)]
        rows=[]
        for i in range(3):
            for t in seq(c.steps(7,4,2))[:-1]:
                def at(a,b):
                    return tuple(mix(x,y,t) for x,y in zip(a,b))
                u,v=at(path[i],path[i+1]),at(edge[i],edge[i+1])
                rows.append([s(*u,.006),s(*u,.033),s(*v,.048),s(*v,.011)])
        rows.append([s(*path[-1],.005),s(*path[-1],.018),s(*edge[-1],.026),s(*edge[-1],.007)])
        m.sheet(rows,piano,Y,smooth=False)
        if c.middle:
            m.tube([r[1] for r in rows],.004,steel,5)
        vane(s,(-.59,.354),(.26,.235),.025,c.paint,.005)
    elif n=='ZR1':
        g=[(.944,.926),(.804,.868),(.473,.368),(.54,.322),(.664,.381)]
        s.well(g,.101,mesh,piano,steel,h=.009,depth=.027)
        vane(s,g[0],g[3],.038,carbon)
        vane(s,(.502,.298),(-.67,.262),.016,c.paint,.004)
    elif n=='M750':
        # The air enters at the *front* edge of the door. The section
        # returns gradually to the rear arch above a small sill inlet.
        g=[(.832,.735),(.455,.448),(.554,.467),(.794,.56)]
        s.well(g,.131,vent,carbon,h=.006,depth=.011)
        rows=[]
        for t in seq(c.steps(35,16,9,5)):
            x=.843-1.674*t
            y=.656-.349*sin(pi*t)**.92
            h=.045*sin(pi*t)**1.27
            rows.append([s(x,y+v,.001+h*d) for v,d in
                         ((-.101,-.12),(-.047,.5),(-.009,.989),(.012,1.),(.044,.42),(.064,-.105))])
        m.sheet(rows,c.paint,Y)
        s.well([(-.618,.092),(-.429,.199),(-.175,.153),(-.217,.103)],
               .178,vent,carbon,h=.008,depth=.008)
    elif n=='Senna':
        # The inset lower observation pane has a rising forward edge.
        g=[(-.122,.76),(.774,.751),(.619,.282),(.168,.359),(-.046,.558)]
        s.well(g,.177,smoke,piano,h=.005,depth=.017)
        if c.middle:
            s.line([(-.028,.696),(.631,.689)],.007,steel,.017)
        s.well([(-.471,.965),(-.287,.983),(-.403,.792),(-.246,.453),
                (-.546,.786)],.167,vent,carbon,pivot=(-.438,.803))
        vane(s,(-.71,.133),(-.346,.269),.047,c.paint)
    elif n=='Chiron':
        # The intake is a sweep below the side window, with no louvred
        # panel across the door. The trim follows the roof, rail and rocker.
        ring=[c.crown(x,1)+Y*.021+Z*.009
              for x in seq(c.steps(21,12,7),c.style.brow-.087,c.style.rear)]
        b=ring[-1]
        foot=c.top(-.878,c.belt,.007)
        guide=bezier((-.893,.964),(-.885,.21),(-.24,.109),(.746,.128),c.steps(35,16,10,6))
        ring+=bezier(b,b+V((-.132,.024,-.037)),foot+Z*.136,foot,c.steps(14,7,4))[1:]
        ring.extend(c.top(-.878,t,.008) for t in seq(c.steps(8,4,3),c.belt+.013,.998))
        ring.extend(s(x,y,.029) for x,y in guide)
        m.tube(ring,.019,piano,c.steps(11,7,5))
        if c.middle:
            m.tube([q+Y*.014 for q in ring],.007,chrome,6)
        # Pressure outlet behind the front wheel. Its sweep is too thin
        # for a centre fan, especially as the forward edge turns outward.
        rows=[]
        for t in seq(c.steps(21,10,6)):
            x=.52+.149*t+.244*t*t
            y=.432+.725*t-.237*t*t
            half=.009+.031*sin(pi*t)
            rows.append([s(x+half*u,y,d) for u,d in
                         ((-1.,.001),(-.78,.012),(.51,.006),(.88,.014),(1.,.002))])
        m.sheet(rows,lambda i,j: cut if j==1 else piano,Y)
    else:
        s.well([(-.839,.547),(-.345,.538),(-.517,.186),(-.831,.187)],
               .13,vent,carbon,h=.011,depth=.017)
        vane(s,(-.361,.549),(-.6,.202),.045,c.paint)
        s.patch([(.913,.499),(.715,.518),(.492,.097),(.9,.093)],carbon,.012,.083)
        s.patch([(-.534,.138),(-.36,.295),(.561,.19),(.469,.103)],c.paint,.016,.089,dome=.012)


def detail(c):
    from coach import X,Z,V,chrome,carbon,trim,piano,steel,seq,smooth,pi
    from panels import Panel
    from cabin import PANEL,led
    n,m=c.name,c.m
    if n=='Stingray':
        # Bridge with a central step, flared tips and wide, integrated feet.
        wing=[]
        for t in seq(c.steps(48,26,14,8),-1.,1.):
            foot=smooth((abs(t)-.82)/.18)
            off=.066*smooth((abs(t)-.42)/.55)
            anchor=c.top(-c.L+.13,t*.947)
            z=.054+.024*smooth((abs(t)-.31)/.16)
            wing.append([anchor+V((off+x,0,z+h)) for x,h in
                         ((.112,-.026),(.066,-.009),(-.068,.019),(-.099,.019),
                          (-.109,-.007),(-.071,-.038-.057*foot),(.091,-.057-.041*foot))])
        m.sheet(wing,lambda i,j: c.paint if j<4 else carbon,ring=True,cap=True,smooth=False)
    if n in ('Chiron','Divo'):
        # A narrow spine separates the exposed banks and climbs to the
        # roof. The Divo vane increases in height towards the trailing edge.
        rows=[]
        for t in seq(c.steps(28,14,9,6)):
            peak=.119*(1-t)**1.43 if n=='Divo' else .02
            width=.043+.022*(1-t)
            origin=c.screen_at(0,t,False)
            rows.append([origin+V((0,width*q,h)) for q,h in
                         ((-1.,-.031),(-.818,.009),(-.177,peak),(.177,peak),
                          (.818,.009),(1.,-.031))])
        m.sheet(rows,c.paint,Z,cap=True)
        if c.middle:
            m.tube([row[2] for row in rows],.005,steel,5)
    if not c.near:
        return
    tail=Panel(c,'tail')
    if n in ('M750','Senna','Divo','Chiron'):
        title='McLaren' if n in ('M750','Senna') else 'B U G A T T I'
        height={'Divo':.726,'Chiron':.642,'M750':.571,'Senna':.614}[n]
        m.sign(tail(0,height,.041),title,.023,chrome,.192,-pi/2,True)
    # Fit small controls around the actual driver dials. The gauges and
    # pointer sweeps are still supplied by the common dashboard assembly.
    dash=min(c.style.screen-.172,c.seat+.834)
    z=min(c.style.cowl-.114,c.frame.roof-.394)+PANEL[n][1]
    with m.local((dash-.11,-.354,z),pitch=-.114):
        if n in ('Divo','Chiron','ZR1'):
            for u,r in ((-.055,.054),(.068,.051)):
                m.torus((-.046,u,.005 if u<0 else 0),X,r,.0024,chrome,32,5)
        else:
            m.tube([(-.061,-.162,.069),(-.061,-.132,.077),(-.061,.132,.077),
                    (-.061,.162,.069)],.0036,c.paint,6)
    x=c.seat+.448
    if n=='Stingray':
        # Sloped centre bridge with the passenger climate control bank.
        with m.local((x-.032,.134,.532),pitch=-.27):
            m.box((0,0,0),(.655,.067,.113),trim,.023)
            for j in range(17):
                u=.018+(j-8)*.034
                m.box((u,0,.061),(.031,.041,.013),piano,.003)
                m.box((u,0,.068),(.004,.017,.002),led)
    elif n in ('M750','Senna'):
        for side in (-1,1):
            with m.local((x+.033,.109*side,.486),pitch=-.362):
                m.box((0,0,0),(.312,.039,.083),carbon,.011)
                for j in range(3):
                    m.cylinder((.068*(j-1),0,.043),.015,.012,steel,16)
                    m.cylinder((.068*(j-1),0,.051),.012,.005,piano,16)
    elif n in ('Chiron','Divo'):
        with m.local((x+.216,0,.605),pitch=-.264):
            m.box((0,0,0),(.078,.062,.297),carbon,.013)
            for j in range(4):
                h=(j-1.5)*.065
                m.cylinder((-.047,0,h),.026,.031,chrome,23,X)
                m.cylinder((-.063,0,h),.023,.005,piano,23,X)
                m.torus((-.067,0,h),X,.017,.0014,led,21,4)
