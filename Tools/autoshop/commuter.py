"""Series-specific civilian bodywork. Measurements live in CivilFleet.h.

Panel coordinates follow each bumper, including the inset towards the wheel.
Every light and licence plate owns a socket even on a distant body.
"""
from coach import (X,Y,Z,V,pi,cos,sin,clamp,circle,seq,mix,finish,shade,trim,smoke,
                   rubber,metal,piano,chrome,steel,ice,lamp,lens,indicator,ruby,cut,refl,pearl,glass)
from panels import Panel,oval,wire,vent,satin
from lamps import projector,housing,strip,bulbs,return_light
from fascia import plate,pipe,star,balance
from aero import utility,spoiler
from vents import tank,bonnet

navy=finish(0x174882,.25,.41)
glacier=finish(0x56a4c4,.2,.41,.092)
teal=finish(0x018465,.25,.38)
black=finish(0x0f1319,.39,.11)
liner=finish(0x252d33,.721,.088,tile=.268)
brushed=finish(0x859198,.366,.715)
cream=finish(0xfff3c4,.31,.32,.225)

# Height of the badge on the hood/grille and tailgate, in metres.
BADGES={'Maverick':(.816,.965),'ZAZ':(.751,.789),'Clio':(.628,.869),
        'Golf':(.662,.836),'E450':(.584,.873),'Corolla':(.662,.816),
        'Octavia':(.765,.847),'Soul':(.815,.889),'Leaf':(.619,.865),'CRV':(.755,.913)}


def medallion(c,k):
    if not c.middle:
        return
    n,m=c.name,c.m
    axis=X*k
    h=BADGES[n][0 if k>0 else 1]
    p=c.face(k,0,h,.041)
    if n=='E450':
        r=.109 if k>0 else .051
        m.cylinder(p,r,.014,piano,30,axis,.004)
        star(m,p+axis*.009,k,r)
        return
    if n in ('Corolla','Maverick'):
        a=.095 if n=='Maverick' else .068
        b=.038 if n=='Maverick' else .048
        m.ellipse(p,(.012,a,b),navy if n=='Maverick' else black,26,9)
        m.tube([p+V((k*.006,a*cos(t),b*sin(t))) for t in seq(32,0,pi*2)],.004,chrome,6)
        if n=='Maverick':
            m.sign(p+axis*.014,'Ford',.039,pearl,.137,k*pi/2,True)
        else:
            for u,v,y in ((.019,.042,0),(.055,.021,.017)):
                m.tube([p+V((k*.015,u*cos(t),y+v*sin(t))) for t in seq(24,0,2*pi)],.004,chrome,6)
        return
    if n=='Clio':
        for s,mat in ((1.,piano),(.844,metal),(.687,chrome),(.446,black)):
            d=.018*(1.-s)
            m.poly([p+V((d*k,v*.058*s,z*.081*s)) for v,z in ((0,-1),(-1,0),(0,1),(1,0))],mat,axis)
        return
    if n=='ZAZ':
        m.box(p,(.014,.071,.052),chrome,.005)
        m.box(p+axis*.009,(.007,.062,.043),ruby,.003)
        for i in (-1,0,1):
            m.box(p+V((k*.014,i*.015,.002)),(.006,.007,.029),pearl)
        return
    if n=='Octavia' and k<0:
        m.sign(p,'S K O D A',.047,chrome,.466,-pi/2,True)
        m.tube([p+V((k*.004,.201,.031)),p+V((k*.004,.193,.024)),
                p+V((k*.004,.185,.031))],.0028,chrome,5)
        return
    if n=='CRV':
        m.box(p,(.018,.147,.121),chrome,.006)
        m.box(p+axis*.011,(.012,.128,.102),black,.006)
        for s in (-1,1):
            m.beam(p+V((.019*k,.031*s,-.042)),p+V((.019*k,.044*s,.042)),.013,.012,chrome)
        m.box(p+axis*.022,(.011,.076,.015),chrome)
        return
    r=.064 if k>0 else .052
    m.cylinder(p,r,.012,navy if n=='Leaf' else black,30,axis,.002)
    m.torus(p+axis*.006,axis,r,.004,chrome,28,6)
    if n=='Golf':
        for s in (-1,1):
            for y,z,u,v in ((.5,.81,0,.03),(.93,-.021,.55,-.72),(.49,-.81,0,-.082)):
                m.beam(p+V((.011*k,s*r*y,z*r)),p+V((.011*k,s*r*u,v*r)),.011,.011,chrome)
    elif n=='Leaf':
        m.box(p+axis*.012,(.017,r*2.27,.041),chrome,.006)
        m.sign(p+axis*.022,'NISSAN',.024,black,r*1.97,k*pi/2,True)
    elif n=='Octavia':
        m.cylinder(p+axis*.009,.048,.008,teal,23,axis)
        m.poly([p+V((.015*k,u,v)) for u,v in ((.034,.019),(-.023,.038),(-.005,.0),
               (-.034,-.022),(.042,-.019),(.018,-.003))],chrome,axis)
    elif n=='Soul':
        m.sign(p+axis*.008,'KIA',.044,chrome,r*1.53,k*pi/2,True)


