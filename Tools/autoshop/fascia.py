"""Front air management, valances, exhausts, diffuser and badging."""
from coach import (X,Y,Z,V,TAU,pi,sin,cos,unit,seq,mix,smooth,clamp,loop,circle,
                   finish,paint,cut,piano,carbon,trim,steel,chrome,metal,rubber,
                   scarlet,ruby,lamp,indicator,pearl,refl,smoke,bronze,limette,bottle)
from panels import Panel,mesh,wire,vent,oval,satin,aluminium
from lamps import projector

gold=finish(0xf4bb3a,.246,.724)
blue=finish(0x297ccc,.333,.271)
enamel=finish(0x0b1023,.13,.184)
slate=finish(0x3a4147,.691,.427)
porcelain=finish(0xdddfe1,.298,.165)
blind=finish(0x121619,.563,.431,ao=.328)

def balance(points):
    return list(points)+[(-x,y) for x,y in points[::-1]]

def rings(m,p,size,axis):
    for i in (-1.5,-.5,.5,1.5):
        m.torus(p+Y*(i*size*1.536),axis,size,.0035,chrome,21,6)

def propeller(m,p,axis,r=.037):
    m.cylinder(p,r,.011,chrome,28,axis,.002)
    m.cylinder(p+axis*.006,r*.894,.003,enamel,28,axis)
    centre=p+axis*.008
    tangent=axis.cross(Y)
    for j in range(4):
        mat=pearl if j%2==0 else blue
        m.poly([centre]+[centre+Y*(r*.632*cos(a))+tangent*(r*.632*sin(a))
                       for a in seq(8,j*pi*.5,(j+1)*pi*.5)],mat,axis)
    m.torus(centre,axis,r*.621,.0017,chrome,20,4)

def star(m,p,k,r):
    m.torus(p,k*X,r,.0067 if r>.08 else .0031,chrome,32,7)
    for a in circle(3):
        with m.local(p,roll=a):
            peak=V((.017*k,0,-r*.059))
            tip=V((0,0,r*1.015))
            for side in (-1,1):
                foot=V((0,r*.169*side,-r*.104))
                m.poly([foot,tip,peak],chrome if side>0 else metal,X*k)
                m.poly([foot,peak,(0,0,-r*.253)],chrome,k*X)

def badge(c):
    m=c.m
    n=c.name
    if not c.middle:
        return
    nose=Panel(c,'nose')
    tail=Panel(c,'tail')
    hood=Panel(c,'hood')
    h=c.style.deck
    if n=='R8':
        rings(m,hood(.112,0,.009),.032,Z)
        rings(m,tail(0,h-.132,.019),.032,-X)
    elif n=='GTS':
        propeller(m,hood(.072,0,.011),Z,.039)
        propeller(m,tail(0,h-.139,.012),-X,.039)
    elif n=='SLS':
        star(m,nose(0,.486,.058),1,.115)
        star(m,tail(0,h-.117,.019),-1,.041)
    elif n in ('Cayman','Hybrid','Spider','GTO','Aventador','Veneno'):
        outline=[(.137,-.041),(.149,0),(.137,.041),(.083,.032),(.051,0),(.083,-.032)]
        if n in ('Spider','GTO'):
            outline=balance([(.032,.114),(.032,.046)])
            outline=[(y,x) for x,y in outline]
        deep=gold if n in ('Spider','GTO') else piano
        hood.patch(outline,deep,.009,.052,seam=(.0042,gold))
        if c.near:
            if n in ('Cayman','Hybrid'):
                for y in (-.019,.019):
                    for i in range(3):
                        m.box(hood(.09+i*.016,y,.013),(.006,.021,.004),scarlet if i%2 else bronze,pitch=.24)
                m.cylinder(hood(.11,0,.017),.014,.004,bronze,9)
            else:
                m.ellipse(hood(.103,0,.013),(.026,.011,.004),cut if n in ('Spider','GTO') else gold,9,5)
        if c.near:
            title={'Cayman':'P O R S C H E','Hybrid':'P O R S C H E','Spider':'458',
                   'GTO':'599','Aventador':'Lamborghini','Veneno':'Lamborghini'}[n]
            origin=tail(0,h-.124,.036 if c.sharp else .021)
            m.sign(origin,title,.034 if c.sharp else .032,chrome,.419,-pi/2,True)
    elif c.civil:
        for p,axis in [(nose(0,c.style.nose-.143,.036),X),(tail(0,h-.139,.026),-X)]:
            m.cylinder(p,.039,.014,piano,20,axis)
            m.torus(p+axis*.009,axis,.038,.0046,metal,24,6)
            m.tube([p+axis*.011+V((0,-.023,.021)),p+axis*.012-Z*.014,
                    p+axis*.011+V((0,.023,.021))],.0056,metal,6)
    if c.near and n not in ('Veneno','P1','Spider'):
        tag={'Cayman':'Cayman S','Hybrid':'918 Spyder','GTS':'M3 GTS','R8':'V10',
             'GTO':'GTO','SLS':'AMG','Aventador':'LP 700-4'}.get(n)
        if tag:
            y=0 if n in ('Cayman','Hybrid') else .52
            loc=tail(y,h-.211 if not y else h-.279,.03)
            m.sign(loc,tag,.033 if not y else .029,chrome,.238,-pi/2,True)

