"""RivWay settlements. Each socket is the centre of the finished floor.
The front looks down -Y. Foundation walls are sunk below irregular lots.
"""
import sys
from math import atan2,ceil
from functools import partial
from random import Random
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import X,Y,Z,V,pi,sin,cos,TAU,export_variants,coat,shade,civil
import frontage as wall
import roofing
import village as detailer
import streetscape as street
from architecture import (windows,entrance,cornice,rooftop,downpipe,trim,shutter,sconce,
                          truss,bollard,cabinet,graphite,iron,alloy,white,concrete,
                          seam,rubber,night,glass,orange,amber,green,ice,blue,cobalt,
                          led,red,tin,brick,timber)

lime=wall.finish(wall.RENDER,coat(0xded6b9,.791))
sand=wall.finish(wall.RENDER,coat(0xc79f74,.89))
rust=civil(3,0x91452c,.73,.31)
weather=wall.finish(wall.BOARD,coat(0x885338,.761))
spruce=coat(0x41604d,.53,.09)
slate=coat(0x404754,.583,.21)
cherry=coat(0xb83827,.43,.038)
stain=civil(2,0x57342a,.831)
saffron=coat(0xdf9b48,.62)
marine=coat(0x658391,.645,.16)
ceramic=coat(0xb24c29,.629)
coral=coat(0xe75f39,.452,.164,.231)
jade=coat(0x107375,.367,.358,.126)
sea=coat(0x446177,.387)
ivory=coat(0xf8e9c7,.438,.135)
bronze=coat(0x886945,.391,.591)

def foundation(m,w,d,base=-5,top=0,mat=concrete):
    m.box((0,0,(base+top)*.5),(w,d,top-base),mat,.075)
    m.box((0,0,top-.124),(w+.18,d+.18,.214),shade(mat,1.19))
    if m.lod<2:
        m.box((0,0,top-.271),(w+.09,d+.09,.084),shade(mat,.651))
        for s in (-1,1):
            for j in range(1,ceil(w/3)):
                m.box((w*j/ceil(w/3)-w/2,s*(d*.5+.022),top-1.174),(.048,.046,1.73),seam)
            for j in range(1,ceil(d/3)):
                m.box((s*(w*.5+.022),d*j/ceil(d/3)-d/2,top-1.174),(.046,.048,1.73),seam)

def rail(m,x,y,z,w,mat=graphite,h=1.06,run=0):
    with m.local((x,y,z),yaw=run):
        m.box((0,0,h),(w+.069,.094,.096),mat,.015)
        if m.lod>=2:
            return
        n=max(1,ceil(w/1.55))
        for i in range(n+1):
            m.box((-w/2+i*w/n,0,h/2),(.079,.079,h),mat)
        m.box((0,0,.175),(w,.059,.057),mat)
        if m.lod:
            m.box((0,0,h*.64),(w,.049,.043),mat)
        else:
            for i in range(ceil(w/.182)):
                m.box((-w/2+(i+.5)*w/ceil(w/.182),0,(h+.17)*.5),(.025,.026,h-.196),mat)

def stairs(m,x,y,w,steps,mat=concrete,to=0):
    for i in range(steps):
        m.box((x,y-.158-i*.316,to-.139*i-2.007),(w,.321,4.01),mat,.018)
        if not m.lod:
            m.box((x,y-.296-i*.316,to-.139*i-.009),(w+.031,.061,.026),shade(mat,1.14))

def siding(m,width,y,z,h,paint,vertical=False):
    if m.lod:
        return
    count=ceil((width if vertical else h)/(.324 if vertical else .232))
    for j in range(count):
        dst=(j+.5)/count-.5
        p=(dst*width if vertical else 0,y-.02,z+(0 if vertical else dst*h))
        dim=(width/count-.009,.041,h) if vertical else (width,.043,h/count-.014)
        m.box(p,dim,shade(paint,.931+.103*(.5+.5*sin(j*5.213))),roll=0 if vertical else -.071)
        if vertical:
            m.box((p[0]+width/(2*count),y-.039,z),(.038,.044,h),shade(paint,.84))

def triplex(m,x,y,z,w,h,tint,shutters=False):
    windows(m,x,y-.019,z,w,h,2,ivory,True,.247)
    if m.lod==2:
        return
    m.box((x,y-.128,z+h*.5+.082),(w+.27,.197,.123),ivory,.021)
    if shutters:
        for s in (-1,1):
            sx=x+s*(w*.5+.216)
            m.box((sx,y-.102,z),(.369,.098,h+.043),tint)
            if not m.lod:
                for j in range(9):
                    m.box((sx,y-.163,z+h*((j+.5)/9-.5)),(.304,.047,.082),shade(tint,1.28),roll=.31)
    if not m.lod:
        for s in (-1,1):
            m.box((x+s*w*.248,y-.137,z),(.022,.036,h-.034),ivory)
        m.box((x,y-.145,z-h*.197),(w-.037,.03,.024),ivory)

def gable(m,w,d,base,rise,wall,roof,trim_mat=ivory,over=.57,spaced=.525):
    for s in (-1,1):
        y=s*d*.5
        m.poly([(-w*.5,y,base),(w*.5,y,base),(0,y,base+rise)],wall,s*Y)
        with m.local((0,0,base),scale=(s,1,1)):
            a=V((0,0,rise+.12))
            b=V((w*.5+over,0,.12-2*rise*over/w))
            slope=atan2(2*rise,w)
            with m.local((a+b)*.5,pitch=slope):
                width=(b-a).length+.089
                depth=d+over*2
                roofing.slope(m,width,depth,roof,roof==ceramic,d>16 or (rise<1.81),spaced)
                if m.lod<2:
                    for t in (-1,1):
                        m.box((.018,t*depth*.5,-.08),(width+.049,.104,.31),trim_mat,.014)
            m.box((b.x-.04,0,b.z-.151),(.183,d+over*2+.04,.339),trim_mat)
            if m.lod<2:
                roofing.trough(m,b.x+.154,d+2*over,b.z-.126)
                m.tube([(w*.5+.16,-d*.5+.254,.037),(w*.5+.16,-d*.5+.254,b.z-1.022),
                        (b.x+.14,-d*.5+.254,b.z-.72),(b.x+.14,-d*.5+.254,b.z-.167)],.063,tin,7)
    roofing.crest(m,base+rise+.121,d+over*2,roof)

