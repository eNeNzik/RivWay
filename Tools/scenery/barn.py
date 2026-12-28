"""Racer hideout. Plank-by-plank machine shed with a circular tile vault.

Local coordinates are metres. The street line, yaw and wheel stop come
from the same driveway socket as every other service plot on the island.
"""
from math import asin, cos, pi, sin, sqrt
from random import Random
from kit import X,Y,Z,V,TAU,coat,shade,civil
import frontage as wall
import architecture as form

W,D,FRONT=5.61,13.22,6.16
RADIUS,CENTRE=6.4,1.59
ANG=asin((W+.32)/RADIUS)
SPRING=CENTRE+sqrt(RADIUS**2-W**2)
JAMB,LINTEL=2.58,4.01
LOFT,BOTTOM,TOP=1.372,5.184,6.94

cedar=wall.finish(wall.BOARD,coat(0xaa9a84,.846),tile=2.366)
ash=wall.finish(wall.BOARD,coat(0x857c6e,.866),tile=1.848)
frame=wall.finish(wall.BOARD,coat(0x8b7158,.809),True,tile=1.628)
ochre=wall.finish(wall.CLAY,coat(0xb6684b,.793))
oldbrick=wall.finish(wall.BRICK,coat(0x985436,.836),tile=1.867)
lime=coat(0xa09380,.95)
rust=civil(0,0x7b4430,.757,.487)
bar=civil(0,0x534736,.55,.674)
iron=civil(0,0x3b3937,.509,.481)
alloy=civil(0,0xb9b8ad,.374,.722)
glow=coat(0xff923b,.663,.0,1.58)
bulb=coat(0xffd17c,.411,0.,4.77)
smoke=coat(0x292731,.847,ao=.25)
black=coat(0x171610,.88,ao=.39)
dirt=coat(0x887962,.976,ao=.847,tile=1.35)
plaster=coat(0xc7b8a3,.811)
teak=coat(0x544233,.851)

def vault(a,y,extra=0.):
    r=RADIUS+extra
    return V((r*sin(a),y,CENTRE+r*cos(a)))

def arch(m):
    # Continuous dark sarking behind the small gaps between fired tiles.
    count=(68,32,20)[m.lod]
    sections=[-ANG+2*ANG*i/count for i in range(count+1)]
    m.sheet([[vault(a,y) for a in sections] for y in (-.34,D+.31)],
            shade(ochre,.815),Z)
    m.sheet([[vault(a,y,-.094) for a in sections] for y in (-.34,D+.31)],frame,-Z)
    for y,n in ((-.354,-Y),(D+.32,Y)):
        m.sheet([[vault(a,y,t) for a in sections] for t in (-.133,.017)],frame,n)
        if m.lod!=2:
            m.tube([vault(a,y+n.y*.013,-.11) for a in sections],.029,shade(cedar,1.13),7)
            m.tube([vault(a,y+n.y*.021,.018) for a in sections],.027,rust,7)
    r=Random(4297)
    # Each course overlaps the next by 23 mm. The radial lips and rolled
    # tiles read clearly at the eaves, particularly from the side road.
    for side in (-1,1):
        edge=vault(side*ANG,0.,-.045)
        m.box((edge.x,D*.5,edge.z),(.066,D+.675,.107),shade(ochre,.66))
        if m.lod==2:
            continue
        for j in range(18):
            m.beam(vault(side*ANG,.035+j*(D-.07)/17,-.105),
                   (side*(W-.084),.035+j*(D-.07)/17,SPRING-.396),
                   .104,.13,frame)
        bands=21
        cols=62
        def at(i,a,b,offset):
            return vault(side*(i+a)*ANG/bands,b,offset)
        if m.lod:
            for i in range(1,bands+1):
                p,q=at(i,0,-.354,.021),at(i,0,D+.327,.021)
                m.beam(p,q,.039,.053,shade(ochre,.88))
            for k in range(cols):
                m.tube([vault(a,-.347+(k+.5)*(D+.67)/cols,.009) for a in sections
                        if a*side>=0],.046,shade(ochre,1.13),5,False)
            continue
        for i in range(bands):
            step=(D+.64)/cols
            for k in range(cols):
                start=-.345+k*step
                depth=r.uniform(-.008,.008)
                top=r.uniform(-.019,.018)
                tint=shade(ochre,r.uniform(.813,1.19))
                prof=((0,.011),(.232,.019),(.466,.009),(.556,.021),(.687,.064),(.817,.069),
                      (.948,.043),(1.,.011))
                def course(t,h):
                    return [at(i,t,start+step*u,h+z+depth) for u,z in prof]
                low=1.018+top
                lines=[course(-.054,.002),course(.938,.039),course(low,.043)]
                m.sheet(lines,tint,Z)
                m.sheet([lines[-1],course(low,-.002)],shade(tint,.788),V((side,0,-.62)),smooth=False)
                if k==0 or k==cols-1:
                    end=0 if k==0 else -1
                    m.sheet([[line[end] for line in lines],
                             [at(i,t,start+(0 if k==0 else step),-.003) for t in (-.054,.938,low)]],
                            tint,-Y if k==0 else Y,smooth=False)
    if m.lod==2:
        m.cylinder((0,D*.5,CENTRE+RADIUS+.046),.143,D+.772,shade(ochre,.82),9,Y)
    else:
        for j in range(35):
            z=CENTRE+RADIUS+.054
            m.lathe((0,-.192+j*(D+.35)/34,z),Y,[(-.207,.154),(-.175,.15),(-.154,.138),(.218,.117)],
                    shade(ochre,r.uniform(.837,1.107)),12,True,.866)
            if j in (0,34):
                m.cylinder((0,-.403 if j==0 else D+.385,z),.104,.009,shade(ochre,.38),12,Y)

