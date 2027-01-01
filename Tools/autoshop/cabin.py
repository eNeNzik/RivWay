"""Seats, consoles, instruments and a separately posed steering wheel."""
from coach import (TRACK,FRONT_ENGINE,MID_ENGINE,X,Y,Z,V,TAU,pi,sin,cos,unit,seq,clamp,mix,smooth,circle,loop,perimeter,
                   finish,shade,trim,cut,piano,rubber,metal,steel,carbon,chrome,
                   pearl,scarlet,indicator,violet,mirror,bronze)
from math import atan2

LEATHER={
    'Challenger':0x38292a,'M4':0x252935,'GT3':0x28282b,'RS5':0x401c1f,
    'Stingray':0x812629,'Huayra':0x9b522e,'F8':0x353338,'M750':0x143d50,
    'Chiron':0x99502d,'Revuelto':0x282932,'Charger':0x29313a,'M5':0x593524,
    'Panamera':0x252022,'RS6':0x232327,'ZR1':0x303033,'Utopia':0x614837,
    'F812':0x22232b,'Senna':0x35373c,'Divo':0x115765,'STO':0x142331,
    'Corolla':0x434a52,
    'Clio':0x282b38,
    'Octavia':0x4d4c4b,
    'Maverick':0x535f72,
    'E450':0x8e6753,
    'CRV':0xada69d,
    'Leaf':0x3d4651,
    'Golf':0x373e44,
    'Soul':0x65272b,
    'ZAZ':0x6b4529,
}
cloth=finish(0x22232b,.821,ao=.712,tile=.182)
skin=finish(0x272832,.582,tile=.328)
thread=finish(0xd8cdc2,.562)
led=finish(0xbbe6fd,.162,.119,1.311)
navy=finish(0x183944,.226,.046,.443)
red_light=finish(0xfb320d,.21,.201,1.08)
harness=finish(0xc44027,.563)
lime=finish(0x9bcc42,.322,.188,.581)

# Steering column adjustment and binnacle height above the base column.
# Calibrated through the actual steering rim from the driver's eye, in m.
PANEL={
    'Challenger':(-.010,.070),'M4':(.005,.076),'GT3':(.015,.082),'RS5':(.0,.08),
    'Stingray':(.008,.086),'Huayra':(.014,.084),'F8':(.022,.088),'M750':(.009,.086),
    'Chiron':(.019,.086),'Revuelto':(.012,.088),'Charger':(-.005,.074),'M5':(.002,.078),
    'Panamera':(.015,.082),'RS6':(-.006,.080),'ZR1':(.012,.08),'Utopia':(.024,.090),
    'F812':(.012,.082),'Senna':(.009,.088),'Divo':(.020,.088),'STO':(.013,.088),
}

def insert(c,rows,back,hue,seam):
    """Padded inlay draped between existing seams on the bucket shell.
    The stitching is on the raised ribs, including the two front corners.
    """
    m=c.m
    up=X if back else Z
    formal=c.name in FRONT_ENGINE or c.name in ('Chiron','Divo','Utopia')
    sporty=c.name in TRACK+('F8','M750','Stingray')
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
    seam=finish(c.frame.tint,.43) if sporty and c.name not in ('F812','GT3','Utopia') else thread
    # Sculpted bucket profiles with a recessed spine and raised bolsters.
    y=k*(.319 if c.name=='ZAZ' else .373 if c.civil else .354)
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
                if c.name in TRACK or c.name=='M4':
                    webbing(m,s,height,harness if c.name!='Revuelto' else lime)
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
        m.cylinder((0,0,0),radius,.052,cut,30,X)
        m.torus((-.032,0,0),X,radius,.0057,metal,30,6)
        m.torus((-.037,0,0),X,radius*.879,.0021,steel,30,5)
        for j in (-2,-1,0,1,2):
            v=j*.301
            width=1.746*radius*(1-v*v)**.5
            m.box((-.034,0,v*radius),(.022,width,.0052),trim,pitch=.146)
            m.box((-.045,0,v*radius+.0017),(.0017,width,.0018),steel)
        m.box((-.049,0,0),(.009,.033,.009),steel)
        m.box((-.054,0,0),(.002,.012,.0023),thread)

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

