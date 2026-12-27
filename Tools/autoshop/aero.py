"""Airfoils, roll hoops, rear clamshells and visible engine bays."""
from coach import (X,Y,Z,V,TAU,pi,sin,cos,unit,seq,mix,smooth,clamp,loop,circle,perimeter,bezier,
                   finish,cut,piano,carbon,trim,steel,chrome,metal,rubber,glass,
                   scarlet,ruby,lamp,indicator,pearl,refl,smoke,bronze,limette,bottle)
from panels import Panel,vent,mesh,wire,oval,satin,aluminium

def airfoil(c,center,half,chord,sweep,arc,coat=carbon):
    # Closed aerofoil perimeter, with the thicker leading edge towards +X.
    m=c.m
    rows=[]
    for t in seq(c.steps(44,22,10,6),-1,1):
        off=sweep*abs(t)**2
        a=center+V((off,t*half,arc*t*t))
        d=chord*(1-.114*abs(t)**3)
        thick=.049 if c.name=='Veneno' else .029
        rows.append([a+V((u*d,0,h*thick)) for u,h in
                     ((.51,-.174),(.483,.126),(.42,.286),(.263,.344),
                      (.021,.384),(-.31,.682),(-.537,1.069),(-.553,.774),
                      (-.426,.454),(-.206,.037),(.087,-.37),(.331,-.428),(.473,-.311))])
    m.sheet(rows,coat,ring=True,cap=True)
    if c.middle:
        m.tube([r[6] for r in rows],.0072,scarlet if c.name=='Veneno' else piano,6)
        if c.near:
            m.tube([r[1] for r in rows],.0036,steel,5)

def spoiler(c):
    m=c.m
    n=c.name
    if n in ('Cayman','Hybrid','Aventador','R8','GTO','Spider'):
        # A flush mounting lip echoes the edge of the hatch.
        pos=V((-c.L+.104,0,c.style.deck+.053))
        span=.63 if n=='Cayman' else .718
        coat=carbon if n in ('GTO','Aventador','Hybrid') else c.paint
        airfoil(c,pos,span,.188,.092,-.007,coat)
        for k in (-1,1):
            m.box(pos+V((.019,k*.436,-.032)),(.138,.057,.062),piano,.009)
    if n in ('Wagon','Hatch'):
        p=V((c.style.rear-.031,0,c.frame.roof-.031))
        airfoil(c,p,c.W*c.style.rail,.222,.073,-.034,c.paint)
    if n not in ('Veneno','SLS','GTS','P1'):
        return
    x=c.L-(.267 if n=='P1' else .243 if n!='Veneno' else .138)
    h={'GTS':1.193,'SLS':1.019,'Veneno':1.203,'P1':1.078}[n]
    span={'GTS':.729,'SLS':.811,'Veneno':.964,'P1':.846}[n]
    chord=.372 if n=='Veneno' else .292 if n=='P1' else .231
    sweep=.276 if n=='Veneno' else .128 if n=='P1' else .049
    arc=.044 if n=='Veneno' else .023 if n=='P1' else .012
    main=V((-x,0,h))
    airfoil(c,main,span,chord,sweep,arc,c.paint if n=='P1' else carbon)
    if n=='Veneno' and c.middle:
        airfoil(c,main+V((.073,0,-.063)),span*.961,chord*.751,sweep,arc,carbon)
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            mount={'GTS':.372,'SLS':.349,'Veneno':.513,'P1':.425}[n]
            a=c.top(-x+sweep*(mount/span)**2+.043,mount/c.width(-x))-.017*Z
            b=main+V((sweep*(mount/span)**2,mount,arc*(mount/span)**2))
            if n=='P1':
                m.cylinder((a+b)*.5,.029,(b-a).length,steel,c.steps(16,9,6),b-a)
                m.cylinder(a.lerp(b,.21),.041,(b-a).length*.63,carbon,10,b-a)
            else:
                profile=[a+X*.106,a-X*.082,b-X*.076,b+X*.062,
                         a.lerp(b,.523)+X*.073]
                m.sheet([[v+Y*q for v in profile] for q in (-.012,.012)],
                        carbon,ring=True,smooth=False,cap=True)
            m.box(a+Z*.022,(.214,.067,.031),piano,.008)
            m.box(b,(.132,.052,.028),steel,.004)
            if c.near:
                for u in (-.047,.041):
                    m.cylinder(b+Y*.029+X*u-Z*.009,.0082,.009,metal,7,Y)
                    m.cylinder(a+X*(u*1.629)+Z*.038,.0072,.009,steel,6,Z)
                if n in ('GTS','SLS'):
                    m.cylinder(a.lerp(b,.51)+Y*.013,.025,.004,piano,13,Y)
                    m.cylinder(a.lerp(b,.51)+Y*.016,.016,.004,metal,13,Y)
            if n!='P1':
                yp=main+V((sweep,span,arc))
                contour=[(-.566,.077),(.469,.049),(.607,.004),(.544,-.061),(-.54,-.033)]
                if n=='Veneno':
                    contour=[(-.636,.081),(.487,.031),(.692,-.057),(.369,-.126),(-.497,-.158)]
                m.sheet([[yp+V((u*chord,t,v)) for u,v in contour] for t in (-.008,.009)],
                        c.paint if n=='Veneno' else carbon,ring=True,smooth=False,cap=True)
                if c.middle:
                    m.tube([yp+V((u*chord,.012,v)) for u,v in contour],.005,
                           scarlet if n=='Veneno' else piano,5)

