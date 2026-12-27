"""Generate sculpted trunks, roots, layered branches and crossed LODs.
The same seed generates both the near tree and the foliage silhouette bake.
"""
import sys
from pathlib import Path
from random import Random
from math import sqrt,pi,cos,sin
from functools import partial
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import Kit, TAU, V, X, Y, Z, coat, shade, unit, export_variants

# Kind, age/height, expected crown radius, trunk taper, first live whorl,
# branch atlas cell, density and season. Every species has its own outline.
TREES={
    'Fir':      ('cone',   19.,3.11,.311,.115,0,18,0xcedccc),
    'Spruce':   ('weep',   22.,3.48,.354,.08,1,21,0xc4d8ea),
    'Cedar':    ('flat',   16.,4.15,.41,.21,2,13,0xd1d5b6),
    'Larch':    ('spire',  17.,2.66,.32,.19,3,18,0xffd991),
    'Pine':     ('crown',  18.,4.06,.344,.49,1,13,0xe0dcbc),
    'Redwood':  ('spire',  29.,4.09,.77,.29,2,22,0xc0cdb8),
    'Juniper':  ('scrub',  7.6,2.75,.239,.115,0,15,0xd4d9c9),
    'Cypress':  ('column', 13.,1.61,.243,.059,2,21,0xc0d49a),
    'Oak':      ('oak',    13.,6.32,.56,.22,5,13,0xc5c591),
    'Birch':    ('birch',  14.,3.558,.199,.33,6,15,0xf2efb1),
    'Maple':    ('maple',  12.,4.68,.35,.181,7,13,0xffd299),
    'Aspen':    ('aspen',  16.,3.08,.29,.21,6,16,0xeada8a),
    'Beech':    ('beech',  15.,5.58,.519,.16,4,15,0xdedcbb),
    'Willow':   ('willow', 12.,5.75,.633,.265,8,14,0xeaf1ab),
    'Alder':    ('alder',  9.2,4.19,.239,.102,11,12,0xb9cab1),
    'Palm':     ('palm',   10.,4.44,.277,.857,9,17,0xe5dbb3),
}
BARK={
    'Birch':0xcfcabe,'Aspen':0xaaa993,'Redwood':0x7a4930,'Pine':0x785641,
    'Cedar':0x5a4333,'Maple':0x66544b,'Beech':0x8a8980,'Palm':0x8f795c,
}
ANGLE=pi*(3.-sqrt(5))

def axis(a):
    return V((cos(a),sin(a),0))

def tint(rgb,amount,slot='Branches',ao=.96):
    return shade(coat(rgb,.82,ao=ao,slot=slot),amount)