def masonry(m,x,y,w,r):
    m.box((x,y,.436),(w,.225,.874),oldbrick)
    m.box((x,y,.869),(w+.025,.267,.099),shade(lime,.82),.014)
    if m.lod: return
    for j in range(9):
        n=round(w/.284)
        for b in range(n+1):
            # Break up the wall with repointed courses, mineral bloom,
            # wedge-shaped spalls and recessed bricks in the bottom rows.
            u=max(-w*.5,-w*.5+(b-(.5 if j%2 else 0))*w/n)+x
            v=min(w*.5,-w*.5+(b+1-(.5 if j%2 else 0))*w/n)+x
            if v-u<.054 or r.random()>.58: continue
            mm=shade(oldbrick,r.uniform(.723,1.19)) if r.random()>.27 else shade(lime,r.uniform(.72,1.17))
            m.box(((u+v)*.5,y-.114,.05+j*.091),(v-u-.016,r.uniform(.009,.022),.083),mm,
                  roll=r.uniform(-.031,.029))

def timber_panel(m,x,y,width,a,b,r,wood=cedar,stub=False):
    if b-a<.014: return
    m.box((x,y,(a+b)*.5),(width-.004,.106,b-a),shade(wood,r.uniform(.796,1.187)))
    if m.lod: return
    # Splits, nail heads and the sun-bleached edge of a sawn board.
    m.box((x+width*.47,y-.054,(a+b)*.5),(.01,.004,b-a),
          shade(wood,r.uniform(1.08,1.23)))
    for z in (a+.099,b-.092):
        if z<a or z>b or stub: continue
        u=x+r.uniform(-.068,.068)
        m.cylinder((u,y-.058,z),.012,.012,iron,7,Y)
        m.cylinder((u,y-.066,z),.006,.004,rust,6,Y)
    for j in range(r.randrange(4)):
        u=x+r.uniform(-.383,.383)*width
        z=a+(b-a)*r.uniform(.015,.79)
        height=min(b-z,r.uniform(.099,.946))
        off=r.uniform(.009,.028)
        m.poly([(u,y-.056,z),(u+.004,y-.056,z),(u+off,y-.056,z+height)],
               shade(wood,r.uniform(.41,.8)),-Y)

