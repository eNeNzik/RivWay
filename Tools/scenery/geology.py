"""Stratified cliff shelves, scree beds, boulders and decaying wood."""
import sys
from pathlib import Path
from functools import partial
from math import sin,cos,pi,copysign
from random import Random
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import V,X,Y,Z,TAU,unit,coat,shade,export_variants
from trees import axis,ANGLE

ROCKS={
    'Granite':(0x757679,1.28,.92,1.04,.89),
    'Basalt':(0x495354,.85,.94,1.29,.59),
    'Limestone':(0xb2ada2,1.412,.881,.916,.76),
    'RedRock':(0x9f5741,1.68,1.01,.91,.49),
    'Shale':(0x596061,1.84,.717,.721,.58),
    'Quartz':(0xbdaf9c,1.17,.916,1.07,.71),
    'MossStone':(0x627258,1.32,.97,.878,.932),
    'Sandstone':(0xb4794b,1.17,.989,1.18,.61),
}
WALLS={'SlateCut':0x656964,'SandCut':0xaa6441,'PaleCut':0x9a9382,'BasaltCut':0x434b51}
LITTER=['Shingle','Talus','Gravel','DryLeaves','Needles','Pinecones','BranchPile','Log','Stump',
        'ShelfFungi','Driftwood','Snag','Cairn','MossPatch']

def stone(color):
    return coat(color,.846,slot='Crag',tile=2.4)

def spow(x,p):
    return copysign(abs(x)**p,x)

def lump(m,p,radius,height,color,rand,shape=.77,small=False,tilt=0):
    w,d=radius
    n=7 if small or m.lod else 16
    angle=rand.random()*TAU
    spin=rand.uniform(-.093,.056)
    grain=[rand.uniform(.856,1.165) for _ in range(n)]
    ax=axis(angle)
    ay=axis(angle+pi*.5)
    rows=[]
    levels=((-1,.71),(.12,1),(.947,.59)) if small or m.lod else (
        (-1,.653),(-.652,.928),(-.081,1.),(.391,.91),(.513,.834),(.756,.721),(1.,.461))
    xform=[]
    for i in range(n):
        a=(i+rand.uniform(-.27,.27))*TAU/n
        xform.append(a)
    for j,(z,factor) in enumerate(levels):
        ring=[]
        for k,a in enumerate(xform):
            t=a+j*spin
            size=factor*grain[k]*rand.uniform(.91,1.099)
            x=spow(cos(t),shape)*size*w
            y=spow(sin(t),shape)*size*d
            h=z+rand.uniform(-.133,.131)
            ring.append(V(p)+ax*x+ay*y+Z*(h*height+x*tilt)+z*.177*w*ax)
        rows.append(ring)
    for j in range(len(rows)-1):
        for i,a in enumerate(rows[j]):
            k=(i+1)%n
            b,c,u=rows[j][k],rows[j+1][k],rows[j+1][i]
            tint=shade(color,rand.uniform(.899,1.072)*(.758+.252*(j+1)/len(rows)))
            m.poly((a,b,c),tint)
            m.poly((a,c,u),shade(tint,rand.uniform(.948,1.066)))
    m.poly(rows[0][::-1],shade(color,.66),-Z)
    top=V(p)+Z*height*1.105
    for i,corner in enumerate(rows[-1]):
        m.poly([corner,rows[-1][(i+1)%n],top],shade(color,rand.uniform(.97,1.057)),Z)

def rock(m,name):
    rgb,w,d,h,power=ROCKS[name]
    rand=Random(rgb)
    base=stone(rgb)
    lump(m,(0,0,.026),(w,d),h,base,rand,power,tilt=.13)
    for i in range(2 if m.lod else 7):
        t=rand.uniform(.122,.416)
        p=axis(i*ANGLE)*w*rand.uniform(.71,1.096)
        lump(m,p,(w*t,d*t),h*t*1.14,shade(base,rand.uniform(.79,1.117)),rand,power,True)

