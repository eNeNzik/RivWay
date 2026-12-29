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
    if not c.middle:
        return
    m,n=c.m,c.name
    nose,tail,hood=Panel(c,'nose'),Panel(c,'tail'),Panel(c,'hood')
    d=c.style.deck
    if n in ('RS5','RS6'):
        rings(m,nose(0,.507,.056),.043,X)
        rings(m,tail(0,d-.176,.041),.034,-X)
    elif n in ('M4','M5'):
        propeller(m,hood(.084,0,.011),Z,.042)
        propeller(m,tail(0,d-.129,.022),-X,.04)
    elif n in ('GT3','Panamera','F8','F812','Revuelto','STO'):
        shield=[(.158,-.041),(.169,0),(.158,.041),(.107,.032),(.079,0),(.107,-.032)]
        if n in ('F8','F812'):
            shield=[(.178,-.023),(.178,.023),(.098,.023),(.098,-.023)]
        hood.patch(shield,piano if c.sharp else gold,.009,.166,seam=(.0027,gold))
        if c.near:
            if n in ('GT3','Panamera'):
                for y in (-.018,.018):
                    for i in range(4):
                        m.box(hood(.113+i*.013,y,.014),(.007,.021,.004),scarlet if i%2 else bronze,pitch=.24)
                m.cylinder(hood(.141,0,.017),.012,.004,bronze,9)
            else:
                m.ellipse(hood(.125,0,.013),(.026,.011,.004),gold if c.sharp else cut,9,5)
    elif n in ('Challenger','Charger'):
        for i in range(2):
            nose.line([(.294+.046*i,c.style.nose-.181),(.244+.046*i,c.style.nose-.117)],.012,scarlet,.053)
    elif n in ('M750','Senna'):
        hood.line([(.127,-.045),(.154,.022),(.148,.055),(.122,.049)],.007,chrome,.017)
    elif n in ('Stingray','ZR1'):
        for k in (-1,1):
            with m.local(scale=(1,k,1)):
                flag=[(.083,.003),(.179,.075),(.162,.118),(.132,.08)]
                hood.patch(flag,scarlet if k>0 else piano,.013,.04,seam=(.003,chrome))
                if k<0 and c.near:
                    for j in range(4):
                        hood.line([(.117+.009*j,.035+.009*j),(.121+.009*j,.041+.009*j)],.003,pearl,.019)
    elif n in ('Divo','Chiron','Huayra','Utopia'):
        bug=n in ('Divo','Chiron')
        center=nose(0,.466,.062) if bug else hood(.158,0,.013)
        m.ellipse(center,(.009,.056,.031) if bug else (.029,.054,.005),
                  scarlet if bug else chrome,24,8)
        if bug and c.near:
            m.sign(center+X*.011,'BUGATTI',.015,pearl,.081,pi/2,True)
    else:
        for p,axis in [(nose(0,c.style.nose-.143,.036),X),(tail(0,d-.139,.026),-X)]:
            m.cylinder(p,.039,.014,piano,20,axis)
            m.torus(p+axis*.009,axis,.038,.0046,metal,24,6)
            m.tube([p+axis*.011+V((0,-.023,.021)),p+axis*.012-Z*.014,
                    p+axis*.011+V((0,.023,.021))],.0056,metal,6)
    if c.near and not c.civil:
        title={'GT3':'P O R S C H E','Panamera':'P O R S C H E','F8':'Ferrari','F812':'Ferrari',
               'Challenger':'D O D G E','Charger':'D O D G E','Revuelto':'Lamborghini','STO':'Lamborghini',
               'Utopia':'P A G A N I','Huayra':'P A G A N I','M750':'McLaren','Senna':'McLaren',
               'Divo':'B U G A T T I','Chiron':'B U G A T T I','ZR1':'CORVETTE','Stingray':'CORVETTE'}
        if n in title:
            height=d-(.17 if n in ('Charger','Challenger') else .183 if n in ('GT3','Panamera','Divo') else .105)
            m.sign(tail(0,height,.051),title[n],.032,chrome,.407,-pi/2,True)
        if n in ('RS6','RS5','M4','M5'):
            marker=tail(.64,d-.314,.031)
            for j,color in enumerate([blue,enamel,scarlet] if n[0]=='M' else [scarlet]):
                m.box(marker+V((0,-.067+j*.012,0)),(.004,.013,.032),color,.001,roll=.222)
            m.sign(marker,n,.035,chrome,.092,-pi/2,True)

