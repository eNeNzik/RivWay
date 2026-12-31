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

def swept_headlamp(p,inner,h):
    """Carry the projector bowl, seal and cover around the front corner together."""
    c=p.c
    # Wing length, fall at the shoulder, tip height, tip thickness (mm).
    reach,drop,rise,tip=[v*.001 for v in {
        'RS5':(173,53,43,21),'RS6':(213,49,58,29),
        'M4':(155,74,36,17),'M5':(184,67,39,22),
        'Charger':(115,63,29,33)}[c.name]]
    rows,cover,guide=[],[],[]
    steps=14 if c.near else 7
    def station(u,d,top,bottom,angle,skew=0.):
        # Project horizontal sections. Following the hood seam vertically
        # here would transfer the sharp change in height at u=1 to the DRL.
        x=c.L-d
        normal=X*cos(angle)+Y*sin(angle)
        def point(q,lift):
            z=h+mix(bottom,top,q)
            if d:
                base=c.side(x,(z-c.ground)/(c.height(x,1.)-c.ground))
            else:
                base=c.face(1,p.w*(u+skew*(1.-q)),z)
            return base+normal*(lift+p.lift)
        heights=(0.,.09,.32,.64,.91,1.)
        # Ease the lens crown down to the gasket on both short edges.
        dome=smooth((u-inner)/.063)*(1.-smooth(d/reach))
        rows.append([point(q,.004+.009*dome*sin(pi*q)**.4) for q in heights])
        if c.near:
            cover.append([point(q,.009+.035*dome*sin(pi*q)**.6) for q in heights])
        if u>=.94:
            guide.append(point(.37,.012+.01*dome))
    for t in seq(steps)[:-1]:
        u=mix(inner,.903,t)
        trim=.009*(1.-smooth(t*steps))
        station(u,0.,.04+.053*(1.-(1.-t)**1.7)-trim,
                -.064+.025*t**3+trim,0.,.053*(1.-t)**3)
    for t in seq(steps)[:-1]:
        station(.903+.097*t,0.,.093-drop*smooth(t),mix(-.039,-.044,smooth(t)),
                .83*smooth(t))
    for t in seq(steps):
        station(1.,reach*t,mix(.093-drop,rise,smooth(t)),
                mix(-.044,rise-tip,smooth(t)),.83+(.5*pi-.83)*smooth(t))
    c.m.sheet(rows,shroud,X+Y)
    if c.near:
        c.m.sheet(cover,lens,X+Y)
    rim=[r[-1] for r in rows]+list(reversed([r[0] for r in rows]))
    loop(c.m,rim,.0068,rubber,8 if c.near else 5)
    if c.near:
        c.m.tube([row[-1] for row in cover],.0032,steel,7)
    c.m.tube(guide[1:-2],.0055,indicator,8 if c.near else 5)