def pointer(m):
    # A six centimetre sweep from the spindle to the tip. Both gauges share
    # this part. FleetView scales it using the calibrated rim on each car.
    if m.lod:
        m.tube([(0,-.009,0),(0,.06,0)],[.003,.0011],red_light,5)
        m.cylinder((-.002,0,0),.008,.006,trim,9,X)
        return
    m.tube([(0,-.012,0),(0,.008,0),(0,.06,0)],[.003,.0026,.001],red_light,8)
    m.tube([(-.0023,.007,0),(-.0009,.058,0)],[.00096,.00049],led,5)
    m.cylinder((-.0016,0,0),.0071,.0054,metal,24,X,.00092)
    m.cylinder((-.0047,0,0),.0053,.0017,piano,18,X)

def instrument(m,kind,y,z,r,color,face):
    tach=kind=='Tach'
    ink=trim if face.rgb==0xedba27 else color
    with m.local((0,y,z)):
        m.cylinder((0,0,0),r,.039,rubber,40,X)
        m.cylinder((-.021,0,0),r*.923,.0063,face,40,X)
        m.torus((-.026,0,0),X,r*.951,.0031,metal,40,7)
        m.torus((-.025,0,0),X,r*.87,.00083,steel,40,5)
        stops=10 if tach else 8
        for j in range(5*stops+1):
            a=pi*(1.24-1.52*j/(5*stops))
            major=j%5==0
            line=.178 if major else .082
            k=r*(.85-line*.5)
            tint=red_light if tach and j>=40 else ink
            m.box((-.0263,k*cos(a),k*sin(a)),(.0018,line*r,.0026 if major else .0013),tint,roll=a)
            if major:
                d=r*.519
                digit(m,j//5 if tach else 10*j,(-.0269,d*cos(a),d*sin(a)),
                      (.071 if tach else .053)*r,tint)
        m.sign((-.0262,0,-r*.424),'x1000' if tach else 'km/h',.102*r,ink,.58*r,-pi/2)
        m.box((-.025,0,-r*.651),(.0026,r*.667,.009),trim)
        for j in range(9):
            m.box((-.0272,(j-4)*.067*r,-r*.651),(.0018,.046*r,.0046),
                  (lime if tach else violet) if j<6 else steel)

