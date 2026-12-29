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
    if n=='Cayman':
        inlet=[(rear+.078,.212),(rear+.184,.254),(rear+.343,.678),(rear+.221,.706),(rear+.061,.623)]
        s.well(inlet,.187,vent,carbon,gap=.119,depth=.021)
        if c.middle:
            vane(s,(rear+.128,.336),(rear+.203,.647),.011,piano)
            s.line([(rear+.293,.676),(rear+.164,.278),(rear+.091,.223)],.0078,c.paint,.027)
    elif n=='GTS':
        vent_x=front-.082
        g=[(vent_x-.192,.781),(vent_x,.819),(vent_x-.041,.693),(vent_x-.114,.706)]
        s.well(g,.163,vent,piano,chrome)
        if c.near:
            s.line([(vent_x-.152,.749),(vent_x-.024,.779)],.0062,metal,.021)
            for i,tint in enumerate((finish(0x52b3eb),finish(0x304894),scarlet)):
                q=s(vent_x-.116+i*.013,.748,.027)
                m.box(q,(.011,.005,.023),tint,pitch=.417)
    elif n=='SLS':
        g=[(front-.376,.799),(front-.016,.813),(front-.073,.253),(front-.277,.346)]
        s.well(g,.058,mesh,piano,metal,depth=.017)
        if c.lod<3:
            for h in (.443,.691):
                vane(s,(front-.432,h-.015),(front-.021,h+.027),.036,carbon)
                s.line([(front-.391,h+.003),(front-.113,h+.031)],.0059,metal,.036)
            if c.near:
                with m.local(s(front-.161,.561,.03),scale=(side,1,1)):
                    m.sign((0,0,0),'6.3',.03,metal,.078,pi)
    elif n=='GTO':
        g=[(front-.39,.548),(front-.031,.739),(front-.097,.316),(front-.31,.432)]
        s.well(g,.103,mesh,carbon)
        s.slats(g,2,mat=satin,h=.019,r=.0131)
        if c.middle:
            sidebadge(s,front-.124,.878)
    elif n=='Spider':
        path=seq(c.steps(24,12,6),rear+.031,.373)
        m.sheet([[s(x,.158,.008),s(x,.171+.134*(1-i/(len(path)-1))**2,.009)]
                 for i,x in enumerate(path)],carbon,Y)
        if c.middle:
            sidebadge(s,front-.132,.841)
            vane(s,(rear+.011,.213),(.439,.204),.016,c.paint,.019)
    elif n=='R8':
        g=[(rear+.467,.981),(rear+.153,.071),(rear+.014,.177),(rear+.011,.896)]
        s.patch(g,carbon,.017,.053,seam=(.0053,cut) if c.middle else None)
        hood=Panel(c,'deck')
        hood.patch([(c.L+rear+.013,1),(c.L+rear+.469,1),(c.L+rear+.391,c.belt),
                    (c.L+rear+.059,c.belt)],carbon,.012)
        duct=[(rear+.13,.217),(rear+.3,.712),(rear+.129,.658),(rear+.034,.266)]
        s.well(duct,.124,vent,piano,gap=.1,h=.024,depth=.017)
        if c.middle:
            s.line([(rear+.132,.133),(rear+.441,.943)],.0132,satin,.027)
            if c.near:
                with m.local(s(front-.167,.704,.017),scale=(side,1,1)):
                    m.sign((0,0,0),'V10',.029,metal,.095,pi)
    elif n=='Hybrid':
        g=[(rear+.023,.277),(rear+.131,.218),(rear+.47,.502),(rear+.527,.793),
           (rear+.406,.748),(rear+.123,.631)]
        s.well(g,.191,mesh,piano,h=.011,depth=.022)
        if c.middle:
            vane(s,(rear+.097,.318),(rear+.36,.574),.026,satin,.024)
            vane(s,(rear+.1,.207),(.593,.224),.038,carbon)
            s.line([(rear+.268,.159),(.26,.133)],.0061,limette,.038)
    elif n in ('Aventador','Veneno'):
        g=[(rear+.019,.212),(rear+.616,.229),(rear+.771,.397),(rear+.155,.797),(rear+.027,.68)]
        if n=='Veneno':
            g=[(rear+.044,.197),(rear+.681,.239),(rear+.867,.381),(rear+.193,.818),(rear+.055,.566)]
        s.well(g,.04,vent,carbon,h=.013,depth=.028,gap=.081)
        vane(s,(rear+.017,.238),(.641,.152),.076,carbon)
        if c.middle:
            s.line([(rear+.094,.236),(rear+.603,.262),(rear+.774,.399)],.017,carbon,.037)
            s.line([(rear+.127,.729),(rear+.637,.469)],.011,c.paint,.047)
            if n=='Veneno':
                vane(s,(rear+.138,.829),(rear+.873,.349),.069,carbon,.033)
                for j,mat in enumerate((bottle,pearl,scarlet)):
                    s.line([(rear+.165,.812-.033*j),(rear+.667,.49-.033*j)],
                           .0081,mat,.089)
                s.line([(-.483,.17),(.405,.141)],.0073,scarlet,.066)
                g=[(front-.13,.229),(front-.036,.317),(front-.016,.823),(front-.238,.431)]
                s.well(g,.027,mesh,carbon)
            # Raised ram air inlet on top of the rear quarter.
            top=Panel(c,'deck')
            v=c.L-c.a+.117
            g=[(v-.126,.834),(v+.147,.822),(v+.528,.902),(v+.293,.967),(v-.101,.936)]
            top.well(g,.053,mesh,carbon,h=.006,depth=.032)
            top.line(g[:3],.011,c.paint,.038)
    elif n=='P1':
        g=[(rear+.038,.651),(rear+.118,.79),(rear+.401,.735),(.268,.343),
           (rear+.646,.189),(rear+.141,.176)]
        s.well(g,.226,vent,carbon,h=.011,depth=.032)
        if c.middle:
            path=bezier((rear+.087,.659),(rear+.217,.169),(.218,.29),(.703,.506),c.steps(23,10,5))
            s.line(path,.023,c.paint,.036)
            s.line(path,.0062,satin,.06)
            s.line([(rear+.122,.731),(rear+.236,.588),(rear+.511,.463)],.0113,carbon,.049)
    elif c.civil:
        path=[(rear,.306),(0,.298),(front,.329)]
        s.line(path,.017,trim,.014)
        if c.middle:
            s.line(path,.0064,metal,.031)
            if n=='Wagon':
                vane(s,(rear,.111),(front,.111),.049,steel,.024)