def front(c):
    m,n=c.m,c.name
    p=Panel(c,'nose')
    if n=='Cayman':
        main=balance([(.328,.379),(.411,.232),(.362,.21)])
        p.well(main,.118,vent,carbon)
        p.slats(main,2,mat=steel,r=.009)
    elif n=='GTS':
        main=balance([(.286,.399),(.486,.236),(.442,.21)])
        p.well(main,.091,mesh,piano)
        p.slats(main,1,h=.016,r=.009)
    elif n=='SLS':
        main=balance([(.386,.61),(.587,.599),(.633,.544),(.498,.356),(.419,.344)])
        p.well(main,.192,mesh,piano,metal,gap=.056)
        p.line([(-.583,.49),(.583,.49)],.019,steel,.031)
        if c.middle:
            p.line([(-.584,.495),(.584,.495)],.012,chrome,.048)
            p.patch(oval(0,.485,.156,.126,c.steps(34,18,10)),piano,.034)
        p.well(balance([(.382,.299),(.63,.212),(.583,.189)]),.063,vent,carbon)
    elif n=='R8':
        main=balance([(.346,.538),(.401,.471),(.374,.232),(.329,.191)])
        p.well(main,.081,mesh,piano,steel,gap=.049)
        p.slats(main,6,mat=trim,r=.0084)
        p.slats(main,5,True,piano,.015,.0057)
    elif n=='GTO':
        main=balance([(.582,.409),(.544,.284),(.457,.211)])
        p.well(main,.212,mesh,piano,metal)
        p.slats(main,3,mat=steel)
        p.slats(main,11,True,satin,r=.006)
    elif n in ('Aventador','Veneno'):
        main=balance([(.281,.296),(.361,.2),(.287,.156)])
        p.well(main,.032,mesh,carbon)
    elif n=='Spider':
        main=balance([(.281,.347),(.459,.445),(.901,.405),(.824,.231),(.568,.185)])
        p.well(main,.11,vent,carbon,gap=.038)
        if c.middle:
            m.cylinder(p(0,.277,.031),.039,.017,metal,14,X,.005)
    elif n=='Hybrid':
        p.well(balance([(.267,.281),(.372,.224),(.31,.193)]),.139,vent,carbon)
    elif n=='P1':
        p.well(balance([(.134,.376),(.444,.299),(.546,.202),(.27,.194)]),.315,vent,carbon)
    elif c.civil:
        t=c.style.nose
        g=[(.412,t-.061),(.374,t-.224),(.219,t-.249)]
        if n=='Hatch':
            g=[(.321,t-.057),(.446,t-.158),(.322,t-.226)]
        p.well(balance(g),.102,mesh,piano,chrome)
        p.slats(balance(g),3 if n!='Wagon' else 4,mat=satin,r=.0091)
        lower=balance([(.496,.424),(.612,.271),(.542,.239)])
        p.well(lower,.162,vent,trim)
        p.slats(lower,3,r=.0084)
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            if n=='Cayman':
                g=[(.436,.404),(.748,.444),(.934,.428),(.893,.245),(.526,.217)]
                p.well(g,.176,mesh,piano,gap=.088,depth=.023)
                p.slats(g,2,mat=trim,h=.017,r=.009)
                if c.middle:
                    projector(p,.767,.316,.061,.044,False,True,.028)
                    p.line([(.492,.388),(.765,.399),(.919,.415)],.014,steel,.019)
            elif n=='GTS':
                g=[(.037,.674),(.224,.71),(.418,.684),(.334,.517),(.103,.506),(.028,.546)]
                p.well(g,.25,cut,piano,steel,gap=.1)
                p.slats(g,7,True,piano,.021,.009)
                cheek=[(.543,.346),(.679,.441),(.942,.466),(.929,.286),(.793,.207),(.663,.219)]
                p.well(cheek,.169,mesh,carbon)
                if c.near:
                    p.line([(.556,.388),(.659,.477),(.845,.489),(.954,.541)],.0039,piano,.005)
            elif n=='SLS':
                cheek=[(.572,.328),(.728,.339),(.913,.303),(.949,.231),(.739,.201)]
                p.well(cheek,.087,mesh,carbon)
                if c.middle:
                    p.line([(.635,.298),(.751,.313),(.888,.292)],.0086,refl,.031)
            elif n=='R8':
                g=[(.467,.374),(.934,.392),(.949,.29),(.841,.213),(.53,.205)]
                p.well(g,.106,vent,piano,gap=.061)
                p.slats(g,3,mat=satin,h=.022,r=.0111)
            elif n=='GTO':
                g=[(.61,.376),(.797,.451),(.929,.451),(.896,.259),(.77,.211),(.655,.224)]
                p.well(g,.142,vent,piano,steel)
                p.slats(g,2,mat=trim,r=.012)
            elif n in ('Aventador','Veneno'):
                g=[(.31,.321),(.74,.409),(.962,.407),(.898,.263),(.687,.152),(.427,.165)]
                if n=='Veneno':
                    g=[(.211,.311),(.714,.396),(.954,.333),(.853,.179),(.494,.129)]
                p.well(g,.018,vent,carbon,gap=.1,depth=.031)
                p.line([(.382,.263),(.781,.335),(.903,.352)],.016,carbon,.041)
                if n=='Veneno':
                    p.line([(.368,.264),(.715,.323),(.869,.338)],.0056,scarlet,.055)
                if c.middle:
                    cheek=[(.891,.201),(.959,.34),(.991,.319),(.917,.181)]
                    p.patch(cheek,carbon,.022)
            elif n=='Spider':
                p.patch([(.257,.325),(.811,.318),(.881,.349),(.721,.251),(.347,.256)],
                        carbon,.033,rounded=.087,dome=.029)
                p.line([(.311,.322),(.787,.316),(.841,.339)],.011,satin,.049)
            elif n=='Hybrid':
                g=[(.389,.273),(.447,.317),(.897,.424),(.966,.378),(.88,.217),(.534,.172)]
                p.well(g,.159,mesh,carbon,gap=.08,depth=.021)
                p.slats(g,3,True,piano,.021,.007)
                p.line([(.518,.329),(.745,.377),(.892,.401)],.015,piano,.022)
            elif n=='P1':
                g=[(.479,.37),(.63,.414),(.919,.429),(.932,.248),(.742,.171),(.543,.203)]
                p.well(g,.329,mesh,carbon,gap=.11)
                if c.middle:
                    p.line([(.633,.345),(.803,.376),(.903,.354)],.0121,satin,.029)
            elif c.civil:
                p.well([(.681,.421),(.939,.458),(.916,.297),(.752,.29)],.18,vent,trim)
                if c.middle and n!='Hatch':
                    projector(p,.809,.362,.061,.042,False,True,.026)
            if c.near:
                # Washer flap, tow-eye cover and a return seam above each
                # corner. Position them clear of the main cooling opening.
                if not c.sharp and n not in ('Spider','SLS','P1','Hybrid'):
                    z=c.style.nose-.076
                    if n in ('Cayman','GTO'):
                        p.line([(.631,z),(.742,z+.006),(.737,z-.022),(.64,z-.026)],
                               .0023,rubber,.0037,True,.117)
                f=Panel(c,'side')
                x=c.a+c.arch+.023
                f.line([(x,.55),(x+.119,.582),(c.L,.582)],.0032,cut,.004)
                if c.sharp:
                    f.patch([(x+.032,.016),(x+.052,.33),(c.L-.046,.503),(c.L-.063,.061)],
                            carbon,.011,.032)
    if c.near and (c.civil or n in ('Cayman','GTS','GTO')):
        p.line(oval(-.252,.459 if not c.civil else .478,.028,.021,16),.0024,cut,.004,True)

