"""Seats, consoles, instruments and a separately posed steering wheel."""
from coach import (X,Y,Z,V,TAU,pi,sin,cos,unit,seq,clamp,mix,smooth,circle,loop,perimeter,
                   finish,shade,trim,cut,piano,rubber,metal,steel,carbon,chrome,
                   pearl,scarlet,indicator,violet,mirror,bronze)
from math import atan2

LEATHER={
    'Cayman':0x83402a,'GTS':0x232732,'SLS':0x272a30,'R8':0x1d2129,'Spider':0x9e2d25,
    'GTO':0x22232b,'Aventador':0xbe2820,'Hybrid':0x373d43,'P1':0x27272a,
    'Veneno':0x282b2b,'Saloon':0x554737,'Wagon':0x484648,'Hatch':0x283751,
}
cloth=finish(0x22232b,.821,ao=.712,tile=.182)
skin=finish(0x272832,.582,tile=.328)
thread=finish(0xd8cdc2,.562)
led=finish(0xbbe6fd,.162,.119,1.311)
navy=finish(0x183944,.226,.046,.443)
red_light=finish(0xfb320d,.21,.201,1.08)
harness=finish(0xc44027,.563)
lime=finish(0x9bcc42,.322,.188,.581)

def insert(c,rows,back,hue,seam):
    """Padded inlay draped between existing seams on the bucket shell.
    The stitching is on the raised ribs, including the two front corners.
    """
    m=c.m
    up=X if back else Z
    formal=c.name in ('R8','Aventador','Veneno','SLS','GTS')
    sporty=c.name in ('P1','GTO','Spider','Hybrid')
    material=shade(hue,.82) if not c.civil else shade(cloth,1.49)
    stations=rows[1:6] if back else rows[1:-2]
    # Follow the actual bucket's centres and interpolate along its length.
    def aft(t,u):
        x=t*(len(stations)-1)
        i=min(int(x),len(stations)-2)
        span=[]
        for band in stations[i:i+2]:
            mid=V(band[6])
            edge=V(band[2 if u<0 else 10])
            a=mid.lerp(edge,abs(u)*.611)
            a[0 if back else 2]=mid[0 if back else 2]
            span.append(a)
        return span[0].lerp(span[1],x-i)
    def point(t,u):
        crown=sin(t*pi)*cos(u*pi*.5)
        ribs=(t*6 if back else t*5)
        if formal:
            groove=abs(sin((ribs+1.5*u)*pi)*sin((ribs-1.5*u)*pi))
        elif sporty:
            groove=abs(sin((ribs-.44*abs(u))*pi))
        else:
            groove=abs(sin(ribs*pi))
        return aft(t,u)+up*(.009+.007*crown+.009*groove**.711)
    vs=seq(30 if formal else 18,-1,1)
    ts=seq(42 if back else 35)
    skin=[[point(t,u) for u in vs] for t in ts]
    m.sheet(skin,shade(cloth,1.58) if sporty else material,up)
    for k in (0,-1):
        edge=[r[k] for r in skin]
        m.sheet([edge,[p-up*.020 for p in edge]],cloth,-Y if k==0 else Y)
        m.tube([p+up*.0016 for p in edge],.00185,shade(seam,.746),5)
        lip=skin[k]
        m.sheet([lip,[p-up*.019 for p in lip]],cloth,(-1 if k==0 else 1)*(Z if back else X))
    # Double topstitch on smooth Italian-style hides. On the pleated
    # seats use a shadowed thread along each channel instead.
    if sporty or c.civil:
        bands=6 if back else 5
        for i in range(1,bands):
            line=[point((i+(.44*abs(u) if sporty else 0.))/bands,u)+up*.001 for u in vs]
            m.tube(line,.0016,shade(hue,.691) if sporty else trim,5)

