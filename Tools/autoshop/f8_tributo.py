"""F8 Tributo pressed panels, cooling ducts and lamps, in axle space.

The three apertures in the bonnet serve separate purposes. The central
outlet is part of the S-duct. The smaller outboard openings cool the
brakes and sit behind, not underneath, the horizontal light clusters.

The S-duct and divided scoop below adapt the Tributo stations in
slow.voyage, makers/ferrari.py, gtb (MIT, Copyright (c) 2026 Pulkit).
See Docs/VehicleCredits.txt for the pinned source and license.
"""
from math import exp, sin, pi

from coach import (Coach, X, Y, Z, V, mix, smooth, seq, bezier, loop, ice,
                   lens, chrome, carbon, steel, metal, rubber, cut, piano, refl,
                   indicator, ruby, lamp, smoke)
from fascia import badge, lip
from italy_design import rear
from panels import Panel, vent, mesh, shroud, oval
from trim_upgrade import _inlet
from vents import sidebadge, tank


def window(v,a,b,c,d):
    return smooth((v-a)/(b-a))*smooth((d-v)/(d-c))


def outlet(d):
    # The donor's outlet extends 500–860 mm behind the nose. The axle
    # midpoint in RivWay shortens the front overhang by about 170 mm.
    # Roll the back into the bonnet before the windscreen reveal.
    t=(d-.330)/.360
    return .330+.070*t, t


def scoop(x):
    # The original opening runs from -300 to -970 mm. Pull the rear
    # edge forward of the wheel return, then round off the five corners.
    t=(-x-.300)/.606
    low=.737-.292*t+.122*t**4
    high=.752+.212*(1-(1-t)**3)-.009*t
    return low, high, t


def lamp_station(u):
    t=(u-.525)/.426
    nose=.048+.014*t+.067*t*t
    end=.157+.091*t+.034*t*t
    return nose,end