def cluster(c):
    m=c.m
    # Reading the dashboard from -X, the entire active face must be nearer
    # than the moulded binnacle. The same centres are exported at every LOD.
    digital=c.name in ('M750','Senna','STO','Revuelto','Stingray','RS5','RS6')
    twin=c.name in ('M4','M5','Huayra','Utopia','Charger','Challenger') or c.civil
    accent=finish(0xedba27,.41,0,.219) if c.name in ('F812','F8','GT3') else cut
    if c.name=='GT3':
        layout=[('Tach',-.043,.005,.056,cut,accent),('Speed',.068,0,.046,led,cut)]
    elif digital:
        # Raised dial on a wide glass panel, speed on the right.
        layout=[('Tach',-.055,.005,.052,lime if c.name=='Revuelto' else led,cut),
                ('Speed',.065,0,.051,led,cut)]
    elif twin:
        layout=[('Tach',-.060,0,.056,led,cut),('Speed',.060,0,.056,led,cut)]
    else:
        layout=[('Tach',-.055,.005,.052,led,accent),('Speed',.068,0,.049,led,cut)]
    depth=-.042 if digital else -.012
    with m.local((depth,0,0)):
        for kind,y,z,r,color,face in layout:
            m.socket(kind,(-.032,y,z))
            m.socket(kind+'Tip',(-.032,y+.808*r,z))
            if c.near:
                instrument(m,kind,y,z,r,color,face)
    if not c.near:
        return
    if c.name=='GT3':
        for k in (-1,1):
            with m.local((-.017,.158*k,-.006),yaw=-.162*k):
                m.cylinder((0,0,0),.036,.031,trim,24,X)
                m.torus((-.017,0,0),X,.034,.0028,steel,28,6)
                for i in range(11):
                    a=pi*(1.156-i*.131)
                    m.box((-.018,.026*cos(a),.026*sin(a)),(.002,.006,.0016),
                          led if i<9 else red_light,roll=a)
                m.sign((-.019,0,-.009),'TEMP' if k<0 else 'FUEL',.006,led,.019,-pi/2)
    elif digital:
        m.box((-.044,0,0),(.024,.342,.151),navy,.012)
        for i in range(2):
            y=-.141 if not i else .143
            m.box((-.058,y,0),(.006,.036,.099),trim,.004)
            for j in range(8):
                m.box((-.062,y,-.029+j*.009),(.002,.021,.0053),
                      (lime if i else violet) if j<6-i else steel)
            m.sign((-.062,y,-.039),('OIL','FUEL')[i],.0058,led,.027,-pi/2)
        for j in range(10):
            m.box((-.059,-.0265+.0059*j,.063),(.003,.0038,.0056),lime if j<5 else indicator if j<8 else red_light)
    elif twin:
        m.box((-.029,0,.049),(.025,.035,.023),trim,.004)
        m.box((-.043,0,.049),(.005,.031,.019),navy,.002)
        for j in range(6):
            m.box((-.047,-.01125+.0045*j,.049),(.002,.0026,.011),violet if j<4 else steel)
    else:
        # An oil temperature arc flanks the centre tachometer.
        with m.local((-.012,-.155,-.019)):
            m.cylinder((-.011,0,0),.046,.03,cut,32,X)
            m.torus((-.027,0,0),X,.044,.003,metal,32,6)
            for i in range(19):
                a=pi*(1.122-1.244*i/18)
                m.box((-.027,.034*cos(a),.034*sin(a)),(.002,.01,.003),violet if i<4 else led if i<15 else red_light,roll=a)
            m.sign((-.027,0,-.017),'OIL',.008,led,.027,-pi/2)
            m.tube([(-.03,0,0),(-.03,-.005,.033)],[.0026,.0012],red_light,6)
            m.cylinder((-.031,0,0),.0048,.004,chrome,10,X)