def return_light(c,k,u,h,span,reach):
    # Continue one lens across the seam between the end and the wing.
    # A common x/y/z section prevents isolated side pieces or open corners.
    m=c.m
    steps=c.steps(9,6,4)
    if c.pressed:
        # Length, upsweep, half-height and relative height of the light
        # guide, separately for the head and tail ends.
        reach,rise,span,guide={
            'Clio':   ((.419,.142,.058,.35),(.346,.044,.059,.291)),
            'Leaf':   ((.626,.173,.07,-.23),(.614,.157,.081,.19)),
            'Golf':   ((.343,.08,.053,-.23),(.393,.052,.079,.37)),
            'Soul':   ((.394,.081,.039,.44),(.363,.117,.049,-.14)),
            'CRV':    ((.412,.098,.068,.11),(.373,.131,.068,.16)),
            'Corolla':((.521,.117,.051,.38),(.57,.103,.056,.277)),
            'Octavia':((.352,.07,.048,-.38),(.484,.088,.064,.019)),
            'E450':   ((.486,.096,.07,.28),(.392,.091,.059,.317)),
        }[c.name][k<0]
        steps=c.steps(17,9,5)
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
        if c.section:
            # Keep the return inside the rounded shoulder. The centre of
            # the guide follows the crown instead of crossing the outer skin.
            y=min(h+.018*inward,ceiling-.028)
            half=min(span,ceiling-y-.006)*(.98-.62*inward**3)
        if c.pressed:
            # Rails on the hatch and saloon are cut to different lengths
            # on each wing. The final millimetres taper into the swage.
            taper=smooth((inward-.38)/.62)
            fall=.784 if c.name in ('Clio','Leaf','Corolla','E450') else .535
            half=span*(1.-fall*taper)
            low=c.arcs(x)
            y=clamp(h+rise*inward**1.63,low+half+.009,ceiling-half-.008)
            half=max(.008,min(half,y-low-.006,ceiling-y-.005))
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
        bright.append(pt(guide if c.pressed else .278,.023))
        dark.append(pt((-.483 if guide>0 else .437) if c.pressed else -.228,.021))
    m.sheet(rows,lambda i,j: piano if j in (0,4) else ruby if k<0 else shroud,
            Y+X*k,smooth=True)
    if c.pressed:
        # The guide sits inside a slightly domed outer lens.
        if c.near:
            m.sheet([[a,bs+Y*.003,d+Y*.006,e+Y*.007,f+Y*.004,g]
                     for a,bs,d,e,f,g in rows],lens,Y+X*k)
        m.tube(bright,[mix(.012,.004,smooth((i/steps-1.436)/.564))
                       for i in range(len(bright))],lamp if k<0 else ice,c.steps(8,6,4))
    else:
        m.tube(bright,.0087,lamp if k<0 else ice,c.steps(7,5,4))
    if c.near:
        m.tube(dark[1:-3],.0054,refl if k<0 else indicator,5)

