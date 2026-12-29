"""Build closed interlocking rock faces on the erosion front.

The domain of a cutting is a section across strike (X) and bedding (Z).
A warped Voronoi partition gives a set of convex fracture polygons. The
exposed surfaces of adjacent polygons share their major geological folds
but expose different cleavage planes. Extrude each taper back into the
same buried mass. All levels use the same faults, including their dip.
"""
from math import sin,cos,hypot,exp,ceil,pi
from random import Random
from mathutils.noise import noise
from kit import V,shade

# Number of cross joints, beds, horizontal and vertical scatter, bedding
# offset, fold height, slippage and the width lost to frost at a seam.
BLOCKS={
    'SlateCut':(6,14,.381,.231,-.138,.318,.86,.072),
    'SandCut':(5,9,.392,.217,.066,.196,1.18,.168),
    'PaleCut':(7,6,.413,.384,.225,.437,1.03,.106),
    'Schist':(8,11,.312,.362,.364,.412,.93,.082),
    'Fold':(5,13,.357,.249,-.186,1.172,1.11,.105),
    'Chalk':(9,5,.277,.391,.197,.314,.93,.114),
    'Gneiss':(5,6,.412,.383,-.301,.631,1.237,.204),
    'Mesa':(6,6,.347,.271,.101,.212,1.214,.162),
    'DuneRock':(5,8,.397,.329,-.157,.685,1.248,.278),
    'Banded':(4,14,.371,.116,.103,.283,1.139,.127)
}

def partition(spec,seed):
    nx,nz,dx,dz,*_=spec
    r=Random(seed)
    start=[(0.,0.),(nx,0.),(nx,nz),(0.,nz)]
    sites=[]
    for j in range(nz):
        for i in range(nx):
            x=i+.5+r.uniform(-dx,dx)
            z=j+.5+r.uniform(-dz,dz)
            sites.append((x,z))
    for a,b in sites:
        ring=start
        for c,d in sites:
            u,v=c-a,d-b
            if (u==v==0.) or u*u+v*v>13.: continue
            edge=[]
            x,y=ring[-1]
            dist=(x-.5*(a+c))*u+(y-.5*(b+d))*v
            for X,Y in ring:
                s=(X-.5*(a+c))*u+(Y-.5*(b+d))*v
                if (dist<0)!=(s<0):
                    t=dist/(dist-s)
                    edge.append((x+(X-x)*t,y+(Y-y)*t))
                if s<=0: edge.append((X,Y))
                x,y,dist=X,Y,s
            ring=edge
        # Tiny faces at near-coincident vertices can collapse when FBX
        # rounds coordinates. The discarded sliver is inside the joint.
        ring=[(17.26*(x/nx-.5),12.97*z/nz-3.457) for x,z in ring]
        while len(ring)>3:
            edges=[hypot(x-ring[i-1][0],z-ring[i-1][1]) for i,(x,z) in enumerate(ring)]
            if min(edges)>.091: break
            i=edges.index(min(edges))
            p,q=ring[i],ring[i-1]
            ring[i-1]=((p[0]+q[0])*.5,(p[1]+q[1])*.5)
            del ring[i]
        yield ring