def card(m,cell,a,b,w,side,col,curve=0.,tip=1.,stiff=.1,flex=.81,normal=None):
    # Curved, tapered sprays. UVs never touch a neighbour in the atlas.
    a,b=V(a),V(b)
    d=b-a
    right=unit(side)*w*.5
    def coord(x,y):
        return ((cell%4+.008+x*.984)*.25,(cell//4+.992-.984*y)*.25)
    def row(t):
        h=a+d*t+Z*(curve*sin(pi*t))
        v=right*(1.-t*(1.-tip))
        return [h-v,h+v]
    n=1 if m.lod or abs(curve)<.012 else 2
    for i in range(n):
        t,u=i/n,(i+1)/n
        start,end=row(t),row(u)
        weights=[stiff+(flex-stiff)*f for f in (t,t,u,u)]
        m.poly([start[0],start[1],end[1],end[0]],col,normal,
               uv=(coord(0,t),coord(1,t),coord(1,u),coord(0,u)),weights=weights)

def trunk(m,kind,h,r,tree,rand):
    # Flaring buttress roots, a fluted lower bole, narrower annual growth.
    color=BARK.get(tree,0x68513e)
    wood=coat(color,.88,slot='Bark',tile=.86)
    phase=rand.random()*TAU
    lean=rand.uniform(.014,.055)
    if kind in ('palm','scrub','oak','willow'):
        lean*=2.06
    elif kind in ('column','spire'):
        lean*=.41
    def stem(t):
        bow=sin(t*4.56)*.36+sin(t*12.91)*.079
        return Z*h*t + axis(phase)*(t+bow)*h*lean+axis(phase+1.5)*sin(t*6.14)*h*lean*.238
    n=8 if m.lod else 15
    origin=-min(.9,r*2.2)/h
    zsteps=[origin,0,.034,.077,.162,.244,.342,.462,.585,.715,.812,.927,1.]
    if m.lod:
        zsteps=[origin,0,.084,.259,.54,.794,1.]
    def radius(t):
        if kind=='palm':
            return r*(.96-.38*t+.48*max(0,1-9*t))
        return r*(max(.031,(1-t)*(.99-.30*t))+.433*max(0.,1-15*t))
    ribs=[rand.uniform(.92,1.15) for i in range(n)]
    rings=[]
    uvs=[]
    for t in zsteps:
        rings.append([stem(t)+axis(TAU*j/n+.41*t)*radius(t)*ribs[j] for j in range(n)])
        uvs.append([(j/n*TAU*r,t*h*.51) for j in range(n)])
    def bark(i,j):
        value=(.7+.318*min(1.,i*.443))*(.93+.081*sin(j*1.813))
        return shade(wood,value)
    m.sheet(rings,bark,ring=True,cap=True,uvs=uvs)
    if not m.lod:
        for i in range(7):
            d=axis(TAU*i/7+rand.random()*.188)
            m.tube([stem(.022)+d*r*.583,d*r*1.61+Z*.134,d*r*2.52-Z*.079,d*r*3.77-Z*.448],
                   [r*.455,r*.311,r*.243,.025],shade(wood,rand.uniform(.68,.93)),6)
        if kind in ('birch','aspen','palm'):
            for j in range(37):
                t=.023+.75*j/37
                d=unit(stem(t+.003)-stem(t-.003))
                a=rand.random()*TAU
                # Bark scars wrap partway around the curved trunk.
                pts=[stem(t)+Z*(.015*sin(j*5+k*3))+axis(a+k*.31)*radius(t)*1.068
                     for k in range(6 if kind!='palm' else 21)]
                m.tube(pts,.014 if kind!='palm' else .027,shade(wood,.44 if kind!='palm' else .61),4)
        else:
            for j in range(6):
                t=.039+rand.random()*.242
                p=stem(t)
                d=axis(j*ANGLE)
                if t<.45:
                    m.tube([p,p+d*r*1.1+Z*.211,p+d*r*1.43+Z*.354],
                           [r*.234,r*.13,r*.081],wood,6)
    return stem,wood

def evergreen(m,kind,height,radius,base,cell,layers,hue,stem,wood,rand):
    # Separate whorls of asymmetric needles. Old branch ends droop and
    # young outer growth rises toward the light.
    for i in range(layers):
        k=i/(layers-1)
        t=base+(.955-base)*k
        w=radius*(1-.90*k)**.74
        if kind=='flat':
            w=radius*(1-.57*k)*(.83+.28*sin(k*2*pi+.47))
        elif kind=='crown':
            w=radius*(sin(.51+k*2.49)**.6)
        elif kind=='column':
            w=radius*(.72+.31*sin(.36+k*pi))*(1-k**6*.66)
        elif kind=='spire':
            w=radius*(1-k*.889)**1.042
        elif kind=='scrub':
            w=radius*(.71+.53*sin(.54+k*3.066))*(1.-.66*k)
        count=max(4,round(6.75-2.1*k)) if not m.lod else 4
        for j in range(count):
            # Thin selected rows, retaining a dominant leader. An
            # asymmetric crown breaks up the silhouette against the sky.
            if j>=3 and rand.random()<.16+.14*sin(i*2.1):
                continue
            a=i*ANGLE+TAU*j/count+rand.uniform(-.294,.294)
            d=axis(a)
            right=axis(a+pi/2)
            p=stem(t+rand.uniform(-.032,.029))
            l=w*rand.uniform(.668,1.243)*(1.+.116*sin(a+5.1*t)+.076*cos(3*a-6.2*t))
            rise={'weep':-.29,'column':.767,'flat':.0,'crown':.133}.get(kind,-.109)+.355*k
            b=p+d*l+Z*((rise+rand.uniform(-.104,.137))*l)+right*rand.uniform(-.159,.159)*l
            bend=-l*(.051 if kind=='flat' else .134)
            if not m.lod:
                r=min(.088,.034*l)
                m.tube([p,p.lerp(b,.48)+Z*bend,p.lerp(b,.88)+Z*bend*.48],
                       [r,r*.57,.014],wood,5)
            tinting=tint(hue,rand.uniform(.839,1.118)*(.77+.26*k),ao=.73+.24*k)
            # Smaller sprays expose light between branch tips.
            count2=3 if m.lod else 4
            for s in range(count2):
                side=1 if s%2==0 else -1
                q=(s//2)*.344+rand.uniform(-.038,.057)
                u=p.lerp(b,q)+Z*bend*sin(q*pi)
                v=p.lerp(b,q+rand.uniform(.678,.893) if not m.lod or s>1 else rand.uniform(.97,1.21))
                v+=right*l*side*(.105+q*.219)+Z*rand.uniform(-.11,.11)*l
                if kind=='weep':
                    v.z-=l*rand.uniform(.02,.24)
                spread=right+Z*side*rand.uniform(.21,1.64)
                width=max(.52,l*rand.uniform(.75,1.)*(1.23 if m.lod else 1.))
                card(m,cell,u,v,width,spread,tinting,bend*(.91-q),.72,.07*t,.51+.31*k)
            if kind in ('weep','cone','flat') and not m.lod:
                for sign in (-1,1):
                    for t0 in (.398,.711):
                        u=p.lerp(b,t0)+Z*bend*sin(pi*t0)
                        v=u+d*l*rand.uniform(.208,.41)+right*l*sign*rand.uniform(.124,.367)
                        v.z-=l*rand.uniform(.18,.59 if kind=='weep' else .325)
                        card(m,cell,u,v,l*rand.uniform(.415,.565),right+Z*sign*.64,
                             shade(tinting,rand.uniform(.81,1.19)),bend*.31,tip=.74,stiff=.29,flex=.88)
    for j in range(11):
        a=j*ANGLE
        t=j/10
        card(m,cell,stem(.864+t*.092),stem(.937+t*.066)+axis(a)*(.922-.814*t)+Z*.36,
             1.26-.87*t,axis(a+pi*.5)+Z*.43,tint(hue,1.09),.041,.27,stiff=.23,flex=.884)

def deciduous(m,kind,h,radius,base,cell,layers,hue,stem,wood,rand):
    for i in range(layers):
        t=i/layers
        a=i*ANGLE+.372
        p=stem(base+(.843-base)*t)
        d=axis(a)
        w=axis(a+pi*.5)
        span=radius*(sin(.811+t*2.108)**.82)*rand.uniform(.746,1.018)
        if kind in ('birch','aspen'):
            span*=.91+.127*sin(3*t)
        rise=h*(.21-.102*t)*rand.uniform(.735,1.26)
        if kind=='oak':
            rise*=.66
        c=p+d*span*.623+Z*rise+w*rand.uniform(-.36,.36)
        half=p.lerp(c,.56)+w*rand.uniform(-.32,.32)+Z*.33
        width=(.185 if kind in ('oak','willow') else .083)*(1-t*.713)
        m.tube([p,half,c],[width*1.25,width*.81,width*.49],wood,5 if m.lod else 8)
        for j in (-1,0,1):
            q=c.lerp(half,.43 if j else 0.)
            distal=d*(.427-.181*abs(j))+w*(.319*j)
            point=q+distal*span+Z*rand.uniform(.23,1.004)
            if i==layers-1:
                point.z=max(point.z,h*.923)
            if not m.lod:
                m.tube([q,q.lerp(point,.5)-Z*.143,point],[width*.57,.044,.012],wood,5)
            size=min(2.77,max(1.527,radius*.453))*(1.-t*.115)
            leaf_count=5 if m.lod else 16
            for k in range(leaf_count):
                angle=k*ANGLE+j*1.827+i*1.173
                up=rand.uniform(-.695,1.068)
                v=axis(angle)+Z*up
                u=point-v*(size*.21)
                length=size*rand.uniform(.675,1.19)
                if m.lod:
                    length*=1.33
                b=point+v*length*.747
                col=tint(hue,rand.uniform(.77,1.16)*(.947+.17*up),ao=.842+.1*up)
                turn=axis(angle+pi*.5)+Z*rand.uniform(-1.21,1.21)
                if kind=='willow' and k%3!=0:
                    u=point+v*size*.372
                    b=u+axis(angle)*.72-Z*min(4.,rand.uniform(1.87,4.35))
                    turn=axis(angle+pi*.5)
                    curve=.235
                else:
                    curve=length*.152
                card(m,cell,u,b,length*1.347,turn,col,curve,.845,.122,.885)
            if not m.lod:
                for side in (-1,1):
                    s=point+(w*side+Z*.687)*size*.559
                    m.tube([q.lerp(point,.816),s],[.026,.006],wood,4)
    for i in range(12):
        turn=axis(i*ANGLE)
        card(m,cell,stem(.844),stem(.971)+turn*radius*.28+Z*.73,radius*.60,
             axis(i*ANGLE+pi*.5),tint(hue,1.025),.17,stiff=.19,flex=.92)

def palm(m,h,radius,cell,layers,hue,stem,wood,rand):
    for i in range(layers):
        t=i/(layers-1)
        a=i*ANGLE
        p=stem(.9+.1*t)
        d=axis(a)
        w=axis(a+pi*.5)
        span=radius*(1-.345*t)
        tip=p+d*span+Z*(-1.98+4.57*t)
        length=2.26-.711*t
        card(m,cell,p,tip,length,w,tint(hue,.764+.28*t),1.45,1,.06,.78)
        if not m.lod:
            c=p.lerp(tip,.5)+Z*1.45
            m.tube([p,c,tip],[.081,.045,.006],wood,5)
            for j in range(19):
                q=(j+1)/21
                root=p.lerp(tip,q)+Z*sin(q*pi)*1.45
                end=root+w*((-1 if j%2 else 1)*sin(q*pi)**.74*length*.45)+d*.622-Z*.57
                m.poly([root-.083*d,root+.078*d,end],coat(0x5b7839,slot='Leaves'),weights=(.4,.4,.9))
    for i in range(7):
        m.ellipse(stem(.931)+axis(i*ANGLE)*.293,(.142,.163,.193),wood,9,5)

def grow(m,name):
    kind,h,w,r,base,cell,count,hue=TREES[name]
    rand=Random(353+list(TREES).index(name)*37)
    stem,wood=trunk(m,kind,h,r,name,rand)
    if kind=='palm':
        palm(m,h,w,cell,count,hue,stem,wood,rand)
    elif cell<4:
        evergreen(m,kind,h,w,base,cell,count,hue,stem,wood,rand)
    else:
        deciduous(m,kind,h,w,base,cell,count,hue,stem,wood,rand)

def extent(m):
    top=max(p.z for p in m.vertices)
    bottom=min(p.z for p in m.vertices)
    width=max(2*max(max(abs(p.x),abs(p.y)) for p in m.vertices),top-bottom)
    return (top+bottom)*.5,width*1.052

def recipe(m,name):
    if m.lod<2:
        grow(m,name)
        return
    # The actual high mesh is projected orthographically in crown_bake.py.
    # Two views preserve asymmetric crowns at very low screen sizes.
    detail=Kit()
    grow(detail,name)
    z,w=extent(detail)
    index=list(TREES).index(name)
    p=Z*z
    for i,d in enumerate((X,-Y)):
        cell=index+i*16
        def uv(a,b):
            return ((cell%4+.001+.998*a)*.25,(cell//4+.001+.998*b)*.125)
        for j in range(2):
            lo=(j-1)*w*.5*Z
            hi=j*w*.5*Z
            half=d*w*.5
            m.poly((p-half+lo,p+half+lo,p+half+hi,p-half+hi),
                   coat(0xffffff,slot='Crown'),uv=(uv(0,1-j*.5),uv(1,1-j*.5),
                   uv(1,.5-j*.5),uv(0,.5-j*.5)),weights=(j*.18,j*.18,.18*(j+1),.18*(j+1)))

if __name__=='__main__':
    recipes={n:(partial(recipe,name=n),3) for n in TREES}
    export_variants('Trees',recipes,sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ())