def grille(c):
    n=c.name
    p=Panel(c,'nose')
    # An individual intake opening following each bonnet's centre and corners.
    openings={
        'Maverick':[(.51,.978),(.51,.651),(.45,.608)],
        'CRV':[(.537,.858),(.459,.664),(.298,.614)],
        'Octavia':[(.479,.731),(.438,.575),(.334,.518)],
        'Leaf':[(.493,.721),(.302,.471),(.249,.441)],
        'Clio':[(.553,.712),(.452,.611),(.177,.525)],
        'E450':[(.541,.713),(.508,.521),(.406,.439)],
        'Golf':[(.538,.724),(.509,.606),(.383,.599)],
        'Soul':[(.486,.761),(.423,.69),(.222,.677)],
        'Corolla':[(.596,.678),(.405,.615),(.161,.592)],
    }
    if n=='ZAZ':
        p.line([(-.991,.732),(-.241,.735),(.222,.735),(.991,.732)],.008,chrome,.012)
        return
    frame=balance(openings[n])
    p.well(frame,.16,black if n=='Leaf' else vent,piano,
           chrome if n in ('Golf','E450','Octavia') else steel)
    if n=='Octavia':
        p.slats(frame,23,True,steel,r=.0081,h=.024)
        p.line([(-.459,.727),(-.125,.722),(0,.703),(.125,.722),(.459,.727)],.009,chrome,.026)
    elif n=='Leaf':
        p.line([(-.479,.725),(-.311,.478),(-.241,.461),(.241,.461),(.311,.478),(.479,.725)],
               .018,chrome,.024)
        # Charging flap is above the faux grille.
        Panel(c,'hood').line([(.07,-.307),(.24,-.271),(.312,-.177),(.312,.177),
                              (.24,.271),(.07,.307)],.004,cut,.005)
        if c.near:
            for i in range(7):
                for j in range(3):
                    x=(i-3)*.075
                    y=.525+j*.031
                    p.line([(x-.011,y),(x+.012,y+.005)],.003,glacier,.027)
    elif n=='E450':
        p.line([(-.525,.59),(-.092,.576),(.091,.576),(.525,.59)],.017,chrome,.024)
        if c.near:
            for j in range(5):
                for i in range(16):
                    x=(i-7.5)*.053+(.023 if j%2 else 0.)
                    c.m.ellipse(p(x,.496+j*.043,.023),(.0041,.0072,.0051),metal,8,4)
    elif n=='Maverick':
        p.slats(frame,8,False,trim,h=.024,r=.011)
        for y in (.826,.777):
            p.line([(-.622,y),(.622,y)],.017,satin,.029)
    elif n=='CRV':
        p.line([(-.877,.851),(-.42,.829),(-.24,.786),(0,.781),(.24,.786),(.42,.829),(.877,.851)],
               .026,chrome,.028)
        p.slats(frame,2,False,trim,h=.016)
    elif n=='Golf':
        p.line([(-.621,.63),(.621,.63)],.0091,chrome,.027)
        p.slats(frame,3,False,satin)
    elif n=='Clio':
        p.line([(-.691,.657),(-.357,.594),(0,.505),(.357,.594),(.691,.657)],.009,chrome,.024)

    lower={
        'Maverick':[(.597,.512),(.518,.357),(.461,.333)],
        'CRV':[(.712,.568),(.544,.37),(.467,.359)],
        'Octavia':[(.653,.474),(.764,.379),(.639,.287)],
        'Leaf':[(.476,.421),(.522,.296),(.401,.271)],
        'Clio':[(.443,.474),(.582,.267),(.482,.242)],
        'E450':[(.441,.389),(.516,.286),(.421,.244)],
        'Golf':[(.54,.515),(.633,.309),(.558,.273)],
        'Soul':[(.54,.608),(.675,.344),(.557,.227)],
        'Corolla':[(.427,.535),(.741,.282),(.58,.219)],
    }
    outline=balance(lower[n])
    p.well(outline,.157,vent,trim,chrome if n in ('Soul','E450') else None)
    p.slats(outline,9 if n=='Corolla' else 4,False,steel if n=='Corolla' else trim,h=.021)
    if c.middle:
        lip=.27 if n in ('CRV','Maverick') else .205
        p.line([(-.937,lip+.071),(-.54,lip),(0,lip-.005),(.54,lip),(.937,lip+.071)],.016,trim,.019)
        for j in (-1,1):
            p.line([(j*.531,lip+.037),(j*.017,lip+.031)],.0081,metal,.024)