def webbing(m,s,h,strap):
    # Flat webbing, folded ends and a cinch bar between two slotted rails.
    path=[(-.017,.099,h*.692),(-.012,.095,h*.623),(-.003,.087,h*.486),
          (.019,.079,h*.381),(.031,.081,h*.252),(.046,.091,h*.174),
          (.068,.109,.086),(.104,.126,.079),(.137,.155,.105)]
    centres=[V((x,y*s,z)) for x,y,z in path]
    section=[(-.023,-.002),(-.023,.001),(-.019,.003),(.019,.003),(.023,.001),(.023,-.002)]
    bands=[]
    for i,p in enumerate(centres):
        dir=unit(centres[max(0,i-1)]-centres[min(i+1,len(path)-1)])
        normal=unit(Y.cross(dir))
        axis=unit(dir.cross(normal))
        bands.append([p+axis*u+normal*v for u,v in section])
    m.sheet(bands,strap,ring=True,cap=True,smooth=False)
    for idx in (1,4):
        m.tube([q[idx]+X*.0013 for q in bands],.0013,shade(strap,1.441),5)
    with m.local(centres[3],pitch=-.16):
        for k in (-1,1):
            m.box((.003,.028*k,0),(.011,.008,.056),steel,.002)
            m.box((.003,0,.024*k),(.011,.056,.008),metal,.002)
        m.cylinder((.006,0,0),.006,.051,chrome,10,Y)
        m.box((.004,0,.069),(.008,.048,.041),cloth,.0025)
        m.box((.009,0,.069),(.003,.029,.004),thread)
    with m.local(centres[-1],pitch=-.811,roll=-.33*s):
        m.box((0,0,0),(.013,.057,.047),steel,.004)
        m.box((.002,.047*s,0),(.008,.051,.027),metal,.002)
        m.box((.007,.057*s,0),(.003,.017,.011),cut)

def seat(c,k):
    m=c.m
    sporty=not c.civil
    hue=finish(LEATHER[c.name],.621,.027,tile=.268)
    seam=finish(c.frame.tint,.43) if sporty and c.name not in ('GTO','Cayman') else thread
    # Sculpted bucket profiles with a recessed spine and raised bolsters.
    y=k*(.373 if c.civil else .354)
    bottom=.373 if c.civil else .302
    if k<0:
        m.socket('DriverSeat',(c.seat,y,bottom))
    height=c.frame.roof-.148-bottom
    with m.local((c.seat,y,bottom)):
        if c.lod>=2:
            m.box((.148,0,.026),(.492,.448,.124),cloth)
            m.box((-.039,0,height*.433),(.138,.463,height*.82),hue,pitch=-.209)
            m.box((-.136,0,height*.842),(.162,.27,height*.255),cloth)
            return
        m.box((.143,0,-.071),(.529,.444,.163),rubber,.05)
        for s in (-1,1):
            m.box((.179,.177*s,-.098),(.667,.038,.041),steel)
        yy=[-.994,-.927,-.766,-.632,-.439,-.297,0,.297,.439,.632,.766,.927,.994]
        base=[]
        for x,z,w in [(-.151,.022,.182),(-.052,.04,.214),(.124,.021,.232),(.216,.041,.234),
                      (.297,.062,.238),(.39,.077,.215),(.441,.041,.194),(.454,-.084,.164)]:
            base.append([(x,w*q,z+.111*smooth((abs(q)-.482)/.47)-.041*smooth((abs(q)-.89)/.1)) for q in yy])
        def upholstery(i,j):
            return hue if j in (0,1,2,9,10,11) else cloth
        m.sheet(base,upholstery,Z)
        contours=[(-.033,.071,.209,.084),(-.042,.174,.221,.132),(-.031,.297,.213,.094),
                  (-.042,.391,.209,.081),(-.071,.551,.241,.104),(-.094,.652,.241,.128),
                  (-.105,.739,.219,.067),(-.117,.81,.144,.044),(-.127,.936,.134,.024),
                  (-.144,.979,.106,.017),(-.183,.991,.097,.008)]
        if not sporty:
            contours=contours[:7]+[(-.13,.808,.184,.027),(-.166,.833,.158,.014)]
        rows,backs=[],[]
        for x,t,w,r in contours:
            rows.append([V((x+r*smooth((abs(q)-.531)/.394)-.039*smooth((abs(q)-.92)/.071)+.011*q*q,
                            q*w,t*height)) for q in yy])
            backs.append([V((x-.104+.071*abs(q)**1.73,w*q,t*height)) for q in yy])
        m.sheet(rows,upholstery,X)
        m.sheet(backs,carbon if sporty else cloth,-X)
        m.sheet([rows[-1],backs[-1]],hue,Z)
        for s in (-1,1):
            j=0 if s<0 else -1
            m.sheet([[a[j],b[j]] for a,b in zip(rows,backs)],hue,Y*s)
            if not c.near:
                continue
            path=[p[2 if s<0 else -3] for p in rows]
            m.tube([p+X*.0031 for p in path],.0029,seam,5)
            m.tube([V(q[3 if s<0 else -4])+Z*.003 for q in base],.0028,seam,5)
            if sporty:
                m.box((-.065,.096*s,.694*height),(.081,.063,.065),cut,.018,pitch=-.19)
                loop(m,[(-.021,.098*s+.041*cos(a),.696*height+.037*sin(a)) for a in circle(14)],.0051,steel,5)
                if c.name in ('GTS','GTO','SLS','Veneno','P1','Hybrid'):
                    webbing(m,s,height,harness if c.name!='Hybrid' else lime)
            else:
                m.cylinder((-.143,.073*s,height*.835),.011,.271,metal,8)
        if not sporty:
            m.box((-.14,0,height*.929),(.169,.292,.197),hue,.044)
        if c.near:
            # Double piping along the rear contours of both side bolsters.
            for sign in (-1,1):
                idx=2 if sign<0 else -3
                ridge=[a[idx]+X*.005 for a in rows[:9]]
                for a,b in zip(ridge,ridge[1:]):
                    for j in range(5):
                        p=a.lerp(b,(j+.07)/5)+Y*sign*.011
                        q=a.lerp(b,(j+.71)/5)+Y*sign*.011
                        m.beam(p,q,.0021,.0022,seam)
            insert(c,rows,True,hue,seam)
            insert(c,base,False,hue,seam)
            m.box((.067,-k*.241,.151),(.094,.043,.079),rubber,.01,pitch=.133)
            m.box((.072,-k*.241,.19),(.078,.036,.014),scarlet,.006)

