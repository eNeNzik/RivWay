"""Structural modules for bridge spans and tunnel portals, in metres.
The bridge deck and the floor at a bore share the origin of the road frame.
X follows traffic, +Y is the right shoulder, Z points up.
"""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import X,Y,Z,V,pi,cos,sin,TAU,export_variants,coat,shade
from bridgeworks import BEAMS
from landmarks import LANDMARKS

grout=coat(0x434847,.92)
core=coat(0x97968e,.82,tile=2.4)
chalk=coat(0xc3c0b2,.8,tile=3.2)
lip=coat(0xe2dfcd,.65,.09,tile=.8)
algae=coat(0x4a524e,.89)
oxide=coat(0x7c4032,.49,.51)
iron=coat(0x414b52,.49,.57)
truss=coat(0x255365,.48,.53)
flange=coat(0x68838c,.38,.54)
mast=coat(0x536571,.36,.58)
alloy=coat(0xb6c5cb,.32,.73)
wire=coat(0xc8cbbf,.46,.52,.029)
black=coat(0x171c1e,.69,.21)
lamp=coat(0xffe8bc,.22,.17,3.4)
copper=coat(0xd57d26,.42,.26,.089)
ruby=coat(0xff2812,.17,.24,2.8)
safe=coat(0x61ffb3,.21,.19,1.44)
sand=coat(0xe4ae30,.53,.22)
hazard=coat(0xfa7418,.43,.13,.11)
white=coat(0xf1efdc,.41,.14,.21)
green=coat(0x0d594a,.41,.24)

def arch(m,offset,radius,depth,width,mat):
    # Extruded elliptic arch. All spring points are in the road frame.
    n=(64,32,18)[m.lod]
    ry,rz=8.9+radius,5.6+radius
    def curve(x,r):
        return [V((x,(ry+r)*cos(i*pi/n),3.9+(rz+r)*sin(i*pi/n))) for i in range(n+1)]
    a,b=offset-depth*.5,offset+depth*.5
    inside,outside=curve(a,0.),curve(a,width)
    tail,outer=curve(b,0.),curve(b,width)
    m.sheet([inside,outside],mat,-X)
    m.sheet([outer,tail],mat,X)
    m.sheet([inside,tail],mat,lambda i,j: V((0,-cos((j+.5)*pi/n),-sin((j+.5)*pi/n))))
    m.sheet([outside,outer],mat,lambda i,j: V((0,cos((j+.5)*pi/n),sin((j+.5)*pi/n))))
    for sign in [-1,1]:
        m.box((offset,sign*(ry+width*.5),1.282),(depth,width,5.25),mat,.026)

def portal(m):
    # Concrete face, inspection railing and layered rings over the bore.
    n=(48,24,12)[m.lod]
    for x in (-1.392,1.002):
        upper=[V((x,10.7*cos(i*pi/n),14.821)) for i in range(n+1)]
        lower=[V((x,10.7*cos(i*pi/n),3.9+7.39*sin(i*pi/n))) for i in range(n+1)]
        m.sheet([lower,upper],core,X if x>0 else -X)
    for side in (-1,1):
        with m.local(scale=(1,side,1)):
            m.box((0,12.43,4.58),(2.828,3.489,20.496),core,.03)
            m.box((-.27,14.38,4.438),(3.23,.736,19.787),chalk,.052)
            m.box((-.201,11.609,.346),(2.91,4.991,1.139),grout,.041)
            m.box((-1.467,11.518,6.693),(.068,.103,13.216),grout)
            m.box((-1.461,12.578,6.6),(.061,.061,13.112),grout)
            m.box((-1.44,13.587,6.709),(.189,.247,13.489),iron)
            # The buff face wraps around the mouth and conceals the join.
            m.beam((-4.332,17.737,4.12),(-.014,13.865,4.12),.736,12.124,core,.134)
            m.beam((-4.332,17.737,10.273),(-.014,13.865,10.273),.847,.227,lip)
            m.box((-1.646,9.122,1.328),(.628,.613,2.723),sand,.076)
            if m.lod<2:
                for i in range(6):
                    m.box((-1.978,9.122,.219+i*.424),(.054,.624,.187),iron,roll=pi*.101)
                m.box((-1.989,9.15,2.692),(.106,.426,.155),white)
                m.cylinder((-1.618,9.172,3.047),.173,.36,copper)
                m.cylinder((-1.618,9.172,3.244),.135,.146,lamp)
                m.box((-1.661,12.387,3.77),(.443,1.497,1.906),grout,.054)
                m.box((-1.902,12.387,3.77),(.073,1.339,1.772),green,.029)
                with m.local((-1.951,12.387,4.222),scale=(1,side,1)):
                    m.sign((0,0,0),'SOS',.367,white,1.051,-pi/2,True)
                for w,h in ((.534,.147),(.147,.534)):
                    m.box((-1.958,12.387,3.484),(.041,w,h),white)
                for i in range(10):
                    z=.592+1.344*i
                    m.box((-1.588,13.587,z),(.126,.438,.094),alloy)
    m.box((0,0,14.884),(3.653,29.91,.431),chalk,.081)
    m.box((-1.876,0,14.81),(.206,29.877,.093),iron)
    m.box((-1.461,0,12.02),(.193,28.46,.071),grout)
    m.box((-1.687,0,13.239),(.672,16.821,1.481),iron,.061)
    m.box((-2.061,0,13.239),(.099,16.431,1.224),truss)
    if m.lod<2:
        m.sign((-2.144,0,13.241),'RIVWAY   //   TUNNEL',.783,white,14.83,-pi/2,True)
        for i in range(-8,9):
            m.cylinder((-1.073,i*1.759,15.68),.05,1.293,mast,8)
        for z in (15.539,16.211):
            m.cylinder((-1.074,0,z),.05,28.245,alloy,8,Y)
        for y in (-6.691,-2.172,2.172,6.691):
            m.beam((-2.136,y,14.233),(-2.876,y,14.427),.101,.1,iron)
            m.box((-2.87,y,14.311),(.376,1.018,.091),alloy)
            m.box((-2.874,y,14.23),(.27,.88,.09),lamp)
        for i in range(1,22):
            angle=i*pi/22
            m.beam((-2.108,9.92*cos(angle),3.9+6.62*sin(angle)),
                   (-2.108,10.49*cos(angle),3.9+7.19*sin(angle)),.029,.025,grout)
    for x,r,d,w,mat in [(-.51,-.076,3.206,1.932,grout),(-1.64,.056,1.174,.455,chalk),
                        (-1.564,.55,.441,.151,black),(-1.643,.889,.893,.694,chalk),
                        (-1.427,1.673,.409,.18,lip)]:
        arch(m,x,r,d,w,mat)
    # Mark the approaching lane and the opposite direction.
    for y in (-3.69,3.69):
        m.box((-1.108,y,7.605),(.472,1.434,1.313),black,.145)
        m.box((-1.094,y,8.645),(.167,.144,.934),iron)
        if y>0:
            m.box((-1.365,y,7.624),(.063,.147,.851),safe)
            for d in (-1,1):
                m.beam((-1.366,y,7.113),(-1.366,y+.412*d,7.534),.127,.151,safe)
        else:
            for d in (-1,1):
                m.beam((-1.366,y-.416*d,7.169),(-1.366,y+.416*d,8.016),.137,.154,ruby)

