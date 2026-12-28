"""Close views of the bark, leaf margins and last growth on each tree.

Lengths are in metres. The tips use the same two-sided leaf material as
ground plants, so a twig and its individual leaves bend in the same gust.
"""
from random import Random
from math import cos,sin,pi
from kit import Z,X,TAU,coat,shade,unit


def plates(tree,arcs,levels):
    # Bilinear coordinates on the actual rings. The first and last
    # rows disappear inside the trunk. Each plate is a raised chip with
    # a darker side, and is only present on the nearest level.
    m=tree.mesh
    count=len(arcs[0])
    rng=Random(tree.seed+356148)
    if tree.kind=='palm': return
    fissured=tree.kind in ('oak','willow','weep','spire','column') or tree.name=='Pine'
    flaking=tree.pale
    offset=rng.random()*TAU
    for i in range(1,len(arcs)-2):
        t=levels[i]
        if t>.716: break
        width=tree.size(t)
        if width<.132: continue
        base=tree.stem(t)
        for j in range(count):
            u=TAU*j/count
            wave=.713+.264*cos(offset+u*9+3.4*t)+.173*sin(i*.26+u*3.29)
            chance=.142 if fissured else .073 if flaking else .084
            if rng.random()>chance*wave*(1.28-t): continue
            pts=[m.vertices[row[k]] for row in arcs[i:i+2] for k in (j,(j+1)%count)]
            a,b,c,d=pts
            out=unit((a+b)*.5-base)
            span=(b-a).length
            lift=min(.027,span*rng.uniform(.174,.331))*(.574 if flaking else 1.)
            q=rng.uniform(.62,.981) if flaking else rng.uniform(.338,.87)
            length=rng.uniform(.221,.672) if flaking else rng.uniform(.589,.986)
            x=rng.uniform(.0,1.-q)
            y=rng.uniform(.0,1.-length)
            pigment=shade(tree.wood,rng.uniform(.666,1.164))
            if flaking and rng.random()<.37:
                pigment=coat(0x493c31,.857,glow=.934,slot='Bark')
            shade0=rng.uniform(.804,1.19)
            body=[]
            for k in range(5):
                h=k*.25
                v=y+h*length
                first=a.lerp(c,v)
                last=b.lerp(d,v)
                left=x+.5*q
                f=q*rng.uniform(.416,.528)*(.586+.414*sin(pi*h))
                row=[]
                for side in (-1,0,1):
                    az=left+side*f+rng.uniform(-.11,.11)*q
                    p=first.lerp(last,az)
                    height=(sin(h*pi)**.731)*(.87+.31*h)-.32-.83*abs(side)
                    row.append(p+out*(lift*height))
                body.append(m.points(row))
            for k in range(4):
                for band in range(2):
                    a0,a1=body[k:k+2]
                    mat=shade(pigment,shade0 if band==0 else .824)
                    u0,u1=(j+band*.5)/count,(j+(band+1)*.5)/count
                    v0,v1=(i+.25*k)*.137,(i+.25*(k+1))*.137
                    m.face((a0[band],a0[band+1],a1[band+1],a1[band]),mat,out,True,
                           ((u0,v0),(u1,v0),(u1,v1),(u0,v1)))