def vent(m,point,radius):
    with m.local(point):
        m.cylinder((0,0,0),radius,.052,cut,18,X)
        m.torus((-.032,0,0),X,radius,.0057,metal,20,6)
        for j in (-2,-1,0,1,2):
            v=j*.301
            m.box((-.034,0,v*radius),(.022,1.81*radius*(1-v*v)**.5,.0052),trim,pitch=.146)
        m.box((-.049,0,0),(.009,.033,.009),steel)

def digit(m,value,p,size,mat):
    # Moulded seven-segment figures on the dial and gear selector.
    bars=((0,1,0),(.55,.52,1),(.55,-.52,1),(0,-1,0),(-.55,-.52,1),
          (-.55,.52,1),(0,0,0))
    digits=('012345','12','01643','01623','5612','05623','056423','012',
            '0123456','012356')
    values=str(value)
    for i,ch in enumerate(values):
        for j in digits[int(ch)]:
            y,z,up=bars[int(j)]
            shift=1.62*(i-(len(values)-1)*.5)
            position=V(p)+V((0,(y+shift)*size,z*size))
            m.box(position,(.00092,(.184 if up else .953)*size,
                            (.918 if up else .174)*size),mat)

def instrument(m,y,z,r,color=led,face=cut):
    with m.local((0,y,z)):
        m.cylinder((0,0,0),r,.039,rubber,24,X)
        m.cylinder((-.021,0,0),r*.923,.0063,face,24,X)
        m.torus((-.026,0,0),X,r*.951,.004,metal,26,6)
        for j in range(27):
            a=pi*(1.238-1.52*j/26)
            line=.217 if j%4==0 else .117
            k=r*(.834-line*.5)
            tint=red_light if j>21 else color
            m.box((-.0263,k*cos(a),k*sin(a)),(.0019,line*r,.00273),tint,roll=a)
        if r>.06:
            for j in range(9):
                a=pi*(1.24-1.52*j/8)
                d=r*.498
                digit(m,j,(-.0269,d*cos(a),d*sin(a)),.0051,red_light if j>=7 else color)
            m.box((-.023,0,-.032),(.005,.059,.015),navy)
            for j in range(9):
                m.box((-.0266,(j-4)*.0057,-.031),(.002,.0039,.006),lime if j<7 else steel)
        a=pi*1.157
        m.tube([(-.031,0,0),(-.031,.783*r*cos(a),.783*r*sin(a))],[.0033,.00096],red_light,5)
        m.cylinder((-.034,0,0),.0074,.0069,metal,8,X)