def gable(m,front):
    r=Random(196+int(front))
    # Split boards at the real openings. They are visible from outside,
    # through the cracked transom and through the gap in the two doors.
    total=54 if m.lod<2 else 16
    cuts=sorted(set([-W+2*W*k/total for k in range(total+1)]+[-JAMB,JAMB,-LOFT,LOFT]))
    for l,h in zip(cuts,cuts[1:]):
        x=(l+h)/2
        edge=max(abs(l),abs(h))
        roof=CENTRE+sqrt(RADIUS**2-edge**2)-.038
        base=LINTEL if front and abs(x)<JAMB else .883
        rows=[(base,roof)]
        if front and abs(x)<LOFT: rows=[(base,BOTTOM),(TOP,roof)]
        for a,b in rows:
            timber_panel(m,x,.005,h-l,a,b,r)
        if not m.lod:
            m.poly([(l,-.046,roof),(h,-.046,roof),
                    (h,-.046,CENTRE+sqrt(RADIUS**2-h*h)-.011),
                    (l,-.046,CENTRE+sqrt(RADIUS**2-l*l)-.011)],frame,-Y)
    if front:
        for s in (-1,1):
            masonry(m,s*(JAMB+W)*.5,.012,W-JAMB,r)
            m.box((s*JAMB,.024,2.066),(.159,.254,4.13),shade(ash,.83))
    else:
        masonry(m,0,.012,W*2,r)
        form.fit.vent(m,0,-.048,5.799,1.414,1.097,iron)
    for s in (-1,1):
        m.box((s*(W-.038),-.031,SPRING*.5),(.201,.205,SPRING),frame,.011)
    if not front and m.lod<2:
        m.box((0,-.082,SPRING-.436),(W*2,.089,.133),frame)
    m.box((0,.133,SPRING-.365),(W*2,.225,.275),teak)

def sash(m,w,h,n,k,loft=False):
    # Glass is set behind wooden putty beads. A few broken panes open
    # into the actual pitched loft, with individual shards at the frame.
    r=Random(857 if loft else n)
    panes=(0x423c35,0x393939,0x444644,0x685139,0x585449,0x62584b,0x574538)
    if not loft:
        wall.panes(m,0,.005,0,w,h,n,wall.BAY,1.96,dim=.783)
    for j in range(n):
        x=-w*.5+(j+.5)*w/n
        for i in range(k):
            z=-h*.5+(i+.5)*h/k
            broken=loft and (j,i) in ((1,1),(2,1),(3,1),(4,2),(3,0))
            colour=coat(r.choice(panes),.636,0,r.uniform(.05,.218))
            if broken and m.lod<2:
                if (j,i)==(2,1): continue
                a=w/n*.5
                b=h/k*.5
                # The frame is viewed from either side, so the broken
                # edges carry front and back faces.
                sign=-1 if i==0 else 1
                for s,e in ((1,.106),(-1,.356 if i!=1 else .623)):
                    p=(x+s*a,.018,z+sign*b)
                    q=(x+s*a,.018,z-sign*b)
                    v=(x+s*a*e,.018,z+sign*b*r.uniform(.027,.881))
                    t=(x+s*.66*a,.018,z+sign*b)
                    for view in (-Y,Y):
                        m.poly([p,q,v,t],colour,view)
                    if not m.lod:
                        m.beam(q,v,.007,.006,shade(plaster,.762))
                        m.beam(v,t,.006,.006,shade(plaster,.542))
            else:
                m.box((x,.027,z),(w/n,.019,h/k),colour)
            if not m.lod and not broken:
                m.box((x,.016,z+h/k*.427),(w/n,.006,.063),shade(colour,.617))
    for j in range(n+1):
        m.box((-w*.5+w*j/n,-.014,0),(.038 if j%3 else .052,.082,h),teak)
    for i in range(k+1):
        m.box((0,-.02,h*(i/k-.5)),(w,.091,.044),teak)
    for s in (-1,1):
        m.box((s*(w*.5+.043),-.025,0),(.116,.238,h+.27),cedar,.008)
        m.box((0,-.055 if s>0 else -.094,s*(h*.5+.059)),(w+.288,.216 if s>0 else .345,.112),frame,.014)
    if m.lod: return
    for j in range(1,n,3):
        m.box((-w*.5+j*w/n-.039,-.064,0),(.041,.031,h),shade(ash,1.19))
    m.box((0,-.165,h*.5+.133),(w+.33,.157,.033),rust,roll=.17)