# Inner edge, centre height, bottom, upper ridge and outer rise of each lid.
DOT={'Maverick':(.53,.795,.637,.945,.0),'CRV':(.447,.729,.643,.808,.055),
     'Leaf':(.461,.632,.553,.703,.061),'Corolla':(.433,.607,.566,.665,.047),
     'Clio':(.447,.609,.548,.664,.071),'Golf':(.49,.644,.573,.705,.027),
     'E450':(.495,.613,.54,.694,.035),'Octavia':(.469,.666,.595,.736,.039),
     'Soul':(.454,.744,.693,.779,.041)}


def headlights(c,side):
    n=c.name
    p=Panel(c,'nose')
    if n=='ZAZ':
        p.patch(oval(.787,.621,.174,.112,26),rubber,.014,cuts=1)
        # Pressed, fluted glass and a warm tungsten reflector, centred
        # at the actual lens so the runtime light follows the reflector.
        p.emitter=p(.787,.621,.044-p.lift)
        ring=oval(.787,.621,.154,.096,38 if c.near else 16)
        p.patch(ring,chrome,.019,cuts=1,bands=2,dome=.007)
        p.patch(oval(.787,.621,.132,.083,24 if c.near else 10),cream,.024,
                cuts=1,bands=3,dome=.013)
        p.patch(oval(.787,.621,.043,.027,18 if c.near else 8),ice._replace(rgb=0xffeab9),
                .038,cuts=1,bands=1,dome=.003)
        if c.near:
            for j in range(-7,8):
                u=j/8
                span=(1.-u*u)**.5
                flutes=[p(.787+.132*u,.621+.083*t*span,.038-.013*(u*u+(t*span)**2))
                        for t in seq(9,-.999,.999)]
                c.m.tube(flutes,.0021,pearl,5)
            p.patch(ring,lens,.028,cuts=1,bands=3,dome=.016)
        p.line(oval(.788,.621,.168,.104,32),.0072,chrome,.027,True,cuts=1)
        p.patch([(.335,.49),(.568,.49),(.568,.565),(.335,.565)],chrome,.014,.095)
        p.patch([(.351,.499),(.552,.499),(.552,.557),(.351,.557)],indicator,.018,.076)
        if c.middle:
            p.line([(.018,.481),(.598,.491),(.62,.599)],.004,rubber,.009)
            p.line([(.005,.659),(.539,.659),(.611,.702)],.004,rubber,.009)
            p.patch([(.0,.502),(.325,.502),(.325,.633),(.0,.633)],pearl,.016,.042)
            for j in range(7):
                p.line([(.005,.516+.016*j),(.32,.516+.016*j)],.0032,metal,.021)
            c.m.ellipse(c.side(1.511,.691,1,.006),(.037,.011,.02),indicator,17,6)
    else:
        u,h,b,t,dy=DOT[n]
        if n=='Maverick':
            shell=[(u,b),(u,t),(.963,t),(.984,b)]
            housing(p,shell,.132)
            projector(p,.777,.717,.093,.05,z=.022)
            p.line([(.539,.799),(.839,.799)],.031,steel,.031)
            strip(p,[(.537,.92),(.899,.92),(.953,.879),(.953,.687),(.911,.663),(.579,.663)],.012)
            bulbs(p,(.612,.87),(.881,.87),9,.007,.02,indicator)
            p.well([(.676,.489),(.98,.511),(.96,.341),(.663,.354)],.11,black)
            if c.near:
                c.m.box(p(.817,.418,.022),(.031,.081,.049),satin,.007)
        elif n=='Soul':
            housing(p,[(u,t),(.96,t+dy),(.922,b),(.65,b-.011),(u,b+.023)])
            strip(p,[(.459,.746),(.821,.751),(.934,.789)],.013)
            low=[(.636,.616),(.925,.634),(.895,.417),(.759,.411)]
            p.well(low,.133,black,trim)
            projector(p,.809,.54,.072,.049,z=.022)
            strip(p,[(.731,.503),(.757,.458),(.861,.465)],.008)
            bulbs(p,(.602,.716),(.818,.724),6,.007,.022,indicator)
        else:
            shape=[(u,t-.015),(.92,t+dy),(.969,t+dy-.028),(.909,b+.022),
                   (.618,b), (u,h-.016)]
            # Vary the inside corner and the shoulder break independently.
            if n=='Corolla':
                shape=[(.421,.646),(.733,.663),(.958,.713),(.94,.649),
                       (.832,.59),(.598,.565),(.493,.593)]
            elif n=='Golf':
                shape=[(.492,.694),(.915,.733),(.963,.65),(.891,.571),
                       (.592,.572),(.491,.596)]
            elif n=='E450':
                shape=[(.517,.668),(.653,.712),(.856,.725),(.948,.676),
                       (.895,.589),(.735,.539),(.571,.56)]
            elif n=='Octavia':
                shape=[(.441,.713),(.736,.741),(.956,.764),(.898,.638),
                       (.817,.6),(.582,.596),(.459,.627)]
            housing(p,shape,.154 if n in ('Corolla','E450') else .106)
            projector(p,.787,h+.014,.073,.042,z=.023)
            if c.middle:
                projector(p,.647,h+.005,.052,.031,fog=True,z=.021)
            if n=='Clio':
                strip(p,[(.49,.652),(.854,.698),(.925,.698),(.947,.651),
                         (.914,.552),(.841,.503),(.682,.495)],.011)
            elif n=='Leaf':
                strip(p,[(.53,.645),(.634,.581),(.852,.611),(.931,.725)],.01)
                hood=Panel(c,'hood')
                wing=[(.044,.648),(.135,.661),(.592,.847),(.232,.875),(.074,.797)]
                rim=hood.patch(wing,satin,.002,.124,dome=.005)
                c.m.sheet([hood.ring(rim,-.017-hood.lift),hood.ring(rim,.002)],trim,ring=True)
                hood.line([(.077,.691),(.315,.786),(.529,.843)],.007,ice,.009)
            elif n=='Corolla':
                strip(p,[(.457,.623),(.559,.593),(.811,.6),(.909,.648)],.009)
                for j in range(3):
                    p.line([(.578+j*.073,.589),(.632+j*.073,.631)],.008,ice,.029)
            elif n=='E450':
                strip(p,[(.532,.594),(.572,.655),(.633,.674),(.881,.692),(.934,.668)],.011)
                bulbs(p,(.58,.574),(.821,.584),11,.0048)
            elif n=='Golf':
                strip(p,[(.515,.616),(.873,.618),(.901,.662)],.007)
                strip(p,[(.732,.689),(.722,.651),(.746,.623),(.836,.627),(.869,.684)],.008)
            elif n=='CRV':
                strip(p,[(.478,.777),(.574,.687),(.859,.706),(.92,.774)],.011)
                bulbs(p,(.555,.761),(.852,.792),10,.0066)
            else:
                strip(p,[(.493,.69),(.568,.626),(.815,.642),(.9,.706)],.0095)
                strip(p,[(.617,.64),(.656,.69)],.0057)
            # Fog lamp pocket at the lower return of each bumper.
            z=.476 if n=='CRV' else .398
            x=.749 if n in ('Clio','Leaf','Golf','E450') else .822
            lip=[(x-.09,z+.066),(.936,z+.102),(.956,z-.083),(x+.008,z-.099)]
            p.well(lip,.148,vent,trim,metal if n in ('E450','CRV') else None)
            if n in ('E450','Golf','Octavia'):
                p.slats(lip,3,False,metal if n=='E450' else satin,.027,.008)
            else:
                strip(p,[(x-.012,z+.016),(.908,z+.031)],.011,.022)
        if c.lod<3:
            return_light(c,1,.909,h+.019,min(.045,(t-b)*.288),.268 if n!='Leaf' else .491)
    c.m.socket('HeadR' if side>0 else 'HeadL',p.emitter)