def veneer(m,name,tone,width,seed):
    m.tangent_angle=.968
    spec=BLOCKS[name]
    nx,nz,_,_,dip,fold,slip,soft=spec
    rng=Random(41137*seed)
    h=rng.random()*71.
    k=rng.random()*81.
    phase=rng.random()*pi*2.
    upper=rng.uniform(-1.07,1.26)
    sandstone=name in ('Mesa','DuneRock','SandCut','Banded')
    natural=name in ('SlateCut','SandCut','PaleCut')
    laminated=nz>=9
    scale=width/16.19
    # Limit the total area of thin triangles on the inside of a spur.
    step=(.159,.369,.893,12.)[m.lod]
    inner=(10,5,2,1)[m.lod]
    peak=13./nz
    def field(a,b,f):
        return noise(V((a*f+h,b*f+k,phase)),noise_basis='PERLIN_NEW')
    def section(x,z):
        # A triangular deformation (first x, then z) preserves the
        # orientation of the cells along very steep anticlines.
        X=x+upper*z*.157+.142*sin(z*.993+phase)+.054*sin(.567*x+.36*z)
        q=.5+.5*sin(.29*X+phase)
        back=max(.0,(z-3.68)/5.9)
        Z=z+dip*X+fold*(.84*sin(.531*X+phase+.13*z)+.345*sin(.917*X-.066*z))
        if natural:
            # At a natural skyline the larger beds erode as a group.
            # A low saddle and unequal shoulders carry across many joints.
            # Keep the profile identical all the way to the distant mesh.
            saddle=exp(-((X-2.65*cos(phase))*.39)**2)
            crown=1.29*q-.475-.97*saddle+.183*cos(.782*X+phase)
            crown-=1.73*abs(x/8.63)**3
            Z+=back*back*crown
        else:
            Z+=back*back*(1.512*q+.617*cos(X*1.314+phase)+.34*sin(X*2.84)-.829-
                          2.419*abs(x/8.63)**3)
        return X*scale,Z
    for index,ring in enumerate(partition(spec,seed)):
        r=Random(607*seed+31*index)
        a=sum(p[0] for p in ring)/len(ring)
        b=sum(p[1] for p in ring)/len(ring)
        length=max(hypot(x-a,z-b) for x,z in ring)
        rings=max(1,round(inner*min(1.39,.479+.281*length)))
        if m.lod==3: rings=1
        low=soft*r.uniform(.672,1.364)
        drop=slip*r.uniform(-.68,.757)
        tilt=r.uniform(-.371,.406)
        lean=r.uniform(-.563,.501)
        fade=r.uniform(-.064,.084)
        a1=r.uniform(-.76,.93)
        a2=r.uniform(-1.19,1.32)
        seep=cos(b*.92+phase)*.126 if sandstone else .049*sin(a*.573)
        block=shade(tone,1.+seep+fade)
        edge=[]
        for j,(x,z) in enumerate(ring):
            u,v=ring[j-1]
            n=max(1,ceil(hypot(x-u,z-v)/step))
            for t in range(n):
                w=t/n
                edge.append((u+(x-u)*w,v+(z-v)*w))
        step_count=len(edge)
        def profile(x,z):
            # Slip along a primary fracture, plus a shorter offset on a
            # second cleavage. Anisotropic erosion follows the lamination.
            X,Z=section(x,z)
            dx,dz=(x-a)/length,(z-b)/peak
            g=field(x,z,.418)
            coarse=field(x,z*1.13,1.138)
            split=dx+.227*dz+.26*coarse-a1
            fault=abs(split)
            notch=.13*max(0.,1.-fault*12.)**2
            shelf=sin(phase+z*1.588+.168*x+1.738*g)
            groove=.121*cos(4.071*z+.67*x+phase+1.42*coarse)
            lc=field(x,z*1.6,3.471) if m.lod<2 else 0.
            chip=abs(field(x,z,9.72)) if not m.lod else .17
            chips=.121*lc+.091*chip
            tiltplane=tilt*dx+lean*dz-.408*max(-.17,min(.64,split))
            bed=groove+.196*shelf if laminated or sandstone else .096*shelf
            joint=sin(phase+.491*x+.171*z)
            undercut=exp(-abs(z*.83+.253*x+a2+coarse*.563)*3.69)
            y=1.018+drop+tiltplane+bed+.631*g+.226*coarse+chips+notch
            y+=.409*joint+.179*cos(x*1.21-z*.717)+.307*undercut
            y+=2.596*max(0.,(z-3.6)/6.)**2+1.031*(abs(x)/8.63)**3
            if y<.43: y=.104+.326/(1.+(.43-y)/.326)
            tone=1.+coarse*.047+lc*.081+g*.086-.832*notch-.122*undercut
            return X,y,Z,tone,coarse
        points=[]
        colours=[]
        tex=[]
        def vertex(p,vis):
            points.append(p)
            colours.append(vis)
        x,y,z,light,_=profile(a,b)
        vertex((x,y,z),light)
        tex.append((a,b))
        def row(rad,wear=0.,offset=0.,rear=False):
            for x,z in edge:
                w=a+(x-a)*rad
                q=b+(z-b)*rad
                X,D,Z,v,fracture=profile(w,q)
                if rear:
                    # A joint ends before reaching intact bedrock. Key
                    # even the highest split fragments into the central
                    # core so that no slab hangs detached over the verge.
                    # The rear cap has only a single fan. Retain its
                    # convexity even where the exposed face bends twice.
                    X=.431*scale*w
                    Z=2.37+.421*(q+dip*w-2.37)
                    D=6.74
                    v=.758
                else:
                    D=min(5.41,D)+offset+low*wear*(1.163+.928*fracture)
                    if D>5.34: D=5.34+.36*(1.-exp((5.34-D)/.36))
                    v*=1.-min(.328,.095*wear+.15*offset)
                vertex((X,D,Z),v)
                tex.append((w,q))
        for j in range(1,rings+1):
            row((1.-low)*j/rings,0. if j<rings else .136)
        if m.lod<2: row(1.-.38*low,.574)
        if m.lod!=3: row(1.-.073*low,1.842,.131)
        if not m.lod: row(.998,2.531,.562)
        row(.994,rear=True)
        vertex((a*scale*.431,6.74,2.37+.421*(b+dip*a-2.37)),.712)
        tex.append((a,b))
        ids=m.points(points)
        def face(i,j,k,smooth=True):
            c=(colours[i]+colours[j]+colours[k])/3.
            painted=shade(block,.349+.651*c)._replace(ao=max(.42,min(1.,c)))
            # Stable parametric UVs are used for tangents. The world shader
            # fetches its normal and albedo at the actual point of contact.
            uv=tex[i],tex[j],tex[k]
            (A,B),(C,D),(E,F)=uv
            if abs((C-A)*(F-B)-(D-B)*(E-A))<.001 or not smooth:
                uv=((0,0),(1,0),(0,1))
            m.face((ids[i],ids[j],ids[k]),painted,smooth=smooth and m.lod!=3,uv=uv)
        last=len(ids)-1-step_count
        for i in range(step_count):
            j=(i+1)%step_count
            face(0,1+i,1+j)
            for n in range(1,last,step_count):
                p,q=n+i,n+j
                smooth=n+step_count<last
                face(p,p+step_count,q+step_count,smooth)
                face(p,q+step_count,q,smooth)
            face(last+j,last+i,len(ids)-1,False)