def flank(m):
    r=Random(13)
    masonry(m,0,.009,D,r)
    openings=(-4.22,0.,4.22)
    span=1.38
    low=2.256
    high=3.677
    cuts=set([-D*.5+j*D/(64 if m.lod<2 else 12) for j in range(65 if m.lod<2 else 13)])
    for u in openings:
        cuts.update((u-span,u+span))
        with m.local((u,0,(low+high)/2)):
            sash(m,span*2,high-low,5,2)
    cuts=sorted(cuts)
    for u,v in zip(cuts,cuts[1:]):
        x=(u+v)*.5
        if v-u<.007: continue
        if min(abs(x-t) for t in openings)<=span:
            timber_panel(m,x,0,v-u,.866,low,r)
            timber_panel(m,x,0,v-u,high,SPRING,r)
        else:
            timber_panel(m,x,0,v-u,.866,SPRING,r)
    for x in (-D*.5,-2.1,2.09,D*.5):
        m.box((x,-.047,SPRING*.5),(.143,.156,SPRING+.07),ash,.012)
        m.box((x,-.048,.473),(.164,.199,.946),oldbrick)
    m.box((0,-.08,SPRING-.157),(D+.23,.096,.31),frame)
    m.box((0,-.095,.942),(D,.131,.095),frame,.017)
    if m.lod==2: return
    for x in (-D*.5+.34,D*.5-.414):
        m.tube([(x,-.151,.182),(x,-.195,3.7),(x,-.401,4.041)],.061,bar,9)
        m.tube([(x,-.151,.205),(x,-.261,.145),(x,-.393,.133)],.07,rust,9,False)
        for z in (.37,1.5,2.71,3.66):
            m.box((x,-.085,z),(.164,.218,.054),rust)
    m.cylinder((0,-.392,4.08),.084,D+.76,bar,13,X)

def lamp(m,x,y,z,interior=False):
    with m.local((x,y,z)):
        if not interior:
            m.cylinder((0,-.034,.312),.129,.089,iron,14,Y)
            m.tube([(0,0,.327),(0,-.157,.414),(0,-.34,.452),(0,-.462,.421),
                    (0,-.53,.339),(0,-.536,.22)],.029,bar,8)
        else:
            m.tube([(0,-.53,.18),(0,-.53,.66)],.016,iron,6)
        p=V((0,-.533,0))
        m.lathe(p,Z,[(-.012,.31),(.031,.304),(.128,.121),(.154,.087),(.241,.078)],bar,24,True)
        m.cylinder(p-Z*.014,.288,.017,glow,24)
        m.torus(p,-Z,.312,.013,rust)
        m.ellipse(p-Z*.051,(.101,.101,.106),bulb)
        if not m.lod:
            m.torus(p+Z*.196,Z,.082,.009,rust)