def front(c):
    n,m=c.name,c.m
    p=Panel(c,'nose')
    h=c.style.nose
    # An intake is a recessed mesh with a rolled lip that follows the
    # moving crown of the bumper. Add horizontal or vertical vanes only
    # to the deep parts of the profile.
    def port(path,r=.105,bars=0,vertical=False,bead=None,depth=.024,inside=vent):
        p.well(path,r,inside,carbon,bead,h=.009,depth=depth)
        if bars:
            p.slats(path,bars,vertical,satin if vertical else trim,h=.017,r=.0057)
    if n in ('Challenger','Charger'):
        shape=balance([(.866,h-.04),(.932,h-.076),(.901,h-.245),(.819,h-.273)])
        port(shape,.157,0,bead=satin,depth=.028)
        port(balance([(.465,.493),(.619,.267),(.571,.232)]),.099,5)
        if c.near:
            for u in (-.35,-.178,.178,.35):
                p.line([(u,.471),(u*1.19,.261)],.008,piano,.024)
    elif n in ('RS5','RS6'):
        # Hexagonal perimeter and a recessed crossbar for the four rings.
        shape=balance([(.424,h-.09),(.61,.545),(.488,.217)])
        port(shape,.064,0,bead=steel,depth=.034,inside=mesh)
        p.line([(-.503,.338),(.503,.338)],.026,piano,.03)
        if c.near:
            p.line([(-.488,.307),(.488,.307)],.0063,satin,.036)
            p.line([(.201,.477),(.334,.477)],.011,scarlet,.051)
    elif n in ('Chiron','Divo'):
        # Horseshoe has a rounded top and flatter, inward tapering sides.
        horseshoe=[(.259*cos(t),.421+.16*sin(t)) for t in seq(23,pi,0)]
        horseshoe.extend([(.239,.273),(.2,.195),(-.2,.195),(-.239,.273)])
        port(horseshoe,.098,10,True,aluminium,.041,wire)
        if c.middle:
            p.line(horseshoe,.009,chrome if n=='Chiron' else blue,.047,True,.138)
    elif n in ('M4','M5'):
        if n=='M5':
            port(balance([(.427,.421),(.481,.253),(.406,.222)]),.066,4)
    elif n=='GT3':
        port(balance([(.715,.438),(.878,.412),(.962,.171)]),.132,0)
        port(balance([(.472,.364),(.57,.331),(.612,.214)]),.194,0,inside=mesh)
    elif n=='Panamera':
        port(balance([(.398,.448),(.527,.271),(.396,.208)]),.179,5)
    elif n in ('M750','Senna','Stingray','ZR1','Revuelto','STO','F8','F812'):
        high={'F8':.387,'Stingray':.428,'ZR1':.435,'M750':.339,'Senna':.293,
              'F812':.458,'STO':.348,'Revuelto':.309}[n]
        half={'F8':.482,'F812':.701,'STO':.261,'Revuelto':.184,'Stingray':.375}.get(n,.455)
        port(balance([(half,high),(half+.118,.226),(half+.014,.194)]),.083,
             6 if n=='F812' else 0,n=='F812',inside=mesh)
        if c.middle and n=='F812':
            for i in range(-8,9):
                p.line([(i*.075,.224),(i*.068,.432)],.0056,steel,.027)
    elif n in ('Utopia','Huayra'):
        port(balance([(.301,.398),(.462,.236),(.284,.191)]),.196,6,True,satin)
    else:
        port(balance([(.361,h-.061),(.419,h-.122),(.361,h-.235)]),.219,3,False,chrome)
        port(balance([(.442,.447),(.559,.293),(.507,.257)]),.102,4)
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            if n in ('M4','M5'):
                tall=n=='M4'
                path=([(.018,.609),(.071,.706),(.333,.684),(.369,.602),(.341,.262),(.231,.214),(.048,.237)]
                      if tall else [(.017,.651),(.053,.728),(.387,.703),(.445,.61),(.386,.492),(.099,.477),(.024,.527)])
                port(path,.163,8,True,chrome if not tall else steel,.036,mesh)
                if tall:
                    p.slats(path,8,False,piano,.031,.0087)
                if c.near:
                    for i in range(3):
                        p.line([(.184+.022*i,.57),(.192+.022*i,.613)],.0086,(blue,enamel,scarlet)[i],.045)
                path=[(.49,.472),(.838,.537),(.932,.316),(.732,.223),(.443,.257)]
                port(path,.068,3)
                p.line([(.457,.25),(.837,.287),(.901,.415)],.027,carbon,.042)
            elif n in ('RS5','RS6'):
                path=[(.694,.546),(.942,.469),(.915,.228),(.538,.213),(.585,.288)]
                port(path,.08,3)
                p.line([(.641,.554),(.891,.461),(.816,.286),(.561,.275)],.029,piano,.043)
            elif n in ('Challenger','Charger'):
                path=[(.614,.49),(.887,.464),(.932,.281),(.717,.238)]
                port(path,.189,3)
                if n=='Charger':
                    projector(p,.808,.361,.066,.049,False,True,.035)
            elif n=='GT3':
                p.line([(.588,.425),(.724,.426),(.844,.414)],.012,trim,.031)
                p.line([(.602,.427),(.751,.425)],.006,refl,.045)
                p.line([(.608,.376),(.683,.366),(.847,.372),(.914,.211)],.016,carbon,.04)
            elif n=='Panamera':
                path=[(.394,.473),(.824,.49),(.946,.339),(.858,.212),(.575,.234)]
                port(path,.164,4)
                p.line([(.541,.443),(.801,.449)],.008,aluminium,.042)
            elif n in ('Divo','Chiron'):
                path=[(.315,.442),(.877,.467),(.928,.231),(.792,.207),(.35,.242)]
                port(path,.101,3,bead=blue if n=='Divo' else piano,inside=mesh)
                if n=='Divo': p.line([(.443,.263),(.711,.29),(.875,.412)],.022,blue,.045)
                else:
                    for z in (.287,.363,.424):
                        p.line([(.339,z),(.889,z+.011)],.011,piano,.036)
            elif n in ('Utopia','Huayra'):
                path=[(.308,.429),(.67,.477),(.923,.404),(.868,.245),(.513,.211)]
                port(path,.183,4,True)
                p.line([(.321,.473),(.546,.258),(.829,.216)],.016,c.paint,.049)
                if c.near:
                    for u in (.514,.739):
                        m.cylinder(p(u,.304,.054),.011,.134,steel,10,X+Z*.754)
            elif c.sharp:
                path=[(.209,.257),(.477,.413),(.959,.361),(.897,.186),(.521,.177)]
                port(path,.035,3,True,inside=wire)
                p.line([(.298,.182),(.591,.316),(.917,.381)],.024,carbon,.047)
                p.line([(.598,.315),(.863,.19)],.019,carbon,.042)
                if n=='STO': p.line([(.437,.205),(.912,.212),(.927,.28)],.012,scarlet,.049)
            elif n in ('F8','F812','Stingray','ZR1','Senna','M750'):
                path={'Stingray':[(.39,.411),(.922,.479),(.865,.203),(.679,.198)],
                      'F812':[(.704,.418),(.929,.463),(.911,.254),(.802,.231)],
                      'Senna':[(.413,.302),(.691,.47),(.931,.42),(.884,.209),(.657,.189)]}.get(n,
                    [(.442,.382),(.85,h-.061),(.963,.259),(.661,.207)])
                port(path,.058,0,inside=mesh)
                p.line([(.486,.209),(.794,.234),(.894,.361)],.019,carbon,.044)
                if n in ('Senna','ZR1','M750'):
                    for j in range(2):
                        p.line([(.584,.221+j*.067),(.906,.273+j*.072)],.011,carbon,.05)
            else:
                port([(.657,.463),(.846,.488),(.903,.309),(.694,.281)],.162,3)
                projector(p,.787,.376,.061,.041,False,True,.029)
            if c.near:
                # Parking transducers and screw rings lie on the bumper.
                for u,z in ((.923,h-.288),(.524,.191)):
                    if z<=c.ground+.01: continue
                    m.cylinder(p(u,z,.015),.013,.011,satin,16,X)
                    m.cylinder(p(u,z,.021),.009,.004,piano,16,X)