def roadster(c):
    s,m=c.style,c.m
    hood=Panel(c,'deck')
    n=c.name
    spider=n=='Spider'
    b=c.back
    top=c.frame.roof-.062
    base=c.style.hip-.012
    # Raised tonneau fairings slope down behind each head restraint.
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            rows=[]
            end=-1.652 if spider else -1.326
            centre=.389 if spider else .427
            for t in seq(c.steps(25,13,7,4)):
                x=mix(b-.024,end,t)
                h=(top-base)*(.991-smooth(t)**.826)+.04*sin(pi*t)
                w=.302*(1-t**2*.676)
                profile=[]
                for u in seq(c.steps(20,11,6,4),-1,1):
                    y=centre+w*u+.174*t**1.3
                    p=c.top(x,y/c.width(x))
                    arch=max(0,1-abs(u)**3.419)**.436
                    rise=h*arch
                    p.z+=rise-.033+.032*arch
                    p.x-=.046*abs(u)**2
                    profile.append(p)
                rows.append(profile)
            m.sheet(rows,c.paint,Z)
            wall=[v.copy() for v in rows[0]]
            m.sheet([wall,[V((v.x,v.y,base-.109)) for v in wall]],c.paint,X)
            # Dark inner trim and the rubber-edged rollover hoop.
            path=bezier((b-.041,centre-.18,base-.044),(b-.057,centre-.194,top+.035),
                        (b-.038,centre+.167,top+.084),(b-.049,centre+.224,base-.044),
                        c.steps(25,13,7,4))
            m.tube(path,.031 if spider else .027,carbon if spider else metal,c.steps(11,7,5))
            if c.middle:
                m.tube([q+X*.027 for q in path],.0053,satin,5)
                m.tube([r[-5 if c.near else -3]+Z*.003 for r in rows],.0041,cut,5)
                if not spider:
                    # Heat shields under the upward exhausts.
                    g=[(.553,.181),(.718,.098),(1.321,.097),(1.454,.409),
                       (1.138,.481),(.721,.469)]
                    hood.well(g,.151,mesh,carbon,h=.016,depth=.024)
                else:
                    # Three near-horizontal louvres cut into each haunch.
                    for i in range(3):
                        x=.354+i*.128
                        u=.561+i*.034
                        g=[(x,u),(x+.079,u+.061),(x+.116,.859),(x+.042,.862)]
                        hood.well(g,.101,vent,carbon,h=.009,depth=.012)
                        hood.line(g[1:3],.0074,piano,.023)
    if c.middle:
        # The transparent windblock is clamped between the two fairings.
        for k in (-1,1):
            m.box((b-.039,.158*k,base+.119),(.038,.029,.283),rubber,.007)
        m.box((b-.039,0,base+.127),(.013,.332,.249),glass,.004)
        m.box((b-.039,0,base+.249),(.021,.328,.021),piano,.007)
        g=[(.279,-.363),(.618,-.462),(1.122,-.18),(1.122,.18),(.618,.462),(.279,.363)]
        if not spider:
            g=[(.294,-.318),(.538,-.429),(.793,-.303),(.793,.303),(.538,.429),(.294,.318)]
        hood.well(g,.237,mesh,carbon,h=.011,depth=.014)
        hood.slats(g,9 if spider else 5,True,mat=satin,h=.021,r=.0092)
        if spider:
            m.tube([hood(x,0,.024) for x in seq(9,.318,1.13)],.026,c.paint,7)