def doors(m):
    r=Random(1701)
    start=.167
    span=2.603
    m.box((0,-.194,LINTEL+.138),(8.094,.183,.186),teak,.012)
    m.box((0,-.317,LINTEL+.088),(8.299,.059,.068),iron)
    m.box((0,-.355,LINTEL+.121),(8.294,.046,.028),rust)
    for s in (-1,1):
        m.box((s*3.98,-.266,LINTEL+.13),(.084,.241,.244),iron)
        with m.local((s*(start+span*.5),-.155,.056),scale=(s,1,1)):
            m.box((0,.032,1.97),(span,.051,3.931),black)
            for j in range(12):
                timber_panel(m,((j+.5)/12-.5)*span,-.034,span/12,.016,3.964,r,
                             ash if j%7 else cedar,True)
            for f in (-1,1):
                u=f*(span-.18)*.5
                m.box((u,-.135,1.992),(.18,.123,3.939),cedar,.006)
                for z in (.161,1.909,3.776):
                    if not m.lod:
                        m.box((u,-.209,z),(.144,.024,.162),bar,.009)
                        for l in (-.041,.041):
                            m.cylinder((u+l,-.229,z),.018,.027,iron,7,Y)
                if m.lod==2: continue
                hanger=u*.842
                m.box((hanger,-.18,3.937),(.103,.063,.45),bar,.011)
                m.cylinder((hanger,-.183,4.145),.104,.087,iron,14,Y)
                m.cylinder((hanger,-.239,4.145),.046,.034,rust,10,Y)
                m.cylinder((hanger,-.266,4.145),.021,.035,alloy,6,Y)
                m.cylinder((hanger,-.219,3.823),.03,.041,iron,6,Y)
            for z in (.149,1.924,3.841):
                m.box((0,-.148,z),(span,.124,.174),frame,.009)
            m.beam((-1.11,-.125,2.011),(1.119,-.125,3.765),.117,.161,frame)
            m.beam((1.114,-.125,.235),(-1.119,-.125,1.84),.117,.167,frame)
            if m.lod<2:
                m.box((-1.031,-.14,1.817),(.217,.152,.314),bar,.014)
                m.tube([(-1.087,-.211,1.71),(-1.087,-.313,1.726),
                        (-1.087,-.321,1.913),(-1.087,-.213,1.919)],.027,iron,10)
    with m.local((0,.021,(TOP+BOTTOM)/2)):
        sash(m,LOFT*2,TOP-BOTTOM,6,3,True)
    lamp(m,0,-.104,4.477)
    if not m.lod:
        m.tube([(-4.158,-.066,4.804),(-.364,-.075,4.78),(-.308,-.107,4.768),
                (0,-.152,4.806)],.012,bar,6)
    # Bounce under the sconce, on the running rail and down the door gap.
    for s in (-1,1):
        m.box((s*start,-.196,2.03),(.011,.092,3.786),shade(glow,.579))
    m.box((0,-.372,LINTEL+.141),(1.09,.019,.018),shade(glow,.708))

def internals(m):
    if m.lod==2:
        m.box((0,D*.5,2.22),(W*2-.21,D-.64,4.423),black)
        return
    m.box((0,D*.5,4.446),(W*2-.23,D-.18,.182),frame)
    for x in (-3.4,0,3.4):
        m.box((x,D*.5,4.224),(.218,D-.11,.391),teak)
    m.box((0,D*.5,.011),(W*2-.15,D+.063,.072),shade(form.concrete,.672))
    lamp(m,0,1.861,3.581,True)
    m.box((0,6.031,1.16),(4.749,1.366,2.32),iron,.025)
    for j in range(6):
        u=(j-2.5)*.742
        m.box((u,5.334,1.15),(.698,.08,2.16),rust,.028)
        m.box((u+.22,5.28,1.07),(.066,.043,.297),alloy)
    for i in (-1,1):
        m.box((i*1.57,2.,2.),(.277,.419,4.061),shade(rust,1.34))
        m.box((i*1.57,2.,2.241),(.396,.476,.238),bar)
    if m.lod: return
    for j in range(5):
        y=1.048+j*2.78
        m.box((0,y,4.855),(W*1.984,.18,.18),ash)
        for s in (-1,1):
            m.beam((s*4.134,y,4.852),(0,y,7.838),.148,.178,frame)
            m.beam((s*2.2,y,4.84),(s*2.2,y,6.515),.131,.165,frame)
            m.beam((s*1.319,y,4.84),(0,y,6.891),.113,.147,frame)
        m.box((0,y,6.282),(.151,.174,3.151),ash)
    m.box((0,3.742,7.263),(2.516,.303,.051),shade(glow,.57))
    form.fit.reel(m,-1.533,1.726,2.11)
    form.fit.extinguisher(m,1.55,1.791)
    for x in (-2.8,3.81,4.65):
        form.wheel_stack(m,x,2.108,4)

