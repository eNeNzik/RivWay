"""Bodyside pressings, intake trunks, shut lines, fuel flaps and cooling."""
from coach import (X,Y,Z,V,TAU,pi,sin,cos,unit,seq,mix,clamp,smooth,bezier,circle,loop,
                   finish,paint,chrome,metal,steel,bronze,cut,trim,piano,carbon,scarlet,limette,
                   pearl,smoke,rubber,bottle)
from panels import Panel,vent,mesh,wire,oval,satin,aluminium

def vane(p,a,b,offset=.044,mat=carbon,h=.014):
    pts=p.path([a,b],cuts=p.c.steps(11,6,3))
    rows=[]
    for i,q in enumerate(pts):
        t=i/(len(pts)-1)
        radius=.013*(1-.63*t)
        reach=offset*(.096+sin(pi*t*.835)*.88)
        base=p(q.x,q.y,h)
        rows.append([base+Y*d+Z*u for d,u in ((-.015,-radius),(reach,-radius*.6),
                    (reach+.004,0),(reach,radius*.4),(-.014,radius))])
    p.m.sheet(rows,mat,ring=True,cap=True,smooth=False)
    if p.c.near:
        p.m.tube([r[2] for r in rows],.0028,steel,5)

def scoops(c,side):
    s=Panel(c,'side')
    m=c.m
    n=c.name
    rear=-c.a+c.arch+.018
    front=-rear
    if n in ('Stingray','ZR1','M750','Senna','Chiron','Divo'):
        from track_design import flank
        flank(c,s)
    elif n in ('F8','Revuelto','STO'):
        conduits={
            'F8':[(.014,.976),(.102,.99),(.447,.898),(.694,.771),(.447,.724),(.234,.753)],
            'Revuelto':[(.033,.196),(.186,.222),(.901,.794),(.743,.85),(.442,.69)],
            'STO':[(.045,.058),(.121,.23),(.355,.246),(.586,.103),(.574,.071)]}
        g=[(rear+x,t) for x,t in conduits[n]]
        s.well(g,.053 if c.sharp else .138,mesh,carbon,h=.007,depth=.028)
        if n=='Revuelto':
            blade=[(rear+.051,.147),(rear+.297,.517),(rear+.869,.832),
                   (rear+.558,.492),(rear+.218,.113)]
            s.patch(blade,carbon,.037,.027,dome=.037)
            s.line([blade[0],blade[1],blade[2]],.009,c.paint,.046)
            s.line([(rear+.518,.437),(front-.254,.592),(front-.133,.778)],.006,c.paint,.012)
        elif n=='STO':
            vane(s,(rear+.011,.048),(rear+.566,.058),.038,c.paint)
            s.line([(rear+.518,.058),(.036,.086),(front-.085,.101)],.011,carbon,.024)
        elif n=='F8':
            s.line([(rear+.16,.762),(rear+.407,.678),(.094,.576),(.788,.638)],.008,c.paint,.011)
            sidebadge(s,front-.124,.831)
    elif n in ('Huayra','Utopia'):
        if n=='Utopia':
            port=[(front-.017,.345),(front-.045,.641),(front-.227,.662),
                  (front-.568,.555),(front-.287,.349),(front-.094,.304)]
            s.well(port,.32,vent,piano,h=.01,depth=.019)
            vane(s,(front-.042,.458),(front-.511,.55),.047,metal)
            port=oval(rear+.229,.343,.19,.208,c.steps(24,16,10),-.036)
            s.well(port,0.,mesh,carbon,metal,h=.01,depth=.018)
            vane(s,(rear+.067,.371),(rear+.405,.312),.067,metal)
            if c.middle:
                for row in (-1,1):
                    for i in range(3):
                        t=.343+row*(.056+.042*i)
                        d=.154-.023*i
                        s.line([(rear+.229-d,t+.024),(rear+.229,t),
                                (rear+.229+d,t-.024)],.0044,piano,.016)
        else:
            port=[(rear+.029,.133),(rear+.08,.758),(rear+.219,.839),
                  (rear+.419,.716),(rear+.253,.253)]
            s.well(port,.27,mesh,carbon,h=.009,depth=.018)
            vane(s,(rear+.06,.36),(rear+.374,.621),.038,c.paint)
            s.line([(rear+.211,.182),(-.213,.075),(.423,.067),(front-.011,.126)],
                   .016,carbon,.018)
        if c.near:
            m.sign(s(-.167,.189,.037),'UTOPIA' if n=='Utopia' else 'Huayra',.05,chrome,.267,pi if side>0 else 0)
    elif n in ('F812','M4','M5'):
        if n=='F812':
            g=[(front-.044,.473),(front-.292,.158),(front-.035,.201)]
            sidebadge(s,front-.195,.848)
        elif n in ('M4','M5'):
            g=[(front-.031,.747),(front-.39,.711),(front-.328,.618),(front-.029,.641)]
        s.well(g,.127,vent,piano,satin if n in ('M4','M5') else None,depth=.019,
               pivot=(front-.122,.27) if n=='F812' else None)
        if n=='F812':
            s.line([g[1],(.441,.217),(-.343,.512),(-.596,.623)],.008,c.paint,.007)

        if c.near and n in ('M4','M5'):
            for i,tone in enumerate((finish(0x1980ca),finish(0x112368),scarlet)):
                x=front-.155+i*.018
                s.line([(x,.654),(x+.018,.709)],.008,tone,.032)
    elif n in ('Challenger','Charger'):
        if c.near:
            m.sign(s(front-.139,.716,.009),'392',.039,chrome,.112,pi if side>0 else 0)
    elif n in ('RS6','RS5','Panamera'):
        vane(s,(rear+.043,.113),(front-.019,.137),.021,trim)
        if n=='Panamera':
            g=[(front-.067,.368),(front-.044,.713),(front-.195,.696),(front-.157,.32)]
            s.well(g,.092,mesh,piano)
            s.slats(g,3,False,satin,.023,.005)
    elif c.middle and not c.section:
        s.line([(rear+.031,.43),(-.015,.447),(front-.062,.499)],.012,trim,.013)
    if c.middle and not c.section:
        for k in (-1,1):
            x=k*(c.a+c.arch+.094)
            s.patch(oval(x,.526,.082,.032,16),scarlet if k<0 else bronze,.009,seam=(.0024,cut))