def flue(m,x,y,z,h):
    m.box((x,y,z+h*.5),(1.007,.733,h),brick,.025)
    m.box((x,y,z+h-.082),(1.159,.938,.197),concrete,.018)
    if m.lod<2:
        for side in (-1,1):
            m.cylinder((x+.24*side,y,z+h+.155),.19,.405,ceramic,12)
            m.cylinder((x+.24*side,y,z+h+.362),.139,.026,night,12)
        if not m.lod:
            for row in range(1,ceil(h/.18)):
                m.box((x,y,z+h-row*.18),(1.012,.738,.018),seam)
                for i in range(3):
                    m.box((x+(i-.954)*.31+.116*(row%2),y-.367,z+h-(row-.5)*.18),(.013,.013,.168),seam)

def porch(m,x,y,z,w,d,base,tint,covered=True):
    m.box((x,y-d*.5,z-.122),(w,d,.244),base,.022)
    if not m.lod:
        for i in range(ceil(w/.243)):
            m.box((x+w*((i+.5)/ceil(w/.243)-.5),y-d*.5,z+.008),(.016,d-.02,.014),shade(base,.5))
    if covered:
        m.box((x,y-d*.51,z+2.865),(w+.28,d+.34,.198),tint,.035,roll=.148)
        m.box((x,y-d-.075,z+2.675),(w+.28,.116,.236),ivory)
    for side in (-1,1):
        u=x+side*(w/2-.172)
        if covered:
            m.box((u,y-d+.17,z+1.31),(.179,.179,2.681),ivory,.016)
            if m.lod<2:
                m.beam((u,y-d+.17,z+1.946),(u-.611*side,y-d+.17,z+2.671),.106,.115,ivory)
        rail(m,u,y-d*.5+.066,z,d-.225,ivory,.882,pi/2)
        rail(m,x+side*(w+1.39)/4,y-d+.17,z,(w-1.81)/2,ivory,.882)
    if z<.94:
        stairs(m,x,y-d,1.92,6,timber,z)
        for side in (-1,1):
            m.box((x+side*(w/2-.172),y-d+.18,z-2.01),(.318,.314,4.04),base)

RESIDENCES={
    'LakeCottage': (8.46,9.16,1,3.139,marine,graphite,cherry),
    'Farmhouse': (11.35,10.92,2,3.382,lime,slate,spruce),
    'AlpineInn': (12.83,15.21,3,4.223,timber,graphite,stain),
    'TimberHouse': (10.46,8.74,2,4.802,weather,spruce,stain),
    'DuneHouse': (14.39,9.86,1,1.932,sand,ceramic,jade),
}

def house(m,name):
    w,d,levels,rise,paint,roof,detail=RESIDENCES[name]
    inn=name=='AlpineInn'
    m.room=wall.HOTEL if inn else wall.HOME
    if name in ('LakeCottage','Farmhouse'):
        paint=wall.finish(wall.BOARD,paint,horizontal=True)
    timbered=name=='TimberHouse' or inn
    hacienda=name=='DuneHouse'
    foundation(m,w+.41,d+.43,top=.251,mat=shade(concrete,.796))
    h=3.224
    height=h*levels+.246
    detailer.cottage(m,w,d,height,inn)
    m.box((0,0,.241+h*levels*.5),(w,d,h*levels+.035),paint)
    gable(m,w,d,height,rise,paint,roof,detail if timbered else ivory,.741 if timbered else .523)
    street.dwelling(m,name,w,d,height,rise,paint,roof,detail,rail)
    if not hacienda:
        flue(m,w*.284,d*.328,height-1.211,rise+1.558)
        if not m.lod: detailer.chimney(m,w*.284,d*.328,height+rise+.351)
    for face in range(4):
        width,depth=(w,d) if face%2==0 else (d,w)
        with m.local(yaw=face*pi/2):
            y=-depth*.5
            front=face==0
            for i in range(levels):
                z=.25+i*h
                if not hacienda:
                    siding(m,width,y,z+h*.5,h,paint,timbered)
                m.box((0,y-.088,z+.084),(width+.158,.181,.164),detail if timbered else ivory)
                for s in (-1,1):
                    m.box((s*(width/2-.031),y-.066,z+h/2),(.18,.171,h),detail if timbered else ivory)
                if front:
                    if i==0 or inn:
                        with m.local((0,-.04,z)):
                            entrance(m,0,y,detail)
                            sconce(m,-1.18,y,2.431)
                    else:
                        triplex(m,0,y,z+1.62,1.41,1.615,detail)
                    count=2
                else:
                    count=max(2,int(width/3.4))
                for j in range(count):
                    u=(-1 if j==0 else 1)*width*.297 if front else width*((j+.5)/count-.5)
                    if ((name in ('LakeCottage','TimberHouse') and face==3 and j==count-1) or
                        (name=='Farmhouse' and face==1 and j==1 and i==0)):
                        with m.local((u,y-.035,z+.177)):
                            street.projecting_window(m,2.526,2.541,ivory,paint,wall.HOME)
                        continue
                    triplex(m,u,y,z+1.622,1.886 if front else 1.58,1.564,detail,not timbered)
                    if front and not m.lod and not inn:
                        detailer.herb_box(m,u,y-.293,z+.643,detail)
                if front and (i==0 or inn):
                    span=w-.41 if inn or name=='Farmhouse' else 4.31
                    porch(m,0,y,z,span,1.883,stain if timbered else graphite,roof,
                          covered=not inn or i==levels-1)
                    if inn and i:
                        rail(m,0,y-1.713,z,1.71,ivory,.882)
                    if inn and i<levels-1:
                        for s in (-1,1):
                            for dx in (.189,.411):
                                m.box((s*(span*.5-dx),y-1.71,z+1.518),(.142,.15,3.12),stain)
            if face%2==0 and rise>2.5:
                triplex(m,0,y,height+rise*.313,1.628,1.21,detail,False)
                if m.lod<2:
                    for s in (-1,1):
                        m.beam((0,y-.12,height+rise-.19),(s*width*.443,y-.12,height+.124),
                               .146,.148,detail)
                    m.box((0,y-.104,height+.121),(w,.128,.169),detail)
            if inn and front and m.lod<2:
                m.box((0,y-2.112,height-.384),(6.39,.273,.721),stain,.043)
                m.sign((0,y-2.278,height-.395),'SUMMIT  LODGE',.435,ivory,5.77,bold=True)
            if face==1:
                m.box((-depth*.246,y-.329,-1.913),(1.394,.942,3.87),concrete)
                cabinet(m,-depth*.246,y-.072)

