"""Coupe clamshells, light assemblies and intake returns for Utopia.

The shoulder controls and the inserts use the same elliptical sections.
The lamps can therefore sit below the skin without intersecting the bonnet.
"""
from math import cos, sin, pi, hypot

from coach import (X,Y,Z,seq,circle,smooth,loop,unit,ice,lens,steel,piano,
                   chrome,metal,smoke,carbon,rubber,cut,lamp,ruby,finish,bezier)
from panels import oval,vent,mesh


def bowl(x,u):
    t=(x-.301)/.178
    r=hypot(t,(u-.756-.032*t)/max(.1,.176-.016*t))
    return .091*smooth((.91-r)/.218)


def recess(k,u,z):
    if k>0:
        r=(((u-.608)/.336)**4+((z-.329-.045*(u-.608))/.122)**4)**.25
        return .065*smooth((1.03-r)/.34)
    r=(abs((u-.767)/.143)**3.5+abs((z-.657)/.196)**3.5)**(1./3.5)
    return .057*smooth((1.08-r)/.32)


def side_inset(x,h):
    # The coupe has one extractor behind the front wheel. The rear
    # quarter flows into the rocker without a second circular opening.
    if x<.565:
        return 0.
    r=hypot((x-.771)/.206,(h-.526-.058*(x-.771))/.171)
    return .058*smooth((1.-r)/.52)


def quarter_panel(c,side,window,gasket):
    """Follow the side glass and place the cap normal to the curved sail."""
    m=c.m
    m.tube([p+Y*(side*.009) for p in gasket],.0035,steel,c.steps(6,4,3))
    if side>0:
        return
    cross=window(-.689,.48)-window(-.769,.48)
    upright=window(-.729,.59)-window(-.729,.37)
    axis=unit(cross.cross(upright))
    if axis.y*side<0:
        axis=-axis
    center=window(-.729,.48)+axis*.006
    n=c.steps(36,18,9)
    m.lathe(center,axis,[(-.021,.069),(-.003,.07),(.003,.064)],rubber,n)
    m.cylinder(center,.064,.009,steel,n,axis)
    m.torus(center+axis*.006,axis,.058,.005,chrome,n,5)
    m.cylinder(center+axis*.007,.048,.008,metal,n,axis)
    m.tube([center+axis*.012+unit(cross)*d for d in (-.033,.033)],.008,piano,7)
    if c.near:
        for t in circle(8):
            radial=unit(cross)*cos(t)+unit(axis.cross(cross))*sin(t)
            m.cylinder(center+axis*.009+radial*.052,.003,.003,cut,6,axis)


def clasp(p,x,v):
    """Leather strap, metal backing and bridge on each clamshell joint."""
    m=p.m
    rows=[]
    for t in seq(8,-1.,1.):
        half=.021-.006*t**6
        rows.append([p(x+half*q,v+t*.095,d) for q,d in
                    ((-1.,-.003),(-1.,.009),(-.78,.012),(.78,.012),(1.,.009),(1.,-.003))])
    leather=finish(0x875a39,.433)
    m.sheet(rows,lambda i,j:leather if j==2 else steel,Y)
    for k in (-1,1):
        pos=p(x,v+k*.071,.013)
        m.cylinder(pos,.011,.006,metal,12,Y)
        m.cylinder(pos+Y*.004,.004,.003,cut,6,Y)
    m.box(p(x,v,.016),(.053,.013,.018),chrome,.004)


