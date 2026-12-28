"""Marine abrasion, lithified beds and tidal shelves.

The arch and sea stacks are closed parametric shells with a submerged
footing below the seabed. The passage through the arch is genuine. All
storm channels are sampled in the same coordinates at all four LODs.
"""
from random import Random
from math import cos,sin,exp,pi,copysign
from mathutils.noise import noise
from mathutils.bvhtree import BVHTree
from kit import V,X,Y,Z,TAU,shade
from quarry import ellipsoid,counts,mineral,WET,SLATE,BASALT,LIME

def saturate(u):
    return max(0.,min(1.,u))

def storm(p,phase):
    # A discontinuous bed with its far side faulted upwards. A low ledge
    # survives in the lee but breaks up around the dominant wave direction.
    x,y,z=p
    a=noise(p*.177+phase,noise_basis='PERLIN_NEW')
    b=noise(p*.622+phase,noise_basis='PERLIN_NEW')
    c=noise(p*1.853-phase,noise_basis='PERLIN_NEW')
    f=x-.192*y-.107*z+.416*a
    layer=.291*(z+.186*x-.215*y)+.081*a+.141*sin(x*.273+y*.624)
    layer+=.198*saturate(f+.343)
    notch=max(0.,1.-abs(layer-round(layer))/.187)
    fracture=abs(sin(.775*f)+.26*sin(.811*z-.213*y))
    crack=max(.0,1.-fracture*5.651)
    breaker=exp(-((z-1.36)/1.866)**2)
    pocket=breaker*(.672+.174*sin(x*.858+a)+.213*cos(.37*y-.3*x))
    relief=a*.172+b*.082+.027*c-.066*crack-.072*notch-.226*pocket
    tone=1.03+.186*a+.088*b+.121*c-.113*crack-.161*notch
    # Calcite in the splash zone, then wet, dark rock at low tide.
    rim=saturate(1.-abs(z-1.791+.389*b)*1.761)
    tone*=.763+.247*saturate((z-.486)/1.294)+.134*rim
    return relief,tone,(1.-.169*crack-.186*notch-.191*pocket),layer

def stretch(x,k):
    return copysign(abs(x)**k,x)

def loft(m,n,rings,tone,seed):
    r=Random(seed)
    phase=V(tuple(r.uniform(-7,7) for _ in range(3)))
    table=[]
    paints=[]
    for q,u,wide,deep in rings:
        row=[]
        paint=[]
        for i in range(n):
            theta=TAU*i/n
            a=stretch(cos(theta),.814)
            b=stretch(sin(theta),.814)
            radius=u*(wide*a)+Y*(deep*b)
            p=q+radius
            erosion,value,occlusion,layer=storm(p,phase)
            v=p+radius*erosion
            row.append(v)
            kind=WET if v.z<2.45 else tone.glow
            col=shade(tone,value*(.953+.056*sin(layer*.586)))
            paint.append(col._replace(glow=kind,ao=occlusion))
        table.append(m.points(row))
        paints.append(paint)
    length=len(rings)-1
    for i in range(length):
        current=table[i]
        next_row=table[i+1]
        for j in range(n):
            k=(j+1)%n
            a,b,c,d=current[j],current[k],next_row[k],next_row[j]
            tex=paints[i][j]
            uv=[(j/n,i/length),((j+1)/n,i/length),((j+1)/n,(i+1)/length),(j/n,(i+1)/length)]
            m.face((a,b,d),tex,smooth=True,uv=uv[:2]+uv[3:])
            m.face((b,c,d),tex,smooth=True,uv=uv[1:])
    for i in (0,-1):
        q=rings[i][0]
        center=m.points([q])[0]
        for j in range(n):
            first,last=table[i][j-1],table[i][j]
            tri=(last,first,center) if i==0 else (first,last,center)
            m.face(tri,paints[i][j],smooth=False,uv=[(.1,.1),(.1,.9),(.9,.5)])