def farm_building(m,red_barn):
    w,d,h=(14.1,20.3,6.537) if red_barn else (18.734,13.23,4.616)
    walls=wall.finish(wall.BOARD,cherry) if red_barn else wall.finish(wall.SHUTTER,sage_metal,horizontal=True)
    m.room=wall.STORAGE
    beams=ivory if red_barn else graphite
    foundation(m,w+.379,d+.402)
    m.box((0,0,h/2),(w,d,h),walls)
    gable(m,w,d,h,5.433 if red_barn else 1.712,walls,slate,beams,.43,.711)
    for j in range(4):
        width,depth=(w,d) if not j%2 else (d,w)
        with m.local(yaw=pi*j*.5):
            y=-depth*.5
            siding(m,width,y,h*.5,h,walls,True)
            m.box((0,y-.085,.314),(width,.171,.633),concrete)
            m.box((0,y-.082,h-.305),(width,.117,.175),beams)
            for s in (-1,1):
                m.box((s*(width/2-.081),y-.063,h/2),(.256,.191,h),beams)
            if j%2==0 and red_barn:
                m.box((0,y-.107,2.591),(6.728,.111,5.383),night)
                for s in (-1,1):
                    x=s*1.647
                    m.box((x,y-.233,2.596),(3.226,.18,5.131),shade(walls,.872))
                    if m.lod<2:
                        trim(m,x,y-.332,2.596,3.198,5.09,beams,.162,.081)
                        for u in (-1,1):
                            m.beam((x+u*1.488,y-.387,.144),(x-u*1.488,y-.387,5.03),.069,.154,beams)
                        windows(m,s*5.183,y-.053,3.57,1.781,1.471,3,beams)
                        sconce(m,s*3.853,y-.136,4.593)
                m.box((0,y-.331,5.236),(9.427,.361,.156),iron)
                windows(m,0,y-.07,h+1.372,2.692,2.296,3,beams)
                truss(m,-w*.5,w*.5,y-.163,h-.078,.928,12,beams)
                stairs(m,0,y-.433,7.,5)
            elif not j and not red_barn:
                for s in (-1,1):
                    shutter(m,s*4.361,y-.081,5.338,3.818,1 if s>0 else 2,amber)
                entrance(m,0,y-.077)
                stairs(m,0,y-.24,16,4)
            else:
                for k in range(5):
                    x=width*(k-2)*.188
                    windows(m,x,y-.067,h*.61,width*.125,h*.314,3,beams)
    street.farm(m,w,d,h,red_barn)
    if red_barn:
        m.box((0,0,h+6.04),(2.53,2.73,1.878),white)
        for j in range(4):
            with m.local(yaw=j*pi/2):
                m.box((0,-1.374,h+6.11),(1.671,.033,.931),night)
                if not m.lod:
                    for k in range(6):
                        m.box((0,-1.41,h+5.72+.152*k),(1.686,.086,.076),alloy)
        m.lathe((0,0,h+6.94),Z,[(0,2.62),(1.296,.074)],slate,4,True,smooth=False,phase=pi/4)

sage_metal=coat(0x668378,.575,.519)

def ladder(m,x,y,low,high,width=.635):
    if m.lod>=2:
        return
    for s in (-1,1):
        m.cylinder((x+s*width*.5,y,(low+high)*.5),.036,high-low,alloy,7)
    if not m.lod:
        for i in range(ceil((high-low)/.35)):
            m.cylinder((x,y,low+i*.35),.023,width,iron,6,X)

def silo(m):
    r,h=4.32,15.61
    n=12 if m.lod>=2 else 24 if m.lod else 48
    m.cylinder((0,0,-2.32),r+.238,5.21,concrete,n)
    m.cylinder((0,0,h*.5),r,h,alloy,n)
    step=3. if m.lod else .593
    for k in range(1,ceil(h/step)):
        m.cylinder((0,0,k*step),r+.042,.063,tin,n)
    m.lathe((0,0,h),Z,[(0,r+.218),(.168,r+.218),(2.357,.578)],iron,n,True)
    m.cylinder((0,0,h+2.468),.674,.282,alloy,18)
    if m.lod<2:
        for k in range(16):
            d=V((cos(k*pi/8),sin(k*pi/8),0))
            m.box(d*(r+.043)+Z*.5*h,(.113,.18,h),tin,yaw=k*pi/8)
            m.tube([d*(r+.263)+Z*(h+.14),d*.52+Z*(h+2.443)],.055,alloy,6)
        m.box((0,-r-.191,1.473),(2.631,.51,2.952),iron)
        entrance(m,0,-r-.469)
        ladder(m,2.126,-r-.034,.41,h+1.028)
        m.tube([(-2.59,-r+.413,.13),(-2.59,-r+.413,h+.741),(-2.56,-r+.562,h+1.567),
                (0,0,h+3.948),(0,0,h+2.44)],.27,alloy,12)
        for j in range(8):
            m.cylinder((-2.59,-r+.413,1.74+j*1.919),.313,.131,iron,12)


# Street shops use deep reveals and slatted awnings so each casts a
# recognisable shadow when approached from either direction.
def canopy(m,x,y,z,w,d,tint):
    bands=1 if m.lod>=2 else max(5,int(w/.354)|1)
    for i in range(bands):
        k=x+w*((i+.5)/bands-.5)
        mat=tint if i%2==0 else ivory
        m.box((k,y-d*.5,z),(w/bands+.002,d*1.031,.093),mat,roll=.276)
        m.box((k,y-d,z-.141*d-.135),(w/bands+.001,.046,.261),mat)
    if m.lod<2:
        for s in (-1,1):
            k=x+s*(w*.5-.158)
            m.beam((k,y,z-.626*d),(k,y-d,z-.173*d),.038,.052,tin)
            m.cylinder((k,y-.03,z-.124*d),.047,.976*d,tin,8)
        m.box((x,y-d,z-.141*d-.26),(w+.02,.061,.043),shade(tint,.715))

def sidewalk(m,w,d,front=3.2):
    foundation(m,w+2.84,d+1.54)
    with m.local((0,-(d+front)*.5,0)):
        foundation(m,w+2.84,front)
        if not m.lod:
            for i in range(1,ceil(w/1.33)):
                m.box((w*(i/ceil(w/1.33)-.5),0,.006),(.021,front,.015),seam)
    stairs(m,0,-d/2-front,w*.585,5)