def flank(p,side):
    c,m=p.c,p.m
    def at(x,t,h):
        return p(x,t,h+(side_inset(x,t) if c.middle else 0))
    def ring(r,h):
        return [at(*uv,h) for uv in oval(.771,.526,.206*r,.171*r,
                                         c.steps(40,22,12,8),.012*r)]
    back=-.037 if c.middle else .009
    rim=[ring(r,h) for r,h in ((1.10,-.006),(1.045,.005),(1.005,.009),
                                (.953,.006),(.808,back))]
    m.sheet(rim,lambda i,j:(c.paint,c.paint,piano,carbon)[i],Y,ring=True)
    m.poly(rim[-1],vent,Y)
    if not c.middle:
        return
    # A thin, curved blade floats across the deep wheel extractor.
    blade=[]
    for t in seq(c.steps(18,9,4)):
        x=.536+t*.453
        z=.505+.034*t
        reach=.012+.049*sin(pi*t)
        blade.append([at(x,z,0)+Y*(q*reach)+Z*h for q,h in
                      ((-.83,-.012),(.85,-.009),(1.,-.002),(1.,.002),
                       (.85,.007),(-.83,.009))])
    m.sheet(blade,lambda i,j:chrome if j==2 else metal,ring=True,cap=True)
    # The seam passes through the exposed catch, then rises to the rear arch.
    joint=bezier((-.521,.482),(-.646,.483),(-.868,.492),(-.99,.554),c.steps(15,7,4))
    p.line(joint,.0037,cut,.003)
    crease=bezier((-.533,.482),(-.155,.471),(.245,.477),(.542,.505),c.steps(17,9,4))
    p.line(crease,.0024,piano,.003)
    # A thumb release sits high under the curved side window.
    release=p(-.346,.862,.006)
    m.ellipse(release,(.043,.008,.031),piano,16,6)
    m.ellipse(release+Y*.006,(.037,.011,.025),metal,16,6)
    m.ellipse(release+Y*.014,(.023,.005,.015),steel,12,5)
    if c.near:
        clasp(p,-.568,.485)
        clasp(p,1.913,.318)
        m.sign(p(-.785,.621,.013),'UTOPIA',.036,chrome,.208,pi if side>0 else 0)


def clamshell(p,end):
    c,m=p.c,p.m
    seam=bezier((.002,.529),(.31,.502),(.918,.633),(end-.009,c.belt-.052),
                c.steps(32,14,7))
    p.line(seam,.0027,cut,.0025)
    # Splitter spine fades out part way up the bonnet. A separate fairing
    # at the base of the windscreen carries the single wiper pivot.
    rows=[]
    for t in seq(c.steps(25,11,6)):
        x=.006+.56*t
        height=.046*(1.-smooth(t))
        w=.013+.022*(1.-t)
        rows.append([p(x,w*q,-.001+height*h) for q,h in
                     ((0,1.),(.22,.98),(.38,.82),(.72,.14),(1.,-.11))])
    m.sheet(rows,c.paint,Z)
    m.poly(rows[0]+[p(.006,0)],carbon,X)
    rows=[]
    for t in seq(c.steps(17,8,4)):
        x=end-.331*(1.-t)
        w=.011+.069*smooth(t)
        rows.append([p(x,w*q,.002+.032*sin(pi*t*.823)*(1-q*q)) for q in seq(6)])
    m.sheet(rows,carbon,Z)
    m.tube([row[-1] for row in rows],.0025,piano,5)
    m.poly(rows[-1]+[p(end,0)],piano,-X)


def twin_projectors(p):
    c,m=p.c,p.m
    def at(x,u,lift=0.):
        return p(x,u,lift+(bowl(x,u) if c.middle else 0.))
    def lip(r,h):
        points=[]
        for t in circle(c.steps(48,26,14,10)):
            x=r*cos(t)
            u=r*sin(t)
            # Paired lamp nacelles make a shallow saddle at the upper rim.
            x-=.11*smooth((x-.66)/.34)*smooth(1.-abs(u)/.443)
            points.append(at(.301+.178*x,.756+.032*x+(.176-.016*x)*u,h))
        return points
    # Continuous shoulder return, dark annulus and one convex clear cover.
    rims=[lip(r,d) for r,d in ((1.062,-.011),(1.036,.001),(1.018,.002),
          (.988,.004),(.953,.002),(.878,-.015),(.773,-.058))]
    m.sheet(rims,lambda i,j:(c.paint,c.paint,rubber,steel,piano,cut)[i],Z,ring=True)
    if c.middle:
        m.poly(rims[-1],piano,Z)
        loop(m,rims[2],.0027,steel,c.steps(6,4,3))
        cover=[lip(r,.006+.034*(1-r*r)) for r in seq(c.steps(8,4,3),.965,.091)]
        m.sheet(cover,lens,Z,ring=True)
        m.poly(cover[-1],lens,Z)
    else:
        p.patch(oval(.301,.756,.154,.165,13,.021),piano,.007,cuts=1)
    axis=unit(X+.107*Y+.255*Z)
    p.emitter=at(.337,.814,.023-p.lift)
    for x,u,r in ((.337,.824,.049),(.306,.677,.048)):
        mid=at(x,u,-.021 if c.middle else .011)
        steps=c.steps(32,18,10,7)
        if not c.middle:
            m.cylinder(mid,r*.66,.007,ice,steps,unit(X+Z))
            continue
        m.lathe(mid,axis,[(-.068,r*1.24),(-.035,r*1.27),(-.011,r*1.15),
                          (.002,r*1.06),(.005,r*.9)],smoke,steps)
        m.cylinder(mid,r*.91,.005,piano,steps,axis)
        m.torus(mid+axis*.005,axis,.817*r,.0041,ice,steps,c.steps(7,5,3))
        m.torus(mid+axis*.003,axis,.974*r,.0027,metal,steps,5)
        m.lathe(mid,axis,[(.004,r*.63),(.012,r*.55),(.018,r*.27),(.019,.002)],
                finish(0x6892ab,.085,.65,.15),steps,True)
        # Light guide below each projector follows its individual lens.
        m.tube([mid+axis*(.009+.012*t)-Z*(r*(.81+.445*t)) for t in seq(4)],
               [.0046,.004,.003,.002,.001],metal,5)
        if c.near:
            m.torus(mid+axis*.007,axis,r*.626,.0021,chrome,steps,5)
            m.cylinder(mid+axis*.019,.004,.002,ice,12,axis)
            across=unit(axis.cross(Z))
            up=unit(across.cross(axis))
            for t in circle(18):
                a=across*cos(t)+up*sin(t)
                b=across*cos(t+.14)+up*sin(t+.14)
                m.poly([mid+axis*.009+r*f*d for f,d in
                        ((.649,a),(.77,a),(.77,b),(.649,b))],metal,axis)