def cut(m,name):
    # The toe is always at local Y=0 or farther from the road. Ledges
    # overlap along X and disappear into the mountain on the far side.
    rgb=WALLS[name]
    r=Random(rgb)
    sandy=name=='SandCut'
    n=17 if m.lod else 46
    levels=[(-3.,1.),(-.41,.4),(.12,.15),(1.1,.53),(1.19,1.11),
            (2.01,.81),(3.56,1.35),(3.79,1.06),(5.14,1.46),(5.23,1.86),
            (6.78,1.37),(7.97,2.42),(9.65,3.32),(10.21,6.78),(8.5,10.2),(-4.,11.4)]
    if m.lod:
        levels=levels[::2]+[levels[-1]]
    else:
        # Break long flat faces into smaller eroded plates.
        levels=[v for (a,b),(c,d) in zip(levels,levels[1:])
                for v in ((a,b),(.53*a+.47*c,.53*b+.47*d+.139))]+[levels[-1]]
    spine=[.27*sin(i*.891)+.342*sin(1.881*i-.57) for i in range(n+1)]
    rows=[]
    for j,(z,y) in enumerate(levels):
        row=[]
        for i in range(n+1):
            x=13.2*(i/n-.5)
            jolt=r.uniform(-.176,.168)
            u=abs(x/6.6)
            dy=.552+spine[i]+jolt+sin(.46*x+.29*z)*.463
            if not sandy:
                dy+=.26*sin(2.372*x+z*.29)
            # Fractures drift across layers. A receding, irregular
            # shoulder keeps the silhouette from forming square blocks.
            dx=.241*sin(1.061*z+x*.379)+.279*sin(x*.642+z*.512)
            dy+=.296*sin(z*1.164+x*.481)+.271*cos(.603*z-x*1.037)
            if z>6:
                dy+=.491*sin(x*.766)*min(1.,(z-6)*.31)
            step=z+.431*sin(.237*x+.9)+x*.095+.34*jolt+.15*cos(1.2*x+z*.63)
            cutback=1.643*u**4*max(0.,z/10)
            row.append((x+jolt*.526+dx,max(.039,y+dy)+u**5*1.361,step-.55*u**6-cutback))
        rows.append(row)
    for j in range(len(rows)-1):
        tone=(.973+.077*sin(j*2.832))*(.857 if j%7==1 else 1.)
        for i in range(n):
            a,b=rows[j][i:i+2]
            d,c=rows[j+1][i:i+2]
            mat=shade(stone(rgb),tone*r.uniform(.934,1.068))
            m.poly((a,b,c),mat)
            m.poly((a,c,d),shade(mat,r.uniform(.943,1.061)))
    for i,s in ((0,-1),(n,1)):
        mid=(s*5.6,5.81,4.46)
        for j in range(len(rows)):
            m.poly([mid,rows[j][i],rows[(j+1)%len(rows)][i]],stone(rgb),s*X)
    for j in range(6 if m.lod else 24):
        s=r.uniform(.14,.84)
        lump(m,(r.uniform(-5.82,5.82),1.11+s,.096),(s*1.54,s),s,stone(rgb),r,.52,True)

