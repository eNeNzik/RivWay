"""Watertight fracture and bedrock primitives for the island.

The sampler is shared by single stones, large cuts, retaining fill and
the coast. A surface is the intersection of a rounded seed with fault
planes. Each exposed face receives erosion in object space before the
world-space material adds mineral grains and staining.
"""
from random import Random
from math import sin,cos,sqrt
from functools import lru_cache
from mathutils.noise import noise as grain
from kit import V,Z,TAU,coat,shade

# The surface kind travels with the stone, independent of its dimensions.
# In M_Crag it selects quartz, bedding, columnar and mossy weathering.
GRANITE=.051
QUARTZ=.168
SLATE=.274
LIME=.389
BASALT=.521
IRON=.652
SAND=.749
MOSS=.869
WET=.957


def mineral(rgb,kind=GRANITE,tone=1.,ao=1.):
    return shade(coat(rgb,.79,glow=kind,ao=ao,slot='Crag',tile=1.91),tone)


def smoothmax(a,b,r):
    h=max(0.,r-abs(a-b))
    return max(a,b)+.25*h*h/r


@lru_cache(None)
def net(n):
    # A welded cube sphere. Opposing faces reverse winding but share
    # their seam vertices. Dyadic levels hit identical profile samples.
    table={}
    points=[]
    quads=[]
    for face in range(3):
        a=(face+1)%3
        b=(face+2)%3
        for sign in (-1,1):
            rows=[]
            for j in range(n+1):
                line=[]
                for i in range(n+1):
                    xyz=[0]*3
                    xyz[face]=sign*n
                    xyz[a]=(2*i-n)*sign
                    xyz[b]=2*j-n
                    key=tuple(xyz)
                    if key not in table:
                        table[key]=len(points)
                        points.append(tuple(k/n for k in xyz))
                    line.append(table[key])
                rows.append(line)
            for j in range(n):
                for i in range(n):
                    quads.append((rows[j][i],rows[j][i+1],rows[j+1][i+1],rows[j+1][i]))
    return points,quads