def induction(c):
    # Mid-engine models have a visible bay under the glass. Hoses,
    # fasteners, two intake banks and runners share the Coach material.
    m=c.m
    n=c.name
    s=c.style
    x=mix(s.tail,s.rear,.409)
    bottom=s.hip-.096
    high=c.screen_at(0,.387,False).z-.124
    height=high-bottom
    count={'R8':5,'P1':4,'Aventador':6,'Veneno':6}[n]
    m.box((x,0,bottom-.058),(1.183,1.356,.121),cut,.041)
    m.box((x+.011,0,bottom+.018),(.766,.676,.146),steel,.031)
    m.box((c.back-.071,0,bottom+.087),(.134,1.332,.21),rubber,.031)
    if c.middle:
        # Black ceramic surround and longitudinal heat ducts.
        for t in (-1,1):
            def screen(u,v):
                return c.screen_at(t*u,v,False)+Z*.007
            rr=seq(c.steps(26,14,6))
            m.sheet([[screen(u,q) for u in (.672,.878,.969)] for q in rr],carbon,Z)
            m.sheet([[screen(u,q)+Z*.003 for u in (.747,.881)] for q in seq(13,.083,.914)],vent,Z)
            for q in seq(12,.15,.88):
                m.tube([screen(u,q)+Z*.011 for u in (.728,.831,.897)],.0092,
                       satin if n=='R8' else piano,6)
            m.tube([screen(.677,q)+Z*.006 for q in rr],.0068,rubber,6)
    if not c.middle:
        return
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            tint=scarlet if n=='R8' else c.paint if n=='P1' else carbon
            m.box((x+.045,.289,bottom+.098),(.662,.199,.123),tint,.027,roll=.22)
            m.box((x+.013,.291,bottom+.158),(.577,.144,.043),carbon,.017,roll=.22)
            m.tube([(x-.354,.319,bottom+.094),(x-.408,.449,bottom+.079),
                    (x-.141,.547,bottom+.096),(x+.318,.51,bottom+.173)],.061,rubber,10)
            if c.near:
                for u in seq(4,-.204,.276):
                    m.cylinder((x+u,.347,bottom+.207),.0063,.012,chrome,6)
                    m.cylinder((x+u,.243,bottom+.17),.0063,.012,metal,6)
                m.box((x+.067,.291,bottom+.184),(.321,.049,.011),tint,.004,roll=.22)
                for i in range(count):
                    a=x+(i-(count-1)/2)*.499/(count-1)
                    m.tube([(a,.201,bottom+.126),(a,.166,high-.044),
                            (a-.014,.09,high),(a-.024,.031,high-.046)],.038,aluminium,10)
                    m.tube([(a,.343,bottom+.083),(a,.46,bottom+.061),
                            (a-.072,.49,bottom-.044)],[.022,.022,.019],bronze,8)
                    m.box((a,.286,bottom+.193),(.018,.091,.016),satin,.004,roll=.22)
                m.cylinder((x+.262,.465,bottom+.148),.073,.106,steel,14)
                m.cylinder((x+.262,.465,bottom+.209),.052,.039,indicator,12)
                for i in range(3):
                    m.tube([(x+.379,.458+i*.029,bottom+.091),(x+.361,.373+i*.029,bottom+.19),
                            (x+.344,.129+i*.029,bottom+.165)],.011,trim if i else scarlet,7)
    m.box((x,0,high-.043),(.682,.105,.096),carbon,.021)
    if c.near:
        for i in range(count):
            m.box((x-.198+i*.373/(count-1),0,high+.009),(.026,.059,.009),metal,.003)
    if c.sharp:
        for q in (.263,.524,.781):
            path=[c.screen_at(u,q,False)+Z*(.017+.021*(1-u*u)) for u in seq(19,-.739,.739)]
            m.tube(path,.023,carbon,7)
            m.sheet([path,[a-X*.061-Z*.016 for a in path]],piano,Z)