def chequers(m):
    # Draped, weathered racing flag. The loose threads are anchored to
    # the bottom hem, mounted right of the sliding doors (local -X).
    r=Random(118)
    n=(5,2,1)[m.lod]
    cols,rows=9,7
    def pt(j,i):
        v=i/(rows*n)
        u=j/(cols*n)
        wav=sin(u*pi)
        droop=.293*wav+.149*u
        ripple=sin(u*22+v*1.54)*.058+sin(u*9-v*1.94)*.051
        return V((-3.252-1.821*u+.049*v*sin(u*8+v),-.405-wav*(.206+ripple*1.39)-.036*v,
                  3.969-droop-1.437*v+.032*wav*cos(u*13+v*5)))
    tints=[shade(black,1.71),shade(plaster,.969)]
    def cloth(i,j):
        b=tints[(i//n+j//n)%2]
        return shade(b,.842+.138*sin((j/n)*1.946-i/(n*6))+.042*r.random())
    grid=[[pt(j,i) for j in range(cols*n+1)] for i in range(rows*n+1)]
    for face in (-Y,Y):
        m.sheet(grid,cloth,face)
    for j in (0,cols*n):
        p=pt(j,0)
        m.tube([p,p+.344*Y],.023,iron,7)
        m.torus(p,Y,.042,.013,bar,12,6)
    if m.lod: return
    m.tube(grid[0],.011,plaster,6)
    for j,q in enumerate(grid[-1]):
        if r.random()<.33: continue
        m.poly([q,q+X*r.uniform(.006,.038),q+V((r.uniform(-.038,.038),-.026,-r.uniform(.014,.184)))],
               plaster if (j//n)%2 else black,-Y)

def tread(m,origin,axis,half,radius,seed):
    # Raised blocks over a recessed belt. Leave the four channels open
    # between them, without the end caps of a solid cylinder over the hub.
    rubber=coat(0x414247,.89,ao=.83)
    count=53
    for lane in range(5):
        offset=(lane-2)*half*.401
        angle=(seed*.627+lane*.36)*TAU/count
        for j in range(count):
            phase=angle+j*TAU/count
            a=half*(.19 if lane%2 else .181)
            sign=1. if lane<2 else -1.
            rings=[]
            for side in (-1.,1.):
                t=offset+a*side
                phi=phase+sign*side*.017
                row=[]
                for r,q in ((radius-.003,-.052),(radius+.008,-.043),
                            (radius+.009,.037),(radius-.003,.049)):
                    v=phi+q
                    row.append(origin+axis*t+(X*cos(v)+axis.cross(X)*sin(v))*r)
                rings.append(row)
            # Face normals and side returns run around the axle.
            color=shade(rubber,.89+.147*cos(1.381*j+lane*2.8))
            m.sheet(rings,color)
            for side,row in zip((-1.,1.),rings):
                m.poly(row,shade(color,.777),axis*side)

def tyre_rack(m):
    dust=coat(0x3d3b37,.93,ao=.91)
    ashgrey=coat(0x343435,.91,ao=.86)
    bead=coat(0x595854,.91,ao=.91)
    with m.local((-4.238,-.724,0.)):
        for i in range(4):
            p=V((.029*sin(i*4),.025*cos(i*5),.183+i*.322))
            m.lathe(p,Z,[(-.161,.217),(-.16,.345),(-.139,.378),(-.123,.389),(.119,.389),
                         (.144,.375),(.16,.344),(.161,.222),(-.161,.217)],
                    ashgrey if i%2 else dust,32 if m.lod else 60)
            if not m.lod:
                tread(m,p,Z,.119,.389,i)
                m.torus(p+Z*.153,Z,.36,.006,bead,45,6)
                if i==3:
                    for radius in (.238,.272,.348):
                        m.torus(p+Z*.16,Z,radius,.004,bead,42,6)
        with m.local((-.627,-.458,.412),yaw=-.28,roll=-.229):
            m.lathe((0,0,0),Y,[(-.155,.275),(-.156,.32),(-.135,.375),(-.094,.393),
                    (.112,.393),(.151,.349),(.157,.281),(-.155,.275)],ashgrey,36 if m.lod else 64)
            if not m.lod:
                tread(m,V((0,.009,0)),Y,.102,.393,4)
                for r,h in ((.301,.156),(.334,.154),(.364,.143)):
                    m.torus((0,-h,0),Y,r,.004,bead,52,5)
            m.lathe((0,0,0),Y,[(-.166,.271),(-.151,.286),(.133,.28),(.135,.25),
                    (-.137,.248),(-.166,.271)],alloy,32)
            m.cylinder((0,-.006,0),.244,.032,iron,24,Y)
            m.cylinder((0,-.078,0),.082,.114,alloy,21,Y,.01)
            for i in range(5):
                a=i*TAU/5
                for v in (-1,1):
                    tip=a+v*.207
                    m.beam((.062*cos(a),-.116,.062*sin(a)),
                           (.263*cos(tip),-.139,.263*sin(tip)),.034,.033,alloy,.006)
                m.cylinder((.049*cos(a),-.138,.049*sin(a)),.011,.02,bar,6,Y)
            m.cylinder((0,-.139,0),.034,.021,iron,12,Y)

def vine(m,x,z,seed,hang=0.):
    r=Random(seed)
    # The broad-leaf shader reads form and transmission from UV1/UV2.
    greens=[coat(i,.79,.81,.42,.93,'Leaves') for i in
            (0x79a539,0x6c852b,0x4f7028,0x466d33,0x91ae4c)]
    # Three lobes, cordate base, a raised keel and curved margin. Every
    # vertex has a leaf-local UV so the midrib runs from stem to point.
    outline=((0.,.011),(-.69,-.109),(-.58,.259),(-.966,.463),
             (-.361,.551),(0.,1.),(.361,.551),(.966,.463),(.58,.259),(.69,-.109))
    if m.lod: outline=(outline[0],outline[2],outline[3],outline[5],outline[7],outline[8])
    for j in range(5):
        start=V((x+r.uniform(-.17,.17),-.238,z-.064))
        height=(hang or z)*(r.uniform(.541,1.) if j else 1.)
        drift=r.uniform(-.46,.46)
        path=[]
        for i in range(31):
            t=i/30
            p=start+V((t*drift+.118*sin(t*13.33+j),-.026*sin(24*t),-t*height))
            path.append(p)
            if (not hang and p.z<.13) or (m.lod and i%2): continue
            for s in (-1,1):
                u=V((s*r.uniform(.031,.161),-r.uniform(.023,.165),-r.uniform(.023,.159)))
                q=V((u.z,.018,-u.x))*.472
                green=r.choice(greens)
                uv=[(.5,.36)]+[(.5+.5*x,.094+.90*y) for x,y in outline]
                points=[p+u*.36-Y*.016]
                for x,y in outline:
                    points.append(p+u*y+q*x-Y*(.004+.007*y-.009*x*x))
                indices=m.points(points)
                for k in range(1,len(indices)):
                    fan=(0,k,k+1 if k+1<len(indices) else 1)
                    m.face([indices[j] for j in fan],green,-Y,True,[uv[j] for j in fan])
        if not m.lod:
            m.tube(path,.009 if j else .023,frame,5,False)

def gravel(m,p,w,h,tint):
    # The hidden underside would always be buried. A triangular fan
    # follows the natural fracture planes of these small stones.
    top=V(p)+Z*h+X*w*.226
    rim=[V(p)+V((w*cos(i*TAU/6),.754*w*sin(i*TAU/6),-.004)) for i in range(6)]
    for i in range(6):
        m.poly([rim[i-1],rim[i],top],tint,Z)

def plot(m):
    # Patch of compacted gravel. Past the apron, a shallow raised shoulder
    # hides the rectangular slab and supports all grass and gravel roots.
    form.slab(m,27.2,21.5,base=-.94)
    m.box((0,10.838,.008),(26.819,21.294,.044),wall.finish(wall.SCREED,dirt))
    m.box((0,10.86,.034),(26.592,21.23,.019),wall.finish(wall.SCREED,shade(dirt,.971)))
    for side in (-1,1):
        # Feather the gravel border with low strips of earth. The pavers
        # under the two paths have the same top as the planted socket.
        rows=[]
        for k in range(42):
            v=k/41
            y=3.874+v*17.231
            start=5.68+.173*sin(v*22.1)+.141*sin(v*14.34)
            if y<6.13: start-=1.74*sin((y-3.874)*pi/2.256)
            rows.append([V((side*(start+(13.231-start)*j/12),y,.046+.003*cos(k*1.23+j)))
                         for j in range(13)])
        m.sheet(rows,lambda k,j:shade(dirt,.739+.12*sin(k*.727-j*.517)+.102*cos(j*.633-k*.166)),Z)
        m.box((side*13.545,10.752,-.147),(.496,21.497,.16),shade(lime,.827))
        if not m.lod:
            # Wall climbers wrap across the coping, with roots in the
            # verge above it. A continuous stem supports every spray.
            for j in range(7):
                u=4.377+2.667*j
                with m.local((side*13.675,u,0),side*pi/2):
                    m.tube([(0,.672,.023),(0,.233,.258),(0,-.151,.219),
                            (0,-.219,.148),(0,-.252,-.121)],.029,teak,7)
                    vine(m,0.,.159,850+j,hang=1.304+sin(j*.831)*.694)
    if m.lod==2: return
    r=Random(457)
    for j in range(2):
        for side in (-1,1):
            def p(k,v):
                c=k/39
                return (side*(.79+.095*j)+v+(1-c)**2*(1.94 if j else -.61),
                        .336+c*5.88,.045+j*.002)
            m.sheet([[p(k,v) for v in (-.107,-.056,.041,.104)] for k in range(40)],
                    lambda i,q:shade(dirt,r.uniform(.618,.84) if q==1 else r.uniform(.732,.928)),Z)
    for s in (-1,1):
        for y in (3.98,8.1,12.3,16.51,20.71):
            m.box((s*11.926,y,.694),(.208,.208,1.331),ash)
            if y>4.:
                for z in (.49,1.107):
                    m.box((s*11.88,y-2.115,z),(.143,4.281,.157),frame)
        if m.lod or s>0: continue
        # A coil of salvaged cable and rough-sawn boards beside the barn.
        for j in range(8):
            a=(-10.629,14.124,.171+.186*j)
            m.box(a,(1.321,5.54-r.random()*.632,.182),shade(frame,r.uniform(.71,1.15)),
                  yaw=.027*sin(j))
        for y in (12.123,15.922):
            m.box((-10.629,y,.838),(1.378,.031,1.558),bar)
    # The living border is composed of existing instanced vegetation
    # by Gardens::Borders, rather than carrying an extra copy in this mesh.
    for i in range(106 if m.lod else 560):
        x,y=r.uniform(-13.076,13.076),r.uniform(3.514,21.)
        if abs(x)<6.184 or (-11.53<x<-9.55 and 11.07<y<17.03): continue
        radius=r.uniform(.021,.165)
        gravel(m,(x,y,.042),radius,radius*r.uniform(.421,.774),shade(dirt,r.uniform(.527,1.174)))
    if m.lod: return
    for i in range(461):
        x,y=r.uniform(-10.2,10.2),r.uniform(.51,6.152)
        radius=r.uniform(.013,.072)*(.44 if abs(x)<2.966 else 1.)
        gravel(m,(x,y,.043),radius,radius*.39,shade(dirt,r.uniform(.423,1.31)))

def workshop(m):
    plot(m)
    with m.local((0,FRONT,.043)):
        arch(m)
        gable(m,True)
        with m.local((0,D,0),pi):
            gable(m,False)
        for s in (-1,1):
            with m.local((s*W,D*.5,0),s*pi*.5):
                flank(m)
                if m.lod<2:
                    for j,x in enumerate((2.03,-2.1,-5.997)):
                        vine(m,x,4.24,573+j)
        doors(m)
        internals(m)
        chequers(m)
        if m.lod<2:
            tyre_rack(m)
            vine(m,-5.388,4.644,686)
            vine(m,5.482,4.218,17)
