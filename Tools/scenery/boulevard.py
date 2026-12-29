"""Street modules for the civic quarter under the flyovers.

Local +X follows the centre line, +Y is the right sidewalk. End sockets
mate at road level. Build with Blender, optionally -- CivicAvenue ...
"""
from math import sin,cos,tan,pi,sqrt,atan2,hypot,radians
from pathlib import Path
from functools import partial
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import X,Y,Z,V,TAU,coat,civil,shade,export_variants
from commons import MODELS
from frontage import finish,SCREED,PRECAST,BRICK

NODE=9.25
LANE=3.46
MARGIN=5.5
RISE=.136
BAY=2.33
screed=finish(SCREED,coat(0xa09f99,.823))
paving=finish(PRECAST,coat(0xb0aca1,.757),tile=3.21)
tar=finish(SCREED,coat(0x484745,.807),tile=5.416)
gutter=finish(SCREED,coat(0x727270,.747),tile=4.73)
curb=civil(1,0xb4afa3,.779)
rim=civil(0,0x888c89,.376,.881)
ink=civil(3,0x253338,.487,.564)
brass=civil(0,0xb69268,.39,.948)
white=coat(0xe5e2cd,.626)
yellow=coat(0xecaf32,.732)
ochre=coat(0xc77b24,.705)
steel=coat(0x909484,.315,.825)
gap=coat(0x343633,.88)
teal=coat(0x007579,.456,.147)
bolt=coat(0x999e99,.326,.89)
night=coat(0x181d21,.626)
iron=coat(0x51504b,.663,.587)
umber=civil(2,0x985e36,.615)
chalk=coat(0xdbd2b9,.575,.149)

def tile(m,x,y,w,d,z,material):
    m.poly(((x-w/2,y-d/2,z),(x+w/2,y-d/2,z),(x+w/2,y+d/2,z),(x-w/2,y+d/2,z)),material,Z)

def dash(m,x,y,length,width,mat=white,yaw=0.,z=.009):
    with m.local((x,y,z),yaw):
        tile(m,0,0,length,width,0,mat)

def access_cover(m,x,y,angle=0.):
    if m.lod>1:return
    with m.local((x,y,.007),angle):
        n=36 if not m.lod else 13
        m.cylinder((0,0,-.009),.414,.023,iron,n)
        if m.lod:return
        m.torus((0,0,.002),Z,.373,.008,gap,n,5)
        m.cylinder((0,0,.003),.361,.006,shade(iron,1.179),n)
        m.torus((0,0,.009),Z,.096,.006,iron,18,5)
        for i in range(18):
            a=i*pi/9
            with m.local(yaw=a):
                for j in range(3):
                    tile(m,.164+j*.067,0,.045,.011+j*.008,.0095,iron)
                if i%3==0: m.cylinder((.39,0,.006),.013,.004,gap,6)

def inlet(m,x,y):
    if m.lod>1:return
    tile(m,x,y,.644,.285,.0115,gap)
    if m.lod==0:
        for i in range(-5,6):
            m.box((x+i*.055,y,.013),(.021,.288,.008),iron)
        for s in (-1,1):
            m.box((x,y+s*.139,.012),(.665,.038,.009),iron)

def warning(m,x,y):
    if m.lod>1:return
    tile(m,x,y,1.88,.495,RISE+.005,ochre)
    if m.lod==0:
        for k in range(-2,3):
            for i in range(-10,11):
                # Cast tactile bars with black joints between panels.
                m.cylinder((x+i*.089,y+k*.087,RISE+.007),.022,.009,yellow,6)

def paving_edge(m,samples):
    """Extrude sidewalk, drainage strip, kerb and bevel from one profile.

    Each sample is (inner curb, outer property line, normal to the road).
    The normal points out of the road. This keeps the gutter the same width
    as both adjoining sockets on corners and yields a continuous reveal.
    """
    last=None
    for i,(a,b,n) in enumerate(samples):
        a=V((*a,0.))
        b=V((*b,0.))
        n=V((*n,0.))
        if m.lod==2:
            row=[a,a+Z*RISE,b+Z*RISE,b-Z*.027]
            paints=[curb,paving,screed]
        else:
            row=[a-n*.313+Z*.004,a+Z*.004,a+Z*.114,a+n*.018+Z*RISE,
                 a+n*.189+Z*RISE,a+n*.214+Z*(RISE-.006),b+Z*RISE,b-Z*.027]
            paints=[gutter,curb,curb,shade(curb,1.036+.028*sin(i*1.611)),gap,paving,screed]
        if last:
            for j,mat in enumerate(paints):
                out=Z
                if mat==curb and (j==1 or m.lod==2 and j==0):out=-n
                if j==len(paints)-1:out=n
                corners=[last[j],row[j],row[j+1],last[j+1]]
                if (corners[2]-corners[3]).length<.0001:corners.pop(3)
                m.poly(corners,mat,out)
        last=row