def headlamp(c,side):
    # All optical parts are in local panel coordinates. Keep the same
    # physical lens centre at distance even when its reflector is omitted.
    n=c.name
    hood,face=Panel(c,'hood'),Panel(c,'nose')
    h=c.style.nose-.136
    p=face
    if n=='Challenger':
        h=.713
        for u in (.595,.804):
            housing(p,oval(u,h,.112,.102,36),0.)
            projector(p,u,h,.098,.087,True,z=.026)
            if c.near:
                p.line(oval(u,h,.082,.076,32),.003,ice,.039,True,cuts=1)
                bulbs(p,(u-.042,h-.047),(u+.042,h-.047),7,.004,.036,indicator)
    elif n in ('M4','M5','Charger','RS6','RS5'):
        # Twin laser notches, segmented Audi blades or a wrapped DRL.
        inner={'M4':.391,'M5':.452,'RS5':.54,'RS6':.553,'Charger':.457}[n]
        skew=.047 if n in ('M4','RS6') else .033
        if c.middle:
            swept_headlamp(p,inner,h)
        else:
            housing(p,[(inner,h+.04),(.702,h+.078),(.95,h+.094),(.937,h-.031),
                       (.829,h-.059),(inner+.053,h-.064)])
        if n in ('M4','M5'):
            for u in (inner+.103,.772):
                v=h+.015+(u-.68)*.091
                projector(p,u,v,.065,.045,z=.019)
                strip(p,[(u-.071,v+.014),(u-.043,v-.042),(u+.031,v-.044),(u+.082,v+.024)],
                      .0082,.043)
                if c.near:
                    p.line([(u-.041,v+.018),(u+.037,v+.028)],.0048,violet,.046)
            strip(p,[(inner+.014,h+.036),(.921,h+.084)],.0048,.034,chrome)
        elif n=='Charger':
            projector(p,.799,h+.006,.084,.062,z=.02)
            projector(p,.615,h+.001,.069,.042,z=.019)
            strip(p,[(.488,h+.034),(.891,h+.079),(.929,h+.054),(.896,h-.028),(.778,h-.045),(.518,h-.047)],.0097,.038)
            bulbs(p,(.569,h-.039),(.758,h-.039),11,.005,.039)
        else:
            projector(p,.792,h-.002,.063,.038,z=.014)
            projector(p,.663,h-.007,.052,.035,z=.015)
            elbow,level,count=(.703,.039,6) if n=='RS6' else (.728,.044,7)
            strip(p,[(inner+.023,h+.018),(elbow-.046,h+.022),(elbow,h+level),(.919,h+level+.012)],.008,.039)
            for j in range(count):
                u=elbow+j*.173/(count-1)
                z=h+level+skew*(u-elbow)
                strip(p,[(u,z+.03),(u+.012,z+.01)],.0047,.041)
            strip(p,[(.628,h-.047),(.829,h-.037),(.876,h-.019)],.005,.032,indicator)
    elif n=='Chiron':
        # Four independent square projectors across each recessed fascia.
        h=.533
        brow=[(.373,.574),(.736,.62),(.903,.609),(.887,.534),(.799,.521),(.426,.484)]
        housing(p,brow,.111)
        for j in range(4):
            u=.464+j*.111
            z=h+.013*j
            projector(p,u,z,.041,.034,z=.016)
            p.line([(u-.043,z+.03),(u+.043,z+.032),(u+.041,z-.03),(u-.041,z-.03)],
                   .0057,ice,.038,True,.153)
        strip(p,[(.834,.506),(.886,.509),(.921,.52)],.0058,.037,indicator)
    else:
        p=hood
        if n in ('GT3','Panamera'):
            x,u,rx,ry=(.292,.757,.186,.155) if n=='GT3' else (.328,.705,.209,.166)
            shell=oval(x,u,rx,ry,34,-.027) if n=='GT3' else [
                (.113,.596),(.188,.55),(.416,.556),(.553,.714),(.423,.868),(.172,.839)]
            housing(p,shell,.244)
            projector(p,x,u,.089,.083,z=.015)
            for a in (-1,1):
                for b in (-1,1):
                    i=x+a*.082
                    j=u+b*.069
                    strip(p,[(i-.012,j-.016),(i+.019,j+.012)],.012,.037)
            if n=='GT3':
                p.line(shell,.007,chrome,.021,True,cuts=1)
            if n!='GT3':
                strip(face,[(.53,.355),(.716,.371),(.882,.384)],.009,.033)
        elif n in ('Huayra','Utopia'):
            u=.717
            x=.35 if n=='Huayra' else .299
            if n=='Huayra':
                housing(p,oval(x,u,.214,.121,30,.047),0.)
                projector(p,x+.049,u+.029,.083,.072,z=.016)
                projector(p,x-.091,u-.039,.057,.051,True,z=.017)
                projector(p,x-.031,u+.055,.031,.029,False,True,z=.02)
                strip(p,[(x-.141,u-.087),(x-.062,u-.098),(x+.047,u-.078),(x+.168,u-.011)],.006,.036)
            else:
                from utopia import twin_projectors
                twin_projectors(p)
        elif n in ('M750','Senna'):
            shell=[(.081,.417),(.176,.488),(.428,.629),(.493,.83),(.426,.918),
                   (.212,.906),(.078,.823),(.042,.659)]
            housing(p,shell,.172)
            projector(p,.293,.744,.09,.068,z=.02)
            projector(p,.225,.621,.068,.056,z=.018)
            if n=='M750':
                strip(p,bezier((.085,.466),(.23,.576),(.499,.766),(.361,.886),c.steps(24,10,6)),.012,.043)
                strip(p,[(.104,.683),(.167,.823),(.295,.884)],.0057,.031,refl)
            else:
                strip(p,[(.116,.507),(.235,.742),(.394,.856),(.441,.858)],.011,.04)
                bulbs(p,(.271,.732),(.375,.837),6,.009,.047)
            face.well([(.598,.262),(.927,.235),(.948,.426),(.786,.391)],.129)
        elif n=='Divo':
            x=.184
            housing(p,[(x-.097,.384),(x-.013,.889),(x+.137,.902),(x+.066,.413)],.103)
            for j in range(4):
                u=.488+j*.107
                d=x+.019*j
                projector(p,d,u,.042,.043,z=.017)
                p.line([(d-.031,u-.041),(d+.043,u-.04),(d+.041,u+.039),(d-.032,u+.039)],
                       .0067,ice,.039,True,.116)
            strip(p,[(.081,.443),(.089,.741),(.152,.902),(.439,.952)],.012,.043)
            strip(face,[(.948,.445),(.942,.327),(.88,.231)],.011,.039)
        elif c.sharp:
            if n=='Revuelto':
                shell=[(.045,.401),(.327,.545),(.586,.811),(.568,.926),(.328,.874),(.146,.707)]
                housing(p,shell,.055)
                projector(p,.389,.729,.077,.067,z=.019)
                projector(p,.479,.82,.064,.047,z=.018)
                # Continuous fork across the leading edge and intake corner.
                path=[p(.013,.496,.019),p(.079,.648,.024),p(.152,.836,.029)]
                face.well([(.423,.294),(.513,.403),(.862,.451),(.938,.403),
                           (.785,.224),(.517,.213)],.062,shroud,carbon,h=.017,depth=.015)
                c.m.tube(path,.011,ice,c.steps(9,6,4))
                c.m.tube([p(.323,.946,.024),path[-1],
                          face(.919,.426,.052),face(.832,.353,.086),
                          face(.777,.296,.081),face(.625,.205,.057)],.012,ice,c.steps(9,6,4))
            else:
                housing(p,[(.072,.496),(.351,.599),(.61,.904),(.394,.912),(.165,.798)],.053)
                projector(p,.39,.761,.083,.071,z=.017)
                for j in range(2):
                    x=.162+.098*j
                    u=.615+.094*j
                    strip(p,[(x-.03,u-.061),(x+.064,u+.055),(x+.045,u+.141)],.0098,.041)
                    strip(p,[(x+.065,u+.055),(x+.14,u+.068)],.0098,.04)
        else:
            # Distinct C7 and C8 diagonal optics, a short F8 return,
            # and the longer leading strip of the front-engined V12.
            shapes={
                'Stingray':[(.047,.402),(.134,.459),(.535,.816),(.619,.933),(.295,.864),(.121,.659)],
                'ZR1':[(.065,.494),(.132,.478),(.431,.699),(.577,.862),(.228,.847),(.114,.671)],
                'F8':[(.039,.443),(.145,.477),(.371,.709),(.486,.932),(.211,.859),(.064,.687)],
                'F812':[(.064,.517),(.218,.524),(.459,.689),(.616,.895),(.312,.838),(.119,.701)]}
            housing(p,shapes[n],.083)
            x,u={'F8':(.24,.718),'F812':(.329,.695),'Stingray':(.31,.741),'ZR1':(.273,.681)}[n]
            projector(p,x,u,.076,.064,z=.018)
            projector(p,x-.105,u-.088,.045,.042,z=.021)
            if n in ('Stingray','ZR1'):
                strip(p,[(.107,.525),(.166,.694),(.29,.816),(.516,.873)],.011,.042)
                if n=='Stingray':
                    strip(p,[(.145,.543),(.252,.634),(.427,.804)],.006,.04)
                bulbs(p,(.196,.737),(.319,.827),9,.004,.045)
            else:
                strip(p,[(.076,.505),(.13,.678),(.267,.794),(.422,.877)],.008,.037)
                bulbs(p,(x+.021,u+.059),(x+.117,u+.132),8,.0068,.041)
                if n=='F8':
                    strip(p,[(.069,.48),(.116,.649),(.26,.783)],.006,.043)
        if c.middle and n!='Utopia':
            # The opening below the outer lens continues down the bumper.
            strip(face,[(.773,.252),(.824,.254),(.889,.271)],.005,.036,indicator)
    if c.middle:
        # Amber reflector and lamp surround wrap onto the return.
        start=c.L-min(c.L-c.a-c.arch-.037,.291 if p==hood else .343)
        sidepanel=Panel(c,'side')
        t=.776 if p==hood else .514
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
    h=c.style.deck-.127
    if n in ('F8','F812','Huayra','Utopia'):
        if n in ('F8','F812'):
            for j,u in enumerate((.527,.785)):
                round_tail(p,u,h+j*.009,.095 if n=='F8' else .088,j==0)
        else:
            h-=.03
            if n=='Utopia':
                from utopia import turbine_pair
                turbine_pair(p)
                c.m.socket('TailR' if side>0 else 'TailL',p.emitter)
                return
            else:
                for j,(u,y) in enumerate(((.628,-.034),(.763,.035),(.825,-.081))):
                    round_tail(p,u,h+y,.052,j!=2)
    elif n in ('Challenger','Charger','M4','M5','RS5','RS6','Panamera'):
        from road_design import rear_light
        h=rear_light(p)
    elif n in ('Stingray','ZR1','M750','Senna','Divo','Chiron'):
        from track_design import lamp_pair
        return lamp_pair(c,side)
    elif n=='GT3':
        h=.731
        p.patch([(0,.748),(.51,.741),(.92,.752),(.991,.735),(.904,.683),
                 (.667,.68),(.499,.702),(0,.695)],shroud,.009,.048)
        strip(p,[(0,h),(.526,h-.003),(.847,h+.001),(.973,h-.003)],.009,.025,lamp)
        if c.middle:
            strip(p,[(.557,.704),(.795,.701),(.934,.71)],.006,.024,ruby)
            strip(p,[(.684,.689),(.824,.693)],.004,.026,clear)

    elif c.sharp:
        h+=.017
        shell=[(.278,h+.076),(.681,h+.096),(.93,h+.082),(.941,h-.013),
               (.781,h-.082),(.336,h-.059)]
        housing(p,shell,.213,True)
        count=1 if n=='Revuelto' else 3
        for j in range(count):
            u=.344+.162*j
            k=.406 if count==1 else .111
            strip(p,[(u,h-.012),(u+k,h+.014),(u+1.39*k,h+.062)],.011,.046,lamp)
            if n=='Revuelto':
                strip(p,[(u+k,h+.014),(u+1.4*k,h-.047)],.011,.046,lamp)
            else:
                strip(p,[(u,h+.056),(u+k,h+.014)],.009,.046,lamp)
        if n=='Revuelto':
            strip(p,[(.301,h+.044),(.667,h+.061),(.768,h+.088)],.006,.04,lamp)
    else:
        h-=.026
        outline=[(.369,h+.035),(.629,h+.078),(.944,h+.069),(.934,h-.092),(.752,h-.113),(.594,h-.041),(.419,h-.039)]
        if c.wagon and c.civil:
            outline=[(.619,h+.136),(.941,h+.094),(.934,h-.187),(.696,h-.184),(.622,h-.105)]
        housing(p,outline,.126,True)
        if c.wagon:
            for v in (-.122,-.031,.06):
                strip(p,[(.692,h+v),(.891,h+v-.011)],.021,.031,refl if v==-.031 else lamp)
        else:
            strip(p,[(.413,h+.026),(.836,h+.046),(.881,h-.057),(.666,h-.087)],.014,.038,lamp)
            p.line([(.653,h-.013),(.822,h-.018)],.014,clear,.036)
        bulbs(p,(.789,h-.068),(.913,h-.069),5,.006,.042,orange)
    if n not in ('F8','F812','Utopia','Huayra','Divo','Chiron','Challenger','Revuelto','STO') and c.lod<3:
        span,reach={'Charger':(.044,.114),'M4':(.059,.283),'M5':(.068,.244),
                    'Panamera':(.033,.186),'RS5':(.063,.196),'RS6':(.071,.247)
                    }.get(n,(.056,.243 if c.long else .19))
        return_light(c,-1,.89,h,span,reach)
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
        elif c.name=='Utopia':
            # The centre of the tail is occupied by the four exhausts.
            # Mount the stop lamp high, at the edge of the engine glass.
            for r,h,mat in ((.011,.007,piano),(.005,.016,lamp)):
                m.tube([c.screen_at(u,.056,False)+Z*h for u in seq(18,-.297,.297)],r,mat,7)
        elif c.name!='GT3':
            p.line([(-.286,c.style.deck-.038),(.286,c.style.deck-.038)],.0093,piano,.011)
            p.line([(-.262,c.style.deck-.038),(.262,c.style.deck-.038)],.0057,lamp,.019)