def pillar_tail(c,p,h):
    # Sweep a single light channel over the tailgate's top corner and
    # up the rear glass. Keep the path attached across the shut line.
    m=c.m
    soul=c.name=='Soul'
    samples=seq(c.steps(23,15,8),0.,.953 if soul else .832)
    def blade(edge):
        pts=[]
        u=.944+edge*.051
        for t in seq(c.steps(10,6,3),0.,1.)[:-1]:
            ceiling=c.height(-c.L,u)
            pts.append(c.face(-1,u*p.w,mix(h+.011,ceiling,t),.023))
        for t in seq(c.steps(12,7,4),0.,1.)[:-1]:
            x=mix(-c.L,c.style.tail,t)
            lateral=mix(u,(.931+edge*.079)*c.belt,t)
            pts.append(c.top(x,lateral)+V((-.021+.006*t,.009*t,.018*sin(pi*t))))
        for t in samples:
            q=c.screen_at(.931+edge*.079,t,False)
            pts.append(q+V((-.018-.008*t,.009,.008*t)))
        return pts
    rows=[blade(edge) for edge in (-1.114,-.965,-.67,0.,.728,.966,1.1)]
    m.sheet(rows,lambda i,j:piano if i in (0,5) else ruby,-X+Z*.72)
    for index in ((2,4) if not soul else (3,)):
        pts=[q+V((-.009,.004,.008)) for q in rows[index]]
        m.tube(pts,.011 if not soul else .018,lamp,c.steps(9,6,4))
    if c.middle:
        for index in (0,6):
            m.tube(rows[index],.009,rubber,6)
    if soul:
        cross=[c.screen_at(u,.953,False)+V((-.026,0,.012)) for u in seq(c.steps(17,9,4),0.,.937)]
        m.tube(cross,.027,ruby,c.steps(9,6,4))
        m.tube([q-X*.021 for q in cross],.009,lamp,c.steps(7,5,4))