def linear(m,parking=False):
    # Cut two slots for a tapered parallel parking lane. The stretches
    # enclosed by a junction retain two full-width through lanes.
    for side in (-1,1):
        with m.local(yaw=0 if side==1 else pi):
            path=[(-20.,0.),(20.,0.)]
            if parking and side==1:
                path=[(-20.,0.),(-17.69,0.),(-16.95,.157),(-14.91,2.106),(-14.29,BAY),
                      (14.29,BAY),(14.91,2.106),(16.95,.157),(17.69,0.),(20.,0.)]
            samples=[]
            for x,e in path:
                samples.append(((x,LANE+e),(x,MARGIN+e),(0.,1.)))
            paving_edge(m,samples)
            for (x,u),(b,v) in zip(path,path[1:]):
                m.poly([(x,0,0),(b,0,0),(b,LANE+v,0),(x,LANE+u,0)],tar,Z)
                if m.lod!=2:
                    count=max(1,round((b-x)/1.78))
                    for k in range(1,count):
                        a=k/count
                        tile(m,x+(b-x)*a,.5*(LANE+MARGIN)+.107+u+(v-u)*a,
                             .018,MARGIN-LANE-.224,RISE+.005,gap)
            inlet(m,18.,LANE-.161)
            for i in range(8):
                dash(m,-17.5+5*i,LANE-.406,3.73 if parking and side>0 else 4.982,.103)
            if parking and side==1:
                for i in range(-2,3):
                    x=i*5.985
                    dash(m,x,LANE+.831,2.1,.099,white,pi/2)
                    if i%2 and not m.lod:
                        # Painted parking P, extruded only on the near model.
                        with m.local((x-2.971,LANE+.772,.018),pi*.5,roll=-pi/2):
                            m.sign((0,0,.0),'P',.838,white,.69)
    for k in range(-3,4):
        dash(m,k*(40/7),0,2.87,.126,yellow)
    access_cover(m,5.661,-.755,.822)
    access_cover(m,-11.806,2.187,-.639)

def corner(m,a,b):
    points=[]
    r=LANE
    s=MARGIN
    if a and b:
        k=6.737
        points=[((NODE,r),(NODE,s),(0.,1.))]
        segments=(14,9,4)[m.lod]
        for i in range(segments+1):
            t=i/segments
            c,d=sin(t*pi/2),cos(t*pi/2)
            inn=k-r
            out=k-s
            points.append(((k-c*inn,k-d*inn),(k-c*out,k-d*out),(c,d)))
        points.append(((r,NODE),(s,NODE),(1.,0.)))
    elif a or b:
        points=[((NODE,r),(NODE,s),(0.,1.)),((0,r),(0,s),(0.,1.))]
        if b: points=[(p[::-1],q[::-1],n[::-1]) for p,q,n in reversed(points)]
    else:
        count=(18,10,5)[m.lod]
        for j in range(count+1):
            u,v=cos(pi*.5*j/count),sin(pi*.5*j/count)
            points.append(((u*r,v*r),(u*s,v*s),(u,v)))
    paving_edge(m,points)
    for (p,_,_),(q,_,_) in zip(points,points[1:]):
        m.poly([(0,0,0),(*p,0),(*q,0)],tar,Z)
    if a:
        m.poly([(0,0,0),(NODE,0,0),(*points[0][0],0)],tar,Z)
    if b:
        m.poly([(0,0,0),(*points[-1][0],0),(0,NODE,0)],tar,Z)

def crossing(m,mask):
    for j in range(4):
        active=bool(mask&(1<<j))
        with m.local(yaw=j*pi/2):
            corner(m,active,bool(mask&(1<<((j+1)%4))))
            if not active:continue
            if mask in (1,5):
                dash(m,5.5,0,2.86,.127,yellow)
                for side in (-1,1):
                    dash(m,6.5,side*(LANE-.406),4.97,.111)
            else:
                for k in range(10):
                    dash(m,7.919,(k-4.5)*.591,1.891,.313)
                dash(m,9.114,-1.678,.222,2.992)
                for side in (-1,1):
                    warning(m,7.97,side*3.97)
                    inlet(m,6.812,side*(LANE-.159))
    if mask==1 and m.lod<2:
        for k in range(-1,2):
            with m.local((-2.211,k*1.576,0)):
                m.cylinder((0,0,.411),.089,.836,ink,10)
                m.cylinder((0,0,.687),.095,.067,white,10)
        for k in range(-2,3):
            dash(m,-1.23,k*1.078,1.029,.174,yellow,pi*.25)
    if mask==5:
        dash(m,0,0,2.86,.127,yellow)
    if mask in (7,15):access_cover(m,-1.054,1.558,.717)

