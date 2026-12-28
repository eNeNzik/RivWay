"""Model-specific LED signatures with separate running and brake circuits."""
from coach import (V,X,Y,Z,pi,sin,cos,seq,mix,clamp,smooth,circle,bezier,loop,finish,
                   ice,lamp,lens,pearl,chrome,refl,mirror,metal,steel,piano,cut,
                   scarlet,ruby,smoke,rubber,indicator,violet,carbon)
from panels import Panel,oval,shroud,satin

clear=finish(0xa2c0d8,.131,.625,.047)
iridium=finish(0x425b75,.127,.669,.014)
bulb=finish(0xfcf4d5,.159,.296,.613)
oxblood=finish(0x550916,.197,.317)
orange=finish(0xe15e12,.223,.193,.178)

def projector(p,x,y,rx,ry,halo=False,fog=False,z=.013):
    c=p.c
    if not fog and not hasattr(p,'emitter'):
        # Refer to the first actual projection lens on the glass, not a
        # generic bumper position. Ignore the coarse LOD anti-z-fight bias.
        p.emitter=p(x,y,z+.023-p.lift)
    if not c.middle:
        p.patch(oval(x,y,rx,ry,8),ice,z+.004,cuts=1)
        return
    n=40 if c.near else 12
    def rim(t):
        return oval(x,y,rx*t,ry*t,n)
    p.patch(rim(1),satin,z,cuts=1,bands=1,seam=(.0062,cut) if c.near else None)
    p.patch(rim(.946),iridium,z+.002,cuts=1,bands=1,dome=.0017)
    p.line(rim(.878),.0061 if halo else .0047,ice if halo or fog else chrome,z+.006,True,cuts=1)
    p.patch(rim(.654),clear,z+.007,cuts=1,bands=2,dome=.0064)
    p.patch(rim(.526),ice if not halo else refl,z+.012,cuts=1,bands=2,dome=.0046)
    if c.near:
        # Faceted reflector segments backed by a recessed anodised ring.
        # Each wedge has its own normal, visible through the curved lens.
        for j in range(20):
            a=j*pi*.1
            def edge(k,s,h):
                return p(x+cos(k)*rx*s,y+sin(k)*ry*s,z+h)
            inner=[edge(a+t,.699,.0066) for t in (.023,.13,.289)]
            outer=[edge(a+t,.831,.0097) for t in (.023,.13,.289)]
            p.m.sheet([inner,outer],lambda i,k:iridium if k else chrome,p.axis,smooth=False)
        if not halo:
            p.line(rim(.576),.0032,smoke,z+.011,True,cuts=1)
        if not fog:
            p.patch(rim(.31),violet,z+.017,cuts=1,bands=1,dome=.0031)
            p.line(rim(.433)[7:16],.0033,pearl,z+.018,cuts=1)
        p.patch(rim(.956),lens,z+.013,cuts=1,bands=3,dome=.0121)

def housing(p,outline,rounded=.1,red=False,pivot=None):
    c=p.c
    edge=scarlet if red else steel
    p.patch(outline,oxblood if red else shroud,.011,rounded,dome=.0023,pivot=pivot)
    if c.middle:
        p.line(outline,.0092,rubber,.007,True,rounded)
        if c.near:
            p.line(outline,.0042,edge,.014,True,rounded)
            p.patch(outline,lens,.022,rounded,dome=.0231,pivot=pivot)

def strip(p,points,r=.008,z=.02,mat=ice):
    if not p.c.near:
        p.line(points,r,mat,z)
        return
    line=p.path(points)
    for radius,lift,coat in ((r+.0034,z-.0046,chrome if mat==ice else oxblood),(r,z,mat)):
        centres=p.ring(line,lift)
        first=(centres[0]-centres[1]).normalized()
        last=(centres[-1]-centres[-2]).normalized()
        arc=[centres[0]+first*(a*radius) for a in (.94,.62)]
        arc+=centres+[centres[-1]+last*(a*radius) for a in (.62,.94)]
        widths=[.33,.794]+[1.]*len(centres)+[.794,.33]
        p.m.tube(arc,[r0*radius for r0 in widths],coat,12)