def ellipsoid(m,origin,axes,mat,seed,n=9,power=3.1,angle=0.,tilt=0.,pitch=.0,rough=1.,
              column=0,rounding=.084,minimum=None,dip=.0):
    """Cut across an anisotropic boulder or a section of a volcanic column.

    n is samples per direction on each of six patches. A column keeps
    most of its side faces aligned, with breakage around the end caps.
    Tilt and pitch are rise per metre in the two local directions.
    """
    center=V(origin)
    ax,ay,az=axes
    ux=V((cos(angle),sin(angle),tilt))
    uy=V((-sin(angle),cos(angle),pitch))
    r=Random(seed)
    phase=r.random()*TAU
    def rnd(): return r.uniform(-1.,1.)
    shifts=V((48*rnd(),68*rnd(),74*rnd()))
    leans=(.159*rnd(),.123*rnd())
    seams=[]
    for i in range(7):
        theta=phase+i*2.39996323
        v=.863*rnd()
        d=sqrt(1.-v*v)
        direction=V((d*cos(theta),d*sin(theta),v))
        limit=r.uniform(.861,1.154)
        if column:
            direction.z=r.choice((-1.,1.))*r.uniform(.56,.93)
            direction.normalize()
            limit=1.243
        seams.append((direction,1./limit))
    fences=[]
    if column:
        for j in range(column):
            a=j*TAU/column+r.uniform(-.061,.061)
            fences.append((cos(a)*r.uniform(.94,1.037),sin(a)*r.uniform(.94,1.037)))
    soft=mat.glow in (LIME,IRON,SAND)
    slab=mat.glow in (SAND,IRON,LIME,SLATE)
    wave=4.3 if soft else 2.613
    grooves=r.uniform(.029,.132)
    light=r.uniform(.877,1.041)
    crease=r.uniform(-.641,.641)
    points,quads=net(n)
    coords=[]
    tones=[]
    ao=[]
    for x,y,z in points:
        rel=V((x,y,z))
        if column:
            section=max(a*x+b*y for a,b in fences)
            radius=smoothmax(section,abs(z),rounding)
        else:
            radius=(abs(x)**power+abs(y)**power+abs(z)**power)**(1./power)
        for plane,strength in seams:
            radius=smoothmax(radius,rel.dot(plane)*strength,rounding)
        rel/=radius
        x,y,z=rel
        s=rel+shifts
        # A coarse ridged component preserves the characteristic shape
        # at all viewing distances. Fine material is removed near joints.
        field=grain(s*1.12,noise_basis='PERLIN_NEW')
        chips=grain(s*3.76,noise_basis='PERLIN_NEW') if n>=5 else 0.
        grainy=abs(grain(s*8.712,noise_basis='PERLIN_NEW')) if n>=10 else .155
        line=z-.136*x+.092*y+dip*(.391*x+.236*y)
        e=line+field*.193
        channel=abs(x+crease+.316*z+.439*y+.227*field)
        shear=max(.0,1.-channel/.124)
        weather=.135*field+.067*chips+(.142-grainy)*.061-grooves*shear*shear
        crack=0.
        if slab or column:
            q=(7.119 if column else wave)*e+phase
            crack=max(.0,1.-abs(q-round(q))/.122)
            crack*=crack
            weather+=.017*cos(q*TAU)-.049*crack
        if column: weather*=.449
        weight=1.+rough*weather
        x=(x*weight+leans[0]*z)*ax
        y=(y*weight+leans[1]*z)*ay
        z=(z*(1.+.589*rough*weather)+.058*rough*field)*az
        v=center+ux*x+uy*y+Z*z
        if minimum is not None:
            # A smooth, strictly monotone limit preserves the front
            # silhouette and prevents folded triangles at the road toe.
            q=v.y-minimum
            if q<.31:
                v.y=minimum+.31/(1.+(.31-q)/.31)
        coords.append(v)
        tones.append(light*(1.+.147*field+.072*chips-.134*shear-.122*crack))
        base=max(0.,min(1.,.52+.59*rel.z))
        ao.append((.714+.286*base)*(1.-.26*shear-.16*crack))
    ids=m.points(coords)
    # One UV island on each of the six parameter patches. The material
    # samples in world space, but the importer still needs a stable tangent
    # frame at a fold or at a small chip near the end of a seam.
    for index,(a,b,c,d) in enumerate(quads):
        u,v=index%n,index//n%n
        A=(u/n,v/n)
        B=((u+1)/n,v/n)
        C=((u+1)/n,(v+1)/n)
        D=(u/n,(v+1)/n)
        tint=(tones[a]+tones[b]+tones[c]+tones[d])*.25
        vis=(ao[a]+ao[b]+ao[c]+ao[d])*.25
        paint=shade(mat,tint*(.788+.229*vis))._replace(ao=mat.ao*vis)
        # Choose the shorter diagonal so a chipped edge never becomes
        # a skinny spike. Keep normals shared through near levels.
        smooth=n>=4
        if (coords[a]-coords[c]).length_squared<(coords[b]-coords[d]).length_squared:
            m.face((ids[a],ids[b],ids[c]),paint,smooth=smooth,uv=(A,B,C))
            m.face((ids[a],ids[c],ids[d]),paint,smooth=smooth,uv=(A,C,D))
        else:
            m.face((ids[b],ids[c],ids[d]),paint,smooth=smooth,uv=(B,C,D))
            m.face((ids[b],ids[d],ids[a]),paint,smooth=smooth,uv=(B,D,A))


def counts(m,near,mid,far=2,very_far=1):
    return (near,mid,far,very_far)[m.lod]

# Width, worn colour, formation index, seed. The front of every large
# section is +Y from a surveyed origin. Exposed height includes a toe
# below the ground line to cover an inclined join between sections.
FORMATIONS={
    'SlateCut':(13.2,0x686e70,SLATE,523),
    'SandCut':(13.2,0xb07958,SAND,1691),
    'PaleCut':(13.2,0xb0ab98,LIME,2577),
    'BasaltCut':(13.2,0x545963,BASALT,2468),
    'Schist':(16.19,0x60666a,SLATE,211),
    'Fold':(16.19,0x76736a,SLATE,748),
    'Chalk':(16.19,0xc5bbaa,LIME,251),
    'Gneiss':(16.19,0x8b7f74,GRANITE,611),
    'Mesa':(16.19,0xac5946,IRON,414),
    'DuneRock':(16.19,0xaf6e4e,SAND,51),
    'Banded':(16.19,0xae7154,IRON,219),
    'LavaRock':(16.19,0x515357,BASALT,222),
}