def taillights(c,side):
    n,m=c.name,c.m
    p=Panel(c,'tail')
    h={'ZAZ':.603,'Maverick':.921,'E450':.791,'Soul':.879,'Clio':.824,
       'Octavia':.851,'Corolla':.803,'Leaf':.868,'Golf':.795,'CRV':.926}[n]
    if n=='ZAZ':
        shell=[(.453,.528),(.958,.528),(.958,.688),(.453,.688)]
        housing(p,shell,.061,True)
        for a,b,mat in ((.464,.584,pearl),(.587,.786,lamp),(.79,.936,indicator)):
            p.patch([(a,.545),(b,.545),(b,.675),(a,.675)],mat,.019,.071)
            if c.near:
                for j in range(1,5):
                    p.line([(mix(a,b,j/5),.555),(mix(a,b,j/5),.662)],.0029,ruby,.026)
        p.line(shell,.0089,chrome,.024,True,.08)
    elif n=='Maverick':
        shell=[(.747,.758),(.751,1.094),(.947,1.102),(.977,.771),(.917,.706)]
        housing(p,shell,.132,True)
        p.line([(.794,1.039),(.9,1.063),(.922,.972),(.911,.798),(.769,.798)],.026,lamp,.022)
        for v in (.855,.933):
            p.line([(.778,v),(.924,v+.007)],.016,refl,.029)
        if c.middle:
            p.line([(.71,1.094),(.708,.664),(.593,.633),(0,.633)],.006,cut)
    else:
        u=.51 if n in ('CRV','Soul') else .364 if n!='E450' else .303
        shell=[(u,h+.056),(.61,h+.086),(.935,h+.074),(.967,h-.041),
               (.715,h-.086),(.556,h-.078),(u,h-.023)]
        if n in ('E450','Clio','Octavia'):
            shell=[(u-.008,h+.018),(.659,h+.086),(.944,h+.073),
                   (.966,h-.028),(.787,h-.087),(.528,h-.047)]
        housing(p,shell,.109,True)
        if n in ('Soul','CRV'):
            pillar_tail(c,p,h)
            # Keep a bevel at the two hard returns even when the distant
            # housing uses a three-sided tube. Otherwise the tangent flips.
            bends=[(.923,h+.048),(.911,h-.037)]
            if n=='CRV' and c.lod==3:
                bends=[(.891,h+.049),(.923,h+.027),(.916,h-.021),(.884,h-.041)]
            strip(p,[(u,h+.041),(.715,h+.061),*bends,(.69,h-.062)],.015,.024,lamp)
            if n=='Soul':
                p.line([(0,h-.066),(.54,h-.058),(.664,h-.051)],.026,ruby,.018)
            else:
                strip(p,[(.532,h-.019),(.819,h-.003)],.01,.023,lamp)
        elif n=='Octavia':
            strip(p,[(.374,h+.013),(.713,h+.057),(.89,h+.045),(.939,h-.014),
                     (.786,h-.051),(.676,h-.051)],.013,.027,lamp)
            strip(p,[(.763,h-.027),(.817,h+.014)],.006,.025,lamp)
        elif n=='Clio':
            strip(p,[(.373,h+.008),(.715,h+.056),(.888,h+.043),(.933,h),
                     (.86,h-.046),(.777,h-.054),(.601,h-.021)],.015,.023,lamp)
        elif n=='E450':
            strip(p,[(.349,h+.011),(.799,h+.057),(.898,h+.032),(.916,h+.003),
                     (.778,h-.044),(.413,h-.019)],.013,.025,lamp)
            bulbs(p,(.437,h+.005),(.815,h+.018),13,.006,.023,lamp)
        elif n=='Leaf':
            strip(p,[(.376,h+.036),(.869,h+.054),(.956,h+.003),
                     (.755,h-.024),(.61,h-.055)],.012,.029,lamp)
            p.line([(.566,h+.017),(.801,h+.034)],.009,refl,.029)
        elif n=='Corolla':
            strip(p,[(.394,h+.018),(.794,h+.059),(.939,h+.014),
                     (.872,h-.02),(.629,h-.029)],.015,.024,lamp)
            bulbs(p,(.453,h-.013),(.618,h+.009),6,.005,.028,lamp)
        else:
            for u0 in (.417,.658):
                strip(p,[(u0,h+.061),(u0+.044,h-.017),(u0+.231,h-.017),
                         (u0+.241,h+.037)],.014,.026,lamp)
        if c.middle:
            p.line([(.61,h-.044),(.883,h-.034)],.007,refl,.026)
    if n!='ZAZ' and c.lod<3:
        return_light(c,-1,.91,h,.049 if n!='Maverick' else .094,.417 if n in ('Leaf','Corolla') else .199)
    m.socket('TailR' if side>0 else 'TailL',c.face(-1,.786*p.w,h,.064))


