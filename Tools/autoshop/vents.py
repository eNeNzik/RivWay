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
    if n in ('Chiron','Divo'):
        # Scoop sill and the wraparound pillar follow three different surfaces.
        g=[(rear+.039,.255),(rear+.046,.894),(rear+.233,.954),
           (rear+.403,.766),(rear+.481,.384),(rear+.37,.266),(rear+.142,.193)]
        s.well(g,.261,vent,piano,None,h=.011,depth=.027)
        if c.middle:
            s.slats(g,6,False,trim,.023,.005)
        a=c.crown(c.style.brow-.108,.994)+Z*.006+Y*.014
        b=c.crown(c.style.rear+.038,1)+Y*.022
        low=s(rear+.017,.705,.038)
        bottom=s(rear+.388,.172,.04)
        end=s(front-.072,.139,.025)
        ring=[]
        for x,y,z,w in [(a,a-X*.345,b+X*.234+Z*.061,b),
                        (b,b-X*.255+Y*.027,low+Z*.212-X*.092,low),
                        (low,low-Z*.179,bottom-X*.236,bottom),
                        (bottom,bottom+X*.345,end-X*.23-Z*.042,end)]:
            ring.extend(bezier(x,y,z,w,c.steps(25,12,6,4))[:-1])
        ring.append(end)
        m.tube(ring,.024 if n=='Chiron' else .031,chrome if n=='Chiron' else carbon,c.steps(10,7,5,4))
        if n=='Chiron':
            # The dark horseshoe returns below the door to the rocker.
            shadow=[(rear+.021,.654),(rear+.124,.938),(rear+.347,.974),
                    (rear+.472,.802),(rear+.437,.203),(rear+.308,.187),(rear+.063,.294)]
            s.patch(shadow,trim,.006,.18)
            if c.middle:
                s.line([(rear+.424,.169),(.128,.139),(front-.061,.136)],.018,piano,.018)
        if n=='Divo':
            vane(s,(rear+.218,.393),(rear+.916,.537),.064,c.paint)
    elif n in ('Stingray','M750','Senna','F8','Revuelto','STO'):
        conduits={
            'Stingray':[(.018,.773),(.205,.931),(1.024,.967),(.403,.664),(.096,.126),(.018,.141)],
            'M750':[(.03,.127),(.051,.735),(.288,.974),(.68,.919),
                    (.598,.743),(.447,.706),(.31,.183)],
            'Senna':[(.047,.105),(.003,.812),(.114,.959),(.359,.937),(.606,.607),(.38,.193)],
            'F8':[(.014,.762),(.027,.939),(.391,.953),(.712,.883),(.387,.734),(.13,.608)],
            'Revuelto':[(.012,.147),(.088,.836),(.283,.996),(.865,.916),(.439,.571),(.236,.102)],
            'STO':[(.014,.212),(.046,.912),(.358,.858),(.537,.353),(.349,.201)]}
        g=[(rear+x,t) for x,t in conduits[n]]
        s.well(g,.053 if c.sharp else .138,mesh,carbon,h=.007,depth=.028,
               pivot=(rear+.27,.775) if n=='Stingray' else None)
        if n in ('F8','M750'):
            s.line([(rear+.063,.656),(rear+.439,.859),(rear+.866,.911),(front-.13,.83)],
                   .016,c.paint,.038,rounded=.139)
            low=[(rear+.056,.067),(rear+.283,.349),(rear+.712,.443),
                 (rear+.463,.274),(rear+.377,.132)]
            s.well(low,.213,vent,carbon,h=.013,depth=.013)
        if n=='Stingray':
            s.line(g[2:5],.027,piano,.049)
            vane(s,(rear+.208,.424),(rear+.535,.781),.036,piano)
        if n=='Senna':
            # Lower dihedral door observation pane.
            s.well([(-.478,.304),(.471,.314),(.652,.638),(-.24,.566)],
                   .155,smoke,carbon,satin,gap=.096,depth=.019)
        if n in ('Revuelto','STO'):
            blade=[(rear+.154,.061),(rear+.333,.533),(rear+.847,.903),
                   (rear+.39,.506),(rear+.771,.141)]
            s.patch(blade,carbon,.043,.023,dome=.032)
            s.line(blade[:3],.009,c.paint,.056)
            if n=='STO' and c.middle:
                for j in range(3):
                    vane(s,(rear+.034,.199+j*.117),(rear+.226,.314+j*.104),.06)
        if n=='F8':
            sidebadge(s,front-.124,.831)
    elif n in ('Huayra','Utopia'):
        for j in range(2):
            g=[(rear+.041,.173),(rear+.06,.464),(rear+.234,.524),(rear+.493,.493),
               (rear+.359,.247),(rear+.19,.133)]
            offset=.413 if j else 0.
            port=[(x+.053*j,y+offset) for x,y in g]
            s.well(port,.287,mesh,carbon,chrome if n=='Utopia' else None,h=.011,depth=.023)
            if c.middle:
                s.slats(port,4,False,satin,.022,.004)
        s.line([(rear+.037,.51),(rear+.522,.526),(.304,.314),(front-.032,.381)],
               .017,c.paint,.036,rounded=.14)
        if c.near:
            m.sign(s(-.167,.189,.037),'UTOPIA' if n=='Utopia' else 'Huayra',.05,chrome,.267,pi if side>0 else 0)
    elif n in ('F812','ZR1','M4','M5'):
        g=[(front-.046,.089),(front-.033,.803),(front-.286,.658),(front-.29,.347)]
        if n=='F812':
            g=[(front-.027,.613),(front-.137,.852),(front-.512,.483),(-.371,.286),(front-.262,.31)]
            sidebadge(s,front-.195,.848)
        elif n in ('M4','M5'):
            g=[(front-.031,.747),(front-.39,.711),(front-.328,.618),(front-.029,.641)]
        s.well(g,.127,vent,piano,satin if n in ('M4','M5') else None,depth=.019,
               pivot=(front-.33,.415) if n=='F812' else None)
        if n in ('ZR1','F812'):
            vane(s,g[1],g[2],.029)
        if c.near and n in ('M4','M5'):
            for i,tone in enumerate((finish(0x1980ca),finish(0x112368),scarlet)):
                x=front-.155+i*.018
                s.line([(x,.654),(x+.018,.709)],.008,tone,.032)
    elif n=='GT3':
        s.line([(rear+.113,.173),(-.113,.076),(front-.12,.102)],.021,carbon,.025)
        if c.near:
            m.sign(s(.273,.174,.029),'GT3',.053,trim,.123,pi if side>0 else 0)
    elif n in ('Challenger','Charger'):
        # Stamped blade on muscle-car doors.
        s.line([(rear+.112,.536),(rear+.339,.703),(front-.164,.699),(front-.041,.748)],
               .008,c.paint,.004,rounded=.13)
        if c.near:
            m.sign(s(front-.156,.754,.027),'392',.039,chrome,.112,pi if side>0 else 0)
    elif n in ('RS6','RS5','Panamera'):
        vane(s,(rear+.043,.113),(front-.019,.137),.021,trim)
        if n=='Panamera':
            g=[(front-.067,.368),(front-.044,.713),(front-.195,.696),(front-.157,.32)]
            s.well(g,.092,mesh,piano)
            s.slats(g,3,False,satin,.023,.005)
    elif c.middle:
        s.line([(rear+.031,.43),(-.015,.447),(front-.062,.499)],.012,trim,.013)
    if c.middle:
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
        # Twin heat extractors and the forward opening of the raised scoop.
        g=[(.752,.382),(.984,.428),(1.033,.578),(.714,.531)]
        p.well(g,.128,mesh,piano,h=.006,depth=.021)
        p.slats(g,5,True,carbon,.022,.006)
        b=.352 if n=='Charger' else .479
        rows=[]
        for i in seq(c.steps(27,13,7)):
            q=b+i*.649
            rows.append([p(q,v*.321,(.062*(1-i*i)+.004)*(1-.962*v**6)) for v in seq(18)])
        c.m.sheet(rows,c.paint,Z)
        c.m.sheet([[p(b,v*.321,.005) for v in seq(18)],rows[0]],mesh,X)
        c.m.tube(rows[0],.008,piano,6)
    elif n=='GT3':
        g=[(.255,.043),(.263,.352),(.426,.386),(.381,.053)]
        p.well(g,.128,mesh,carbon,h=.005,depth=.013)
        p.slats(g,3,True,trim,.017,.005)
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
    elif n in ('Revuelto','STO','Senna','M750','Divo','Huayra'):
        g=[(.337,.173),(.581,.139),(.839,.441),(.763,.545),(.496,.378)]
        if n in ('Senna','M750','Huayra'):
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