def dashboard(c):
    m=c.m
    s=c.style
    # Driver position is measured from the axle pair, not from the bumper.
    driver=-.319 if c.name=='ZAZ' else -.373 if c.civil else -.354
    dash=min(s.screen-.172,c.seat+.834)
    wheel=dash-.266
    z=min(s.cowl-.114,c.frame.roof-.394)
    lift,cluster_height=PANEL.get(c.name,(0.,.092))
    c.m.socket('Column',(wheel,driver,z+lift))
    w=c.width(dash)*c.belt
    dark=skin if c.civil else carbon
    h=min(s.cowl-.064,c.height(dash+.177,0)-.033)
    m.box((dash+.037,0,h-.112),(.281,2*w,.228),trim,.048)
    m.box((dash+.004,0,h-.251),(.217,2*w-.065,.176),skin,.038)
    rows=[]
    cowl=mix(dash,s.screen,.63)
    def clearance(x):
        return mix(w,min(w,c.inboard),smooth((x-c.a+c.arch+.28)/.276))
    for i in seq(c.steps(43,18,9),-1,1):
        v=w*i
        high=h+.037*sin(i*pi*.723)**2
        rows.append([(dash-.112,v,high-.126),(dash-.127,v,high-.051),
                     (dash-.094,v,high-.004),(dash+.003,v,high+.026),
                     (cowl,i*clearance(cowl),min(high-.006,.936*c.height(s.screen,i*c.belt)+.033)),
                     (s.screen+.019,i*min(c.belt*c.width(s.screen),clearance(s.screen)),
                      c.height(s.screen,i*c.belt)-.053)])
    m.sheet(rows,skin,Z)
    centre=V((dash-.11,driver,z+cluster_height))
    with m.local(centre,pitch=-.114):
        cluster(c)
    if not c.middle:
        return
    m.tube([p[1] for p in rows],.007,metal,6)
    m.tube([(dash-.108,y,h-.131) for y in seq(9,-w*.955,w*.955)],.014,dark,7)
    with m.local(centre,pitch=-.114):
        # An overhanging binnacle keeps the dials readable under the sun.
        frame=seq(23,0.,pi)
        m.sheet([[(x,t*cos(a),.114*sin(a)-.012) for a in frame]
                 for x,t in [(.012,.204),(-.024,.207),(-.093,.212)]],skin,Z)
        if c.near:
            m.tube([(-.093,.212*cos(a),.114*sin(a)-.012) for a in frame],.0038,steel,6)
            for sgn in (-1,1):
                stalk=V((-.113,sgn*.093,-.104))
                m.tube([(-.102,0,-.091),stalk,stalk+Y*(sgn*.089)+Z*.027],[.016,.009,.014],trim,8)
    m.tube([(dash-.064,driver,z-.062),(wheel,driver,z+lift)],[.083,.036],trim,12)
    if not c.near:
        return
    if c.name=='ZAZ':
        # Mechanical tuner, ashtray, glovebox and paired air registers.
        with m.local((dash-.137,0,h-.166)):
            m.box((.014,0,0),(.032,w*1.887,.139),finish(0x483124,.49),.012)
            m.box((-.002,.339,-.006),(.015,.319,.105),rubber,.011)
            m.box((-.012,.339,-.006),(.012,.312,.098),trim,.009)
            m.box((-.019,.339,.026),(.018,.069,.011),chrome,.004)
            m.box((-.008,0,0),(.027,.261,.097),metal,.009)
            m.box((-.024,0,.018),(.014,.139,.041),piano,.004)
            for j in range(-10,11):
                m.box((-.032,j*.006,.02),(.002,.0016,.016 if j%5==0 else .009),pearl)
            m.box((-.034,.017,.018),(.002,.002,.035),scarlet)
            for j in range(-2,3):
                m.box((-.025,j*.024,-.023),(.029,.021,.018),cut,.003)
            for k in (-1,1):
                m.cylinder((-.027,.096*k,0),.024,.031,rubber,16,X)
                m.cylinder((-.043,.096*k,0),.019,.004,metal,18,X)
                m.box((0,.08*k,.109),(.02,.134,.05),cut,.006)
                for j in range(-2,3):
                    m.box((-.012,.08*k,.109+j*.008),(.013,.123,.003),steel,pitch=-.22)
                m.box((-.018,.08*k,.109),(.006,.012,.032),piano,.002)
        pedals(m,dash,driver)
        return
    for y in (-w*.87,w*.87,-.077,.077):
        vent(m,(dash-.112,y,h-.071),.051 if abs(y)<.1 else .056)
    if c.name=='Utopia':
        from italy_design import instruments
        instruments(c,dash,h)
        pedals(m,dash,driver)
        return
    # Map screen, climate switches, start button and aluminium foot pedals.
    with m.local((dash-.13,.011,h-.221),pitch=.21):
        m.box((0,0,0),(.056,.297,.216),dark,.023)
        m.box((-.031,0,.023),(.016,.239,.121),navy,.006)
        # Dashboard navigation insert with a shaded inlet, an interchange,
        # a hill road and a raised car chevron, all in the coach material.
        inlet=[(-.114,.08),(-.073,.08),(-.067,.059),(-.076,.041),
               (-.062,.016),(-.079,-.009),(-.094,-.005),(-.114,-.012)]
        m.poly([(-.04,y,u) for y,u in inlet],finish(0x206397,.54,0,.51),-X)
        lanes=[
            [(-.105,.058),(-.075,.032),(-.019,.018),(.037,.014),(.111,-.015)],
            [(-.094,-.029),(-.055,.011),(-.047,.054),(-.028,.079)],
            [(-.112,.064),(-.04,.041),(.008,.041),(.036,-.007),(.026,-.032)],
            [(-.039,-.033),(-.033,.001),(-.003,.019),(.005,.072)],
            [(.029,.073),(.025,.046),(.085,.01),(.079,-.028)],
            [(.058,.076),(.073,.059),(.075,.027),(.116,.047)]]
        for road in lanes:
            m.tube([(-.041,y,u) for y,u in road],.00143,steel,5)
        m.torus((-.042,.034,.019),X,.014,.0016,steel,14,5)
        line=[(-.098,-.027),(-.061,.004),(-.038,.003),(-.016,.011),(.008,.041),
              (.031,.045),(.046,.037),(.067,.044),(.094,.067)]
        m.tube([(-.044,y,u) for y,u in line],.0028,violet,7)
        m.torus((-.045,.094,.067),X,.007,.002,red_light,16,6)
        with m.local((-.048,-.015,.012),roll=-.678):
            m.poly([(0,y,u) for y,u in [(-.01,-.008),(0,.014),(.01,-.008),(0,-.004)]],led,-X)
        m.sign((-.044,-.104,.031),'N',.012,led,.013,-pi/2)
        for j in range(-3,4):
            m.box((-.037,.026*j,-.071),(.023,.022,.016),steel,.003)
        for sgn in (-1,1):
            m.cylinder((-.054,sgn*.116,-.072),.022,.035,chrome,13,X)
            m.cylinder((-.073,sgn*.116,-.072),.017,.009,rubber,13,X)
    pedals(m,dash,driver)
    m.tube([(dash-.129,.238,h-.122),(dash-.129,.514,h-.122)],.012,metal,7)
    m.torus((dash-.147,-.176,h-.177),X,.022,.0029,chrome,25,6)
    m.cylinder((dash-.134,-.176,h-.177),.021,.021,scarlet,24,X)
    m.sign((dash-.146,-.176,h-.177),'START',.0062,thread,.029,-pi/2)