def furniture(m,x,y,h=.719):
    m.cylinder((x,y,.051),.263,.084,iron,14)
    m.cylinder((x,y,h*.5),.054,h,tin)
    m.cylinder((x,y,h),.47,.063,timber,24,bevel=.021)
    for s in (-1,1):
        with m.local((x+s*.773,y,0),yaw=s*pi*.5):
            for a in (-1,1):
                for b in (-1,1):
                    m.tube([(.245*a,.249*b,.012),(.199*a,.192*b,.466)],.016,graphite,6)
                m.tube([(.188*a,-.199,.421),(.188*a,-.283,.974)],.022,iron,6)
            m.box((0,0,.439),(.455,.476,.068),rust,.021)
            m.box((0,-.267,.829),(.443,.044,.242),rust,.019,roll=.168)

def shop(m,cafe=False):
    m.room=wall.CAFE if cafe else wall.SHOP
    w,d,h=(15.19,10.68,4.13) if cafe else (21.21,14.51,5.199)
    detailer.market(m,w,d,cafe)
    name='MORNING   TIDE' if cafe else 'SUNSET   MARKET'
    body=lime if cafe else brick
    color=jade if cafe else coral
    sidewalk(m,w,d,4.073)
    street.commercial(m,w,d,h,cafe,color)
    m.box((0,0,h/2),(w,d,h),body)
    m.box((0,0,.337),(w+.14,d+.14,.692),shade(color,.605))
    cornice(m,0,0,h,w+.51,d+.51,graphite,color)
    rooftop(m,w*.24,d*.17,h+.183)
    for j in range(4):
        width,depth=(w,d) if j%2==0 else (d,w)
        with m.local(yaw=j*pi/2):
            y=-depth/2
            for s in (-1,1):
                m.box((s*(width*.5-.177),y-.091,h*.484),(.441,.393,h-.18),ivory,.035)
            if j==0:
                entrance(m,0,y,color)
                for s in (-1,1):
                    x=s*(width*.25+.274)
                    windows(m,x,y,1.788,width*.5-1.979,2.377,5 if cafe else 7,graphite,True,.45)
                    canopy(m,x,y,2.933,width*.5-1.82,1.44,color)
                    sconce(m,s*.98,y,2.531)
                    if not m.lod:
                        if cafe:
                            for i in range(2):
                                furniture(m,s*(2.38+i*2.784),y-2.33)
                        else:
                            for i in range(3):
                                bollard(m,s*(1.288+3.946*i),y-3.39,color)
                m.box((0,y-.19,h-.624),(width-.872,.466,1.021),shade(color,.644),.056)
                m.box((0,y-.433,h-.987),(width-.954,.061,.056),ivory)
                if m.lod<2:
                    m.sign((0,y-.472,h-.589),name,.567,led,width-2.27,bold=True)
                if not cafe:
                    m.box((0,y-.95,h-1.537),(4.035,1.982,.211),color,.091)
                    for s in (-1,1):
                        m.box((s*1.836,y-1.746,1.71),(.224,.22,3.481),graphite,.031)
            elif j==2:
                cabinet(m,width*.213,y)
                shutter(m,-2.13,y,3.332,2.621,1,graphite)
                ladder(m,width*.415,y-.232,.558,h+1.32)
            else:
                windows(m,-width*.177,y,1.788,width*.484,2.046,6,graphite,True)
                canopy(m,-width*.177,y,2.79,width*.50,1.11,color)
                downpipe(m,width*.409,y,h)
                m.box((width*.255,y-.065,2.206),(width*.223,.167,2.631),shade(color,.82))
                if m.lod<2:
                    m.sign((width*.25,y-.196,2.208),'MT' if cafe else 'SM',1.063,ivory,width*.201, bold=True)

def motel(m):
    m.room=wall.HOTEL
    w,d=31.1,10.447
    sidewalk(m,w,d,3.27)
    street.motel(m,w,d,coral)
    m.box((0,0,3.3),(w,d,6.602),sand)
    cornice(m,0,-.93,6.664,w+.213,d+2.913,ivory,coral)
    rooftop(m,9.83,.113,6.853)
    rooftop(m,-8.74,.113,6.853)
    for j in range(2):
        z=3.248*j
        y=-d/2
        m.box((0,y-1.132,z-.066),(w+.076,2.274,.163),ivory)
        for k in range(6):
            x=(k-2.5)*4.923
            with m.local((x,0,z)):
                entrance(m,-1.368,y,jade)
                windows(m,.862,y,1.458,2.53,1.688,3,ivory)
                with m.local(yaw=pi):
                    windows(m,0,y,1.468,2.816,1.716,3,ivory)
                sconce(m,-.436,y,2.413)
                if not m.lod: detailer.inn_numbers(m,-.437,y,1.314)
                if not m.lod:
                    m.sign((-1.37,y-.231,1.836),str((j+1)*100+k+1),.234,white,.868,bold=True)
                m.box((-2.417,y-.914,1.61),(.237,1.91,3.293),coral)
        if j:
            rail(m,0,y-2.185,z,w-.184,ivory)
    for side in (-1,1):
        x=side*(w/2+1.06)
        with m.local((x,0,0),yaw=pi):
            m.box((0,6.33,3.146),(2.132,2.313,.218),ivory)
            for k in range(18):
                m.box((0,5.041-k*.32,3.148-k*.18),(1.977,.334,.207),tin)
            for edge in (-.89,.89):
                for h in (-.26,1.026):
                    m.beam((edge,5.233,3.211+h),(edge,-.656,.03+h),.077,.084,ivory)
                if not m.lod:
                    for k in range(18):
                        m.box((edge,5.122-k*.32,3.64-k*.18),(.053,.056,1.157),jade)
            rail(m,side*.91,6.244,3.26,2.21,ivory,run=pi/2)
            rail(m,0,7.326,3.26,1.919,ivory)
        for j in range(2):
            with m.local((side*w*.5,0,3.25*j),yaw=side*pi/2):
                windows(m,1.388*side,0,1.48,2.482,1.781,4,ivory)
    for side in (-1,1):
        m.box((side*5.82,-5.76,7.24),(.156,.177,2.478),iron)
    m.box((0,-5.76,8.236),(13.729,.583,2.443),jade,.122)
    trim(m,0,-6.065,8.236,13.51,2.29,coral,.137,.157)
    if m.lod<2:
        m.sign((0,-6.141,8.226),'PACIFIC MOTEL',1.214,ivory,12.36,bold=True)

TOWNS={
    'BrickLoft':(18.86,15.61,4,brick,ivory,weather),
    'TideHotel':(23.523,18.77,8,lime,bronze,jade),
    'CityHall':(23.08,17.314,5,sand,ivory,graphite),
    'GlassTower':(27.0,21.24,16,sea,alloy,blue),
    'NorthSpire':(24.643,23.11,22,graphite,marine,cobalt)
}