def intake(p):
    c,m=p.c,p.m
    def curve(a):
        return a**.5 if a>=0 else -(-a)**.5
    def at(u,z,h):
        return p(u,z,h+(recess(1,u,z) if c.middle else 0.))
    def rim(r,h):
        return [at(.608+.336*r*curve(cos(t)),.329+.122*r*curve(sin(t))+
                   .015*r*curve(cos(t)),h) for t in circle(c.steps(44,26,14,10))]
    back=-.038 if c.middle else .008
    loops=[rim(r,h) for r,h in ((1.057,-.003),(1.018,.007),(.984,.009),
           (.942,.004),(.838,back))]
    m.sheet(loops,lambda i,j:(c.paint,c.paint,carbon,piano)[i],X,ring=True)
    m.poly(loops[-1],vent,X)
    # The centre blade terminates in a small auxiliary lamp on each side.
    axis=unit(X+.24*Y)
    lamp_base=at(.798,.368,.037)
    n=c.steps(32,18,9,7)
    m.lathe(lamp_base,axis,[(-.09,.053),(-.028,.054),(.001,.048)],carbon,n)
    m.cylinder(lamp_base,.045,.01,steel,n,axis)
    m.torus(lamp_base+axis*.007,axis,.036,.003,chrome,n,c.steps(7,5,3))
    if not c.middle:
        m.cylinder(lamp_base+axis*.009,.019,.004,ice,n,axis)
        return
    m.torus(lamp_base+axis*.005,axis,.043,.002,chrome,n,5)
    m.lathe(lamp_base,axis,[(.004,.031),(.017,.024),(.02,.005)],smoke,n,True)
    m.cylinder(lamp_base+axis*.018,.015,.005,ice,n,axis)
    vane=[]
    for u in seq(c.steps(21,12,5),.263,.916):
        z=.368+.014*(.8-u)
        vane.append([at(u,z+off,h) for off,h in
                    ((-.007,-.016),(-.005,.026),(.002,.028),(.009,.023),(.016,-.018))])
    m.sheet(vane,lambda i,j:steel if j==1 else carbon,ring=True,cap=True)
    lip=[]
    for u in seq(c.steps(24,12,6),.283,.938):
        z=.209+.042*smooth((u-.379)/.174)-.058*smooth((u-.763)/.12)
        lip.append([at(u,z+d,h) for d,h in
                   ((-.024,-.013),(-.014,.043),(-.006,.049),(.003,.044),(.018,-.028))])
    m.sheet(lip,carbon,ring=True,cap=True)
    m.tube([row[2] for row in lip],.0035,steel,5)