def dashboard(c):
    m=c.m
    s=c.style
    # Driver position is measured from the axle pair, not from the bumper.
    driver=-.373 if c.civil else -.354
    dash=min(s.screen-.172,c.seat+.834)
    wheel=dash-.266
    z=min(s.cowl-.114,c.frame.roof-.394)
    c.m.socket('Column',(wheel,driver,z))
    w=c.width(dash)*c.belt
    dark=skin if c.civil else carbon
    h=min(s.cowl-.064,c.height(dash+.177,0)-.033)
    m.box((dash+.037,0,h-.112),(.281,2*w,.228),trim,.048)
    m.box((dash+.004,0,h-.251),(.217,2*w-.065,.176),skin,.038)
    rows=[]
    for i in seq(c.steps(43,18,9),-1,1):
        v=w*i
        high=h+.037*sin(i*pi*.723)**2
        rows.append([(dash-.112,v,high-.126),(dash-.127,v,high-.051),
                     (dash-.094,v,high-.004),(dash+.003,v,high+.026),
                     (mix(dash,s.screen,.63),v,min(high-.006,.936*c.height(s.screen,i*c.belt)+.033)),
                     (s.screen+.019,i*c.belt*c.width(s.screen),c.height(s.screen,i*c.belt)-.053)])
    m.sheet(rows,skin,Z)
    if not c.middle:
        return
    m.tube([p[1] for p in rows],.007,metal,6)
    m.tube([(dash-.108,y,h-.131) for y in seq(9,-w*.955,w*.955)],.014,dark,7)
    centre=V((dash-.11,driver,z+.092))
    with m.local(centre,pitch=-.114):
        # An overhanging binnacle keeps the dials readable under the sun.
        frame=seq(19,0.,pi)
        m.sheet([[(x,t*cos(a),.114*sin(a)-.012) for a in frame]
                 for x,t in [( .012,.204),(-.024,.207),(-.093,.212)]],skin,Z)
        if c.near:
            if c.name in ('P1','Veneno','Aventador','Hybrid'):
                m.box((-.047,0,0),(.024,.327,.149),navy,.015)
                instrument(m,0,0,.069,lime if c.name=='Hybrid' else led)
                for i in (-1,1):
                    for j in range(7):
                        m.box((-.059,i*.119,-.033+j*.012),(.004,.029+.041*j/6,.004),violet)
            elif c.name in ('GTS','SLS','R8'):
                instrument(m,-.091,.002,.079)
                instrument(m,.091,.002,.079,led,cut)
                m.box((-.041,0,.028),(.026,.048,.084),navy,.004)
                for j in range(6):
                    m.box((-.057,-.002,.054-j*.011),(.003,.027-j*.002,.0022),red_light if j==5 else led)
            elif c.civil:
                instrument(m,-.096,.001,.073)
                instrument(m,.096,.001,.073)
                m.box((-.037,0,.013),(.019,.056,.065),navy,.004)
            else:
                accent=finish(0xedba27,.41,0,.219) if c.name in ('GTO','Spider') else cut
                instrument(m,0,0,.078,led,accent)
                instrument(m,-.119,-.016,.051)
                instrument(m,.119,-.016,.051)
            for sgn in (-1,1):
                stalk=V((-.113,sgn*.093,-.104))
                m.tube([(-.102,0,-.091),stalk,stalk+Y*(sgn*.089)+Z*.027],[.016,.009,.014],trim,8)
    m.tube([(dash-.064,driver,z-.062),(wheel,driver,z)],[.083,.036],trim,12)
    if not c.near:
        return
    for y in (-w*.87,w*.87,-.077,.077):
        vent(m,(dash-.112,y,h-.071),.051 if abs(y)<.1 else .056)
    # Map screen, climate switches, start button and aluminium foot pedals.
    with m.local((dash-.13,.011,h-.221),pitch=.21):
        m.box((0,0,0),(.056,.297,.216),dark,.023)
        m.box((-.031,0,.023),(.016,.239,.121),navy,.006)
        for j in range(5):
            m.box((-.041,.019,-.023+j*.022),(.002,.181,.0028),steel,roll=.127)
        line=[(-.043,-.096,-.014),(-.043,-.043,.023),(-.043,-.012,.01),
              (-.043,.038,.056),(-.043,.1,.044)]
        m.tube(line,.0032,violet,5)
        for j in range(-3,4):
            m.box((-.037,.026*j,-.071),(.023,.022,.016),steel,.003)
        for sgn in (-1,1):
            m.cylinder((-.054,sgn*.116,-.072),.022,.035,chrome,13,X)
            m.cylinder((-.073,sgn*.116,-.072),.017,.009,rubber,13,X)
    for i in range(3):
        y=driver+(i-1)*.106
        m.tube([(dash+.117,y,.29),(dash+.142,y,.419),(dash+.052,y,.569)],.011,steel,7)
        m.box((dash+.098,y,.294),(.025,.071,.132),metal,.007,pitch=.344)
        for j in range(4):
            m.box((dash+.066+.011*j,y,.241+.032*j),(.012,.064,.011),rubber,pitch=.344)
    m.tube([(dash-.129,.238,h-.122),(dash-.129,.514,h-.122)],.012,metal,7)
    m.cylinder((dash-.134,-.176,h-.177),.022,.021,red_light,14,X)