def lip(c,k):
    m=c.m
    racing=not c.civil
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
        if c.name=='GT3':
            reach=.084 if k>0 else .103
            rise=.019+.009*high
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
        if j<2 and (not racing or c.name in ('M4','M5','F812','F8','RS5','RS6','Charger','Challenger')):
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
    if c.middle and c.name=='STO':
        m.tube([r[3] for r in rows],.012,finish(0xf47817,.28,.18),6)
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

# Outlet centres, in metres. Keep socket transforms independent of tessellation.
def outlets(c):
    n,m=c.name,c.m
    pair={
        'Challenger':(.687,.274),'Charger':(.692,.288),'M4':(.392,.27),'M5':(.599,.273),
        'RS5':(.654,.301),'RS6':(.704,.292),'Panamera':(.632,.306),'GT3':(.076,.266),
        'Stingray':(.721,.279),'ZR1':(.129,.275),'F812':(.685,.294),'F8':(.635,.519),
        'Huayra':(.056,.702),'Utopia':(.054,.673),'Chiron':(.689,.337),'Divo':(.126,.257),
        'Revuelto':(.094,.697),'STO':(.319,.529),'M750':(.095,.642),'Senna':(.084,.699)}
    y,z=pair.get(n,(.526,.256))
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            pos=c.face(-1,y,z,.102)
            if n in ('Huayra','Utopia'):
                for dz in (-.056,.056):
                    pipe(c,pos+Z*dz,.054,hot=True)
                if c.middle and k==1:
                    m.torus(pos-Y*y+X*.023,-X,.142,.008,metal,36,6)
            elif n in ('Challenger','Charger'):
                pipe(c,pos,.128,.487,points=8)
                for offset in (-.047,.047):
                    pipe(c,pos+Y*offset+X*.025,.045)
            elif n=='Chiron':
                for j in (-1,1):
                    pipe(c,pos+Z*(j*.081),.071,hot=True)
            elif n in ('RS5','RS6'):
                pipe(c,pos,.134,.584)
                if c.middle:
                    for offset in (-.052,.052):
                        pipe(c,pos+Y*offset+X*.021,.049)
            elif n in ('Revuelto','M750','Senna'):
                pipe(c,pos,.096 if n=='Revuelto' else .085,1.,points=6 if n=='Revuelto' else 8,hot=True)
            elif n in ('F8','STO','GT3'):
                pipe(c,pos,.074 if n=='GT3' else .087,hot=True)
            elif n in ('ZR1','Divo','Stingray','M4','M5','Panamera','F812'):
                for j in (-1,1):
                    pipe(c,pos+Y*(.063*j),.057,.914 if n=='F812' else 1.,
                         points=8 if n=='Divo' else None,hot=n in ('ZR1','Divo','F812'))
            elif k<0:
                pipe(c,pos,.046,.821)
            m.socket('ExhaustR' if k>0 else 'ExhaustL',pos)

