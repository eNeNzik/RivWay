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
        rings(m,tail(0,d-.104,.041),.034,-X)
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
               'Utopia':'P A G A N I','Huayra':'P A G A N I','ZR1':'CORVETTE','Stingray':'CORVETTE'}
        if n in title:
            height=d-(.17 if n in ('Charger','Challenger') else .183 if n in ('GT3','Panamera','Divo') else .105)
            height={'Utopia':.488,'Huayra':.546,'Revuelto':.545,'STO':.676}.get(n,height)
            m.sign(tail(0,height,.051),title[n],.032,chrome,.407,-pi/2,True)
        if n in ('RS6','RS5','M4','M5'):
            marker=tail(.64 if n[0]=='M' else -.56,d-.314,.031)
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
    if n=='Challenger':
        port(balance([(.846,.828),(.943,.786),(.944,.648),(.857,.596)]),
             .164,0,bead=satin,depth=.021)
        port(balance([(.664,.433),(.632,.301),(.557,.245)]),.173,1)
    elif n=='Charger':
        port(balance([(.477,.754),(.512,.616),(.395,.579)]),.102)
        port(balance([(.514,.492),(.59,.296),(.537,.236)]),.107,0,inside=mesh)
        p.well(balance([(.29,.585),(.362,.531)]),.16,cut,c.paint,h=.006,depth=.017)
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
    elif n=='M750':
        port(balance([(.289,.271),(.423,.181),(.37,.163)]),.112,0,inside=mesh)
    elif n in ('Senna','Stingray','ZR1','Revuelto','STO','F8','F812'):
        high={'F8':.387,'Stingray':.428,'ZR1':.435,'Senna':.293,
              'F812':.458,'STO':.348,'Revuelto':.309}[n]
        half={'F8':.482,'F812':.701,'STO':.261,'Revuelto':.184,'Stingray':.375}.get(n,.455)
        port(balance([(half,high),(half+.118,.226),(half+.014,.194)]),.083,
             6 if n=='F812' else 0,n=='F812',inside=mesh)
        if c.middle and n=='F812':
            for i in range(-8,9):
                p.line([(i*.075,.224),(i*.068,.432)],.0056,steel,.027)
    elif n=='Utopia':
        port(balance([(.195,.383),(.28,.227),(.155,.189)]),.23,5,True,satin)
    elif n=='Huayra':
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
            elif n=='Challenger':
                port([(.739,.431),(.868,.429),(.853,.263),(.696,.25)],.193)
            elif n=='Charger':
                port([(.634,.487),(.891,.504),(.904,.292),(.722,.255)],.12,4)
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
            elif n=='Utopia':
                from utopia import intake
                intake(p)
            elif n=='Huayra':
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
            elif n=='M750':
                # The lower scoop is separated from the lamp cavity by a
                # bridge of paint and edged by a thin, swept carbon blade.
                port([(.435,.227),(.638,.326),(.807,.303),
                      (.948,.213),(.797,.196),(.553,.185)],.18,0,inside=mesh)
                p.line([(.448,.206),(.772,.21),(.946,.243)],.009,carbon,.038)
                p.well([(.431,.478),(.889,.496),(.822,.371),(.708,.373)],
                       .214,cut,piano,h=.008,depth=.012)
                p.line([(.498,.459),(.723,.461),(.872,.486)],.007,steel,.029)
            elif n in ('F8','F812','Stingray','ZR1','Senna'):
                path={'Stingray':[(.39,.411),(.922,.479),(.865,.203),(.679,.198)],
                      'F812':[(.704,.418),(.929,.463),(.911,.254),(.802,.231)],
                      'Senna':[(.413,.302),(.691,.47),(.931,.42),(.884,.209),(.657,.189)]}.get(n,
                    [(.442,.382),(.85,h-.061),(.963,.259),(.661,.207)])
                port(path,.058,0,inside=mesh)
                p.line([(.486,.209),(.794,.234),(.894,.361)],.019,carbon,.044)
                if n in ('Senna','ZR1'):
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

# Air dam and diffuser return heights, flat fraction of the front and
# rear edges, rocker projection and rear ramp height (dimensions in mm).
LOWER={
    'GT3':       (11,24,.49,.38, 6,21),
    'Panamera':  (13,21,.33,.30,-9,13),
    'M4':        (18,23,.51,.46, 3,25),
    'M5':        (13,25,.43,.37,-4,15),
    'RS5':       (16,22,.47,.49, 1,19),
    'RS6':       (15,29,.52,.43,-2,23),
    'Challenger':( 8,20,.63,.48,-6,12),
    'Charger':   (12,25,.54,.45,-5,16),
    'Stingray':  (13,23,.51,.51, 2,37),
    'ZR1':       (22,30,.62,.54,10,46),
    'F812':      (17,29,.45,.39, 1,32),
    'F8':        (18,33,.46,.42, 4,53),
    'Chiron':    (15,30,.31,.34,-1,27),
    'Divo':      (24,36,.43,.41, 7,44),
    'M750':      (21,31,.36,.41, 4,42),
    'Senna':     (28,36,.59,.50,11,72),
    'Utopia':    (14,25,.35,.34,-3,29),
    'Huayra':    (19,31,.41,.37, 3,38),
    'STO':       (31,34,.61,.49,10,67),
    'Revuelto':  (26,37,.57,.50, 8,59),
}