def bulbs(p,a,b,n,r=.006,z=.022,mat=ice):
    if not p.c.near:
        return
    for t in seq(n-1):
        pos=p(*V(a).lerp(V(b),t),z)
        p.m.cylinder(pos,r,.007,mat,8,p.axis)
        p.m.cylinder(pos-p.axis*.003,r*1.39,.0045,steel,8,p.axis)

def return_light(c,k,u,h,span,reach):
    # Continue one lens across the seam between the end and the wing.
    # A common x/y/z section prevents isolated side pieces or open corners.
    m=c.m
    steps=c.steps(9,6,4)
    rows=[]
    bright=[]
    dark=[]
    for i in range(-steps,steps+1):
        t=i/steps
        inward=max(t,0.)
        x=k*(c.L-inward*reach)
        v=mix(u,1.,min(t+1.,1.))
        ceiling=c.height(x,v)
        y=mix(h,min(ceiling-.061,h+.023),inward)
        half=min(span,ceiling-y-.009)*(.986-.696*inward**3)
        def pt(delta,out):
            z=y+delta*half
            if i<0:
                base=c.face(k,v*c.width(x),z)
            else:
                base=c.side(x,(z-c.ground)/(ceiling-c.ground))
            a=pi*.5*smooth((t+.597)/1.019)
            return base+V((k*cos(a),sin(a),0.))*(out+(0,.003,.009,.017)[c.lod])
        rows.append([pt(q,d) for q,d in [(-1,.002),(-.87,.013),(-.439,.016),
                                         (.478,.018),(.897,.014),(1,.002)]])
        bright.append(pt(.278,.023))
        dark.append(pt(-.228,.021))
    m.sheet(rows,lambda i,j: piano if j in (0,4) else ruby if k<0 else shroud,
            Y+X*k,smooth=True)
    m.tube(bright,.0087,lamp if k<0 else ice,c.steps(7,5,4))
    if c.near:
        m.tube(dark[1:-3],.0054,refl if k<0 else indicator,5)