def pedals(m,dash,driver):
    for i in range(3):
        y=driver+(i-1)*.106
        m.tube([(dash+.117,y,.29),(dash+.142,y,.419),(dash+.052,y,.569)],.011,steel,7)
        m.box((dash+.098,y,.294),(.025,.071,.132),metal,.007,pitch=.344)
        for j in range(4):
            m.box((dash+.066+.011*j,y,.241+.032*j),(.012,.064,.011),rubber,pitch=.344)


def console(c):
    m=c.m
    x=c.seat+.448
    z=.422 if not c.civil else .469
    if c.name=='ZAZ':
        m.box((x-.18,0,.256),(.993,.18,.088),cloth,.033)
        if c.middle:
            for i in range(6):
                m.torus((x,0,.301+.011*i),Z,.068-.008*i,.008,rubber,19,6)
            tip=V((x-.068,0,.625))
            m.tube([(x,0,.319),(x,0,.376),tip],.009,chrome,10)
            m.ellipse(tip,(.031,.031,.039),piano,14,9)
            m.tube([(x-.37,.061,.276),(x-.351,.061,.33),(x-.139,.061,.376)],.013,steel,9)
            m.tube([(x-.271,.061,.347),(x-.142,.061,.375)],.018,rubber,10)
        return
    base=c.ground+.007
    m.box((x-.083,0,(.42+base)*.5),(1.141,.236,.42-base),skin,.035)
    m.box((x-.334,0,z-.019),(.543,.201,.106),trim,.036)
    m.box((x+.084,0,z),(.468,.212,.057),carbon,.019)
    if not c.near:
        return
    if c.name in ('F812','F8','Huayra','Utopia','STO','Revuelto'):
        from italy_design import selector
        selector(c,x,z)
        return
    if c.name in MID_ENGINE+('ZR1',):
        # Glass-faced drive selector and twin gauges on the lower console.
        with m.local((x+.041,0,z+.049),pitch=-.362):
            m.box((0,0,0),(.414,.191,.079),piano,.016)
            m.box((.071,0,.043),(.202,.14,.011),navy,.004)
            luminous=lime if c.name=='Revuelto' else violet
            m.box((.15,0,.049),(.028,.129,.002),trim)
            with m.local((.15,0,.051),pitch=pi/2):
                m.sign((0,0,0),'E-DRIVE' if c.name=='Revuelto' else 'SPORT',.014,luminous,.103,-pi/2)
            for s in (-1,1):
                with m.local((.093,.033*s,.05),pitch=pi/2):
                    m.cylinder((0,0,0),.03,.002,cut,30,X)
                    for i in range(17):
                        a=pi*(1.23-1.46*i/16)
                        k=.024
                        m.box((-.002,k*cos(a),k*sin(a)),(.0018,.006,.003),
                              luminous if i<(10 if s<0 else 13) else steel,roll=a)
                    m.sign((-.003,0,-.013),'OIL' if s<0 else 'TEMP',.0063,led,.027,-pi/2)
                    m.tube([(-.004,0,0),(-.004,.009*s,.015)],[.0028,.001],red_light,6)
            for i in range(3):
                offset=.048-.028*i
                with m.local((offset,-.036,.051),pitch=pi/2):
                    m.sign((0,0,0),('DAMPER','STEER','POWER')[i],.0081,led,.055,-pi/2)
                for j in range(6):
                    m.box((offset,.005+j*.01,.051),(.014,.0065,.0025),luminous if j<4+i else steel)
            m.box((-.125,0,.048),(.113,.127,.017),carbon,.006)
            m.cylinder((-.129,0,.06),.038,.037,metal,24)
            m.cylinder((-.129,0,.081),.029,.011,scarlet if c.name!='Revuelto' else lime,22,Z,.003)
            m.torus((-.129,0,.086),Z,.025,.0029,chrome,18,6)
            for y in (-.037,0,.037):
                m.box((-.051,y,.049),(.029,.027,.022),steel,.004)
                m.box((-.05,y,.061),(.003,.017,.002),led)
    else:
        m.box((x+.093,0,z+.034),(.238,.113,.029),piano,.015)
        m.lathe((x+.086,0,z+.035),Z,[(0,.059),(.023,.055),(.031,.039),(.046,.044),
                 (.066,.026),(.076,.033),(.09,.013)],rubber,22,True)
        m.cylinder((x+.086,0,z+.135),.014,.043,metal,16)
        m.ellipse((x+.086,0,z+.175),(.041,.037,.044),trim)
        m.cylinder((x+.086,0,z+.215),.024,.008,chrome,24)
        m.cylinder((x+.086,0,z+.22),.019,.003,piano,22)
        m.box((x+.086,0,z+.222),(.002,.027,.002),thread)
        for i in range(-1,2):
            m.box((x+.086,.011*i,z+.222),(.021,.002,.002),thread)
    for s in (-1,1):
        for i in range(6):
            a=x-.019+i*.049
            m.box((a,s*.085,z+.034),(.032,.024,.013),steel,.003)
            m.box((a,s*.085,z+.042),(.018,.003,.004),thread)
    for x0 in (x-.168,x-.283):
        m.cylinder((x0,0,z+.036),.044,.014,cut,16)
        m.torus((x0,0,z+.041),Z,.044,.0041,metal,16,5)