def lip(c,k):
    # Sweep a rolled cross-section continuously from the centre to the
    # arch. Match the longitudinal centre datum to the existing undertray.
    front=k>0
    profile=LOWER[c.name]
    rise=profile[0 if front else 1]*.001
    span=profile[2 if front else 3]
    reach=.112 if front else .151
    if c.sharp:
        # The STO stripe now follows the rolled skin. Include the old
        # raised piping in the tip dimension of the two near meshes.
        reach+=.033 if c.name=='STO' and c.middle else .022
    elif c.name=='GT3':
        reach=.084 if front else .103
    n=c.steps(26,16,10,7)
    path=[]
    for t in seq(n):
        p=c.face(k,c.width(k*c.L)*t,c.ground)
        turn=smooth((t-span)/(1-span))
        path.append((p,V((k*reach*(1-.78*turn),.046*t,0)),rise*turn))
    for t in seq(c.steps(13,9,6,4))[1:]:
        x=mix(c.L,c.a+c.arch+.009,t)
        p=c.side(k*x,0)
        fade=smooth(t)
        path.append((p,V((k*reach*.22*(1-t)**2,.046-.039*fade,0)),rise*(1-.56*fade)))
    # Fair all three rails through the corner in plan. Keep this operation
    # local so it does not pull in the middle of the splitter at lower LODs.
    for _ in range(c.steps(10,5,3,2)):
        path=[path[0]]+[tuple((a+2*b+d)*.25 for a,b,d in zip(prev,mid,nxt))
                          for prev,mid,nxt in zip(path,path[1:],path[2:])]+[path[-1]]
    half=[]
    for p,offset,h in path:
        edge=p+offset+h*Z
        axis=offset.normalized()
        section=[p-axis*.026+Z*(.048+h), p+offset*.36+Z*(.024+h),
                 edge-axis*.009+Z*.009,edge-axis*.002+Z*.005,
                 edge-Z*.002,edge-axis*.002-Z*.010,edge-axis*.012-Z*.015,
                 p-axis*.042-Z*.014]
        if not c.middle:
            section=[section[j] for j in (0,1,2,4,6,7)]
        half.append(section)
    rows=[[V((v.x,-v.y,v.z)) for v in row] for row in half[:0:-1]]+half
    # Keep the shelf below the diffuser dark, including under police paint.
    painted=front and c.name in ('M4','M5','F812','F8','RS5','RS6','Charger','Challenger','Panamera')
    orange=finish(0xf47817,.28,.18)
    def coat(i,j):
        if c.name=='STO' and c.middle and j in (3,4):
            return orange
        return c.paint if painted and j<2 else carbon
    c.m.sheet(rows if front else rows[::-1],coat,cap=True)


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
        'ZR1':(.129,.275),'F812':(.685,.294),'F8':(.635,.519),
        'Huayra':(.056,.702),'Utopia':(.054,.673),'Chiron':(.689,.337),'Divo':(.126,.257),
        'Revuelto':(.094,.697),'STO':(.319,.529)}
    y,z=pair.get(n,(.526,.256))
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            pos=c.face(-1,y,z,.102)
            if n in ('Huayra','Utopia'):
                for dz in (-.056,.056):
                    pipe(c,pos+Z*dz,.054,hot=True)
                if c.middle and k==1:
                    m.torus(pos-Y*y+X*.023,-X,.142,.008,metal,36,6)
            elif n=='Charger':
                pipe(c,pos,.076)
            elif n=='Challenger':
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
            elif n=='Revuelto':
                pipe(c,pos,.096,1.,points=6,hot=True)
            elif n in ('F8','STO','GT3'):
                pipe(c,pos,.074 if n=='GT3' else .087,hot=True)
            elif n=='F812':
                from italy_design import rectangular_outlet
                rectangular_outlet(c,pos)
            elif n in ('ZR1','Divo','M4','M5','Panamera'):
                for j in (-1,1):
                    pipe(c,pos+Y*(.063*j),.057,
                         points=8 if n=='Divo' else None,hot=n in ('ZR1','Divo'))
            elif k<0:
                pipe(c,pos,.046,.821)
            m.socket('ExhaustR' if k>0 else 'ExhaustL',pos)

def fascia(c):
    front(c)
    from coach import DESIGNS
    DESIGNS[c.name].rear(c)
    for k in (-1,1):
        lip(c,k)
    badge(c)