def headlamp(c,side):
    n=c.name
    hood=Panel(c,'hood')
    face=Panel(c,'nose')
    p=hood
    if n=='Cayman':
        shell=[(.059,.627),(.086,.559),(.219,.552),(.373,.617),(.476,.741),
               (.453,.819),(.314,.887),(.132,.869),(.061,.774)]
        housing(p,shell,.394)
        projector(p,.297,.736,.095,.093)
        projector(p,.154,.671,.062,.061)
        strip(p,bezier((.112,.798),(.192,.853),(.349,.826),(.39,.79),c.steps(13,7,3)),.0072)
        bulbs(p,(.145,.819),(.264,.849),7,.0041,mat=refl)
        strip(p,[(.093,.71),(.13,.78)],.0059,mat=clear)
        strip(face,[(.554,.394),(.821,.404),(.92,.426)],.0118,.031)
    elif n=='Hybrid':
        shell=[(.111,.618),(.172,.559),(.335,.6),(.607,.764),(.521,.877),
               (.423,.916),(.226,.894),(.107,.793)]
        housing(p,shell,.297)
        projector(p,.312,.761,.108,.099)
        for u,v in [(.183,.694),(.208,.857),(.407,.694),(.426,.845)]:
            strip(p,[(u-.013,v-.013),(u+.044,v+.002)],.0141)
        if c.near:
            p.line([(.167,.631),(.233,.612),(.46,.713)],.0059,satin,.018)
        strip(face,[(.546,.331),(.723,.358),(.887,.399)],.0112,.031)
    elif n in ('Spider','GTO'):
        if n=='Spider':
            shell=[(.082,.598),(.189,.552),(.366,.68),(.506,.724),(.804,.754),(.837,.813),
                   (.446,.875),(.194,.861),(.084,.782)]
            housing(p,shell,.142,pivot=(.396,.764))
            projector(p,.227,.723,.102,.097)
            strip(p,[(.329,.749),(.401,.753),(.787,.784)],.0114)
            bulbs(p,(.361,.791),(.779,.798),9,.011)
            if c.near:
                for x in seq(7,.354,.693):
                    p.line([(x,.778),(x+.051,.834)],.0069,steel,.015)
            p.line([(.091,.665),(.126,.755)],.0087,refl,.019)
        else:
            shell=[(.061,.614),(.101,.534),(.247,.565),(.496,.713),(.578,.836),
                   (.456,.897),(.253,.884),(.123,.807)]
            housing(p,shell,.324)
            projector(p,.318,.764,.108,.084)
            projector(p,.166,.677,.071,.067)
            strip(p,[(.131,.606),(.244,.619),(.414,.725)],.0064,mat=clear)
            bulbs(p,(.217,.815),(.431,.858),7,.0084)
            if c.near:
                p.line([(.423,.739),(.492,.801)],.0119,indicator,.02)
    elif n in ('Aventador','Veneno'):
        if n=='Veneno':
            shell=[(.028,.41),(.071,.394),(.304,.57),(.766,.698),(.873,.926),(.324,.866),(.169,.624)]
            housing(p,shell,.049,pivot=(.338,.715))
            strip(p,[(.062,.439),(.258,.626),(.509,.725),(.816,.879)],.0131)
            strip(p,[(.267,.624),(.374,.801),(.67,.852)],.0114)
            projector(p,.481,.768,.063,.054,True)
            bulbs(p,(.531,.748),(.73,.853),7,.0056)
            if c.near:
                p.line([(.413,.627),(.674,.712),(.774,.861)],.0052,satin,.016)
        else:
            shell=[(.052,.394),(.098,.395),(.497,.62),(.553,.902),(.292,.842),(.187,.572)]
            housing(p,shell,.041,pivot=(.347,.659))
            projector(p,.406,.762,.082,.078)
            strip(p,[(.114,.468),(.294,.626),(.471,.673)],.0101)
            strip(p,[(.294,.626),(.314,.766),(.432,.833)],.0117)
            bulbs(p,(.314,.578),(.467,.674),6,.006)
            if c.near:
                p.line([(.498,.707),(.518,.842)],.0065,indicator,.017)
    elif n=='P1':
        shell=[(.092,.411),(.167,.416),(.37,.526),(.535,.685),(.521,.845),
               (.434,.912),(.22,.834),(.166,.762),(.221,.644)]
        housing(p,shell,.187,pivot=(.313,.64))
        curve=bezier((.122,.439),(.234,.471),(.47,.575),(.485,.777),c.steps(23,9,5))
        curve.extend(bezier((.485,.777),(.492,.857),(.333,.829),(.218,.797),c.steps(14,7,3))[1:])
        strip(p,curve,.0123)
        projector(p,.334,.723,.088,.081,True)
        bulbs(p,(.235,.779),(.413,.822),7,.0073)
    else:
        p=face
        if n=='GTS':
            shell=[(.413,.706),(.714,.724),(.961,.689),(.902,.566),
                   (.727,.516),(.526,.531),(.452,.554)]
            housing(p,shell,.233)
            for u,h,r in [(.581,.614,.065),(.763,.627,.071)]:
                projector(p,u,h,r/.754,r,True)
            strip(p,[(.471,.689),(.741,.708),(.919,.687)],.0061)
            strip(p,[(.848,.588),(.897,.662)],.0114,mat=indicator)
        elif n=='SLS':
            shell=[(.666,.469),(.703,.618),(.879,.669),(.96,.633),
                   (.944,.405),(.851,.348),(.774,.36)]
            housing(p,shell,.119)
            projector(p,.827,.521,.099,.077)
            strip(p,[(.91,.607),(.901,.419),(.832,.393),(.789,.416)],.0114)
            bulbs(p,(.746,.481),(.786,.396),4,.009)
            if c.middle:
                p.patch([(.714,.581),(.734,.656),(.891,.655),(.911,.579)],shroud,.019)
                p.line([(.752,.627),(.873,.633)],.0091,ice,.024)
                bulbs(p,(.767,.61),(.853,.611),5,.0067,.022)
        elif n=='R8':
            shell=[(.431,.537),(.924,.578),(.959,.529),(.873,.417),
                   (.582,.408),(.504,.431)]
            housing(p,shell,.073)
            projector(p,.784,.495,.075,.05)
            strip(p,[(.496,.521),(.895,.552),(.915,.519),(.859,.439),(.578,.429),(.531,.457)],.0092)
            bulbs(p,(.558,.477),(.685,.483),5,.0081)
        else:
            h=c.style.nose-.151
            roof=.12 if n=='Wagon' else .095
            shell=[(.422,h+.013),(.496,h+.078),(.941,h+roof),(.913,h-.052),
                   (.752,h-.121),(.53,h-.089)]
            housing(p,shell,.217 if n=='Hatch' else .09)
            projector(p,.639,h,.087,.067)
            projector(p,.814,h+.021,.076,.061)
            strip(p,[(.532,h-.059),(.755,h-.096),(.894,h-.038)],.0078)
            bulbs(p,(.881,h-.013),(.906,h+.078),4,.0097,mat=indicator)
            if n=='Hatch':
                projector(face,.786,.334,.062,.046,False,True,.027)
    if c.middle:
        # Amber reflector and lamp surround wrap onto the return.
        start=c.L-min(c.L-c.a-c.arch-.037,.291 if p==hood else .343)
        sidepanel=Panel(c,'side')
        t=.776 if p==hood else .514
        if p==face:
            h=c.style.nose-(.121 if n=='SLS' else .096 if n=='GTS' else .093 if n=='R8' else .142)
            return_light(c,1,.868,h,.062 if n=='R8' else .079,.291 if c.civil else .234)
        sidepanel.patch(oval(start+.086,t-.031,.072,.035,16,-.017),rubber,.003,bands=1,cuts=1)
        sidepanel.patch(oval(start+.086,t-.031,.063,.025,16,-.014),orange,.005,
                        dome=.0027,bands=2,cuts=1)
        if c.near:
            for j in range(-3,4):
                u=start+.086+j*.014
                v=t-.031-j*.0031
                sidepanel.line([(u-.002,v-.014),(u+.002,v+.014)],.0014,indicator,.007,cuts=1)
    c.m.socket('HeadR' if side>0 else 'HeadL',p.emitter)