def blade(m,origin,tip,side,camber,pigment,stiffness=.54,tip_weight=.94,notches=0):
    """Fold a leaf across its midrib. The opaque blade has genuine edges."""
    direction=tip-origin
    norm=unit(direction.cross(side))
    if norm.length<.99: return
    blade=coat(pigment,.659,metal=1.,glow=.331,ao=.946,slot='Leaves')
    # Blade and midrib meet. The alternating margin gives oak leaves a
    # genuine lobed silhouette even in an oblique view.
    n=8 if notches else 4
    rows=[]
    for i in range(n+1):
        t=i/n
        center=origin+direction*t+camber*sin(t*pi)
        w=sin(t*pi)**.836*(1.04-t*.117)
        if notches: w*=(.993+.334*sin(t*notches*pi))*(.51+t*.969)
        l=center-side*w-norm*(w*.226*side.length)
        r=center+side*w-norm*(w*.188*side.length)
        if i in (0,n):
            index=m.points([center])[0]
            rows.append([index]*3)
        else: rows.append(m.points([l,center,r]))
    for k in range(n):
        for half in range(2):
            corners=[(k,half),(k,half+1),(k+1,half+1),(k+1,half)]
            if k==0: corners.pop(0)
            if k==n-1: corners.pop(3)
            ids=[rows[i][j] for i,j in corners]
            uv=[(.5 if i in (0,n) else j*.5,i/n) for i,j in corners]
            flex=[stiffness+(tip_weight-stiffness)*i/n for i,j in corners]
            value=.896+half*.153+.043*k/n
            m.face(ids,shade(blade,value),norm,True,uv,flex)


def willow(tree,start,tip,up,cross,seed):
    # Narrow pendulous shoots terminal to the wider masked sprays. They
    # taper down to a thread and carry separate alternate lanceolate leaves.
    rng=Random(seed)
    mesh=tree.mesh
    bend=cross*rng.uniform(-.231,.211)+up*rng.uniform(.219,.392)
    def position(t):
        return start.lerp(tip,t)+bend*sin(t*pi)-Z*(.042*sin(t*TAU))
    for i in range(10):
        u=i/10
        v=(i+1)/10
        p,q=position(u),position(v)
        side=cross*(.0049-.0036*u)
        skin=coat(0x635336,.76,slot='Leaves')
        # A supple stem uses the same wind weights as its leaf attachments.
        a,b=.113+u*.77,.113+v*.77
        mesh.poly([p-side,p+side,q+side,q-side],skin,uv=((0,0),(1,0),(1,1),(0,1)),weights=(a,a,b,b))
        for j in range(2):
            s=.5*j+rng.uniform(.114,.433)
            t=u+(v-u)*s
            node=p.lerp(q,s)
            direction=unit(up*rng.uniform(-.416,.418)+cross*(1.-j*2)*rng.uniform(.377,.918)-Z)
            w=unit(direction.cross(up))
            if w.length<.8: w=cross
            length=rng.uniform(.063,.148)
            base=.113+.77*t
            blade(mesh,node,node+direction*length,w*length*.081,up*length*.061,
                  rng.choice((0x76934a,0x687e37,0x899c4a,0x8ca857)),base,min(.999,base+.134))


def spur(tree,a,b,seed):
    # Young conifer growth. Tapered needles form whorls around the last
    # ten centimetres of a woody twig, with resinous buds at its tip.
    rng=Random(seed)
    d=unit(b-a)
    side=unit(d.cross(Z if abs(d.z)<.82 else X))
    up=side.cross(d)
    length=rng.uniform(.071,.156)
    palm=tree.name=='Pine'
    start=b-d*min(length,(b-a).length*.77)
    m=tree.mesh
    bud=b+d*rng.uniform(.013,.028)
    m.tube([start,b,bud],[.0046,.0037,.0017],tree.twigs,4)
    for j in range(21):
        azimuth=j*2.39996+tree.phase+.42*rng.random()
        normal=up*sin(azimuth)+side*cos(azimuth)
        tangent=unit(normal.cross(d))
        u=(j+.315)/22.
        p=start.lerp(b,u)
        tilt=.372+.578*u+rng.uniform(-.117,.171)
        n=rng.uniform(.029,.087) if palm else rng.uniform(.017,.045)
        w=tangent*(.00139 if palm else .00164)
        q=p+normal*(n*cos(tilt))+d*(n*sin(tilt))
        ink=rng.choice((0x728c45,0x647342,0x6f834b,0x587345)) if tree.name!='Larch' else 0xc7a345
        mat=coat(ink,.633,metal=1.,glow=.117,ao=.896,slot='Leaves')
        m.poly((p-w,p+w,q),mat,uv=((0,0),(1,0),(.5,1)),weights=(.017,.017,.097))
