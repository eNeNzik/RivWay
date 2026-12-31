"""Optical pockets and grille returns, local to the Utopia coupe.

The shoulder controls and the inserts use the same elliptical sections.
The lamps can therefore sit below the skin without intersecting the bonnet.
"""
from math import cos, sin, pi, hypot

from coach import (X,Y,Z,seq,circle,smooth,loop,unit,ice,lens,steel,piano,
                   chrome,metal,smoke,carbon,rubber,cut,lamp,ruby,finish)
from panels import oval,vent,mesh,aluminium


def bowl(x,u):
    r=hypot((x-.301)/.158,(u-.756-.138*(x-.301))/.17)
    return .091*smooth((.91-r)/.218)


def recess(k,u,z):
    if k>0:
        r=(((u-.608)/.336)**4+((z-.329-.045*(u-.608))/.122)**4)**.25
        return .065*smooth((1.03-r)/.34)
    return .057*smooth((1.08-hypot((u-.767)/.161,(z-.657)/.193))/.32)


def side_inset(x,h):
    # The circular inlet feeds the rear brakes. The much shallower exit
    # behind the front wheel tapers toward the leading edge of the door.
    if x<0:
        return .058*smooth((1.-hypot((x+.754)/.19,(h-.343+.189*(x+.754))/.208))/.44)
    return .043*smooth((.978-x)/.078)*smooth((x-.427)/.35)*smooth((.149-abs(h-.5))/.085)


def twin_projectors(p):
    c,m=p.c,p.m
    def at(x,u,lift=0.):
        return p(x,u,lift+(bowl(x,u) if c.middle else 0.))
    def lip(r,h):
        return [at(*xy,h) for xy in oval(.301,.756,.158*r,.17*r,c.steps(46,26,14,10),.0218*r)]
    # Continuous shoulder return, dark annulus and one convex clear cover.
    rims=[lip(r,d) for r,d in ((1.062,-.011),(1.036,.001),(1.018,.002),
          (.988,.004),(.953,.002),(.878,-.015),(.773,-.058))]
    m.sheet(rims,lambda i,j:(c.paint,c.paint,rubber,steel,piano,cut)[i],Z,ring=True)
    if c.middle:
        m.poly(rims[-1],piano,Z)
        loop(m,rims[2],.0027,steel,c.steps(6,4,3))
        cover=[lip(r,.006+.026*(1-r*r)) for r in seq(c.steps(8,4,3),.965,.091)]
        m.sheet(cover,lens,Z,ring=True)
        m.poly(cover[-1],lens,Z)
    else:
        p.patch(oval(.301,.756,.154,.165,13,.021),piano,.007,cuts=1)
    axis=unit(X+.12*Y+.393*Z)
    p.emitter=at(.337,.814,.023-p.lift)
    for x,u,r in ((.337,.814,.053),(.304,.691,.042)):
        mid=at(x,u,-.021 if c.middle else .011)
        steps=c.steps(32,18,10,7)
        if not c.middle:
            m.cylinder(mid,r*.66,.007,ice,steps,unit(X+Z))
            continue
        m.lathe(mid,axis,[(-.041,r*.93),(-.014,r),(0.,r),(.005,r*.9)],steel,steps)
        m.cylinder(mid,r*.91,.005,piano,steps,axis)
        m.torus(mid+axis*.005,axis,.817*r,.0036,ice,steps,c.steps(7,5,3))
        m.torus(mid+axis*.003,axis,.974*r,.0027,metal,steps,5)
        m.lathe(mid,axis,[(.004,r*.63),(.012,r*.55),(.018,r*.27),(.019,.002)],
                finish(0x476477,.116,.51,.112),steps,True)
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
    if c.middle:
        # Small runners trace the bottom of the optical pocket.
        rail=[at(.301+.124*cos(t),.756+.132*sin(t)+.017*cos(t),-.014)
              for t in seq(c.steps(15,8,6),.683*pi,1.271*pi)]
        m.tube(rail,.009,smoke,6)
        for center in rail:
            m.cylinder(center+axis*.008,.0038,.004,ice,7,axis)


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
    if not c.middle:
        return
    for u in seq(c.steps(7,5,3),.364,.85):
        h=.092*(1-((u-.608)/.283)**4)**.25
        z=.329+.045*(u-.608)
        rows=[]
        for t in seq(c.steps(8,4,3),-1,1):
            v=u+.017*t
            w=z+h*t
            tip=-.004-.008*t*t
            rows.append([at(v+delta,w,q) for delta,q in
                         ((-.009,back),(-.005,tip),(.002,tip+.001),(.012,back))])
        m.sheet(rows,lambda i,j:aluminium if j==1 else carbon,X,smooth=False)
    m.tube([at(u,.187+.048*(u-.61),.027) for u in seq(17,.322,.886)],
           .012,carbon,7)


def turbine_pair(p):
    c,m=p.c,p.m
    center=.657
    axis=unit(-X+.31*Y+.044*Z)
    def at(u,z,d):
        return p(u,z,d+(recess(-1,u,z) if c.middle else 0.))
    p.emitter=at(.767,center,.029-p.lift)
    def outline(r,h):
        return [at(*uv,h) for uv in oval(.767,center,.161*r,.193*r,c.steps(44,24,12,9))]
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
        m.torus(base+axis*.006,axis,.059,.009,lamp,n,c.steps(9,6,4,3))
        if c.middle:
            m.torus(base+axis*.005,axis,.074,.003,metal,n,5)
            m.cylinder(base+axis*.006,.042,.009,piano,n,axis)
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
    p.well(shape,.195,mesh,carbon,h=.008,depth=.01)
    if c.middle:
        # Curved horizontal aerodynamic brace and recessed vertical fins.
        p.slats(shape,4,True,piano,.014,.005)
        if c.near:
            # Open hexagonal cells over the radiator. Keep the gap for
            # the exhaust cone rather than intersecting the titanium tips.
            for row in range(12):
                z=.524+.0234*row
                for col in range(12):
                    u=.212+.0336*col+.0168*(row%2)
                    if z<.548 or z>.779 or z>.692+.222*(u-.19):
                        continue
                    if u<.253 or u>.564 or z<.465+.694*(u-.368):
                        continue
                    if hypot(u*p.w,z-.673)<.182:
                        continue
                    q=p(u,z,.019)
                    m.sheet([[q+Y*(d*cos(t+pi/6))+Z*(d*sin(t+pi/6)) for t in circle(6)]
                             for d in (.01545,.0135)],aluminium,-X,ring=True,smooth=False)
        for offset,color in ((0.,carbon),(.009,metal)):
            p.line([(u,.579+.097*(u-.19)+.112*(u-.19)**2+offset)
                    for u in seq(12,.188,.615)],.011 if not offset else .0035,color,.031)
        for u in (.23,.581):
            pos=p(u,.731,.024)
            m.cylinder(pos,.009,.008,steel,10,-X)
            m.cylinder(pos-X*.005,.004,.004,cut,6,-X)