def scoop(c):
    s,m=c.style,c.m
    n=c.name
    span=.174 if n=='P1' else .127
    front=-.018
    rear=s.rear-.179
    def location(x,q):
        if x>=s.rear:
            return c.crown(x,q*span/(c.W*s.rail))
        return c.screen_at(q*span/(c.W*s.rail),(x-s.tail)/(s.rear-s.tail),False)
    rows=[]
    for t in seq(c.steps(20,11,5,3)):
        x=mix(front,rear,t)
        arc=.107*(1-t*t)+.011
        grille=[]
        for u in seq(c.steps(16,10,6,4),-1,1):
            p=location(x,u*(1-.454*t))
            p.z+=arc*max(0,1-abs(u)**2.821)**.47-.013
            grille.append(p)
        rows.append(grille)
    m.sheet(rows,carbon if n=='Veneno' else c.paint,Z)
    m.sheet([rows[0],[V((p.x,p.y,c.frame.roof-.036)) for p in rows[0]]],vent,X)
    m.tube(rows[0],.014,carbon,7)
    if n!='Veneno':
        return
    # The central vertical fin reaches from the induction scoop to the
    # tailplane. Its trailing edge continues underneath the main element.
    profile=[(-.411,c.frame.roof+.045),(-.997,1.226),(-1.551,1.234),(-2.317,1.238),
             (-2.398,1.058),(-2.291,.808),(-1.771,.799),(-1.039,.991),(-.503,1.09)]
    m.sheet([[(x,y,h) for x,h in profile] for y in (-.018,.018)],carbon,ring=True,smooth=False,cap=True)
    m.tube([(x,0,h) for x,h in profile[:5]],.021,c.paint,c.steps(9,6,4))
    if c.middle:
        for k in (-1,1):
            m.tube([(x,k*.021,h-.014) for x,h in profile[:4]],.0064,scarlet,5)

def utility(c):
    # Hatchglass, short roof antenna, rear arm, lamps and the wagon's
    # two crossbars. All on the civil car's own roof and rear glass.
    n=c.name
    s=c.style
    m=c.m
    if not c.middle or not c.civil:
        return
    if n=='Wagon':
        for t in (.189,.776):
            x=mix(s.rear,s.brow,t)
            path=[c.crown(x,u)+Z*(.111-.022*u*u) for u in seq(18,-.861,.861)]
            m.tube(path,.0181,steel,8)
            for q in (-.816,.816):
                m.box(c.crown(x,q)+Z*.071,(.126,.093,.073),trim,.015)
    if n!='Saloon':
        x=s.rear+.266
        b=c.crown(x,0)
        m.ellipse(b,(.074,.036,.026),smoke,12,5)
        m.tube([b,b+V((-.284,0,.18))],[.008,.003],trim,7)
        p=c.screen_at(-.091,.103,False)
        m.cylinder(p-X*.016,.034,.047,trim,12,X)
        path=[c.screen_at(t,.17+.048*t,False)-X*.024 for t in seq(13,-.065,.816)]
        m.tube(path,.0127,rubber,6)
        m.tube([p-X*.031,path[5]-X*.026,path[8]],[.021,.014,.012],piano,8)
        face=Panel(c,'tail')
        face.line([(-.166,s.deck-.242),(.158,s.deck-.242)],.017,trim,.016)
        for k in (-1,1):
            face.line([(k*.622,s.deck-.041),(k*.577,s.deck-.283),(k*.548,.469),
                      (k*.462,.44),(0,.421)],.0039,cut,.0046)

def aero(c):
    utility(c)
    if c.open:
        roadster(c)
    if c.name in ('Veneno','R8','Aventador','P1'):
        induction(c)
    if c.name in ('P1','Veneno'):
        scoop(c)
    spoiler(c)