def lip(c,k):
    m=c.m
    racing=not c.civil and c.name!='Cayman'
    u=c.steps(48,24,14,10)
    rows=[]
    for t in seq(u,-1,1):
        a=abs(t)
        high=smooth((a-.458)/.481)
        reach=(.112 if k>0 else .125) if racing else .072
        rise=.018+high*.033
        if c.sharp:
            reach+=.061*high+.022*cos(t*pi*2)
            rise+=.041*(1.-smooth(abs(a-.611)/.203))
        if k<0:
            reach+=.026
        p=c.face(k,c.width(k*c.L)*t,c.ground)
        rows.append([p+V((k*x,y*t,z)) for x,y,z in
                     ((-.122,-.021,.082),(-.011,.004,rise+.028),
                      (reach-.029,.053,rise),(reach,.083,.005),
                      (reach-.006,.079,-.023),(-.224,-.011,-.012))])
    for side in (-1,1):
        # Curl back towards the wheel opening.
        for t in seq(c.steps(12,7,4,2))[1:]:
            x=mix(c.L,c.a+c.arch+.011,t)
            p=c.side(k*x,0,side)
            fall=(1.-t)**2
            rise=.032+.014*fall
            strip=[p+V((k*a,b*side,z)) for a,b,z in
                   ((-.055,-.127,.105),(.014,-.013,rise+.032),
                    (.028,.028+.029*fall,rise),(.036,.049+.034*fall,.005),
                    (.031,.047+.032*fall,-.023),(-.047,-.162,-.012))]
            if side>0:
                rows.append(strip)
            else:
                rows.insert(0,strip)
    mat=carbon if racing else trim
    def coat(i,j):
        if j<2 and (not racing or c.name in ('GTS','GTO','Spider','R8')):
            return c.paint
        return mat
    def normal(i,j):
        if j==4:
            return -Z
        side=rows[i][1].y
        sign=1 if side>0 else -1
        along=smooth((abs(side)-c.W*.679)/(.226*c.W))
        return X*k*(1.-along)+Y*sign*along+Z*(.811 if j<3 else -.012)
    m.sheet(rows,coat,normal,smooth=False)
    for index in (0,-1):
        m.poly(rows[index],mat,-X*k)
    if c.middle and c.name=='Veneno':
        m.tube([r[3] for r in rows],.0072,scarlet,6)
    if c.near:
        m.tube([r[2] for r in rows],.0045,piano,5)