def rear_compartment(c,wall,h):
    # The shelf narrows at the strut towers and stops inside the rounded
    # tailgate. Leave a void for each loaded tyre under the rear armrests.
    m,s=c.m,c.style
    inner=c.inboard
    floor=c.ground+.053
    ceiling=h-.046
    front=s.screen
    m.box(((front+wall)*.5,0,floor),(front-wall,inner*2,.068),cloth,.016)
    m.box((wall+.012,0,(floor+ceiling)*.5),(.066,inner*2,ceiling-floor),cloth,.019)
    back=max(s.tail+.031,-c.L+.327)
    end=wall+.011
    shelf=[]
    for x in seq(c.steps(18,11,6),back,end):
        # A shallow stamped channel, return lip and carpeted top.
        half=mix(inner-.004,c.width(x)*.847,smooth((x-back)/.248)*smooth((x+c.a-c.arch+.019)/.197))
        z=min(h-.044,c.height(x,.856)-.053)
        shelf.append([V((x,u*half,z+rise)) for u,rise in
                      ((-.96,-.054),(-1.,-.034),(-.973,.002),(-.918,.009),
                       (-.877,.0),(.877,.0),(.918,.009),(.973,.002),(1.,-.034),(.96,-.054))])
    m.sheet(shelf[::-1],cloth,ring=True,cap=True,smooth=False)
    if c.middle:
        for j in (3,6):
            m.tube([r[j] for r in shelf],.0051,skin,6)
        if c.near:
            # A latch and two fabric handles on the retractable shade.
            for k in (-1,1):
                p=V((back+.096,.213*k,shelf[1][4].z))
                path=[p+V((.017*sin(pi*t),.066*cos(pi*t),.017*sin(pi*t))) for t in seq(10)]
                m.tube(path,.0057,rubber,6)