def cliff(m,name):
    width,rgb,kind,seed=FORMATIONS[name]
    r=Random(seed)
    wide=width/16.19
    sand=kind in (SAND,IRON)
    dark=kind==BASALT
    tilt=r.uniform(-.29,.297)
    base=shade(mineral(rgb,kind),r.uniform(.876,1.092))
    drift=r.uniform(-.61,.61)
    serial=0
    def place(x,y,z,a,b,c,angle,power=4.37,slant=tilt,pitch=0.,rough=1.,tone=1.,
              col=0,level=1,threshold=3,wear=.073):
        nonlocal serial
        serial+=1
        if m.lod>threshold: return
        count=((18,10,5,3),(13,7,4,2),(8,4,2,1),(5,3,2,1),(3,2,1,1))[level][m.lod]
        ellipsoid(m,(x*wide,y,z+tilt*x*.37),(a*wide,b,c),shade(base,tone),seed*733+serial,count,
                  power,angle,slant,pitch,rough,col,wear,.04,drift)
    # The cut is made into solid bedrock. An asymmetric back fills the
    # slope regardless of which of the detailed ledges faces the camera.
    place(-.21,6.69,1.215,8.643,5.151,6.394,.009,3.479,tilt*.419,.181,1.091,.866,level=0)
    place(.67,6.4,5.018,7.143,4.986,4.219,-.012,3.163,tilt*.68,-.096,1.101,.96,level=1)
    if dark:
        # A cooling front creates irregular five-, six- and seven-sided
        # columns. Neighbours share a dip, joint heights and chipped caps.
        lean=r.uniform(-.216,.139)
        tall=name=='BasaltCut'
        for course in range(2):
            for i in range(13):
                x=(i-6)*1.214+course*.608+r.uniform(-.08,.081)
                y=.967+course*.923+.813*abs(i-6)/6+.399*sin(x*.741)
                size=r.uniform(.689,.891)
                summit=6.93+2.34*sin(x*.481+seed)+1.58*cos(x*.66)+r.uniform(-.4,.62)
                height=summit+course*1.911 if tall else summit*.617+course*2.49
                joint=min(height-.63,r.uniform(1.241,3.817))
                sides=r.choice((5,6,6,6,7))
                shade0=r.uniform(.781,1.17)
                for k,(low,high) in enumerate(((-2.96,joint+.073),(joint-.081,height))):
                    z=(low+high)*.5
                    q=(high-low)*.561
                    # Breaks and offsets above the horizontal cooling seam.
                    place(x+lean*z,y+.104*z,z,size,size*.96,q,.031*i+.024*k,
                          slant=.073,pitch=-.113,rough=.681,tone=shade0*(.886+.136*k),
                          col=sides,level=2,threshold=3 if not course else 2,wear=.026)
        for i in range(9):
            x=r.uniform(-6.92,7.)
            place(x,1.417,1.119,r.uniform(.47,1.088),.988,r.uniform(1.51,3.17),
                  r.uniform(-.388,.372),slant=.236,col=6,level=2,threshold=2,wear=.029)
    elif sand or kind==SLATE:
        # Sandstone benches weather back at different rates. A shale seam
        # forms a notch in the folds below alternating resistant layers.
        count={'Mesa':7,'SandCut':9,'Banded':12,'Schist':13,'SlateCut':9,
               'Fold':10,'DuneRock':6}[name]
        base_z=-2.772
        phase=r.random()*TAU
        cracked=name in ('Schist','Fold','SlateCut')
        for i in range(count):
            f=(i+.5)/count
            height=(12.376/count)*r.uniform(.81,1.329)
            z=base_z+.5*height
            base_z+=height
            value=1.+.13*sin(i*1.76+phase)+r.uniform(-.071,.063)
            split=3 if name=='Fold' else (2 if i%3 or cracked else 1)
            bend=.22*sin(i*.37+phase) if name=='Fold' else .089*sin(i*.43)
            for j in range(split):
                x=(j-(split-1)*.5)*15.231/split+r.uniform(-.628,.632)
                rise=.693*cos(x*.412+f*1.917) if name=='Fold' else .116*cos(x*.797)
                thickness=height*r.uniform(.723,.919)
                depth=3.463+r.uniform(-.584,.682)
                groove=.612+.396*cos(i*.671+x*.483+phase)+f*f*2.247
                steep=tilt+bend+(.172*sin(x*.483) if cracked else .036)
                place(x,depth+groove,z+rise,9.319/split+r.uniform(.145,.649),depth,thickness,
                      r.uniform(-.161,.162),4.33 if cracked else 3.396,steep,
                      r.uniform(-.038,.05),.993 if cracked else .823,value*r.uniform(.889,1.103),
                      level=1,threshold=3 if i%2==0 or split<2 else 2,wear=.096 if not cracked else .047)
                # Fragile plates above the line of erosion. Keep even the
                # broken outer edge keyed well into the parent bed.
                for k in range(3 if split==1 else 2):
                    dx=r.uniform(-5.18,5.18)/split
                    q=x+dx
                    s=r.uniform(.76,1.871)
                    place(q,groove+.811,z+rise+steep*dx+r.uniform(-.34,.37)*height,
                          s,1.411,.11+thickness*r.uniform(.193,.42),r.uniform(-.317,.277),
                          4.9,steep,-.083,.91,value*r.uniform(.883,1.139),level=3,threshold=1)
        if name=='DuneRock':
            for j in range(3):
                x=-4.591+4.456*j
                place(x,3.571,1.464,3.98,3.086,r.uniform(3.56,7.4),.219,2.42,tilt,.301,.894,1.097,level=1)
    else:
        # Interlocking spurs with two families of joints. Rounded corners
        # distinguish exfoliating granite from weathered limestone.
        soft=kind==GRANITE
        for i in range(6):
            x=(i-2.5)*2.663+r.uniform(-.57,.48)
            a=r.uniform(1.964,2.581)
            b=r.uniform(2.881,4.176)
            rise=r.uniform(6.51,10.89)+.773*sin(x*.76)
            y=b+.798+.538*sin(i*.98)
            yaw=r.uniform(-.33,.294)
            direction=r.uniform(-.571,.487)
            power=2.641 if soft else 4.79
            place(x,y,2.444,a,b,4.912,yaw,power,direction,.179,1.137,
                  r.uniform(.896,1.092),level=1)
            place(x+direction*.76,y+.498,rise-2.36,a*1.103,b,2.946,yaw+.16,power,
                  direction,.26,1.18,r.uniform(.971,1.142),level=1)
            for k in range(4):
                z=.72+1.461*k+r.uniform(-.411,.427)
                s=r.uniform(.449,1.194)
                place(x+r.uniform(-1.246,1.238),y-b+.943,z,a*.69,1.867,s,
                      yaw-.17,power,tilt,.031,1.171,r.uniform(.824,1.153),level=2,threshold=2)
    # Fragmented talus. Large foreground stones overlap the first ledge,
    # fines stay close to ground and wash into the roadside scree.
    for k in range(13):
        x=r.uniform(-7.23,7.21)
        radius=r.uniform(.53,2.157)
        up=r.uniform(.443,1.659)
        place(x,radius*.671+.676,-.31+up*.52,radius*1.329,radius,up*1.129+.714,
              r.uniform(-.436,.518),r.uniform(2.357,4.219),r.uniform(-.36,.48),
              .244,1.129,r.uniform(.798,1.136),level=2,threshold=2)
    for k in range(43):
        x=r.uniform(-7.11,7.013)
        s=r.uniform(.208,.697)
        place(x,.819+s,-.151,s*1.192,s*1.142,s*r.uniform(.71,1.595),
              r.uniform(-1.,1.),3.31,r.uniform(-.268,.275),.16,1.118,
              r.uniform(.742,1.186),level=4,threshold=1)