def round_tail(p,u,h,r,ring=True):
    c=p.c
    def dot(scale):
        return oval(u,h,r*scale/p.w,r*scale,c.steps(34,20,12,8))
    p.patch(dot(1.07),piano,.013,cuts=1)
    p.patch(dot(.981),ruby,.019,cuts=1,dome=.008)
    p.line(dot(.744),r*.183,lamp,.037,True,cuts=1)
    if c.middle:
        p.line(dot(.977),.0064,scarlet,.032,True,cuts=1)
        p.patch(dot(.495),oxblood,.031,cuts=1,dome=.0065)
        p.patch(dot(.296),refl if ring else orange,.04,cuts=1,dome=.0051)
    if c.near:
        p.line(dot(.421),.0038,chrome,.041,True,cuts=1)
        p.patch(dot(.993),lens,.037,cuts=1,dome=.016,bands=4)
        for a in circle(17):
            x,y=u+r*.744*cos(a)/p.w,h+r*.744*sin(a)
            c.m.cylinder(p(x,y,.051),.0062,.0052,lamp,7,-X)

def taillamp(c,side):
    p=Panel(c,'tail')
    n=c.name
    d=c.style.deck
    h=d-.122
    if n in ('Spider','GTO'):
        h=d-.103
        u=.753 if n=='Spider' else .756
        round_tail(p,u,h,.103 if n=='Spider' else .107)
        if c.near:
            bulbs(p,(u-.084,h-.144),(u+.11,h-.125),7,.0062,.038,refl)
    elif n in ('Aventador','Veneno'):
        h=d-.126
        shell=[(.302,h+.031),(.357,h+.077),(.963,h+.033),(.904,h-.073),(.412,h-.061)]
        housing(p,shell,.05,True)
        count=3 if n=='Aventador' else 4
        for i in range(count):
            du=.531/count
            u=.376+i*du
            v=h+.009-i*.007
            strip(p,[(u,v+.038),(u+du*.42,v),(u+du*.963,v)],.0107,.032,lamp)
            strip(p,[(u,v-.038),(u+du*.42,v)],.0102,.032,lamp)
        if c.near:
            p.line([(.455,h-.069),(.848,h-.08)],.0054,clear,.035)
    elif n=='P1':
        h=d-.163
        arch=bezier((.213,h+.062),(.74,h+.153),(1.061,h+.079),(.841,h-.171),c.steps(22,12,6))
        strip(p,arch,.021,.034,piano)
        strip(p,arch,.013,.051,lamp)
        strip(p,[(.841,h-.171),(.699,h-.201),(.542,h-.147)],.013,.045,lamp)
        if c.near:
            bulbs(p,(.482,h-.024),(.827,h-.01),10,.0063,.034,clear)
    elif n=='R8':
        shell=[(.377,h+.04),(.942,h+.064),(.914,h-.062),(.478,h-.06)]
        housing(p,shell,.127,True)
        p.line([(.433,h+.028),(.899,h+.045),(.867,h-.043),(.498,h-.042)],.0111,lamp,.027,True,.172)
        if c.middle:
            p.line([(.523,h-.014),(.822,h-.001)],.0096,refl,.024)
    elif n=='SLS':
        h=d-.134
        shell=[(.35,h+.047),(.897,h+.087),(.977,h+.035),(.857,h-.081),(.507,h-.076)]
        housing(p,shell,.226,True)
        for y in (-.041,.004,.035):
            strip(p,[(.453,h+y*.744),(.624,h+y),(.893,h+y+.023)],.0096,.024,lamp if y else refl)
    elif n in ('Cayman','Hybrid'):
        h=d-(.114 if n=='Cayman' else .142)
        shell=[(.334,h+.043),(.839,h+.08),(.96,h+.047),(.957,h-.027),
               (.806,h-.082),(.461,h-.07)]
        housing(p,shell,.16,True)
        strip(p,[(.412,h+.026),(.883,h+.054),(.899,h+.007),(.826,h-.039),(.493,h-.042)],.013,.024,lamp)
        if n=='Hybrid':
            strip(p,[(.499,h-.009),(.67,h-.007),(.818,h+.011)],.0087,.028,lamp)
        else:
            p.line([(.452,h+.003),(.783,h+.016)],.0131,clear,.021)
            bulbs(p,(.509,h-.036),(.802,h-.031),10,.0064,.031,lamp)
    else:
        h=d-.148
        height=.184 if n=='Wagon' else .154 if n=='Hatch' else .116
        if n=='Wagon':
            shell=[(.637,h+.124),(.944,h+.074),(.936,h-height),(.704,h-height),(.639,h-.11)]
        else:
            shell=[(.339,h+.068),(.658,h+.095),(.953,h+.083),(.93,h-height),
                   (.637,h-height),(.514,h-.043),(.38,h-.036)]
        housing(p,shell,.084,True)
        if n=='GTS':
            for j in (-.03,.002,.035):
                strip(p,[(.415,h+j+.021),(.653,h+j+.031),(.67,h+j-.06),(.889,h+j-.036)],.0094,.028,lamp)
            p.line([(.718,h+.039),(.897,h+.051)],.013,clear,.027)
        elif n=='Wagon':
            for v in (-.122,-.031,.06):
                strip(p,[(.692,h+v),(.891,h+v-.011)],.021,.031,refl if v==-.031 else lamp)
        else:
            strip(p,[(.413,h+.046),(.836,h+.056),(.881,h-.057),(.666,h-.087)],.017,.03,lamp)
            p.line([(.653,h-.013),(.822,h-.018)],.015,clear,.027)
        if c.near:
            bulbs(p,(.811,h-.081),(.916,h-.087),5,.0068,.03,orange)
    if n not in ('Spider','GTO','P1') and c.lod<3:
        return_light(c,-1,.848 if n=='SLS' else .889,h,.063,.281 if c.long else .197)
    c.m.socket('TailR' if side>0 else 'TailL',c.face(-1,.761*p.w,h,.062))

def lighting(c):
    m=c.m
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            headlamp(c,k)
            taillamp(c,k)
    p=Panel(c,'tail')
    if c.middle:
        if c.long and not c.civil:
            m.tube([c.screen_at(u,.061,False)+Z*.006 for u in seq(14,-.327,.327)],.0075,lamp,6)
        elif c.civil:
            m.tube([c.screen_at(u,.924,False)+Z*.006 for u in seq(14,-.266,.266)],.0081,lamp,6)
        else:
            p.line([(-.286,c.style.deck-.038),(.286,c.style.deck-.038)],.0093,piano,.011)
            p.line([(-.262,c.style.deck-.038),(.262,c.style.deck-.038)],.0057,lamp,.019)
