"""F8 Tributo pressed panels, cooling ducts and lamps, in axle space.

The three apertures in the bonnet serve separate purposes. The central
outlet is part of the S-duct. The smaller outboard openings cool the
brakes and sit behind, not underneath, the horizontal light clusters.
"""
from math import exp, sin, pi

from coach import (Coach, X, Y, Z, V, mix, smooth, seq, bezier, loop, ice,
                   lens, chrome, carbon, steel, metal, rubber, cut, piano,
                   indicator, ruby, lamp, smoke)
from fascia import badge, lip
from italy_design import rear
from panels import Panel, vent, mesh, shroud, oval
from trim_upgrade import _inlet
from vents import sidebadge, tank


def window(v,a,b,c,d):
    return smooth((v-a)/(b-a))*smooth((d-v)/(d-c))


def lamp_station(u):
    t=(u-.525)/.426
    nose=.048+.014*t+.067*t*t
    end=.157+.091*t+.034*t*t
    return nose,end


class Tributo(Coach):
    def controls(self,gx,top,side,skirt):
        # Local bands support the rounded lip, lamp rebate and door inlet.
        x=list(gx)
        for v in [self.L-u for u in (.059,.088,.128,.164,.187,.219,.247,.28,.32,
                                     .377,.407,.451,.489,.533,.606)]+[-.876,-.841,-.772,-.638,-.52]:
            if min(abs(v-w) for w in x)>.013:
                x.append(v)
        return (sorted(x),top+[.118,.249,.312,.42,.52,.615,.71,.815,.853,.918],
                sorted(side+[.162,.267,.452,.595,.751,.899]),
                [0.,.084,.171,.313,.497,.671,.853,.944])

    def height(self,x,t):
        h=super().height(x,t)
        if x<self.style.screen:
            return h
        d=self.L-x
        u=abs(t)
        # Central concave bonnet channel with two raised haunches.
        width=.188+.246*d
        h-=.057*window(d,.21,.406,.48,.994)*smooth((width+.073-u)/.152)
        h+=.014*window(d,.147,.484,.686,1.008)*exp(-((u-width-.095)/.074)**2)
        if self.middle:
            a,b=lamp_station(u)
            h-=.043*window(u,.495,.588,.902,.981)*window(d,a-.038,a+.035,b-.031,b+.027)
            h-=.038*window(u,.724,.794,.859,.922)*window(d,b,b+.062,.413,.536)
        return h

    def face(self,k,y,z,out=0.):
        if k>0 and self.middle:
            u=abs(y/self.width(self.L))
            # Deep radiator beds in the bumper, with the middle bridge
            # carried forward between them. Taper away from the corners.
            belly=window(z,.163,.231,.36+.063*u,.435+.04*u)
            out-=belly*(.053*window(u,.185,.368,.841,.985)+.017*smooth((.22-u)/.069))
        return super().face(k,y,z,out)

    def side(self,x,t,k=1,extra=0.):
        if -.933<x<.859:
            reach=window(x,-.933,-.765,-.319,.838)
            belt=.62+.161*((x-.31)/1.11)**2
            extra-=.032*reach*window(t,.098,.326,belt-.098,belt)
            extra+=.012*reach*exp(-((t-belt)/.051)**2)
            if self.middle:
                aft=-x
                extra-=.050*window(aft,.236,.637,.794,.914)*window(
                    t,.615,.681,.695+.234*aft,.746+.25*aft)
        return super().side(x,t,k,extra)

    def fittings(self):
        rear(self)
        for k in (-1,1):
            lip(self,k)
        badge(self)
        nose(self)
        bonnet(self)
        for side in (-1,1):
            with self.m.local(scale=(1,side,1)):
                headlight(self,side)
                rear_light(self,side)
                intake(self)
                tank(self,side)
        if self.middle:
            p=Panel(self,'tail')
            z=self.style.deck-.038
            p.line([(-.287,z),(.287,z)],.012,piano,.015)
            p.line([(-.265,z),(.265,z)],.005,lamp,.024)