def plate(c,h):
    m=c.m
    p=Panel(c,'tail')
    w=.262
    pos=p(0,h,.036)
    c.m.socket('Plate',c.face(-1,0,h,.054))
    if c.lod==3:
        return
    g=balance([(.417,h+.113),(.456,h-.078),(.399,h-.096)])
    p.patch(g,trim if not c.sharp else carbon,.013,.151,dome=.012)
    m.box(pos+X*.021,(.049,.523,.149),piano,.017)
    m.box(pos-X*.007,(.008,.491,.117),porcelain,.006)
    if c.middle:
        m.box(pos+V((-.013,-.223,0)),(.004,.036,.11),enamel,.002)
        for side in (-1,1):
            m.cylinder(pos+V((-.012,.193*side,.023)),.0056,.004,steel,8,X)
            m.box(pos+V((0,side*.129,.076)),(.029,.061,.011),refl,.004)
        m.box(pos+V((.009,0,.086)),(.053,.342,.025),piano,.006)
    if c.near:
        m.cylinder(pos+V((-.019,0,.083)),.008,.009,mirror_blue,9,X)
        m.sign(pos+V((-.016,-.223,-.026)),'RW',.013,pearl,.026,-pi/2)
        for a in circle(8):
            m.cylinder(pos+V((-.016,-.223+.011*cos(a),.018+.011*sin(a))),.00193,.002,gold,6,X)
        for i in range(7):
            m.box(pos+V((-.006,-.074+i*.013,-.065)),(.004,.007,.003),metal)

mirror_blue=finish(0x4b6e8e,.111,.432)

def pipe(c,centre,r,oval=1.,axis=-X,points=None,hot=False):
    # The dark taper continues inside a rolled stainless edge.
    m=c.m
    p=V(centre)
    n=points or c.steps(32,16,9,7)
    axis=unit(axis)
    phase=pi/n if points else 0.
    for profile,coat in [
        ([(-.138,r*.814),(-.089,r),(-.012,r),(0,r*.956)],steel if not hot else bronze),
        ([(0,r*.956),(.002,r*.909),(-.004,r*.808)],chrome if not hot else metal),
        ([(-.004,r*.808),(-.073,r*.708),(-.094,r*.261)],blind)]:
        m.lathe(p,axis,profile,coat,n,oval=oval,smooth=not points,radial=Y,phase=phase)
    m.lathe(p,axis,[(-.023,r*.764),(-.021,r*.752)],cut,n,True,oval,radial=Y,phase=phase)
    if c.near:
        m.lathe(p,axis,[(-.022,r*1.003),(-.017,r*1.003)],metal,n,
                oval=oval,smooth=not points,radial=Y,phase=phase)