CIRCLE=21.6
RING=15.84
FILLET=3.64

def sector(m):
    # Circular road and tangent reverse curve to each of the four radials.
    cx=sqrt((RING+FILLET)**2-(FILLET+LANE)**2)
    cy=FILLET+LANE
    sweep=atan2(cy,cx)
    vertices=[((CIRCLE,LANE),(CIRCLE,MARGIN),(0.,1.))]
    w=MARGIN-LANE
    steps=(21,11,5)[m.lod]
    for k in range(steps+1):
        a=(pi/2-sweep)*k/steps
        u,v=sin(a),cos(a)
        vertices.append(((cx-u*FILLET,cy-v*FILLET),(cx-u*(FILLET-w),cy-v*(FILLET-w)),(u,v)))
    for k in range(1,steps+1):
        a=sweep+(pi/4-sweep)*k/steps
        u,v=cos(a),sin(a)
        vertices.append(((u*RING,v*RING),(u*(RING+w),v*(RING+w)),(u,v)))
    vertices.extend([(a[::-1],b[::-1],n[::-1]) for a,b,n in vertices[-2::-1]])
    paving_edge(m,vertices)
    path=[(CIRCLE,0)]+[row[0] for row in vertices]+[(0,CIRCLE)]
    for p,q in zip(path,path[1:]):
        m.poly([(0,0,0),(*p,0),(*q,0)],tar,Z)
    for i in range(5):
        y=-.591-.569*i
        m.poly([(18.306,y-.213,.01),(18.306,y+.213,.01),(18.94,y,.01)],white,Z)
    for i in range(10):
        dash(m,20.135,(i-4.5)*.595,1.891,.313)
    for side in (-1,1):
        warning(m,20.149,side*3.962)
    dash(m,19.849,0,3.44,.144,yellow)
    for k in range(6):
        with m.local(yaw=pi*(k+.5)/12):
            dash(m,12.511,0,1.526,.125,white,-pi/2)
        if k in (2,3):continue
        # Countersunk perimeter lights and a stainless inlay in the apron.
        with m.local(yaw=pi*(k+.5)/12):
            m.cylinder((8.844,0,.213),.128,.028,rim,8)
            m.cylinder((8.844,0,.232),.09,.017,coat(0xffdf97,.2,.13,1.99),9)
    for turn in (.55,.931):
        with m.local(yaw=turn):
            dash(m,10.956,0,1.601,.184,white,pi/2)
            m.poly([(10.513,-.691,.013),(10.946,-1.369,.013),(11.397,-.691,.013)],white,Z)

def ring(m):
    n=(156,96,48)[m.lod]
    for j in range(4):
        with m.local(yaw=j*pi/2):
            sector(m)
    m.cylinder((0,0,.074),9.907,.168,curb,n,bevel=.046)
    m.cylinder((0,0,.148),9.697,.133,paving,n)
    m.cylinder((0,0,.211),7.611,.324,shade(screed,.616),n,bevel=.133)
    m.cylinder((0,0,.469),7.053,.21,rim,n,bevel=.071)
    m.cylinder((0,0,.561),6.891,.192,shade(ink,1.113),n)
    # Segmented sandstone blocks and alternating compass rose.
    for i in range(48 if not m.lod else 24):
        da=TAU/(48 if not m.lod else 24)
        a=i*da
        with m.local(yaw=a):
            for r,t,z,d in ((9.284,.304,.22,1.),(7.014,.332,.689,-1.)):
                w=tan(da/2)
                verts=[(r+t,(r+t)*(w-.00092)),(r-t,(r-t)*(w-.00092)),
                       (r-t,-(r-t)*(w-.00092)),(r+t,-(r+t)*(w-.00092))]
                m.sheet([[(x,y,q) for x,y in verts] for q in (z-.181,z)],
                        shade(curb if d==1 else paving,.96+.081*sin(i*3.714)),smooth=False,ring=True,cap=True)
            if i%2==0:
                m.poly([(6.38,0,.665),(3.121,.437,.665),(3.121,-.437,.665)],brass,Z)
            if not m.lod:
                dash(m,8.161,0,1.273,.027,gap,z=.219)
                dash(m,5.481,0,2.381,.021,steel,z=.667)
    m.cylinder((0,0,.947),3.877,.723,screed,n,bevel=.172)
    m.cylinder((0,0,1.37),2.874,.726,ink,n,bevel=.091)
    m.cylinder((0,0,1.776),2.664,.313,brass,n,bevel=.036)
    if m.lod!=2:
        for i in range(36):
            with m.local(yaw=TAU*i/36):
                m.cylinder((2.46,0,1.947),.083,.117,steel,6)
                m.cylinder((2.46,0,1.939),.123,.033,iron,12)

