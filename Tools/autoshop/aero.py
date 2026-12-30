"""Airfoils, roll hoops, rear clamshells and visible engine bays."""
from coach import (MID_ENGINE,X,Y,Z,V,TAU,pi,sin,cos,unit,seq,mix,smooth,clamp,loop,circle,perimeter,bezier,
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
        thick=.049 if c.name=='STO' else .029
        # The 750S brake blade is pitched up about its hydraulic mounts.
        pitch=.44 if c.name=='M750' else 0.
        rows.append([a+V((u*d,0,h*thick-u*d*pitch)) for u,h in
                     ((.51,-.174),(.483,.126),(.42,.286),(.263,.344),
                      (.021,.384),(-.31,.682),(-.537,1.069),(-.553,.774),
                      (-.426,.454),(-.206,.037),(.087,-.37),(.331,-.428),(.473,-.311))])
    m.sheet(rows,coat,ring=True,cap=True)
    if c.middle:
        m.tube([r[6] for r in rows],.0072,scarlet if c.name=='STO' else piano,6)
        if c.near:
            m.tube([r[1] for r in rows],.0036,steel,5)

def spoiler(c):
    m=c.m
    n=c.name
    if n=='GT3':
        from gt3 import wing
        return wing(c)
    if n in ('Challenger','Charger','M4','M5','RS5'):
        from road_design import deck_lip
        return deck_lip(c)
    if n in ('F8','F812','Chiron','Revuelto'):
        # The trailing ledge blends upward into the boot lid.
        for i in (-1,1):
            lip=[]
            for t in seq(c.steps(24,12,6),0,.91):
                edge=c.top(-c.L+.108,i*t)
                lift=(.062 if n=='F812' else .038)*(1.-t**4)
                lip.append([edge+V((x,0,z)) for x,z in (
                    (.119,-.041),(.047,lift*.33),(-.034,lift),(-.083,lift+.003),(-.051,-.04))])
            c.m.sheet(lip,carbon if n=='F812' else c.paint,Z)
    if c.wagon:
        p=V((c.style.rear-.031,0,c.crown(c.style.rear,0).z+.011))
        finish=piano if n=='Leaf' else c.paint
        airfoil(c,p,c.W*c.style.rail,.264 if n=='Clio' else .222,.073,-.034,finish)
    # Axial inset, height, half span, chord, sweep, dihedral, support spacing.
    foils={'Senna':(.273,1.143,.867,.362,.093,.023,.478),
           'ZR1':(.202,1.044,.819,.229,.074,.034,.386),
           'STO':(.245,1.119,.814,.282,.122,.023,.447),
           'Divo':(.306,1.056,.87,.256,.109,.021,.436),
           'M750':(.159,1.041,.824,.309,.053,.039,.413),
           'Huayra':(.182,1.047,.797,.226,.087,.035,.417)}
    if n not in foils:
        return
    inset,h,span,chord,sweep,arc,mount=foils[n]
    x=c.L-inset
    main=V((-x,0,h))
    airfoil(c,main,span,chord,sweep,arc,c.paint if n in ('M750','Divo') else carbon)
    if n=='STO' and c.middle:
        airfoil(c,main+V((.097,0,-.067)),span*.993,.151,sweep,.023,carbon)
    if n=='Senna' and c.middle:
        airfoil(c,main+V((.089,0,-.065)),span*.921,chord*.577,sweep,arc,carbon)
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            a=c.top(-x+sweep*(mount/span)**2+.043,mount/c.width(-x))-.017*Z
            b=main+V((sweep*(mount/span)**2,mount,arc*(mount/span)**2))
            if n=='Senna':
                # Swan-neck mounts curl around the leading wing edge.
                path=[a-X*.048,a+Z*.061,b+V((chord*.604,0,-.052)),b+V((chord*.569,0,.041)),b+V((.008,0,.019))]
                foot=[q-X*t for q,t in zip(path,(.106,.077,.035,.028,.013))]
                for offset in (-.013,.013):
                    m.sheet([[q+Y*offset for q in chain] for chain in (path,foot)],carbon,Y*offset)
                for chain in (path,foot):
                    m.sheet([[q+Y*d for q in chain] for d in (-.013,.013)],carbon,X)
            elif n in ('M750','Divo'):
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
                if n in ('STO','ZR1'):
                    m.cylinder(a.lerp(b,.51)+Y*.013,.025,.004,piano,13,Y)
                    m.cylinder(a.lerp(b,.51)+Y*.016,.016,.004,metal,13,Y)
            if n not in ('M750','Divo'):
                yp=main+V((sweep,span,arc))
                contour=[(-.566,.077),(.469,.049),(.607,.004),(.544,-.061),(-.54,-.033)]
                if n=='STO':
                    contour=[(-.636,.081),(.487,.031),(.692,-.057),(.369,-.126),(-.497,-.158)]
                m.sheet([[yp+V((u*chord,t,v)) for u,v in contour] for t in (-.008,.009)],
                        c.paint if n=='STO' else carbon,ring=True,smooth=False,cap=True)
                if c.middle:
                    m.tube([yp+V((u*chord,.012,v)) for u,v in contour],.005,
                           scarlet if n=='STO' else piano,5)

def roadster(c):
    s,m=c.style,c.m
    hood=Panel(c,'deck')
    # Open V12 cabin with separate rollover hoops.
    b=c.back
    top=c.frame.roof-.062
    base=c.style.hip-.012
    # Raised tonneau fairings slope down behind each head restraint.
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            rows=[]
            end=-1.647
            centre=.392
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
            m.tube(path,.027,carbon,c.steps(11,7,5))
            if c.middle:
                m.tube([q+X*.027 for q in path],.0053,satin,5)
                m.tube([r[-5 if c.near else -3]+Z*.003 for r in rows],.0041,cut,5)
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
        hood.well(g,.237,mesh,carbon,h=.011,depth=.014)
        hood.slats(g,9,True,mat=satin,h=.021,r=.0092)
        m.tube([hood(x,0,.024) for x in seq(9,.318,1.13)],.026,c.paint,7)

def charge(c,x,base,high,count):
    """One bank in local +Y. The fuel rail, harness and clamps mount to
    the cam cover and each velocity stack rather than flat floating plates.
    """
    m=c.m
    metal_cap=finish(0xb4b7bc,.233,.782)
    casting=finish(0x454953,.437,.66)
    jacket=finish(0x161d22,.762,.038)
    belt=finish(0x1b191c,.73)
    anodised=scarlet if c.name=='F8' else bronze if c.sharp else metal
    cable=finish(0xda773e,.383,.32) if c.name=='Senna' else rubber
    def coupling(p,axis,radius,depth=.017):
        m.lathe(p,axis,[(-depth*.5,radius*.968),(-depth*.36,radius*1.087),
                      (depth*.34,radius*1.087),(depth*.5,radius*.968)],metal_cap,16)
        m.torus(p,axis,radius*1.091,.0012,steel,16,4)
    # Curved runners with separate throttle housings and heat-stained headers.
    for i in range(count):
        a=x+.012+(i-(count-1)/2)*.482/(count-1)
        top=high-.014*max(0.,(x-a)*4)
        tube=bezier((a,.227,base+.116),(a,.149,top-.007),
                    (a-.009,.145,top+.031),(a-.022,.034,top-.034),13)
        m.tube(tube,[.029+.008*sin(pi*k) for k in seq(13)],aluminium,14)
        for step in (2,9):
            coupling(tube[step],unit(tube[step+1]-tube[step-1]),.0349,.012)
        stud=V((a,.203,base+.147))
        m.cylinder(stud,.0112,.048,steel,10)
        m.cylinder(stud+Z*.018,.0135,.016,anodised,8)
        m.tube(bezier(stud+Z*.025,stud+Z*.056,(a,.251,base+.222),
                      (a,.259,base+.205),7),.0042,cable,6)
        exhaust=bezier((a,.335,base+.097),(a,.421,base+.077),
                       (a+.037,.444,base-.017),(a+.041,.488,base-.046),9)
        m.tube(exhaust,.021,bronze,9)
        m.torus(exhaust[3],unit(exhaust[4]-exhaust[2]),.0214,.00165,metal,10,4)
        # Ignition coil plugs with spring clips and flexible leads.
        p=V((a,.301,base+.193))
        m.box(p,(.046,.061,.025),casting,.0055,roll=.22)
        m.box(p+Z*.013,(.034,.042,.012),jacket,.0029,roll=.22)
        m.box(p+Z*.021,(.006,.033,.003),anodised,.0011,roll=.22)
        m.cylinder(p+V((.017,.02,.016)),.0036,.008,metal_cap,6)
        m.tube(bezier(p+Y*.015+Z*.014,p+V((.017,.055,.041)),
                      p+V((-.026,.076,.008)),(a-.007,.385,base+.173),8),.0043,jacket,7)
    # Fuel rail, retaining straps and continuous cable raceway.
    m.cylinder((x+.012,.222,base+.18),.009,.55,metal_cap,16,X)
    m.cylinder((x+.012,.386,base+.173),.0115,.557,belt,14,X)
    for side in (-1,1):
        for v,h in ((.222,.18),(.386,.173)):
            m.cylinder((x+.012+side*.276,v,base+h),.013,.021,metal,6,X)
            m.cylinder((x+.012+side*.289,v,base+h),.009,.009,steel,10,X)
        m.tube(bezier((x+.012+side*.29,.386,base+.173),
                (x+.012+side*.362,.386,base+.173),(x+.012+side*.31,.489,base+.166),
                (x+.012+side*.31,.491,base+.106),9),.0098,belt,8)
    for i in range(33):
        m.torus((x-.232+i*.015,.386,base+.173),X,.0114,.00154,steel if i%10==1 else rubber,10,4)
    for u in seq(4,-.196,.217):
        m.box((x+u,.239,base+.179),(.012,.053,.013),satin,.0038)
        m.cylinder((x+u,.254,base+.186),.006,.004,chrome,6)
    # Reservoir with rolled cap, moulding ribs and a return line.
    p=V((x+.262,.465,base+.146))
    m.lathe(p,Z,[(-.064,.054),(-.046,.068),(.021,.068),(.035,.059),
                 (.044,.032),(.054,.032)],steel,28,cap=True)
    m.torus(p,Z,.068,.0034,satin,28,5)
    m.cylinder(p+Z*.057,.038,.019,indicator,24,Z,.003)
    m.cylinder(p+Z*.067,.031,.007,cut,28,Z,.002)
    m.torus(p+Z*.07,Z,.023,.0026,indicator,24,5)
    for a in circle(14):
        m.box(p+V((cos(a)*.038,sin(a)*.038,.058)),(.004,.0067,.011),indicator,.0012,yaw=a)
    loop(m,[p+Z*.072+X*.007+Y*.009,p+Z*.072-X*.012,
            p+Z*.072+X*.007-Y*.009],.0019,indicator,6)
    for i in range(3):
        path=bezier((x+.39,.446+i*.029,base+.086),(x+.367,.425+i*.029,base+.243),
                    (x+.353,.315+i*.029,base+.193),(x+.344,.139+i*.029,base+.161),16)
        m.tube(path,.009,trim if i else scarlet,8)
        for j in (4,13):
            coupling(path[j],unit(path[j+1]-path[j-1]),.0096,.009)

def motor(c):
    # Mid-engine models have a visible bay under the glass. Hoses,
    # fasteners, two intake banks and runners share the Coach material.
    m=c.m
    n=c.name
    s=c.style
    x=mix(s.tail,s.rear,.409)
    bottom=s.hip-.121
    high=c.screen_at(0,.387,False).z-.144
    count={'STO':5,'Revuelto':6,'Utopia':6,'Chiron':8,'Divo':8}.get(n,4)
    m.box((x,0,bottom-.058),(1.183,1.356,.121),cut,.041)
    m.box((x+.011,0,bottom+.018),(.766,.676,.146),steel,.031)
    m.box((c.back-.071,0,bottom+.087),(.134,1.332,.21),rubber,.031)
    if not c.middle:
        return
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            tint=scarlet if n=='F8' else c.paint if n=='Senna' else carbon
            m.box((x+.045,.289,bottom+.098),(.662,.199,.123),tint,.027,roll=.22)
            m.box((x+.013,.291,bottom+.158),(.577,.144,.043),carbon,.017,roll=.22)
            m.tube([(x-.354,.319,bottom+.094),(x-.408,.449,bottom+.079),
                    (x-.141,.547,bottom+.096),(x+.318,.51,bottom+.173)],.061,rubber,10)
            if c.near:
                for u in seq(4,-.204,.276):
                    m.cylinder((x+u,.347,bottom+.207),.0063,.012,chrome,6)
                    m.cylinder((x+u,.243,bottom+.17),.0063,.012,metal,6)
                m.box((x+.067,.291,bottom+.184),(.321,.049,.011),tint,.004,roll=.22)
                charge(c,x,bottom,high,count)
    m.box((x,0,high-.043),(.682,.105,.096),carbon,.021)
    if c.near:
        m.box((x+.021,0,high+.01),(.48,.073,.014),piano,.004)
        with m.local((x+.024,0,high+.018),yaw=-pi*.5,roll=-pi*.5):
            m.sign((0,0,0),('W' if count==8 else 'V')+str(2*count),.062,pearl,.061,bold=True)
        for s in (-1,1):
            for i in range(5):
                m.box((x+.021+s*(.082+i*.033),0,high+.019),(.008,.049,.006),metal,.0016)
            for k in (-1,1):
                m.cylinder((x+.021+s*.221,.026*k,high+.017),.0049,.005,metal,6)


def induction(c):
    motor(c)
    n,m=c.name,c.m
    if n in ('STO','Revuelto'):
        return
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
                       satin if n=='F8' else piano,6)
            m.tube([screen(.677,q)+Z*.006 for q in rr],.0068,rubber,6)
    if not c.middle:
        return
    if c.sharp:
        for q in (.263,.524,.781):
            path=[c.screen_at(u,q,False)+Z*(.017+.021*(1-u*u)) for u in seq(19,-.739,.739)]
            m.tube(path,.023,carbon,7)
            m.sheet([path,[a-X*.061-Z*.016 for a in path]],piano,Z)