def console(c):
    m=c.m
    x=c.seat+.448
    z=.422 if not c.civil else .469
    m.box((x-.083,0,.272),(1.141,.236,.296),skin,.035)
    m.box((x-.334,0,z-.019),(.543,.201,.106),trim,.036)
    m.box((x+.084,0,z),(.468,.212,.057),carbon,.019)
    if not c.near:
        return
    if c.name in ('P1','Hybrid','Veneno','Aventador','Spider'):
        # Driver settings, fuel segments, and a thumb wheel in the lower
        # centre console are distinct from the switchable navigation panel.
        with m.local((x+.041,0,z+.049),pitch=-.362):
            m.box((0,0,0),(.414,.191,.079),piano,.016)
            m.box((.071,0,.043),(.202,.14,.011),navy,.004)
            for i in range(5):
                offset=.147-.037*i
                m.box((offset,0,.049),(.0027,.132,.0023),steel)
                m.box((offset-.009,-.036,.05),(.006,.044,.0023),led,.001)
                m.box((offset-.019,-.04,.05),(.003,.037,.0023),violet)
                for j in range(4):
                    m.box((offset-.013,.018+j*.013,.051),(.015,.009,.0025),
                          (lime if c.name=='Hybrid' else violet) if i+j<5 else steel)
            m.box((-.125,0,.048),(.113,.127,.017),carbon,.006)
            m.cylinder((-.129,0,.06),.038,.037,metal,24)
            m.cylinder((-.129,0,.081),.029,.011,scarlet if c.name!='Hybrid' else lime,22,Z,.003)
            m.torus((-.129,0,.086),Z,.025,.0029,chrome,18,6)
            for y in (-.037,0,.037):
                m.box((-.051,y,.049),(.029,.027,.022),steel,.004)
                m.box((-.05,y,.061),(.003,.017,.002),led)
    else:
        m.box((x+.093,0,z+.034),(.238,.113,.029),piano,.015)
        m.lathe((x+.086,0,z+.035),Z,[(0,.059),(.029,.05),(.077,.026),
                 (.084,.018),(.134,.013)],rubber,14,True)
        m.ellipse((x+.086,0,z+.194),(.041,.037,.046),trim)
        m.cylinder((x+.086,0,z+.235),.024,.008,chrome,12)
    for s in (-1,1):
        for i in range(6):
            a=x-.019+i*.049
            m.box((a,s*.085,z+.034),(.032,.024,.013),steel,.003)
            m.box((a,s*.085,z+.042),(.018,.003,.004),thread)
    for x0 in (x-.168,x-.283):
        m.cylinder((x0,0,z+.036),.044,.014,cut,16)
        m.torus((x0,0,z+.041),Z,.044,.0041,metal,16,5)