def floor(m,name):
    r=Random(191+LITTER.index(name)*29)
    if name in ('Shingle','Talus','Gravel','Cairn','MossPatch'):
        cairn=name=='Cairn'
        for i in range(6 if m.lod or cairn else 22):
            w=r.uniform(.047,.171)
            d=r.uniform(.616,1.15)*w
            p=axis(i*ANGLE)*r.uniform(.03,.812)
            h=.391*w
            if cairn:
                w,d,h=.381-i*.047,.259-i*.029,.136-i*.013
                p=axis(i*ANGLE)*.046+Z*(i*.223-i*i*.011)
            if name=='Talus':
                p*=1.81
                w*=2.24
                h=w*.623
            if name=='Gravel':
                w*=.49
                d*=.46
                h*=.57
            if name=='MossPatch':
                w*=1.67
            color=r.choice((0x817769,0x655e57,0x998f83,0xb4a891)) if name!='MossPatch' else 0x61682c
            lump(m,p,(w,d),h,stone(color),r,r.uniform(.491,.961),True)
        return
    if name in ('Needles','DryLeaves','Pinecones'):
        for i in range(15 if m.lod else 61):
            p=axis(i*ANGLE)*r.uniform(.12,.786)+Z*r.uniform(.012,.043)
            a=r.random()*TAU
            d=axis(a)
            w=axis(a+pi/2)*r.uniform(.019,.047)
            col=coat(r.choice((0x914e1d,0xa5722b,0x513b16,0xa3842f,0xc38947)),slot='Leaves')
            if name=='Needles':
                for j in (0.,.22,.32):
                    q=axis(a+j)*r.uniform(.06,.151)
                    m.poly((p,p+w*.18,q+p+Z*.007),col,Z)
            elif name=='Pinecones':
                if i>9:
                    break
                m.lathe(p+Z*.026,d,[(-.064,.012),(-.041,.034),(.013,.038),
                                   (.061,.022),(.083,.004)],col,7,True)
                if not m.lod:
                    for k in range(14):
                        v=Z*sin(k*ANGLE)+axis(a+pi*.5)*cos(k*ANGLE)
                        q=p+Z*.026+v*.033+d*(k*.007-.047)
                        m.poly([q-d*.021,q+v*.023+d*.019,q+d*.024],shade(col,1.39))
            else:
                m.poly([p,p+w+d*.041,p+.12*d+Z*.014,p-w+d*.055],col,Z)
                m.poly([p-w*.072,p+w*.072,p+d*.112+Z*.026],shade(col,.65),Z)
        return
    if name=='ShelfFungi':
        # Bracket fungi grow in shelves around the tapered snag.
        for i in range(13 if not m.lod else 6):
            h=.612+i*.078+r.uniform(-.04,.04)
            d=axis(i*.711+.36*sin(i*2))
            p=d*(.416-.021*h)+Z*h
            f=r.uniform(.66,1.214)
            m.lathe(p,Z,[(-.046*f,.063*f),(-.031*f,.102*f),(.016*f,.153*f),(.041*f,.052*f)],
                    coat(0xab5b38),12,True,oval=.807)
            m.lathe(p,Z,[(-.033*f,.106*f),(-.024*f,.135*f),(-.019*f,.138*f)],
                    coat(0xddb789),10,False,oval=.807)
        return
    wood=coat(0x736251 if name=='Driftwood' else 0x574436,.91,slot='Bark')
    heart=coat(0xb3824e,.76,slot='Bark')
    if name in ('Stump','Snag'):
        h=6.33 if name=='Snag' else .773
        m.lathe((0,0,0),Z,[(-.48,.672),(.05,.564),(.36,.411),(h,.28)],wood,12,True)
        m.cylinder((0,0,h+.014),.241,.045,heart,12)
        for i in range(6):
            d=axis(i*ANGLE)
            m.tube([Z*.21,d*.727+Z*.163,d*1.33-Z*.184],[.191,.128,.045],wood,6)
        if name=='Snag':
            for j in range(9):
                p=Z*(1.984+j*.479)
                d=axis(j*ANGLE)
                m.tube([p,p+d+Z*.256,p+d*1.611+Z*1.119,p+d*2.205+Z*1.299],
                       [.17,.093,.055,.027],wood,7)
        elif not m.lod:
            for j in range(3):
                m.torus((0,0,h+.037),Z,.052*(j+1),.006,wood)
        return
    for j in range(11 if name=='BranchPile' else 1):
        radius=.334 if name=='Log' else .193 if name=='Driftwood' else .025
        length=4.812 if name=='Log' else 2.418 if name=='Driftwood' else 1.15
        p=Y*r.uniform(-.47,.47)+Z*radius*.91
        d=axis(r.uniform(-.263,.231))
        normal=unit(d.cross(Z))
        m.tube([p-d*length*.5,p+normal*.056+Z*.014,p+d*length*.5],
               [radius,radius*.89,radius*.73],wood,7 if m.lod else 13)
        for s in (-1,1):
            m.cylinder(p+d*s*(length*.5+.011),radius*(.864 if s<0 else .625),.03,heart,11,d)
        for i in range(3):
            a=p+d*r.uniform(-length*.35,length*.35)
            m.tube([a,a+normal*radius*1.22+Z*radius,a+normal*radius*1.77+Z*2.12*radius],
                   [radius*.42,radius*.312,radius*.15],wood,6)

MODELS={name:(partial(fn,name=name),2) for family,fn in ((ROCKS,rock),(WALLS,cut),(LITTER,floor))
        for name in family}
if __name__=='__main__':
    export_variants('Debris',MODELS,sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ())