def headlight(c,side):
    # Spanwise stations through the front wing. The clear outer dome is
    # supported by the uncut shoulder while the projector sits in the bowl.
    m=c.m
    def point(u,v,h):
        a,b=lamp_station(u)
        x=c.L-mix(a,b,v)
        base=Coach.height(c,x,u)
        return V((c.nose(x,u),u*c.width(x),base+h))
    n=c.steps(26,16,9,5)
    rows=[]
    cover=[]
    up=X*.7+Z
    bias=(0,.003,.012,.019)[c.lod]
    for t in seq(n):
        u=.525+.426*t
        end=.441*(1.-smooth(t/.14))+.331*smooth((t-.895)/.105)
        arc=sin(pi*t)**.48
        rows.append([point(u,mix(end,1.-end,v),bias+h) for v,h in
                     ((-.084,-.009),(-.038,.004),(.02,.006),(.087,.003),
                      (.253,.001),(.744,.001),(.943,.003),(.985,.007),(1.08,-.008))])
        cover.append([point(u,mix(end,1.-end,v),bias+.008+.017*arc*sin(pi*v))
                      for v in seq(c.steps(7,5,3))])
    m.sheet(rows,lambda i,j: rubber if j in (0,7) else steel if j in (1,6) else shroud,up)
    if c.middle:
        m.sheet(cover,lens,up)
        for j,direction in ((0,-Y),(-1,Y)):
            m.sheet([cover[j],[v-Z*.019 for v in cover[j]]],rubber,direction)
        loop(m,[r[0] for r in cover]+[r[-1] for r in cover[::-1]],.0041,piano,6)
    # Two recessed projector lenses, black apertures and thin light guides.
    for u,r in ((.72,.046),(.818,.036)):
        p=point(u,.55,.009+bias)
        axis=V((.647,.218,.731)).normalized()
        count=c.steps(28,16,9,7)
        m.lathe(p,axis,[(-.026,r*.75),(-.005,r),(.002,r),(.006,r*.84),
                       (.001,r*.70)],lambda i,j: steel if i==2 else piano,count,True,oval=.77)
        m.cylinder(p+axis*.004,r*.65,.004,smoke,count,axis)
        m.cylinder(p+axis*.007,r*.36,.003,ice,count,axis)
        if c.near:
            m.torus(p+axis*.007,axis,r*.546,.0024,chrome,20,5)
            m.lathe(p,axis,[(.009,r*.57),(.014,r*.36),(.016,.004)],lens,20,True)
    if c.middle:
        guide=[point(t,.17+.043*sin(pi*t),.013+bias) for t in seq(n,.583,.916)]
        m.tube(guide,.006,piano,7)
        m.tube([v+Z*.004 for v in guide],.0025,ice,6)
        for i in range(4):
            u=.608+i*.018
            m.beam(point(u,.393,.009+bias),point(u+.003,.625,.009+bias),.006,.005,metal)
    m.socket('HeadR' if side>0 else 'HeadL',point(.72,.55,.038))
    hood=Panel(c,'hood')
    g=[(.252,.736),(.301,.884),(.402,.856),(.514,.814),(.387,.752)]
    hood.well(g,.165,vent,carbon,h=.006,depth=.006)
    if c.middle:
        hood.line([(.283,.754),(.381,.769),(.487,.813)],.0045,c.paint,.012)
        s=Panel(c,'side')
        s.patch(oval(c.L-.217,.789,.059,.018,14,-.018),indicator,.007,cuts=1)


def bonnet(c):
    p=Panel(c,'hood')
    # A single stepped slot across the low point of the central channel.
    rows=[]
    for u in seq(c.steps(38,20,11,7),-1,1):
        d=.349+.055*u*u
        w=1.-.7*abs(u)**8
        rows.append([p(d+x*w,u*(.233+x*.25),z) for x,z in (
            (-.04,-.007),(-.016,.007),(-.009,.018),(.008,.021),
            (.015,.009),(.047,.008),(.111,.01),(.122,.019),(.142,-.006))])
    c.m.sheet(rows,lambda i,j: cut if j in (3,4) else rubber if j==5 else
              carbon if j==6 else c.paint,Z,smooth=False)
    if c.middle:
        for k in (-1,1):
            line=bezier((.156,k*.314),(.242,k*.441),(.63,k*.445),
                        (c.L-c.style.screen-.014,k*(c.belt-.069)),c.steps(29,13,7))
            p.line([(.133,0),(.14,k*.194),*line],.0028,cut,.0038,cuts=1)
        c.m.tube([row[3] for row in rows],.0033,piano,6)