def sidebadge(s,x,t):
    v=[(x-.053,t+.049),(x,t+.064),(x+.054,t+.049),(x+.049,t-.027),(x,t-.093),(x-.05,t-.026)]
    s.patch(v,finish(0xf4c12b,.21,.177),.011,.064,seam=(.003,carbon))
    if s.c.near:
        for i,mat in enumerate((bottle,pearl,scarlet)):
            s.line([(x-.047+i*.031,t+.036),(x-.016+i*.031,t+.036)],.0047,mat,.015)
        s.m.ellipse(s(x,t-.011,.018),(.009,.002,.014),piano,8,4)

def tank(c,side):
    m=c.m
    if not c.middle or side!=(1 if c.name in ('Cayman','GTS','R8','Hybrid','SLS','GTO') else -1):
        return
    # Sample the flank independently at each point so the flap follows
    # the curvature above the wheel and sits flush with the metalwork.
    front=c.name=='Cayman'
    x=(c.a+.272) if front else -c.a-.263
    radius=.051 if c.sharp else .059
    marked=c.name in ('R8','Hybrid','GTO','SLS','Veneno')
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
    if n=='GTS':
        g=[(.83,.392),(1.061,.318),(1.078,.439),(.9,.491)]
        p.well(g,.167,vent,carbon,h=.004,depth=.006)
        p.slats(g,4,True,trim,.011,.006)
    elif n=='SLS':
        g=[(1.151,.384),(1.217,.612),(1.593,.652),(1.51,.419)]
        p.well(g,.079,mesh,carbon,h=.004,depth=.009)
        p.slats(g,6,True,satin,.015,.009)
        g=[(.413,.261),(.668,.276),(.683,.473),(.474,.438)]
        p.well(g,.112,mesh,carbon,h=.004,depth=.011)
        p.slats(g,3,True,steel,.014)
    elif n=='GTO':
        for x,y in [(.441,.171),(.927,.478)]:
            g=[(x,y),(x+.241,y+.014),(x+.319,y+.172),(x+.063,y+.144)]
            p.well(g,.106,mesh,piano,h=.004,depth=.01)
            p.slats(g,4,True,carbon,.015,.007)
    elif n in ('Veneno','P1'):
        g=[(.337,.173),(.581,.139),(.839,.441),(.763,.545),(.496,.378)]
        if n=='P1':
            g=[(.403,.121),(.526,.063),(.842,.071),(.763,.447),(.639,.381)]
        p.well(g,.079 if c.sharp else .232,mesh,carbon,h=.005,depth=.016)
        if c.near:
            p.line(g[2:4],.0069,steel,.021)
        if n=='Veneno':
            # Exposed composite channels on the wheel pods.
            for x in (.947,1.012,1.077,1.142):
                throat=[(x,.688),(x+.039,.691),(x+.071,.891),(x+.019,.907)]
                p.patch(throat,cut,.008,.067)
                p.line(throat[1:3],.0084,carbon,.013)
    elif n=='Hybrid':
        g=[(.382,.193),(.471,.126),(.635,.171),(.686,.301),(.568,.293)]
        p.well(g,.23,mesh,carbon,h=.004,depth=.006)
        p.slats(g,3,True,piano,.009,.0048)
    elif n=='Spider':
        p.line([(.234,.412),(.522,.477),(.891,.642)],.0048,c.paint,.005)
    if n=='Veneno':
        p.line([(.062,.248),(.231,.176),(.543,.131),(.877,.262)],.011,carbon,.012)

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