def sidebadge(s,x,t):
    v=[(x-.053,t+.049),(x,t+.064),(x+.054,t+.049),(x+.049,t-.027),(x,t-.093),(x-.05,t-.026)]
    s.patch(v,finish(0xf4c12b,.21,.177),.011,.064,seam=(.003,carbon))
    if s.c.near:
        for i,mat in enumerate((bottle,pearl,scarlet)):
            s.line([(x-.047+i*.031,t+.036),(x-.016+i*.031,t+.036)],.0047,mat,.015)
        s.m.ellipse(s(x,t-.011,.018),(.009,.002,.014),piano,8,4)

def tank(c,side):
    m=c.m
    if not c.middle or side!=(1 if c.name in ('GT3','M4','M5','RS5','RS6','F812','Panamera') else -1):
        return
    # Sample the flank independently at each point so the flap follows
    # the curvature above the wheel and sits flush with the metalwork.
    front=c.name=='GT3'
    x=(c.a+.272) if front else -c.a-.263
    radius=.051 if c.sharp else .059
    marked=c.name in ('Challenger','Utopia','Huayra','F812','STO','Chiron')
    bottom=max(c.arcs(x+radius*s) for s in (-1,1))
    roof=min(c.height(x+radius*s,1) for s in (-1,1))
    h=(bottom+roof)*.5
    radius=min(radius,.477*(roof-bottom))
    def at(a,d,offset):
        px=x+radius*d*cos(a)
        z=h+radius*d*sin(a)
        return c.side(px,(z-c.arcs(px))/(c.height(px,1)-c.arcs(px)),1,offset)
    n=31 if c.near else 14
    for t,off,mat in [(1.,.0043,cut),(.926,.0064,metal if marked else c.paint)]:
        grid=[[at(a,q*t,off) for a in circle(n)] for q in (.021,.55,1.)]
        m.sheet(grid,mat,Y,ring=True)
    if c.near and marked:
        loop(m,[at(a,.71,.0081) for a in circle(n)],.0031,piano,5)
        m.box(at(0,.31,.009),(.019,.006,.065),steel,.002)
        for a in circle(8):
            m.cylinder(at(a,.817,.008),.0035,.004,steel,6,Y)