def outlets(c):
    n=c.name
    m=c.m
    p=lambda y,z: c.face(-1,y,z,.113)
    if n=='P1':
        pos=c.face(-1,0,.594,.082)
        pipe(c,pos,.144,.597,points=6,hot=True)
        for k in (-1,1):
            m.socket('ExhaustR' if k==1 else 'ExhaustL',pos+Y*k*.059)
        return
    if n=='Aventador':
        pos=c.face(-1,0,.272,.114)
        pipe(c,pos,.193,.461,points=6)
        if c.middle:
            for y in (-.102,-.034,.034,.102):
                pipe(c,pos+V((.008,y,0)),.036)
        for k in (-1,1):
            m.socket('ExhaustR' if k==1 else 'ExhaustL',pos+Y*k*.062)
        return
    if n=='Spider':
        pipe(c,p(0,.314),.058)
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            if n=='Hybrid':
                pos=c.top(-1.116,.248)+Z*.202
                axis=unit(V((-.591,0,.807)))
                pipe(c,pos,.085,1.,axis,hot=True)
                m.lathe(pos,axis,[(-.186,.137),(-.056,.12),(-.041,.088)],carbon,
                        c.steps(31,17,9),radial=Y)
            elif n=='Veneno':
                pos=p(.166,.296)
                for q in (-1,1):
                    pipe(c,pos+Y*.068*q,.065,points=6,hot=True)
            elif n=='Spider':
                pos=p(.126,.314)
                pipe(c,pos,.062)
            elif n=='GTO':
                pos=p(.557,.284)
                for q in (-1,1):
                    pipe(c,pos+Y*.062*q,.055)
            elif n=='GTS':
                pos=p(.342,.273)
                for q in (-1,1):
                    pipe(c,pos+Y*.058*q,.051)
            elif n=='Cayman':
                pos=p(.058,.249)
                pipe(c,pos,.055)
            elif n=='R8':
                pos=p(.61,.288)
                pipe(c,pos,.079)
            elif n=='SLS':
                pos=p(.631,.311)
                for q in (-1,1):
                    pipe(c,pos+Y*.068*q,.063,.791,points=8)
            else:
                pos=p(.57,.282)
                if k<0 or n=='Wagon':
                    pipe(c,pos,.046,.809)
            m.socket('ExhaustR' if k==1 else 'ExhaustL',pos)