def turbine_pair(p):
    c,m=p.c,p.m
    center=.657
    axis=unit(-X+.31*Y+.044*Z)
    def at(u,z,d):
        return p(u,z,d+(recess(-1,u,z) if c.middle else 0.))
    p.emitter=at(.767,center,.029-p.lift)
    def outline(r,h):
        def corner(q):
            return (1. if q>0 else -1.)*abs(q)**(2./3.5)
        return [at(.767+.143*r*corner(cos(t)),center+.196*r*corner(sin(t)),h)
                for t in circle(c.steps(44,24,12,9))]
    edge=[outline(r,d) for r,d in ((1.08,-.003),(1.026,.006),(.977,.007),
          (.926,.004),(.841,-.03 if c.middle else .007))]
    m.sheet(edge,lambda i,j:(c.paint,c.paint,steel,carbon)[i],-X,ring=True)
    m.poly(edge[-1],vent,-X)
    for k in (-1,1):
        base=at(.767,center+.083*k,.013)
        n=c.steps(40,22,12,9)
        m.lathe(base,axis,[(-.081,.074),(-.018,.079),(.0,.077),(.005,.073)],
                carbon,n)
        m.cylinder(base,.074,.007,ruby,n,axis)
        m.torus(base+axis*.006,axis,.059,.0055,lamp,n,c.steps(8,6,4,3))
        if c.middle:
            m.torus(base+axis*.005,axis,.074,.003,metal,n,5)
            m.cylinder(base+axis*.006,.042,.009,piano,n,axis)
            m.torus(base+axis*.011,axis,.046,.0029,lamp,n,6)
            m.torus(base+axis*.011,axis,.032,.003,ruby,n,6)
            m.cylinder(base+axis*.012,.021,.008,smoke,n,axis)
            m.torus(base+axis*.015,axis,.017,.002,chrome,n,4)
        if c.near:
            across=unit(axis.cross(Z))
            up=unit(across.cross(axis))
            for t in circle(18):
                radial=across*cos(t)+up*sin(t)
                m.cylinder(base+axis*.014+radial*.059,.0041,.004,lamp,8,axis)
                m.tube([base+axis*.009+radial*.024,
                        base+axis*.013+radial*.042+axis.cross(radial)*.006],.0018,steel,5)


def rear_vent(p):
    c,m=p.c,p.m
    shape=[(.177,.749),(.366,.806),(.58,.818),(.619,.777),
           (.6,.577),(.477,.497),(.249,.502),(.19,.548)]
    p.well(shape,.225,mesh,carbon,h=.008,depth=.01)
    # An annular carbon shroud houses all four titanium tips. Use the
    # same centre as the exhaust emitters, independent of panel curvature.
    if not m.mirror:
        origin=c.face(-1,.054,.673,.102)-Y*.054
        n=c.steps(52,30,16,10)
        m.lathe(origin,-X,[(-.099,.168),(-.037,.157),(-.012,.147),
                          (-.009,.14),(-.046,.134),(-.106,.133)],carbon,n)
        if c.middle:
            m.torus(origin+X*.009,-X,.144,.0037,metal,n,6)
    # Twin aerodynamic bridges converge at the shroud. They stand proud
    # of the dark grille and return tangentially into the lamp nacelles.
    for upper in (False,True):
        blade=[]
        for t in seq(c.steps(26,14,7,4)):
            u=.118+.521*t
            z=.783-.027*t+.019*sin(t*pi) if upper else .565+.122*t*t
            depth=.032+.052*(1-t)**2+.025*sin(pi*t)
            h=.012+.018*sin(pi*t)
            blade.append([p(u,z+h*a,depth*b) for a,b in
                          ((-.38,-.12),(-.49,.67),(-.34,.95),(-.05,1.),
                           (.36,.94),(.69,.56),(.51,-.12))])
        m.sheet(blade,lambda i,j: c.paint if j>=3 else carbon,ring=True,cap=True)
        if c.middle:
            m.tube([r[3] for r in blade],.0032,steel,5)
    if c.middle:
        # The lower paired reflectors are separate from the stop circuit.
        pos=p(.486,.215,.059)
        axis=unit(-X+.084*Y)
        m.lathe(pos,axis,[(-.062,.056),(-.007,.054),(.003,.047)],steel,20,
                oval=.478,radial=Y)
        m.lathe(pos,axis,[(.001,.049),(.006,.036),(.008,.004)],ruby,20,True,
                oval=.478,radial=Y)