def scoop(c):
    s,m=c.style,c.m
    n=c.name
    span=.174 if n=='Senna' else .127
    front=-.018
    rear=s.rear-.179
    def location(x,q):
        if x>=s.rear:
            return c.crown(x,q*span/(c.W*s.rail))
        return c.screen_at(q*span/(c.W*s.rail),(x-s.tail)/(s.rear-s.tail),False)
    rows=[]
    for t in seq(c.steps(20,11,5,3)):
        x=mix(front,rear,t)
        arc=(.053 if n=='STO' else .065)*(1-t*t)+.011
        grille=[]
        for u in seq(c.steps(16,10,6,4),-1,1):
            p=location(x,u*(1-.454*t))
            p.z+=arc*max(0,1-abs(u)**2.821)**.47-.013
            grille.append(p)
        rows.append(grille)
    m.sheet(rows,carbon if n=='STO' else c.paint,Z)
    m.sheet([rows[0],[V((p.x,p.y,c.frame.roof-.036)) for p in rows[0]]],vent,X)
    m.tube(rows[0],.014,carbon,7)
    if n!='STO':
        return
    # The central vertical fin reaches from the induction scoop to the
    # tailplane. Its trailing edge continues underneath the main element.
    profile=[(-.391,c.frame.roof+.041),(-.804,1.183),(-1.518,1.124),(-1.893,1.019),
             (-1.895,.787),(-1.313,.806),(-.925,.978),(-.503,1.063)]
    m.sheet([[(x,y,h) for x,h in profile] for y in (-.012,.012)],carbon,ring=True,smooth=False,cap=True)
    m.tube([(x,0,h) for x,h in profile[:4]],.012,c.paint,c.steps(9,6,4))