def rear(c):
    m=c.m
    p=Panel(c,'tail')
    d=c.style.deck
    n=c.name
    if n=='P1':
        p.well(balance([(.681,.82),(.936,.763),(.819,.419),(.612,.359)]),
               .159,mesh,carbon,gap=.038,h=.006,depth=.011)
    elif n=='Veneno':
        p.well(balance([(.491,.731),(.96,.731),(.912,.289),(.531,.196)]),.027,
               vent,carbon,gap=.049,depth=.017)
    elif n=='Aventador':
        p.well(balance([(.342,.601),(.947,.566),(.836,.356),(.633,.313)]),.023,
               mesh,piano,gap=.046,depth=.015)
    elif n in ('GTO','Spider'):
        p.well(balance([(.39,d-.223),(.91,d-.34),(.813,d-.471),(.46,d-.449)]),
               .12,vent,carbon,gap=.059)
    elif n=='Hybrid':
        p.well(balance([(.56,.521),(.96,.543),(.856,.351),(.543,.339)]),.13,
               mesh,carbon,gap=.062)
    elif n in ('R8','SLS'):
        for k in (-1,1):
            with m.local(scale=(1,k,1)):
                g=[(.462,.593),(.919,.61),(.966,.476),(.912,.393),(.507,.391)]
                if n=='SLS':
                    g=[(.547,.514),(.916,.54),(.914,.41),(.576,.386)]
                p.well(g,.097,vent,carbon)
                p.slats(g,3 if n=='R8' else 1,mat=satin,h=.021,r=.0112)
    low=.223 if c.civil else c.ground+.006
    y=.348 if n=='GTS' else .373
    if n=='P1':
        y=.281
    elif n=='Hybrid':
        y=.253
    elif n=='Hatch':
        y=.334
    outline=balance([(.328,y),(.577,y-.053),(.81,y+.012),(.974,y-.038),(.919,low+.028),(.824,low)])
    if c.sharp or n in ('Spider','GTO','SLS','R8'):
        outline=balance([(.721,.395),(.952,.346),(.913,low+.043),(.744,low)])
    # The upper border dips around the exhausts. Loft vertical strips
    # between two curves to keep even the pinched middle free of foldovers.
    controls=outline[:len(outline)//2]
    peaks=controls[:-2]
    points=p.path([(0,peaks[0][1]),*peaks])
    rows=[]
    for point in points:
        u=point.x/peaks[-1][0]
        toe=mix(low,controls[-2][1],smooth((u-.831)/.169))
        far=mix(point.x,controls[-2][0],smooth((u-.937)/.063))
        rows.append([p(mix(far,point.x,t),mix(toe,point.y,t),.019)
                     for t in seq(c.steps(8,4,3,2))])
    rows=[[V((v.x,-v.y,v.z)) for v in row] for row in rows[:0:-1]]+rows
    m.sheet(rows,carbon if not c.civil else trim,-X)
    if c.middle:
        m.tube([r[-1] for r in rows],.006,rubber,6)
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            if n=='Cayman':
                p.well([(.543,.538),(.936,.542),(.832,.414),(.634,.429)],
                       .218,vent,piano)
                t=.377
            elif n=='GTS' or c.civil:
                t=.417 if not c.civil else .441
            else:
                t=.367
            strip=[(.719,t-.004),(.809,t),(.906,t+.027)]
            p.line(strip,.016,piano,.026)
            p.line(strip,.0107,ruby,.036)
            if c.middle:
                flank=Panel(c,'side')
                x=-c.a-c.arch-.017
                flank.line([(-c.L,.611),(x-.127,.611),(x,.576)],.0039,cut,.004)
                if c.sharp or n in ('R8','P1','Hybrid'):
                    flank.well([(-c.L+.039,.17),(-c.L+.075,.438),(x-.023,.531),(x-.054,.221)],
                               .07,mesh,carbon)
            if c.near:
                for u in (.417,.709):
                    p.line(oval(u,.426 if n=='Cayman' else .567,.014,.011,12),.0023,piano,.006,True)
            if not c.civil and c.lod<3:
                # Vertical strakes are real airfoils. They taper forwards
                # under the car rather than ending at the painted fascia.
                fins={'Cayman':[.233,.371,.549],'GTS':[.126,.483,.617],
                      'SLS':[.113,.302,.434],'R8':[.127,.263,.429],
                      'Veneno':[.061,.302,.416,.557,.714,.812],
                      'Aventador':[.227,.381,.527,.697],
                      'P1':[.092,.196,.326,.47,.636]}.get(n,[.233,.354,.45,.716])
                for i,u in enumerate(fins):
                    x=c.face(-1,u,.264,.067).x
                    up=.612 if n=='Veneno' and u>.341 else .294 if c.sharp else .249
                    if n=='Spider' and u<.257:
                        up=.23
                    z=c.ground-.029
                    pts=[(x+.431,z+.002),(x+.046,z-.002),(x-.045,z+.034),
                         (x-.039,up-.058),(x+.047,up),(x+.411,up-.026)]
                    m.sheet([[(a,u+b,h) for a,h in pts] for b in (-.008,.008)],
                            carbon,ring=True,cap=True,smooth=False)
                    if c.near:
                        m.tube([(a,u,h) for a,h in pts[1:5]],.0084,scarlet if n=='Veneno' else steel,5)
    if c.near:
        p.line([(-.974,d-.292),(-.724,d-.288),(-.507,d-.306)],.0033,cut,.005)
        p.line([(.974,d-.292),(.724,d-.288),(.507,d-.306)],.0033,cut,.005)
    plate(c,{'Cayman':.478,'SLS':.509,'R8':.506,'Veneno':.484,'Spider':.499,
             'GTO':.512,'Aventador':.497,'Hybrid':.449,'P1':.381}.get(n,.577))
    outlets(c)

def fascia(c):
    front(c)
    rear(c)
    for k in (-1,1):
        lip(c,k)
    badge(c)