def tower(m,name):
    w,d,stories,facade,clad,accent=TOWNS[name]
    tall=stories>=14
    spire=name=='NorthSpire'
    deco=name=='CityHall'
    hotel=name=='TideHotel'
    m.room=wall.HOTEL if hotel else wall.HOME if name=='BrickLoft' else wall.OFFICE
    m.entry=wall.LOBBY
    h=3.254 if not tall else 3.728
    roof=4.331+h*stories
    sidewalk(m,w,d,4.56)
    if not tall:
        street.promenade(m,w,d,roof,name,clad,rail)
    cornice(m,0,0,4.231,w+.956,d+.96,clad,accent)
    m.box((0,0,2.084),(w,d,4.186),graphite)
    sections=[(0,stories,0)] if not spire else [(0,12,0),(12,18,1.812),(18,22,3.71)]
    for low,high,gap in sections:
        lw,ld=w-2*gap,d-2*gap
        z0,z1=4.32+low*h,4.32+high*h
        m.box((0,0,(z0+z1)/2),(lw,ld,z1-z0),facade)
        cornice(m,0,0,z1,lw+.841,ld+.841,clad,accent)
        for j in range(4):
            width,depth=(lw,ld) if not j%2 else (ld,lw)
            with m.local(yaw=j*pi*.5):
                y=-depth*.5
                count=round((width-.713)/(1.354 if tall else 3.315))
                pitch=(width-.786)/count
                if low==0:
                    if j==0:
                        for sign in (-1,1):
                            x=(width*.25+.843)*sign
                            windows(m,x,y,2.076,width*.5-3.022,3.585,6,clad,True,.36,wall.LOBBY)
                            entrance(m,sign*.729,y,alloy,pair=0.)
                            if m.lod<2:
                                for k in range(3):
                                    bollard(m,(2.391+k*3.283)*sign,y-3.758,clad)
                        m.box((0,y-1.36,3.239),(7.413,3.064,.379),clad,.061)
                        m.box((0,y-1.326,3.038),(6.89,3.02,.051),led)
                        for sign in (-1,1):
                            m.cylinder((sign*3.21,y-2.624,1.581),.169,3.331,bronze,14)
                        if not m.lod:
                            word={'NorthSpire':'NORTH','GlassTower':'ATLAS','CityHall':'CIVIC  CENTRE',
                                  'TideHotel':'THE  TIDE','BrickLoft':'PIER   08'}[name]
                            m.box((0,y-2.779,3.704),(7.423,.307,.716),graphite,.031)
                            m.sign((0,y-2.959,3.715),word,.468,ivory,6.775,bold=True)
                    else:
                        windows(m,0,y,2.10,width-1.81,3.579,8,clad,True)
                if tall:
                    if m.lod<2:
                        for i in range(count+1):
                            x=(i-count/2)*pitch
                            heavy=i%5==0
                            m.box((x,y-.173,(z0+z1)*.5),(.195 if heavy else .084,.309 if heavy else .179,
                                  z1-z0-.102),clad if heavy else tin)
                            if heavy:
                                m.box((x,y-.351,(z0+z1)*.5),(.042,.04,z1-z0-.063),accent)
                    for i in range(low,high):
                        z=4.33+i*h
                        m.box((0,y-.026,z+h*.567),(width-.738,.091,h*.776),shade(sea,.511))
                        m.box((0,y-.134,z+.389),(width-.173,.288,.259),clad if i%5==0 else graphite)
                        wall.panes(m,0,y-.121,z+h*.567,width-.786,h*.762,count,
                                   wall.OFFICE,sill=.395,dim=.647 if spire else .769)
                        if not m.lod:
                            for k in range(count+1):
                                x=(k-count/2)*pitch
                                if not k%5: continue
                                m.box((x,y-.185,z+h*.518),(.034,.023,h*.879),graphite)
                                m.box((x,y-.201,z+h*.438),(.061,.011,.043),alloy)
                        if m.lod==2 and i%6!=0:
                            continue
                        m.box((0,y-.183,z+h*.762),(width-.643,.069,.081),alloy)
                else:
                    for i in range(stories):
                        z=4.33+i*h
                        if deco or not i%2:
                            m.box((0,y-.154,z+.076),(width+.253,.312,.183),clad)
                        for k in range(count):
                            x=pitch*(k-(count-1)/2)
                            if (not hotel and not deco and j in (0,3) and k in (1,count-2)):
                                with m.local((x,y-.069,z+.271)):
                                    street.projecting_window(m,pitch*.887,h*.807,ivory,weather,wall.HOME)
                                continue
                            if not m.lod:
                                windows(m,x,y,z+h*.524,pitch*.661,h*.63,2,clad,True,.356)
                                m.box((x,y-.237,z+h*.863),(pitch*.744,.466,.162),clad)
                            else:
                                wall.panes(m,x,y-.097,z+h*.524,pitch*.664,h*.642,2)
                            if deco and i==stories-1:
                                with m.local((x,y-.263,z+h*.68)):
                                    street.fanlight(m,pitch*.699,.027,.119,.132,ivory,night)
                            if hotel and (i%3==1 or ((k==1 or k==count-2) and j!=1)):
                                m.box((x,y-.49,z+.167),(pitch*.907,1.061,.149),shade(lime,.85))
                                rail(m,x,y-.963,z+.217,pitch*.894,bronze,.968)
                                for edge in (-1,1):
                                    rail(m,x+pitch*.447*edge,y-.522,z+.217,.877,bronze,.968,pi/2)
                            if deco or k==0:
                                u=x-pitch*.5
                                m.box((u,y-.137,z+h*.5),(.371,.312,h-.071),clad)
                    if not m.lod:
                        downpipe(m,width*.474,y,roof)
                    if j==1 and m.lod<2:
                        for i in range(stories):
                            z=4.489+i*h
                            m.box((0,y-.706,z),(4.275,1.469,.123),iron)
                            rail(m,0,y-1.364,z,4.24)
                            if deco or hotel:
                                ladder(m,1.59,y-1.838,z-.213,z+h+.181)
    s=3.77 if spire else 0.
    detailer.highrise(m,w,d,roof,s,tall)
    m.box((0,0,roof+1.36),(w*.475-s,d*.465-s,2.424),graphite)
    m.box((0,0,roof+2.64),(w*.495-s,d*.484-s,.274),clad)
    for sign in (-1,1):
        rooftop(m,sign*(4.05 if deco else 2.091),0,roof+2.76)
        if m.lod<2:
            m.cylinder((sign*(w/2-s),d*.5-s,roof+.498),.111,.371,red)
    if tall:
        height=13 if spire else 6
        m.cylinder((0,0,roof+height*.5+2.76),.176,height,ivory)
        m.cylinder((0,0,roof+height+2.945),.229,.376,red)
        if m.lod<2:
            m.cylinder((0,0,roof+height*.256+2.76),.296,height*.463,iron)
            for s in (-1,1):
                m.tube([(0,0,roof+height*.792+2.76),(s*w*.174,s*d*.162,roof+2.74)],.027,graphite,5)
    if deco:
        for s in (-1,1):
            for k in range(3):
                u=s*(k*2.61+4.796)
                m.lathe((u,-d*.5-.867,0),Z,[(0,.557),(.411,.518),(.57,.346),
                        (3.517,.326),(3.709,.531),(4.149,.575)],ivory,16,True)
        # Allow the clock to clear the pediment from the road and
        # return both cornices all the way around the belfry.
        m.box((0,0,roof+6.293),(5.298,5.147,9.54),lime)
        for height in (5.687,10.669):
            m.box((0,0,roof+height),(5.827,5.753,.271),ivory)
            m.box((0,0,roof+height+.169),(5.914,5.828,.074),bronze)
        for j in range(4):
            with m.local((0,0,roof+8.243),yaw=j*pi*.5):
                for u in (-2.297,2.297):
                    m.box((u,-2.656,-.096),(.318,.392,4.63),ivory)
                    m.box((u,-2.689,2.101),(.513,.549,.319),clad)
                    if m.lod<2:
                        m.box((u,-2.854,-.096),(.099,.126,3.824),street.stone)
                m.cylinder((0,-2.649,0),1.714,.197,bronze,28,Y)
                m.cylinder((0,-2.813,0),1.531,.157,ivory,28,Y)
                if m.lod<2:
                    for i in range(12):
                        angle=i*pi/6
                        m.box((1.352*cos(angle),-2.895,1.352*sin(angle)),(.22,.053,.087),graphite,pitch=-angle)
                    m.beam((0,-2.994,0),(.879,-2.994,.485),.039,.089,graphite)
                    m.beam((0,-2.994,0),(-.421,-2.994,.782),.04,.126,graphite)
        m.cylinder((0,0,roof+15.743),.076,1.121,bronze,10)
        m.ellipse((0,0,roof+16.313),(.219,.219,.25),bronze,10,6)
        m.lathe((0,0,roof+11.05),Z,[(0,4.375),(.42,4.21),(4.352,.087)],jade,4,True,smooth=False,phase=pi*.25)