def interior(c):
    m=c.m
    s=c.style
    b=c.back
    a=s.screen
    # The opaque rear bulkhead separates the cockpit from the engine bay.
    h=s.hip-.013
    w=c.W*c.belt
    m.box(((a+b)*.5,0,.205),(a-b,w*1.936,.098),cloth,.018)
    m.box((b+.012,0,h*.541),(.066,1.984*w,h*.898),cloth,.027)
    if not c.open:
        rear=min(c.back-.011,s.rear)
        m.box(((rear+s.tail)*.5,0,h-.196),(max(.036,rear-s.tail+.12),1.96*w,.106),cut,.024)
    for k in (-1,1):
        seat(c,k)
        # Interior door skins return into the windowsill.
        stop=b if c.open else s.tail
        rows=[]
        for x in seq(c.steps(38,18,9),stop,a):
            p=c.glass_foot(x,k)
            rows.append([p+V((0,k*t,d)) for t,d in ((.043,-.039),(.0,.003),(-.036,-.018),
                         (-.048,-.086),(-.042,-.218),(-.078,-.296),(-.048,-.369),(-.028,.204-p.z))])
        m.sheet(rows,skin,-Y*k)
        if c.near:
            m.tube([r[2] for r in rows],.0052,metal,6)
            p=c.glass_foot(c.seat+.355,k)-Z*.191-Y*(.081*k)
            m.box(p,(.431,.099,.077),shade(trim,1.32),.02,pitch=-.107)
            m.tube([p+V((-.079,0,0)),p+V((.181,-.013*k,.051)),p+V((.269,.018*k,.096))],
                   .014,metal,7)
            m.cylinder(p+V((.137,-.032*k,.022)),.012,.012,cut,7)
            m.cylinder(p+V((.248,-.041*k,-.116)),.074,.036,trim,19,Y)
            for j in range(4):
                m.torus(p+V((.248,-.063*k,-.116)),Y,.018+j*.014,.003,piano,18,5)
            upper=V((b+.041,k*(w-.106),s.hip+.009))
            m.tube([upper+X*.083,upper,upper-Z*.462],.024,rubber,6)
    dashboard(c)
    console(c)
    if not c.middle:
        return
    if c.name=='GTS':
        cage=finish(0xf85412,.323,.171)
        for k in (-1,1):
            m.tube([(b,.559*k,.215),(b,.564*k,.843),(b-.104,.451*k,c.frame.roof-.108),
                    (b-.104,0,c.frame.roof-.096)],.027,cage,9)
            m.tube([(b-.122,k*.496,c.frame.roof-.166),(s.tail+.294,k*.514,s.hip-.076)],.027,cage,8)
            m.tube([(b-.113,k*.468,c.frame.roof-.17),(b-.059,-k*.49,.437)],.026,cage,8)
    if c.civil:
        m.box((b-.287,0,.439),(.537,1.21,.142),skin,.055)
        m.box((b-.585,0,.638),(.181,1.244,.607),cloth,.054,pitch=-.228)
        for k in (-1,1):
            m.box((b-.649,k*.373,.948),(.173,.258,.176),skin,.027,pitch=-.113)
    p=c.screen_at(0,.833)-X*.14
    m.tube([c.screen_at(0,.914),p+Z*.029],.014,rubber,7)
    m.box(p,(.046,.25,.081),trim,.014,yaw=-.093,pitch=.179)
    m.box(p-X*.024,(.012,.223,.06),mirror,.006,yaw=-.093,pitch=.179)