def arch_shell(m):
    # Move the cross section along the legs and over the crown. Both
    # spring points are shared rows. Curvature stays outside the throat.
    rings=[]
    n=counts(m,96,48,24,12)
    h=counts(m,24,12,6,3)
    w=counts(m,56,28,14,8)
    def sample(t,z):
        step=sin(t)
        cross=cos(t)
        centre=V((15.729*cross+.062*z-.136*step,1.49*step-.827*cross+.762*sin(z*.261+t),z))
        side=V((cross,0,step))
        a=7.43+.713*sin(z*.641+t*1.53)-1.702*step+.74*cross
        b=9.61+1.116*cos(z*.421+t*2.69)-2.16*step+.618*cross
        rings.append((centre,side,a,b))
    for z in (-34.,-24.,-12.): sample(0.,z)
    for i in range(h): sample(0.,-3.+14.5*i/h)
    for i in range(w+1):
        t=pi*i/w
        sample(t,11.5+13.62*sin(t))
    for i in range(h): sample(pi,11.5-14.5*(i+1)/h)
    for z in (-12.,-24.,-34.): sample(pi,z)
    loft(m,n,rings,mineral(0x95877a,LIME),2883)

def spire(m,x,y,h,rx,ry,dx,dy,tone,seed,main=False):
    # A wave-cut taper with a few resistant courses at the tip.
    n=counts(m,64,32,16,9) if main else counts(m,32,16,8,5)
    slices=counts(m,56,28,14,7) if main else counts(m,28,14,8,4)
    rows=[]
    phase=seed*.713
    for z in [-35.,-24.,-12.]+[-4.+(h+4.)*k/slices for k in range(slices+1)]:
        t=saturate((z+4.)/(h+4.))
        r=1.061-.415*t-.256*t**8+.083*sin(phase+z*.603)+.045*sin(phase+z*1.316)
        a=x+dx*t+.481*sin(z*.287+phase)
        b=y+dy*t-.393*cos(z*.496+.233*phase)
        rows.append((V((a,b,z)),X,rx*r,ry*r))
    loft(m,n,rows,tone,seed)