def balustrade(m,radius,z,n,h=1.054):
    if m.lod>=2:
        return
    for step in ([h] if m.lod else [h,.48,.139]):
        m.torus((0,0,z+step),Z,radius,.048,iron,n,5)
    for i in range(n):
        angle=i*TAU/n
        m.cylinder((radius*cos(angle),radius*sin(angle),z+h*.5),.049,h,iron,7)

def lighthouse(m):
    detailer.light_tower(m)
    m.room=wall.HOME
    detail=72 if m.lod==0 else 28 if m.lod==1 else 16
    m.cylinder((0,0,-2.872),9.333,6.452,concrete,detail,bevel=.17)
    m.cylinder((0,0,.47),8.367,.424,shade(concrete,.84),detail,bevel=.116)
    steps=[(.573,5.355,concrete),(.769,5.517,ivory),(1.023,5.47,ivory),(1.249,5.037,concrete),
           (1.459,4.553,concrete),(5.635,4.409,ivory),(5.772,4.443,slate),
           (10.934,4.018,cherry),(16.083,3.693,ivory),(21.416,3.327,cherry),
           (26.553,2.794,ivory),(26.855,2.829,iron),(27.233,3.352,ivory),
           (27.806,4.03,ivory),(28.137,4.38,graphite),(28.51,4.387,ivory)]
    for (a,ra,_),(b,rb,mat) in zip(steps,steps[1:]):
        coatwork=wall.finish(wall.RENDER,mat) if b<27 else civil(3,mat.rgb,.51,.21)
        m.lathe((0,0,0),Z,[(a,ra),(b,rb)],coatwork,detail)
    m.cylinder((0,0,28.489),4.394,.127,graphite,detail)
    balustrade(m,4.178,28.566,detail)
    m.cylinder((0,0,28.982),2.694,.972,white,detail)
    m.cylinder((0,0,29.578),2.668,.293,graphite,detail)
    m.cylinder((0,0,29.828),1.472,.283,bronze,detail)
    # The optic turns independently within the copper lantern.
    m.socket('Lens',(0,0,31.102))
    for i in range(12):
        with m.local(yaw=i*pi/6):
            m.cylinder((0,-2.51,31.089),.088,3.251,graphite,8)
            if not m.lod:
                m.tube([(0,-2.515,29.684),(.628,-2.316,31.263),(1.255,-2.179,32.544)],.022,alloy,5)
    for h in (30.091,32.317):
        m.torus((0,0,h),Z,2.506,.069,graphite,detail,6)
    m.cylinder((0,0,32.782),3.096,.349,graphite,detail)
    m.lathe((0,0,32.861),Z,[(0,3.139),(.177,3.351),(.832,2.155),(1.773,1.184),(2.466,.192)],cherry,detail,True)
    m.cylinder((0,0,36.044),.096,2.147,alloy,12)
    m.ellipse((0,0,35.532),(.422,.422,.446),bronze,12,7)
    m.ellipse((0,0,37.119),(.155,.155,.238),red)
    stairs(m,0,-5.113,3.242,9,concrete,.773)
    with m.local((0,0,.784)):
        m.box((0,-4.59,1.472),(2.526,1.178,3.131),ivory)
        entrance(m,0,-5.218,cherry)
        m.box((0,-4.921,3.086),(3.083,1.671,.268),shade(concrete,.91))
        sconce(m,0,-5.196,2.928)
    for i in range(9):
        height=3.228+i*2.651
        radius=4.851-.0722*height
        with m.local(yaw=(i+1)*pi*.511):
            m.box((0,-radius+.133,height),(.932,.362,1.977),white)
            windows(m,0,-radius-.048,height,.681,1.645,1,iron)
    if m.lod<2:
        for i in range(12):
            with m.local(yaw=i*pi/6):
                m.beam((0,-2.873,26.355),(0,-4.191,28.18),.18,.244,graphite)