class Tributo(Coach):
    def controls(self,gx,top,side,skirt):
        # Local bands support the rounded lip, lamp rebate and door inlet.
        x=list(gx)
        hood=(.059,.088,.128,.164,.187,.219,.247,.28,.32,
              .333,.377,.407,.451,.489,.533,.606,.663,.699,.737)
        for v in [self.L-u for u in hood]+[-.912,-.884,-.841,-.772,-.638,-.52,-.371]:
            if min(abs(v-w) for w in x)>.013:
                x.append(v)
        return (sorted(x),top+[.118,.249,.312,.389,.42,.52,.615,.71,.815,.853,.918],
                sorted(side+[.162,.267,.452,.595,.751,.899]),
                [0.,.084,.171,.313,.497,.671,.853,.944])

    def height(self,x,t):
        h=super().height(x,t)
        if x<self.style.screen:
            return h
        d=self.L-x
        u=abs(t)
        # Central concave bonnet channel with two raised haunches.
        width,progress=outlet(d)
        w=width/self.width(x)
        h-=.028*window(d,.154,.351,.511,.981)*smooth((w+.045-u)/.125)
        h+=.009*window(d,.147,.484,.686,1.008)*exp(-((u-w-.083)/.092)**2)
        if self.middle:
            h-=.070*window(progress,-.041,.229,.434,.922)*smooth((w+.003-u)/.094)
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
                lo,hi,v=scoop(x)
                # Below the shoulder, form a continuous pressed pocket
                # in the painted skin, including the wall by the arch.
                extra-=.094*window(v,.025,.68,.805,1.018)*window(
                    t,lo-.033,lo+.108,hi-.121,hi+.008)
        return super().side(x,t,k,extra)

    def fittings(self):
        rear(self)
        for k in (-1,1):
            lip(self,k)
        badge(self)
        nose(self)
        bonnet(self)
        tail_panel(self)
        for side in (-1,1):
            with self.m.local(scale=(1,side,1)):
                headlight(self,side)
                rear_light(self,side)
                intake(self)
                tank(self,side)
        if self.middle:
            p=Panel(self,'tail')
            z=self.style.deck-.038
            # Upper extraction slot with a floating third brake light.
            p.well([(-.521,z+.018),(.521,z+.018),(.45,z-.026),(-.45,z-.026)],
                   .13,vent,carbon,h=.023,depth=.009)
            p.line([(-.301,z),(.301,z)],.0135,piano,.036)
            p.line([(-.282,z),(.282,z)],.005,lamp,.049)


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
    # A body-colour ramp inside the 70 mm outlet, a dark throat and a
    # rolled lip. Each row follows the bonnet in physical width units.
    def section(u):
        row=[]
        for d,h in ((.282,-.005),(.308,.006),(.325,.011),(.336,.008),
                    (.365,.011),(.405,.013),(.509,.021),(.534,.022),
                    (.547,.019),(.56,.012),(.587,.008),(.615,-.003)):
            d+=.031*u*u
            width,_=outlet(d)
            v=(width-.048)*u/c.width(c.L-d)
            row.append(p(d,v,h+.009*abs(u)**5))
        return row
    rows=[section(u) for u in seq(c.steps(32,17,10,6),-1,1)]
    c.m.sheet(rows,lambda i,j: carbon if j in (2,3,7,8) else cut if j in (4,5,6)
              else c.paint,Z)
    if c.middle:
        for k in (-1,1):
            line=bezier((.156,k*.314),(.242,k*.474),(.63,k*.477),
                        (c.L-c.style.screen-.014,k*(c.belt-.069)),c.steps(29,13,7))
            p.line([(.133,0),(.14,k*.194),*line],.0028,cut,.0038,cuts=1)
            wall=rows[0 if k<0 else -1][1:10]
            c.m.sheet([wall,[a+Y*k*.022-Z*.019 for a in wall]],carbon,Z)
        c.m.tube([row[3] for row in rows],.0033,piano,6)
        if c.near:
            for row in rows[2:-1:2]:
                c.m.beam(row[5],row[6],.003,.003,steel)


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
        if c.near:
            p.slats(center,11,True,steel,.023,.002)
            p.slats(center,3,False,carbon,.024,.002)


def intake(c):
    p=Panel(c,'side')
    start=-c.a+c.arch+.007
    # The pocket seals against the quarter panel at each end. Spanwise
    # quads keep the carbon walls and the recessed grille on the same rim.
    def at(t,q,h):
        x=-.300-.606*t
        lo,hi,_=scoop(x)
        return p(x,mix(lo,hi,q),h)
    steps=seq(c.steps(32,18,10,6),.017,.989)
    rows=[]
    for t in steps:
        fade=window(t,.017,.154,.881,1.027)
        rows.append([at(t,mix(.5,q,.69+.31*fade),h*fade+.004) for q,h in (
            (-.06,-.010),(.01,.009),(.094,.018),(.188,.026),
            (.32,.026),(.51,.023),(.749,.026),(.87,.024),(.959,.009),(1.03,-.01))])
    c.m.sheet(rows,lambda i,j: c.paint if j in (0,8) else carbon if j in (1,2,7)
              else mesh if j in (4,5) else cut,Y)
    if c.middle:
        for end,normal in ((0,X),(-1,-X)):
            edge=rows[end]
            c.m.sheet([edge,[v-Y*.038 for v in edge]],carbon,normal)
    if c.lod<3:
        deck=Panel(c,'deck')
        _inlet(c,lambda t,u:deck(.407-.203*t+.019*u,
                .601+.049*t+u*(.026+.085*smooth(t))),c.paint)
    if c.middle:
        sidebadge(p,-start-.125,.817)
        # The shoulder and lower reveal turn faster here than the standard
        # shut line samples. Follow both transitions up to the intake lip.
        end=c.style.rear+(c.style.brow-c.style.rear)*.193
        lo,hi,_=scoop(end)
        p.line([(end,t) for t in seq(8,hi-.012,.994)],.0037,cut,.008,cuts=1)
        p.line([(end-.021*(.836-t)/.368,t) for t in seq(7,.526,lo)],
               .0037,cut,.004,cuts=1)
        # A swept, closed airfoil bridges the scoop, rather than tracking
        # its floor. The root is bonded to the lip beside the wheel arch.
        blade=[]
        for t in steps:
            a=at(t,.012,.004)
            b=at(t,.973,.004)
            point=a.lerp(b,.442+.102*t)
            chord=.015+.026*sin(pi*t)
            size=.008+.014*t
            blade.append([point+Y*(d*chord)+Z*(v*size) for d,v in
                          ((-1.,-.43),(.192,-.89),(.634,-.56),(.731,.22),
                           (.424,.759),(-.231,.831),(-1.,.54))])
        c.m.sheet(blade,lambda i,j: carbon if j in (0,1,6) else c.paint,
                  ring=True,cap=True)
        c.m.tube([row[1] for row in blade],.0027,piano,5)
        if c.near:
            for row in rows[10:-4:2]:
                c.m.tube([v+Y*.006 for v in row[3:7]],.003,steel,5)