def stones(m,name):
    seed={'SeaArch':9962,'SeaStack':3149,'Skerry':5955}[name]
    r=Random(seed)
    is_arch=name=='SeaArch'
    stack=name=='SeaStack'
    mineral_type=LIME if is_arch else BASALT if stack else SLATE
    color=0x928476 if is_arch else 0x646569 if stack else 0x72777d
    tone=mineral(color,mineral_type)
    serial=0
    def block(p,size,n,angle=0.,slope=0.,pitch=0.,value=1.,power=4.034,cols=0,tint=None):
        nonlocal serial
        serial+=1
        if not n: return
        mat=tint if tint else (mineral(color,WET) if p[2]<2.22 else tone)
        ellipsoid(m,p,size,shade(mat,value),seed*335+serial,n,power,angle,
                  slope,pitch,1.041,cols,.092)
    if is_arch:
        arch_shell(m)
        for k in (-1,1):
            # Fractures fan out at the feet and turn with the vault.
            for i in range(8):
                a=i*.661-.628
                p=(k*(16.61+6.274*sin(a)),7.314*cos(a),r.uniform(-1.62,2.48))
                block(p,(r.uniform(2.92,4.27),r.uniform(2.54,4.954),r.uniform(4.221,9.713)),
                      counts(m,12,6,3,2),a,.293*k,.176,r.uniform(.796,.991))
            for j in range(6):
                t=.212+j*.225
                x=16.343*cos(t)*k
                h=11.9+14.372*sin(t)
                for b in (-1,1):
                    d=4.908+1.348*cos(t)
                    p=(x,d*b+r.uniform(-.912,.821),h+r.uniform(-1.516,1.671))
                    block(p,(r.uniform(2.232,4.162),r.uniform(1.723,3.372),r.uniform(2.143,5.092)),
                          counts(m,12,6,4,2),r.uniform(-.29,.32),-.389*k,.152,
                          r.uniform(.856,1.113))
        for i in range(9):
            x=(i-4)*3.316
            p=(x,r.uniform(-2.941,3.81),29.516-.037*x*x+r.uniform(-.519,.495))
            block(p,(r.uniform(2.481,4.37),r.uniform(3.085,4.823),r.uniform(1.327,3.614)),
                  counts(m,10,6,3,2),-.113,-.126,.071,r.uniform(1.,1.22))
    elif stack:
        spire(m,-1.36,1.47,39.52,11.36,9.08,-4.523,2.163,tone,seed,True)
        spire(m,9.623,3.61,22.773,7.128,6.041,-4.216,.38,shade(tone,.934),seed+52)
        spire(m,-7.473,-5.613,27.941,6.712,5.893,-.789,.651,shade(tone,1.063),seed-32)
        for i in range(19):
            a=i*TAU/19.
            x=11.868*cos(a)
            y=8.136*sin(a)
            height=6.148+8.661*(.5+.5*sin(a*4.612))+9.134*r.random()
            bottom=-4.734
            for j in range(2):
                top=height*(.374 if j==0 else 1.)
                mid=(bottom+top)*.5
                block((x-.136*mid,y+.045*mid,mid),
                      (r.uniform(1.797,3.521),r.uniform(1.81,3.24),.574*(top-bottom)),
                      counts(m,13,6,3,2),.12*sin(a),-.116,.183,
                      r.uniform(.779,1.086),4.617,r.choice((5,6,7)))
                bottom=top-.238
        for j in range(8):
            t=j*TAU/8.
            block((-5.27+2.414*cos(t),3.74+2.913*sin(t),37.306),
                  (2.731,2.66,r.uniform(2.371,5.893)),counts(m,10,5,3,2),t,.114,.163,
                  r.uniform(.873,1.083),cols=6)
    else:
        spire(m,-.82,1.13,9.27,11.21,8.,-2.34,.44,tone,seed,True)
        # Broken, distinctly sloping steps rise out of one common bench.
        for i in range(-3,4):
            x=i*5.603
            height=6.774+4.513*cos(i*.847)+r.uniform(-2.711,1.829)
            spire(m,x,.634+.26*x,height-1.11,6.422,6.993,.538,2.217,tone,seed-45*i)
            for j in range(5):
                z=height*(j-1)/4.-.817
                block((x-.44*j,1.12+.227*x+.477*j,z),(r.uniform(4.2,6.218),
                      r.uniform(6.28,8.411),r.uniform(1.993,3.646)),
                      counts(m,11,5,3,2),.271,.374,-.112,r.uniform(.855,1.125),5.614)
    # Intertidal fragments are seated on the measured surface, including
    # the vaulted underside. The same rays are cast at each detail level.
    if m.lod>=3: return
    tree=BVHTree.FromPolygons(m.vertices,m.faces,all_triangles=True)
    for j in range(96):
        a=j*2.399963+r.uniform(-.231,.311)
        z=r.uniform(-.244,2.376) if j%4 else r.uniform(2.384,14.61)
        d=V((cos(a),sin(a),0))
        p,n,_,_=tree.ray_cast(d*47+Z*z,-d,43.)
        angle=r.uniform(-.412,.367)
        h=r.uniform(.183,.773) if j%4 else r.uniform(.548,1.883)
        scale=r.uniform(.524,1.668)
        dark=r.uniform(.633,.827)
        if not p or (is_arch and abs(p.x)<6.82 and z>3.): continue
        size=(h*1.147*scale,h*.94,h*.812)
        block(p-n*(h*.197),size,counts(m,4,2 if not j%2 else 0,1 if not j%4 else 0),
              angle,.185,.139,dark,2.935,tint=mineral(0x665f53,WET))

NAMES=('SeaArch','SeaStack','Skerry')
ROCKS={name:(lambda m,n=name:stones(m,n),4) for name in NAMES}