def steering(m,race):
    # Local axis X rotates with steering. Wheel, spokes and paddles are
    # independent of the main mesh to avoid rotating an entire dashboard.
    r=.17 if race else .185
    n=104 if not m.lod else 28
    pts=[(0,r*cos(a),max(-.135 if race else -.175,r*sin(a))) for a in circle(n)]
    loop(m,pts,.0217,skin,16 if not m.lod else 6)
    if not m.lod:
        for i,a in enumerate(circle(n)):
            if abs(r*sin(a))>.135 and sin(a)<0:
                continue
            with m.local(roll=a):
                for k in (-1,1):
                    m.beam((-.017,r-.011,-.0025*k),(-.021,r-.0046,.0025*k),
                           .00125,.00125,shade(thread,.59) if not race else harness)
            if i%13==0 and abs(cos(a))>.621:
                with m.local(roll=a):
                    m.torus((0,r,0),Z,.02176,.00142,trim,18,5)
    m.cylinder((0,0,0),.076,.068,trim,24,X,.012)
    m.cylinder((-.031,0,0),.069,.033,piano,24,X,.009)
    for a in (-pi*.052,pi*1.052,-pi*.5):
        length=.132 if a==-pi*.5 else r
        with m.local(roll=a):
            m.box((0,length*.589,0),(.041,length*.718,.045),carbon,.009)
            m.box((-.023,length*.642,-.018),(.014,length*.514,.013),metal,.004)
            if not m.lod:
                for j in range(3):
                    m.box((-.027,.083+j*.022,.007),(.008,.016,.016),trim,.002)
    m.cylinder((-.05,0,0),.025,.011,metal,16,X,.004)
    m.cylinder((-.055,0,0),.019,.008,scarlet if race else trim,28,X,.002)
    if not m.lod:
        for k in (-1,1):
            m.poly([(-.06,.011*u,.004*k+d) for u,d in
                    ((-1,-.004),(0,.001),(1,-.004),(0,.005))],pearl,-X)
            m.box((.032,k*.112,.041),(.004,.016,.0026),pearl)
            if k>0:
                m.box((.032,k*.112,.041),(.004,.0026,.016),pearl)
        m.torus((-.048,0,0),X,.058,.00186,steel,44,6)
    if not m.lod:
        m.cylinder((0,0,r),.0226,.014,indicator,12,Y)
        for k in (-1,1):
            m.box((.043,k*.106,0),(.015,.028,.122),metal,.005,roll=.121*k)
            m.tube([(0,k*.152,.063),(-.005,k*.129,.076),(-.014,k*.119,.052)],
                   [.019,.017,.012],skin,8)
    # A five-level rotary selector, LED strip and backlit multifunction
    # switches. Rotate with the rim around the steering column.
    if not m.lod:
        for k in (-1,1):
            m.cylinder((-.031,.087*k,-.034),.016,.017,steel,17,X,.003)
            m.cylinder((-.041,.087*k,-.034),.012,.012,scarlet if k<0 else trim,16,X)
            m.box((-.047,.087*k,-.029),(.002,.0025,.011),led,roll=.729*k)
            for j in range(3):
                m.box((-.032,.083*k+j*.022*k,.007),(.003,.006,.0016),pearl)
            for j in range(5):
                a=pi*(.126+j*.193)
                m.cylinder((-.028,.087*k+.0192*cos(a),-.034+.0192*sin(a)),.0017,.003,pearl,6,X)
        if race:
            for i in range(11):
                y=(i-5)*.011
                m.box((-.02,y,(r*r-y*y)**.5-.007),(.009,.007,.006),
                      (lime if i<4 else indicator if i<7 else red_light) if i<3 else trim,.001)
        for a in circle(8):
            m.cylinder((-.05,.042*cos(a),.042*sin(a)),.0031,.004,metal,6,X)