def nose(c):
    p=Panel(c,'nose')
    m=c.m
    center=[(-.318,.405),(0,.391),(.318,.405),(.164,.248),(-.164,.248)]
    p.well(center,.126,vent,carbon,h=.015,depth=.014)
    for side in (-1,1):
        with m.local(scale=(1,side,1)):
            g=[(.177,.216),(.315,.391),(.592,.418),(.849,.434),
               (.926,.392),(.831,.227),(.617,.192),(.327,.193)]
            p.well(g,.124,mesh,piano,h=.016,depth=.021)
            if not c.middle:
                continue
            # A painted airfoil curves down to the splitter and leaves
            # a slit between its trailing edge and the radiator throat.
            rows=[]
            for t in seq(c.steps(22,12,6)):
                u=.885+.062*sin(pi*t)-.021*t
                z=.454-.244*t
                w=.036+.048*t*t
                fillet=smooth(t/.117)*smooth((1.-t)/.14)
                rows.append([p(u+w*dx,z+dz,mix(-.008,h,fillet)) for dx,dz,h in (
                    (-1.3,.002,.022),(-.98,.001,.047),(-.63,0,.052),
                    (.13,-.004,.04),(.53,-.014,.008),(.73,-.021,-.012))])
            m.sheet(rows,lambda i,j: carbon if j==0 else c.paint,X)
            p.line([(.193,.21),(.253,.295),(.335,.396)],.013,carbon,.047)
            p.line([(.204,.218),(.338,.204),(.645,.211),(.879,.242)],.014,carbon,.042)
            if c.near:
                p.slats(g,4,False,steel,.022,.0035)
    if c.middle:
        p.line([(-.224,.306),(0,.296),(.224,.306)],.012,steel,.043)
        p.line([(-.202,.298),(0,.289),(.202,.298)],.006,carbon,.049)


def intake(c):
    p=Panel(c,'side')
    start=-c.a+c.arch+.007
    g=[(start+x,t) for x,t in ((.023,.96),(.144,.946),(.383,.842),(.606,.702),
                                  (.521,.632),(.299,.612),(.162,.665),(.063,.786))]
    p.well(g,.154,vent,carbon,h=.015,depth=.011)
    if c.lod<3:
        deck=Panel(c,'deck')
        _inlet(c,lambda t,u:deck(.407-.203*t+.019*u,
                .601+.049*t+u*(.026+.085*smooth(t))),c.paint)
    if c.middle:
        sidebadge(p,-start-.125,.817)
        rows=[]
        for t in seq(c.steps(22,13,7)):
            x=start+.098+.506*t
            z=.814-.118*t+.019*sin(pi*t)
            reach=.024+.031*sin(pi*t)
            rows.append([p(x,z+v,h*reach) for v,h in
                         ((-.038,.09),(-.018,.84),(-.007,1.),(.006,.91),(.026,.14))])
        c.m.sheet(rows,lambda i,j: carbon if j==0 else c.paint,Y)
        c.m.tube([row[1] for row in rows],.0034,piano,5)
        if c.near:
            c.m.tube([row[2] for row in rows],.0027,steel,5)


def rear_light(c,side):
    # Twin round lamps have a dark central lens and a separate annular
    # emitter. The recessed optic stays legible behind transparent glass.
    p=Panel(c,'tail')
    z=c.style.deck-.125
    for j,u in enumerate((.531,.787)):
        h=z+.006*j
        def rim(r):
            return oval(u,h,r/p.w,r,c.steps(42,23,14,9))
        p.patch(rim(.099),piano,.015,cuts=1)
        p.patch(rim(.091),ruby,.025,cuts=1,dome=.004)
        p.line(rim(.074),.0093,lamp,.035,True,cuts=1)
        if c.middle:
            p.line(rim(.087),.0047,ruby,.036,True,cuts=1)
            p.patch(rim(.055),cut,.033,cuts=1)
            p.patch(rim(.041),smoke,.039,cuts=1,dome=.009)
            p.line(rim(.042),.0027,steel,.041,True,cuts=1)
            p.patch(rim(.089),lens,.043,cuts=1,dome=.014)
    c.m.socket('TailR' if side>0 else 'TailL',p(.755,z,.06))