def helix(m):
    # Bearing height 1.93 m above the plaza. All blades meet both the
    # spindle and the cap. Stainless ribs run along both rolled edges.
    n=(76,47,24)[m.lod]
    copper=civil(3,0xda5924,.338,.546)
    bronze=civil(3,0xffab43,.287,.643)
    steelwork=civil(0,0x99b2b5,.284,.838)
    m.lathe((0,0,0),Z,[(-.06,2.12),(.047,2.2),(.392,1.87),(.502,1.34),(.992,.913),
                       (4.347,.275),(9.253,.186),(11.832,.644),(12.326,.117)],steelwork,n,True)
    for k in range(5):
        with m.local(yaw=k*TAU/5):
            rings=[]
            for j in range(n+1):
                t=j/n
                a=-.187+3.849*t
                z=.421+11.531*t
                r=.823-.564*t+4.838*sin(t*pi)*(.532+.817*t)
                wide=.193+.834*sin(pi*t)**1.7
                thick=.073+.146*sin(pi*t)
                twist=-.714+1.852*t
                pos=V((r*cos(a),r*sin(a),z))
                u=V((cos(a+twist),sin(a+twist),0))*thick
                v=V((-sin(a+twist),cos(a+twist),0))*wide
                rings.append([pos+v+u,pos+u*1.381,pos-v+u,pos-v-u,pos-u*1.381,pos+v-u])
            m.sheet([q[::-1] for q in rings],lambda i,j: (steelwork,steelwork,bronze,copper,copper,rim)[j],
                    smooth=True,ring=True,cap=True)
            if m.lod==0:
                m.tube([q[2] for q in rings],.047,brass,8)
                m.tube([q[5] for q in rings],.044,steelwork,8)
                for i in range(3,n-1,3):
                    m.ellipse(rings[i][0],(.045,.045,.045),steel,8,5)
    m.ellipse((0,0,12.061),(.573,.573,.601),brass,28,16)

def motor(m,name,tint):
    # Assemble measured civilian rigs on their own axles. The street cars
    # are drawn in one section including all tyres, glazing and paint.
    sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
    from fleet import FRAMES,body,wheel,brake
    lod=m.lod
    m.lod+=1
    f=FRAMES[name]
    body(m,name)
    for i in range(4):
        pos=V(m.sockets['Axle'+str(i)])*.01
        t=f.tyre/.34
        outside=t if i%2 else -t
        with m.local(pos,scale=(outside,outside,t)):
            wheel(m,name)
        # The wheel is baked into the parked car. Consume its transformed
        # hub before assembling the next one. The caliper remains behind
        # the axle on both sides while the left tyre turns through 180°.
        seat=V(m.sockets.pop('BrakeOuter'))*.01
        if lod==0:
            carrier=abs(seat.x-pos.x)/.2
            with m.local((pos.x,seat.y,pos.z),scale=(carrier,outside,carrier)):
                brake(m)
    m.lod=lod
    m.sockets={}
    for k,(mat,smooth,uv,weights) in enumerate(m.data):
        mat=mat._replace(glow=max(0.,mat.glow))
        if mat.slot=='Paint': mat=mat._replace(rgb=tint,rough=.191,metal=.37)
        if mat.slot=='Glazing':
            mat=mat._replace(rgb=0x283744 if mat.ao>.6 else 0x9fa9af,rough=.118,metal=.382,ao=.95)
        if mat.slot=='Ice': mat=mat._replace(rgb=0xd7eafa,glow=.079)
        if mat.slot=='Lamp': mat=mat._replace(rgb=0xbb1422,glow=.214)
        m.data[k]=(mat._replace(slot='Civil',treatment=3),smooth,uv,weights)

ASSETS={**MODELS,
    'CivicHatch':(partial(motor,name='Clio',tint=0xb9361d),3),
    'CivicWagon':(partial(motor,name='Octavia',tint=0x284759),3),
    'CivicSaloon':(partial(motor,name='Corolla',tint=0xd7d3c6),3),
    'CivicCircle':(ring,3),'CivicSpiral':(helix,3),
    'CivicAvenue':(linear,3),'CivicParking':(partial(linear,parking=True),3),
    'CivicCrossing':(partial(crossing,mask=15),3),'CivicFork':(partial(crossing,mask=7),3),
    'CivicCorner':(partial(crossing,mask=3),3),'CivicThrough':(partial(crossing,mask=5),3),
    'CivicEnd':(partial(crossing,mask=1),3)
}

if __name__=='__main__':
    export_variants('Civic',ASSETS,sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ())