def rear(c):
    if c.name=='GT3':
        from gt3 import rear as gt3_rear
        return gt3_rear(c)
    p=Panel(c,'tail')
    n,m,d=c.name,c.m,c.style.deck
    high=n in ('Revuelto','STO','M750','Senna','Huayra','Utopia','F8')
    motorsport=n in ('Chiron','Divo','GT3','ZR1','Stingray','F8','F812')
    # Vent plenums behind the exhaust tips and the rear brake outlets.
    if high:
        pagani=n in ('Huayra','Utopia')
        belt=balance([(.39,d-.028),(.886,d-.069),(.944,.581),(.816,.415),(.283,.452)])
        p.well(belt,.161 if pagani else .054,mesh,carbon,h=.008,depth=.017)
        if pagani:
            p.well(oval(0,d-.174,.222,.175,c.steps(46,22,14,9)),0.,vent,piano,satin,h=.022,depth=.026)
        if n=='Revuelto':
            p.well(balance([(.172,.806),(.241,.706),(.138,.591)]),.058,vent,steel,h=.024,depth=.023)
    elif n in ('Chiron','Divo'):
        p.well(balance([(.828,d-.136),(.931,d-.188),(.887,.338),(.14,.332)]),
               .166 if n=='Chiron' else .052,mesh,carbon,satin)
        if n=='Chiron':
            for sign in (-1,1):
                with m.local(scale=(1,sign,1)):
                    p.well(oval(.778,.351,.126,.191,32),0.,vent,carbon,h=.027,depth=.019)
            p.line([(-.923,d-.105),(0,d-.097),(.923,d-.105)],.018,piano,.022)
    top=.38 if high or motorsport else .373 if not c.civil else .316
    # A strip section follows the tuck under the bumper. A centre fan
    # folds over itself near the raised corners of this concave opening.
    rows=[]
    for u in seq(c.steps(56,32,18,10),-.957,.957):
        t=abs(u)
        edge=top-.043+.071*smooth((t-.392)/.443)-.061*smooth((t-.82)/.137)
        base=c.ground-.007+.024*smooth((t-.521)/.445)
        rows.append([p(u,mix(base,edge,q),.014+.011*sin(q*pi)) for q in seq(c.steps(8,6,3,2))])
    m.sheet(rows,trim if c.civil else carbon,-X)
    if c.middle:
        m.tube([row[-1] for row in rows],.0085,piano,c.steps(8,5,4))
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            if high or motorsport:
                inner=.512 if n!='GT3' else .533
                lower=.33 if high else .37
                upper=d-.254 if n not in ('GT3','STO') else d-.208
                if n not in ('Utopia','Chiron','Divo'):
                    release=[(inner,upper-.027),(.917,upper+.024),(.881,lower),(.636,lower+.032)]
                    p.well(release,.081,vent,carbon,h=.014,depth=.012)
                    if n in ('ZR1','Stingray','F812','GT3'):
                        p.slats(release,3,False,trim,.025,.005)
                if c.middle:
                    start=.429 if n not in ('M750','Senna','STO','Revuelto') else .309
                    p.line([(.71,start),(.886,start+.016)],.0095,ruby,.041)
                    p.line([(.747,start),(.869,start+.011)],.004,refl,.047)
            else:
                y=top+.084
                blade=[(.565,y-.01),(.898,y+.019),(.921,y-.016),(.649,y-.044)]
                p.well(blade,.184,ruby,piano,h=.012,depth=.009)
                if c.middle:
                    p.line([(.644,y-.018),(.875,y+.004)],.008,scarlet,.027)
                if n in ('M5','M4','RS6','RS5'):
                    g=[(.837,.562),(.955,.617),(.943,.378),(.856,.406)]
                    p.well(g,.071,vent,carbon)
                    p.slats(g,4,False,satin,.018,.0046)
            if c.middle and not c.civil:
                fins={'GT3':(.208,.31,.411,.572,.756),'M4':(.097,.251,.553,.702),
                      'Divo':(.259,.432,.641,.796),'Chiron':(.056,.476,.586,.732),
                      'ZR1':(.264,.446,.612),'Revuelto':(.104,.337,.506,.729),
                      'STO':(.098,.318,.518,.693),'Stingray':(.14,.337,.508),
                      'Senna':(.064,.188,.334,.476,.615,.767)}.get(n,(.105,.281,.453))
                for u in fins:
                    x=c.face(-1,u,.264,.062).x
                    up=.428 if high and u>.402 else .314 if motorsport else .244
                    z=c.ground-.026
                    pts=[(x+.431,z+.002),(x+.046,z-.002),(x-.039,z+.034),
                         (x-.037,up-.058),(x+.047,up),(x+.411,up-.026)]
                    m.sheet([[(a,u+b,h) for a,h in pts] for b in (-.008,.008)],
                            carbon,ring=True,cap=True,smooth=False)
                    if c.near:
                        m.tube([(a,u,h) for a,h in pts[1:5]],.0062,satin,5)
            if c.near:
                p.line([(.974,d-.307),(.813,d-.294),(.506,d-.321)],.0031,cut,.006)
                for u in (.499,.886):
                    m.cylinder(p(u,top+.132,.036),.012,.006,piano,12,-X)
    plate(c,.413 if high else .481 if motorsport else .552 if n!='RS6' else .621)
    outlets(c)

def fascia(c):
    front(c)
    rear(c)
    for k in (-1,1):
        lip(c,k)
    badge(c)