def door_return(c,k,p):
    inner=c.inboard
    floor=c.ground+.069
    if c.section:
        # Keep the door card under the rolled rear quarter at the far
        # end of the fixed glass, including the coarser wing chords.
        fall=smooth((-p.x-c.a+.026)/.32)
        p=p-Z*(.026*fall)-Y*(k*.019*fall)
    if c.name=='F812':
        # Tuck the card under the closed rear deck before the wing tapers.
        p=p-Z*(.034*smooth((-p.x-1.39)/.453))
    # Pull the lower card towards the cabin without turning a strip
    # inside out on the short overhang of a hatchback.
    end=max(0.,-p.x-c.L+.607)*.587
    panel=[]
    for offset,d in ((.017,-.036),(.0,.002),(-.031,-.019),(-.047,-.082),
                     (-.043,-.214),(-.084,-.291),(-.067,-.355),(-.047,floor-p.z)):
        z=p.z+d
        turn=end*smooth((p.z-z)/.281)
        u=p.x+turn
        skirt=smooth((c.arch+.269-abs(abs(u)-c.a))/.148)
        inward=skirt*max(smooth((c.r*2+.133-z)/.098),smooth((-d-.016)/.066))
        y=abs(p.y)+offset-.437*turn
        panel.append(V((u,k*mix(y,min(y,inner),inward),z)))
    return panel