def tail_panel(c):
    # Carry the centre of the rear apron up between the round lamps.
    # Its outer ends curl under the black surrounds on the rear wings.
    p=Panel(c,'tail')
    rows=[]
    for u in seq(c.steps(40,24,16,10),-1,1):
        x=abs(u)
        height=.742-.062*smooth((x-.31)/.29)-.018*smooth((x-.72)/.28)
        depth=.019+.012*(1-x*x)
        roll=smooth((x-.888)/.112)
        rows.append([p(u*.969,height+dz,mix(h,-.006,roll)) for dz,h in (
            (-.131,-.007),(-.088,.014),(-.024,depth),(-.009,depth+.003),
            (.001,depth),(.005,depth-.007),(.006,.008))])
    c.m.sheet(rows,lambda i,j: carbon if j==5 else c.paint,-X)
    if c.middle:
        c.m.tube([r[-2] for r in rows],.003,piano,5)
        # Recessed fog light between the central diffuser fences.
        p.well([(-.109,.288),(.109,.288),(.079,.204),(-.079,.204)],
               .13,cut,carbon,h=.049,depth=.009)
        p.patch([(-.087,.277),(.087,.277),(.063,.219),(-.063,.219)],
                ruby,.063,.134,dome=.004)
        if c.near:
            for z,w in ((.235,.057),(.25,.064),(.264,.071)):
                p.line([(-w,z),(0,z),(w,z)],.003,ruby,.07)


def rear_light(c,side):
    # Twin round lamps have a dark central lens and a separate annular
    # emitter. The recessed optic stays legible behind transparent glass.
    p=Panel(c,'tail')
    z=c.style.deck-.125
    for j,u in enumerate((.556,.782)):
        h=z+.006*j
        def rim(r):
            return oval(u,h,r/p.w,r,c.steps(42,23,14,9))
        p.patch(rim(.097),piano,.015,cuts=1)
        p.patch(rim(.086),ruby,.025,cuts=1,dome=.004)
        p.line(rim(.066),.0082,lamp,.035,True,cuts=1)
        if c.middle:
            p.line(rim(.081),.0047,ruby,.036,True,cuts=1)
            p.patch(rim(.05),cut,.033,cuts=1)
            p.patch(rim(.036),smoke,.039,cuts=1,dome=.009)
            p.line(rim(.037),.0027,steel,.041,True,cuts=1)
            p.patch(rim(.023),ruby if j else refl,.049,cuts=1,dome=.003)
            p.line(rim(.022),.003,ruby,.05,True,cuts=1)
            if c.near:
                outer,inner=rim(.081),rim(.071)
                for a,b in zip(outer[::2],inner[::2]):
                    p.line([a,b],.0015,ruby,.042,cuts=1)
            p.patch(rim(.089),lens,.043,cuts=1,dome=.014)
    c.m.socket('TailR' if side>0 else 'TailL',p(.755,z,.06))