def reservoir(m):
    h=16.35
    detailer.tank(m,h)
    m.cylinder((0,0,-2.074),8.266,4.818,concrete,24)
    for j in range(8):
        with m.local(yaw=j*pi/4):
            m.cylinder((0,-6.933,.674),.662,.691,concrete)
            m.tube([(0,-6.918,.78),(0,-5.411,h)],.25,iron,12)
            for k in range(4):
                z=.933+k*3.854
                r=6.94-k*.381
                a=V((0,-r,z)); b=V((r*.707,-r*.707,z))
                m.beam(a,b,.176,.213,rust)
                if m.lod<2:
                    m.tube([a,b+V((-.266,.266,3.854))],.064,alloy,6)
                    m.tube([b,a+V((0,.38,3.854))],.064,alloy,6)
    m.cylinder((0,0,h*.5),.798,h,tin,12)
    m.lathe((0,0,h),Z,[(-3.256,.753),(-1.863,4.751),(-.312,5.55),(.2,5.661)],iron,28,True)
    m.cylinder((0,0,h),6.634,.418,graphite,28)
    balustrade(m,6.478,h+.173,36)
    m.cylinder((0,0,h+3.733),5.476,7.689,rust,32)
    m.cylinder((0,0,h+4.117),5.494,2.406,ivory,32)
    for i in range(6):
        m.cylinder((0,0,h+.42+i*1.416),5.677,.149,iron,32)
    m.lathe((0,0,h+7.614),Z,[(0,5.94),(.11,6.011),(2.41,.714)],tin,24,True,smooth=False)
    m.cylinder((0,0,h+10.211),.751,.454,iron)
    ladder(m,0,-7.224,.399,h+1.277)

def firewatch(m):
    m.room=wall.OFFICE
    foundation(m,9.663,9.342)
    for side in range(4):
        with m.local(yaw=side*pi/2):
            m.beam((-4.166,-4.166,0),(-2.939,-2.939,13.841),.371,.323,weather)
            for i in range(4):
                w=4.166-i*.307
                z=i*3.461
                m.beam((-w,-w,z),(w,-w,z),.231,.27,stain)
                for sign in (-1,1):
                    m.beam((-w*sign,-w,z),((w-.306)*sign,.306-w,z+3.461),.139,.186,timber)
            rail(m,0,-4.11,14.083,8.118,stain)
            windows(m,0,-2.998,16.041,5.694,1.896,6,ivory)
            if not m.lod:
                z=side*3.462
                for j in range(18):
                    m.box((-2.617+.279*j,-2.117,z+j*.192),( .304,1.077,.083),stain)
                for run in (-2.573,-1.701):
                    m.beam((-2.89,run,z-.209),(2.454,run,z+3.307),.104,.158,stain)
                    m.beam((-2.72,run,z+.912),(2.41,run,z+4.417),.062,.078,timber)
                    for q in (0,4,9,13,17):
                        m.box((-2.617+.279*q,run,z+.48+q*.192),(.056,.061,1.147),weather)
                m.box((2.29,-2.208,z+3.31),(1.569,1.502,.233),timber)
                m.beam((2.496,-2.233,z+3.12),(3.732-side*.29,-3.782+side*.29,z+3.17),
                       .148,.215,stain)
    m.box((0,0,13.883),(8.53,8.53,.441),stain)
    m.box((0,0,15.621),(5.944,5.944,3.109),saffron)
    m.box((0,0,17.289),(8.65,8.65,.21),white)
    m.lathe((0,0,17.314),Z,[(0,6.281),(1.863,1.161)],spruce,4,True,smooth=False,phase=pi/4)
    m.cylinder((0,0,20.342),.075,3.72,tin)
    m.cylinder((0,0,22.174),.138,.271,red)

def turbine(m):
    detailer.mill(m)
    m.room=wall.STORAGE
    n=64 if m.lod==0 else 22 if m.lod==1 else 16
    m.cylinder((0,0,-2.773),5.626,6.22,concrete,n)
    m.lathe((0,0,0),Z,[(0,2.785),(1.752,2.472),(17.18,2.18),(39.49,1.711),(65,1.388)],
            ivory,n,True)
    if m.lod<2:
        for z,r in ((2.14,2.496),(17.18,2.196),(39.49,1.746),(63.76,1.472)):
            m.cylinder((0,0,z),r,.151,tin,n)
        entrance(m,0,-2.52)
        stairs(m,0,-2.72,1.733,6)
    m.box((0,.517,65.711),(3.957,7.31,3.71),white,.554)
    m.cylinder((0,0,67.8),.208,.573,red,12)
    m.cylinder((0,-3.329,65.711),1.852,.672,graphite,n,Y)
    if not m.lod:
        m.box((0,2.863,67.676),(3.081,1.237,.372),alloy,.091)
        for s in (-1,1):
            for j in range(16):
                m.box((s*1.972,1.895+.1*j,65.78),(.084,.048,1.841),iron)
    m.lathe((0,-3.688,65.711),-Y,[(0,1.794),(.83,1.816),(1.723,1.435),(2.537,.791),(2.68,.111)],white,n,True)

def rotor(m):
    # The origin of this separate mesh is the drive shaft.
    for i in range(3):
        with m.local(pitch=TAU*i/3):
            rows=[]
            for z,w,t,f in [(1.284,.916,.978,0),(2.354,.921,.857,.1),
                            (6.519,2.197,.476,.287),(13.,1.884,.336,.391),
                            (27.,1.15,.192,.562),(30.,.958,.139,.618),
                            (33.61,.175,.097,.766)]:
                n=12 if not m.lod else 6
                row=[(w*cos(j*TAU/n)-.31*w,t*sin(j*TAU/n)+f+.09*w*cos(j*TAU/n),z) for j in range(n)]
                rows.append(row)
            m.sheet(rows,lambda k,j:coral if k==5 else white,ring=True,cap=True)

def cargo(m,paint):
    x,y,z=12.19,2.437,2.597
    paint=civil(3,paint.rgb,.596,.352)
    m.box((0,0,z/2),(x,y,z),paint,.04)
    for s in (-1,1):
        m.box((0,y*s*.5,z-.064),(x+.034,.119,.151),shade(paint,.742))
        m.box((0,y*s*.5,.086),(x+.034,.114,.171),shade(paint,.656))
        if m.lod<2:
            for i in range(46):
                m.box((x*((i+.5)/46-.5),s*y*.498,z*.5),(.117,.123,z-.234),shade(paint,1.053))
        with m.local((x*s*.5,0,0),yaw=pi*.5*s):
            for k in (-1,1):
                m.box((k*.598,-.037,z*.5),(1.175,.109,z-.114),shade(paint,.866))
                if m.lod<2:
                    trim(m,k*.603,-.092,z/2,1.208,z-.042,paint,.125,.161)
                    m.cylinder((k*.626,-.176,z*.496),.041,2.423,alloy,7)
                    m.box((k*.478,-.222,1.116),(.425,.081,.079),tin)
            if not m.lod:
                m.sign((0,-.219,2.062),'RW  -  11571',.134,white,1.13)
        if not m.lod:
            m.sign((0,y*s*.526,z*.529),'H A R B O R',.524,ivory,6.81,yaw=0 if s<0 else pi,bold=True)