def roof_aerial(c):
    m,s=c.m,c.style
    if c.name=='Clio':
        b=c.crown(s.rear+.227,0)
        m.ellipse(b,(.058,.032,.022),smoke,15,6)
        m.tube([b,b+V((-.093,0,.173))],[.008,.003],trim,8)
        return
    # A machined base bedded into the crown, with the aerial sweeping
    # back to a rounded tip. Paint on the sides, dark seal underneath.
    colour=piano if c.name in ('Golf','Leaf','Soul') else c.paint
    x=s.rear+.248
    b=c.crown(x,0.)
    m.ellipse(b,(.123,.049,.018),rubber,18,6)
    profile=[(-.101,.016,.021),(-.083,.034,.048),(-.052,.04,.068),
             (-.031,.041,.074),(-.016,.043,.069),(.012,.041,.046),(.067,.024,.026),(.101,.011,.016)]
    rings=[]
    for u,w,h in profile:
        p=c.crown(x+u,0.)
        rise=h*.68 if c.name=='RS6' else h
        rings.append([p+V((0,w*t,rise*(1.-t*t)**.56)) for t in seq(10,-1.,1.)])
    m.sheet(rings,colour,Z)
    for end in (0,-1):
        m.poly(rings[end],colour,X if end<0 else -X)