def lining(m):
    for side in (-1,1):
        with m.local(scale=(1,side,1)):
            m.box((0,8.475,1.543),(12.12,.114,3.183),chalk)
            for z in (.467,.763,2.731):
                m.box((0,8.393,z),(12.14,.067,.168 if z>.5 else .074),truss if z>.7 else sand)
            m.box((0,8.51,3.253),(12.161,.716,.299),iron)
            if m.lod<2:
                for z in [3.628,3.937,4.214]:
                    m.cylinder((0,8.361,z),.093,12.041,oxide if z<3.8 else mast,8,X)
                for x in (-4.4,-1.4,1.4,4.4):
                    m.box((x,8.352,3.922),(.107,.283,.859),iron)
                    m.box((x,8.349,1.566),(.038,.065,3.099),grout)
                    m.box((x,8.28,1.306),(.153,.11,.316),lamp)
            m.box((0,5.371,7.934),(12.048,.343,.326),iron,roll=.286)
            m.box((0,5.33,7.747),(7.664,.562,.276),alloy,.046 if not m.lod else 0.,roll=.286)
            m.box((0,5.238,7.601),(7.321,.481,.093),lamp,roll=.286)
            if not m.lod:
                for x in (-3.279,-1.514,.0,1.514,3.279):
                    m.box((x,5.273,7.64),(.066,.651,.22),iron,roll=.286)
    arch(m,-5.927,-.19,.263,.262,grout)

def fan(m):
    for side in (-1,1):
        with m.local((0,side*1.72,7.853)):
            m.cylinder((0,0,0),.658,4.163,mast,24,X)
            for dir in (-1,1):
                x=dir*2.057
                m.cylinder((x,0,0),.706,.216,alloy,24,X)
                m.cylinder((x+.115*dir,0,0),.612,.066,black,24,X)
                m.cylinder((x+.162*dir,0,0),.167,.116,flange,16,X)
                if m.lod: continue
                for i in range(9):
                    a=i*TAU/9
                    m.beam((x+.174*dir,.148*cos(a),.148*sin(a)),
                        (x+.163*dir,.58*cos(a+.433),.58*sin(a+.433)),.043,.138,iron)
                m.torus((x+dir*.217,0,0),X,.378,.025,alloy,24,5)
            for x in (-1.724,1.724):
                m.box((x,0,.874),(.208,.291,1.136),iron)
                m.cylinder((x,0,0),.69,.164,iron,20,X)

ASSETS={**BEAMS,**LANDMARKS,
        'TunnelGate':(portal,3),'TunnelRib':(lining,2),'TunnelFan':(fan,2)}
if __name__=='__main__':
    export_variants('Structures',ASSETS,sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ())