def interior(c):
    m=c.m
    s=c.style
    b=c.back
    a=s.screen
    # The opaque rear bulkhead separates the cockpit from the engine bay.
    h=s.hip-.013
    w=c.W*c.belt
    rear_row=c.four or c.civil or c.name in ('Challenger','M4')
    wall=-.994 if c.name=='ZAZ' else b-.738 if rear_row else b
    if c.pressed or c.name=='RS6':
        rear_compartment(c,wall,h)
    else:
        # On a mid-engine car leave the upper deck open for the engine.
        # Keep the floor and transverse bulkheads inside the wheel tubs.
        inner=min(w,c.inboard)
        floor=max(.171,c.ground+.024)
        m.box(((a+b)*.5,0,floor+.032),(a-b,inner*2,.061),cloth,.015)
        m.box((wall+.012,0,(floor+h)*.5),(.066,inner*2,h-floor),cloth,.023)
        if not c.open:
            rear=min(wall-.011,s.rear)
            m.box(((rear+s.tail)*.5,0,h-.196),(max(.036,rear-s.tail+.062),2*inner,.106),cut,.024)
    for k in (-1,1):
        seat(c,k)
        # Interior door skins return into the windowsill.
        stop=b if c.open else s.tail
        rows=[]
        xs=seq(c.steps(38,18,9),stop,a)
        # Even a distant car has to turn in ahead of the wheel, rather
        # than stretching the last quad across the arch.
        for sign in (-1,1):
            start=sign*(c.a-c.arch-.048)
            if stop<start<a and all(abs(u-start)>.028 for u in xs):
                xs.append(start)
        for x in sorted(xs):
            p=c.glass_foot(x,k)
            rows.append(door_return(c,k,p))
        # Distance along the sill and the rolled panel are stable UV
        # directions even above a return that changes its dominant axis.
        uvs=[]
        for x,row in zip(sorted(xs),rows):
            line=[(x/skin.tile,0.)]
            for lower,upper in zip(row[1:],row):
                line.append((x/skin.tile,line[-1][1]+(lower-upper).length/skin.tile))
            uvs.append(line)
        m.sheet(rows,skin,-Y*k,uvs=uvs)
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
    if c.name=='GT3':
        cage=finish(0xf85412,.323,.171)
        for k in (-1,1):
            m.tube([(b,.559*k,.215),(b,.564*k,.843),(b-.104,.451*k,c.frame.roof-.108),
                    (b-.104,0,c.frame.roof-.096)],.027,cage,9)
            m.tube([(b-.122,k*.496,c.frame.roof-.166),(s.tail+.294,k*.514,s.hip-.076)],.027,cage,8)
            m.tube([(b-.113,k*.468,c.frame.roof-.17),(b-.059,-k*.49,.437)],.026,cage,8)
    if c.name=='ZAZ':
        # Short vinyl bench ends below the louvred rear engine cover.
        vinyl=finish(LEATHER[c.name],.59,.019,tile=.154)
        m.box((-.716,0,.365),(.425,2*c.inboard,.122),vinyl,.039)
        with m.local((-.923,0,.572),pitch=-.157):
            m.box((0,0,0),(.142,2*c.inboard,.474),vinyl,.044)
            if c.near:
                for j in range(-10,11):
                    m.tube([(.071,.046*j,-.143),(.071,.046*j,.201)],.0025,skin,6)
                    m.tube([(.068,.046*j,.21),(.049,.046*j,.234)],.002,thread,5)
        if c.near:
            for j in range(-10,11):
                m.tube([(-.557,.046*j,.426),(-.824,.046*j,.426)],.0025,skin,6)
    elif rear_row:
        m.box((b-.287,0,.439),(.537,2*min(c.inboard,.605),.142),skin,.055)
        m.box((b-.585,0,.638),(.181,2*min(c.inboard,.622),.607),cloth,.054,pitch=-.228)
        for k in (-1,1):
            m.box((b-.649,k*.373,.948),(.173,.258,.176),skin,.027,pitch=-.113)
            if c.near:
                # Stitched rear bench, outboard belts and latch tongues.
                for stripe in (-1,1):
                    y=k*.373+stripe*.139
                    m.tube([(b-.501,y,.798),(b-.447,y,.52),(b-.103,y,.504)],.004,thread,6)
                m.tube([(b-.646,k*.586,.964),(b-.436,k*.399,.742),(b-.397,k*.193,.497)],.014,rubber,6)
                m.box((b-.356,k*.192,.51),(.043,.03,.061),scarlet,.006)
    if c.near and c.name in ('Charger','M5','Panamera','RS6','ZR1','Utopia','F812','Senna','Divo','STO'):
        # A compact incident terminal beside the passenger airbag.
        with m.local((c.seat+.526,.178,s.cowl-.159),yaw=.301,pitch=-.141):
            m.box((0,0,0),(.034,.262,.169),rubber,.009)
            m.box((-.019,0,0),(.007,.236,.135),navy,.003)
            for j in range(6):
                m.box((-.024,-.061+j*.005,.041-.016*j),(.002,.084-j*.009,.003),led)
            for j in range(3):
                m.tube([(-.024,.015,.041-.015*j),(-.024,.065-.015*j,.022-.024*j),
                        (-.024,.11,.028-.018*j)],.0016,red_light if j==1 else violet,5)
            for j in range(5):
                m.cylinder((-.018,.118,.061-.024*j),.005,.008,trim,10,X)
    if hasattr(c,'mirror_mount'):
        mount=c.mirror_mount
        p=mount-X*.125-Z*.058
    else:
        # Seat the stem on the cabin side of the curved pane. The end
        # ring has a radius of 14 mm and the STO screen is steeply raked.
        p=c.screen_at(0,.833)-X*.18
        mount=c.screen_at(0,.914)-X*.032-Z*.012
    m.tube([mount,p+Z*.029],.014,rubber,7)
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