def bumper(c,k):
    p=Panel(c,'tail' if k<0 else 'nose')
    m=c.m
    n=c.name
    if n=='ZAZ':
        # Ventilated rear panel, chromed bumpers and black rubber overriders.
        for z,d,r,mat in ((.342,.056,.043,chrome),(.35,.091,.023,rubber)):
            p.line([(-1.,z-.018),(-.821,z),(-.19,z+.003),(.192,z+.003),(.838,z),(1.,z-.018)],r,mat,d)
        for side in (-1,1):
            if c.middle:
                m.box(p(.662*side,.329,.079),(.079,.064,.151),rubber,.019,pitch=.18*k)
                m.box(p(.662*side,.337,.123),(.019,.042,.113),chrome,.006,pitch=.18*k)
                m.tube([p(side*.916,.332,.077),p(side*.989,.329,.054),
                        V((k*(c.L-.129),side*(c.W-.052),.313))],.027,metal,9)
        return
    level=.37 if n=='Maverick' else .343 if n=='CRV' else .291
    if k<0:
        outline=balance([(.977,level+.053),(.91,level-.039),(.587,level-.072)])
        p.patch(outline,liner,.012,.159)
        p.line([(-.847,level-.028),(-.544,level-.047),(.545,level-.047),(.847,level-.028)],
               .011,brushed if n in ('E450','CRV','Octavia') else trim,.024)
        for s in (-1,1):
            if c.middle:
                p.line([(s*.654,level+.149),(s*.913,level+.152)],.0135,ruby,.014)
                p.line([(s*.736,level+.149),(s*.89,level+.152)],.007,lamp,.021)
            if c.near:
                for u in (.423,.754):
                    m.cylinder(p(u*s,level+.191,.008),.01,.009,trim,14,p.axis)
        if n=='Maverick':
            p.line([(-.929,.532),(-.573,.532),(-.53,.434),(.53,.434),(.573,.532),(.929,.532)],
                   .048,black,.046)
            if c.middle:
                m.box(p(0,1.086,.02),(.047,.29,.076),trim,.015)
                m.box(p(0,1.084,.043),(.012,.233,.029),cut,.003)
                m.sign(p(0,.789,.021),'M A V E R I C K',.097,brushed,.914,-pi/2,True)
                m.box((-c.L+.049,0,.29),(.207,.174,.115),steel,.024)
                m.box((-c.L-.06,0,.29),(.036,.084,.079),cut,.005)
        if n=='Leaf':
            p.patch(balance([(.826,.956),(.51,.809),(.18,.763)]),black,.011,.109)
    if c.near:
        for side in (-1,1):
            # Ripple-free shut line at the bumper's joint with each wing.
            x=k*(c.L-.266)
            m.tube([c.side(x-.044*k*t,t,side,.006) for t in seq(14,.093,.589)],.0029,rubber,5)