def cargo_yard(m):
    foundation(m,18.722,14.31)
    for i in range(4):
        for j in range([1,3,2,2][i]):
            with m.local((.471*sin(1.1*i+2*j),(i-1.5)*2.942,j*2.617)):
                cargo(m,[marine,rust,green,saffron][(i+j*3)%4])


def path_tile(m,drive):
    # Length from -2 to +2. Placement stretches each lane between the last
    # stair and the shoulder, accounting for the local change in elevation.
    w=4.86 if drive else 1.853
    body=wall.finish(wall.SCREED,coat(0x69635d,.853)) if drive else concrete
    m.box((0,0,-2.236),(w,4.,4.472),body)
    for s in (-1,1):
        m.box((s*w*.5,0,-.112),(.157,4.,.306),shade(body,1.187))
    if m.lod==0:
        for k in range(9):
            if drive:
                for side in (-1,1):
                    m.box((side*.874,(k-4)*.444,.003),(.356,.451,.012),
                          shade(body,.851+.011*(k%3)))
            else:
                m.box((0,(k-4)*.447,.003),(w-.18,.007,.009),seam)
                m.box(((-.339 if k%2 else .339),(k-4)*.447-.218,.003),(.022,.441,.008),seam)

def tread(m):
    # 33 cm going, 17 cm rise. The back overlaps the inclined stone
    # stringer. Only the front edge has a lip and non-slip grooves.
    cast=wall.finish(wall.SCREED,coat(0xa29784,.839))
    m.box((0,.002,-.109),(1.86,.337,.21),cast,.006)
    m.box((0,-.012,-.023),(1.874,.358,.046),shade(cast,1.093),.005)
    if m.lod<2:
        m.box((0,-.178,-.054),(1.859,.011,.016),seam)
        if not m.lod:
            for j in range(3):
                m.box((0,-.17+j*.017,.0016),(1.836,.008,.0033),rubber)
            for s in (-1,1):
                m.box((s*.757,-.11,.001),(.178,.023,.002),shade(cast,.727))


def hand_post(m):
    from steelwork import bolt
    n=(18,10,6)[m.lod]
    m.cylinder((0,0,.448),.029,.927,iron,n)
    m.cylinder((0,0,.017),.083,.043,iron,n,Z,.005)
    if m.lod<2:
        m.lathe((0,0,0),Z,[(.034,.061),(.052,.046),(.162,.039),(.193,.046),
               (.209,.042),(.224,.027)],iron,n,True)
        for z in (.517,.912):
            m.cylinder((0,0,z),.043,.074,iron,n,Z,.007)
            m.cylinder((0,0,z-.043),.037,.014,alloy,n,Z,.002)
    if not m.lod:
        for j in range(4):
            a=(j+.5)*pi/2
            bolt(m,(.061*cos(a),.061*sin(a),.039),Z,.009,alloy)


def hand_rail(m):
    # The post heads hide the sockets. No internal end caps.
    m.lathe((0,0,0),X,[(-.501,.025),(.501,.025)],iron,(16,9,6)[m.lod])


def mailbox(m):
    m.box((0,0,-1.04),(.118,.122,4.348),timber)
    m.box((0,0,1.093),(.198,.616,.083),stain,.013)
    m.box((0,0,1.252),(.313,.588,.249),shade(marine,.662),.038)
    m.cylinder((0,0,1.323),.151,.592,shade(marine,.661),15,Y,bevel=.012)
    m.box((.163,0,1.435),(.037,.048,.308),coral)
    m.box((.169,.077,1.586),(.041,.174,.097),cherry)
    if not m.lod:
        m.box((0,-.307,1.314),(.276,.048,.178),ivory,.027)
        m.box((0,-.345,1.335),(.079,.045,.037),tin,.016)

def planter(m):
    m.box((0,0,-1.518),(1.548,1.168,4.041),concrete,.078)
    m.box((0,0,.468),(1.646,1.234,.179),ivory,.044)
    m.box((0,0,.559),(1.442,1.061,.036),stain)
    if not m.lod:
        detailer.path_garden(m)
        return
    r=Random(56)
    for i in range(7):
        p=V((r.uniform(-.61,.61),r.uniform(-.418,.418),.67))
        m.ellipse(p,(.239,.273,.348),shade(spruce,r.uniform(.883,1.614)),6,4)


def pallets(m):
    m.box((0,0,-1.854),(2.352,1.611,3.711),concrete)
    for i in range(5):
        with m.local((.073*sin(i*4),0,i*.261),yaw=.081*cos(i*3)):
            for x in (-.821,0,.821):
                m.box((x,0,.127),(.181,1.458,.226),timber)
            for j in range(6):
                m.box((0,(j-2.5)*.246,.213),(2.118,.219,.084),shade(timber,.827+.102*(j%4)))
                if not m.lod:
                    for s in (-1,1):
                        m.cylinder((s*.821,(j-2.5)*.246,.256),.012,.016,iron,6)

RECIPES={name:(partial(house,name=name),3) for name in RESIDENCES}
RECIPES.update({'RedBarn':(partial(farm_building,red_barn=True),3),'PackingShed':(partial(farm_building,red_barn=False),3),
                'GrainSilo':(silo,3)})
RECIPES.update({'HarborCafe':(partial(shop,cafe=True),3),'Market':(shop,3),'RoadMotel':(motel,3)})
RECIPES.update({name:(partial(tower,name=name),3) for name in TOWNS})
RECIPES.update({'LightHouse':(lighthouse,3),'WaterTank':(reservoir,3),'Lookout':(firewatch,3),
                'WindTower':(turbine,3),'WindBlade':(rotor,2),'Containers':(cargo_yard,3)})
RECIPES.update({'StoneTread':(tread,3),'StairPost':(hand_post,3),'StairRail':(hand_rail,3)})
RECIPES.update({'Walkway':(partial(path_tile,drive=False),2),'YardLane':(partial(path_tile,drive=True),2),
                'LetterBox':(mailbox,2),'Planter':(planter,2),'Pallets':(pallets,2)})
if __name__=='__main__':
    export_variants('Districts',RECIPES,sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ())