def utility(c):
    # Hatchglass, short roof antenna, rear arm, lamps and the wagon's
    # two crossbars. All on the civil car's own roof and rear glass.
    n=c.name
    s=c.style
    m=c.m
    if not c.middle or not (c.civil or c.wagon):
        return
    if n in ('Octavia','CRV','Soul','RS6'):
        for k in (-1,1):
            lift=.013 if n=='RS6' else .046
            rail=[c.crown(mix(s.rear,s.brow,t),k*.817)+Z*(.021+lift*sin(pi*t)) for t in seq(20)]
            m.tube(rail,.016,satin,8)
            for leg in (rail[1],rail[-2]):
                m.box(leg-Z*.021,(.092,.038,.054),piano,.008)
    if n=='Octavia':
        for t in (.189,.776):
            x=mix(s.rear,s.brow,t)
            path=[c.crown(x,u)+Z*(.111-.022*u*u) for u in seq(18,-.861,.861)]
            m.tube(path,.0181,steel,8)
            for q in (-.816,.816):
                m.box(c.crown(x,q)+Z*.071,(.126,.093,.073),trim,.015)
    if n in ('E450','Corolla'):
        roof_aerial(c)
    if c.wagon:
        if c.pressed or n=='RS6':
            roof_aerial(c)
        else:
            b=c.crown(s.rear+.266,0)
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
    if c.name in MID_ENGINE:
        induction(c)
    if c.name in ('Senna','STO'):
        scoop(c)
    spoiler(c)