def exhausts(c):
    # Both sockets are retained by the common car rig. The Leaf instead
    # terminates under a closed aero panel. No tailpipe or fake combustion.
    m=c.m
    n=c.name
    h=.326 if n in ('Maverick','CRV') else .271
    for s in (-1,1):
        centre=c.face(-1,(.524 if n=='ZAZ' else .673)*c.W*s,h,.027)
        m.socket('ExhaustL' if s<0 else 'ExhaustR',centre)
        if n=='Leaf' or (n not in ('E450','CRV','Soul') and s>0):
            continue
        if n=='E450':
            pipe(c,centre,.071,.551)
        elif n=='Soul':
            pipe(c,centre-Y*(s*.411),.046,.926)
        elif n=='ZAZ':
            pipe(c,centre,.027)
        else:
            pipe(c,centre,.047 if n=='CRV' else .038)


def tail(c):
    n=c.name
    bumper(c,-1)
    p=Panel(c,'tail')
    if c.middle and n not in ('ZAZ','Maverick'):
        c.m.tube([c.screen_at(u,.901 if c.wagon else .111,False)+V((-.009,0,.01))
                  for u in seq(16,-.257,.257)],.0079,lamp,6)
        if n not in ('Octavia','Soul','Leaf'):
            p.line([(-.439,.731),(0,.71),(.439,.731)],.006 if n=='Golf' else .011,chrome,.02)
        if c.near:
            words={'Clio':'C L I O','Corolla':'COROLLA','E450':'E 450','Golf':'GOLF',
                   'CRV':'CR-V','Octavia':'OCTAVIA','Leaf':'LEAF','Soul':'SOUL'}
            c.m.sign(p(.561,.651,.024),words[n],.026,chrome,.153,-pi/2,True)
    plate(c,{'Clio':.479,'Maverick':.502,'ZAZ':.603,'E450':.621,
             'Corolla':.611,'Leaf':.622,'Octavia':.621}.get(n,.55))
    exhausts(c)