def bonnet(c):
    if not c.middle:
        return
    n=c.name
    p=Panel(c,'hood')
    end=c.L-c.style.screen
    # The wipers and forward seam sit on the same glass station.
    width=.594 if c.civil else .583 if c.long else .451 if c.sharp else .492
    start=.164 if not c.long else .068
    side=bezier((start,width-.111),(.297,width),(.669,width-.052),
                (end-.007,c.belt-.086),c.steps(31,14,8))
    p.line([(start-.037,0),(start-.018,width-.212),*side],.0034,cut,.0029)
    if c.near:
        line=bezier((.342,.246),(.74,.433),(.87,.402),(end-.036,c.belt-.177),37)
        if not c.sharp:
            p.line(line,.0048,c.paint,.0021)
        p.line([(end-.016,.063),(end-.032,c.belt-.082)],.0042,rubber,.003)
    if n in ('Challenger','Charger'):
        # Shaker on the Challenger. The Charger has a broad low mouth.
        shaker=n=='Challenger'
        b,w,d=(.573,.221,.445) if shaker else (.448,.282,.698)
        if shaker:
            p.patch([(.488,0),(.506,.18),(.604,.244),(.993,.261),(1.061,.2),
                     (1.072,0)],piano,.006,.146)
        rows=[]
        for i in seq(c.steps(27,13,7)):
            q=b+i*d
            high=(.071 if shaker else .051)*(1-i*i)+.007
            rows.append([p(q,v*w,high*(1-.898*v**6)) for v in seq(c.steps(14,8,5))])
        c.m.sheet(rows,c.paint,Z)
        c.m.sheet([[p(b,v*w,.004) for v in seq(c.steps(14,8,5))],rows[0]],mesh,X)
        c.m.tube(rows[0],.007,piano,6)
        if shaker and not c.m.mirror:
            c.m.tube([p(b,0,.004),rows[0][0]],.012,c.paint,6)
    elif n=='GT3':
        g=[(.281,.116),(.287,.394),(.336,.414),(.321,.112)]
        p.well(g,.1,cut,carbon,h=.005,depth=.009)
        p.line([(.333,.414),(.589,.452),(.761,.471)],.004,c.paint,.004)
    elif n in ('F812','ZR1','F8'):
        g=[(.312,.024),(.591,.081),(.738,.383),(.461,.271)]
        if n=='F812':
            g=[(.817,0),(.906,0),(1.057,.648),(.945,.547)]
        if n=='ZR1':
            g=[(.473,0),(1.267,0),(1.239,.302),(.582,.273)]
            p.patch(g,carbon,.013,.145,dome=.053)
            g=[(.568,.068),(.886,.065),(.881,.231),(.582,.223)]
        p.well(g,.097,mesh,piano,h=.052 if n=='ZR1' else .006,depth=.016)
        if n!='F812':
            p.slats(g,5,True,carbon,.079 if n=='ZR1' else .017,.0071)
    elif n=='M750':
        # Narrow cooling passages taper towards the headlamp recesses.
        g=[(.577,.442),(.69,.408),(.97,.357),(.946,.444),(.791,.463)]
        p.well(g,.137,cut,piano,h=.005,depth=.012)
        if c.middle:
            p.line([(.611,.449),(.777,.466),(.937,.444)],.006,satin,.015)
    elif n in ('Revuelto','STO','Senna','Divo','Huayra'):
        g=[(.337,.173),(.581,.139),(.839,.441),(.763,.545),(.496,.378)]
        if n in ('Senna','Huayra'):
            g=[(.403,.121),(.526,.063),(.842,.071),(.763,.447),(.639,.381)]
        if n=='Revuelto':
            g=[(.173,.247),(.711,.14),(.791,.22),(.273,.276)]
        p.well(g,.068 if c.sharp else .214,mesh,carbon,h=.005,depth=.012)
        if c.near:
            p.line(g[2:4],.0061,satin,.021)
        if n in ('STO','Senna','Divo'):
            for x in (.867,.932,.997,1.062):
                throat=[(x,.688),(x+.039,.691),(x+.071,.891),(x+.019,.907)]
                p.patch(throat,cut,.008,.067)
                p.line(throat[1:3],.0084,carbon,.013)
    elif n in ('M4','M5','RS6','RS5'):
        p.line([(.183,.221),(.71,.321),(end-.009,.468)],.0053,c.paint,.004)
    elif n=='Chiron':
        # Nine pressure relief bores per front wing, in staggered rows.
        for row in range(3):
            for j in range(3):
                x=c.L-c.a-.193+.092*j+.023*row
                u=.727+.066*row-.016*j
                path=oval(x,u,.028,.024,15 if c.near else 9)
                p.well(path,0.,cut,metal,None,h=.004,depth=.004)
        p.line([(.014,.002),(.337,.002),(end-.026,.002)],.0071,metal,.011)
        p.line([(.264,.207),(.462,.286),(.797,.392),(end,.547)],.0057,c.paint,.005)
    elif n in ('Utopia','Stingray'):
        p.line([(.174,.103),(.432,.191),(end-.021,.113)],.0055,c.paint,.004)

def vents(c):
    for side in (-1,1):
        with c.m.local(scale=(1,side,1)):
            scoops(c,side)
            tank(c,side)
            bonnet(c)
            if c.middle:
                d=Panel(c,'deck')
                link=c.L+c.style.tail if not c.open else c.L+c.back
                d.line([(.064,.051),(.037,.552),(.213,.708),(link,c.belt)],.0039,cut,.0037)