def pickup(c):
    # The opening is cut in the shoulder grid by shell.hull. Connect the
    # bed liner to that exact ring, including tapered sides of the tailgate.
    m=c.m
    xs=[x for x in c.ring if -2.382<=x<=-1.202]
    a,b=xs[0],xs[-1]
    well=.675
    m.box(((a+b)*.5,0,well-.035),(b-a+.014,1.523,.07),liner,.009)
    for side in (-1,1):
        upper=[c.top(x,c.belt*side) for x in xs]
        lip=[p+V((0,-side*.044,.017)) for p in upper]
        wall=[V((p.x,side*.693,well)) for p in upper]
        m.sheet([upper,lip,wall],liner,-Y*side,smooth=False)
        m.tube(lip,.026,rubber,c.steps(9,6,4))
        m.box((-c.a-.039,side*.63,.708),(.791,.263,.201),liner,.061)
        if c.middle:
            for x in (a+.102,b-.116):
                m.box((x,.676*side,.92),(.111,.041,.079),black,.009)
                m.torus((x,.65*side,.924),Y,.029,.006,metal,13,6)
    for x,k in ((a,1),(b,-1)):
        top=[c.top(x,v) for v in seq(c.steps(19,11,6),-c.belt,c.belt)]
        m.sheet([top,[V((x,p.y,well)) for p in top]],liner,X*k,smooth=False)
        m.tube(top,.021,black,c.steps(8,6,4))
    for j in range(-8,9):
        m.box(((a+b)*.5,j*.077,well+.006),(b-a-.046,.035,.019),trim,.006)
    if c.middle:
        for side in (-1,1):
            for x in (a+.081,b-.093):
                m.box((x,.672*side,.799),(.143,.047,.047),refl,.009)
            m.box((0,side*.866,.251),(2.014,.147,.093),liner,.029)
            for j in range(10):
                m.box(((j-4.5)*.191,side*.896,.305),(.136,.091,.017),trim,.004)
        for x in (-.365,.328):
            m.tube([c.screen_at(x,t,False)-X*.019 for t in seq(14,.046,.959)],.017,rubber,7)
        m.tube([c.screen_at(t,.907,False)-X*.016 for t in seq(16,-.357,.357)],.013,lamp,7)


def zaporozhets(c):
    m=c.m
    if c.middle:
        # Rear-mounted air-cooled engine. Two banks of deck louvres, then
        # the small lateral slots behind the rear wheel arch of the 968M.
        deck=Panel(c,'deck')
        for k in (-1,1):
            for i in range(11):
                x=.357+i*.027
                deck.line([(x,k*.058),(x+.006,k*.297),(x,k*.603)],.0078,cut,.007)
                deck.line([(x-.008,k*.058),(x-.004,k*.296),(x-.008,k*.605)],.0041,c.paint,.012)
            with m.local(scale=(1,k,1)):
                s=Panel(c,'side')
                for j in range(9):
                    u=-1.661+.033*j
                    s.line([(u,.51),(u+.024,.738)],.008,rubber,.006)
                    s.line([(u-.009,.514),(u+.017,.736)],.004,c.paint,.012)
                s.line([(-1.841,.892),(-1.352,.894),(-.122,.899),(.49,.899),(1.446,.897),(1.812,.899)],
                       .0071,chrome,.012)
                # Thin chrome vent window frames and stainless rain gutter.
                x=.458
                m.tube([c.glass_foot(x,1),c.crown(c.style.brow,.998)],.0105,metal,7)
                m.tube([c.crown(t,1)+Y*.014 for t in seq(19,c.style.rear,c.style.brow)],.0081,chrome,7)
        m.sign(c.face(-1,.337,.742,.018),'968 M',.036,chrome,.155,-pi/2,True)


def finish_body(c):
    n=c.name
    grille(c)
    bumper(c,1)
    tail(c)
    for k in (-1,1):
        medallion(c,k)
        with c.m.local(scale=(1,k,1)):
            headlights(c,k)
            taillights(c,k)
            if n not in ('ZAZ','Leaf'):
                tank(c,k)
            bonnet(c)
    if n=='Maverick':
        pickup(c)
    elif n=='ZAZ':
        zaporozhets(c)
    else:
        utility(c)
        spoiler(c)
    if c.middle and n not in ('Maverick','ZAZ'):
        for k in (-1,1):
            with c.m.local(scale=(1,k,1)):
                p=Panel(c,'side')
                # Form a real door crease distinct from the shut line.
                a=c.a-c.arch
                v=.223 if n in ('Leaf','Golf') else .307
                p.line([(-a,v+.113),(-.597*a,v+.013),(.586*a,v-.023),(a,v-.029)],
                       .011,brushed if n in ('Octavia','E450') else c.paint,.012)
                if n in ('Soul','CRV','Leaf'):
                    p.line([(-a,.096),(.0,.096),(a,.096)],.018,black,.013)
