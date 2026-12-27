"""Small island plants, roadside meadow clumps and forest-floor dressing."""
from pathlib import Path
import sys
from functools import partial
from math import sin,cos,sqrt,pi
from random import Random
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import TAU,V,X,Y,Z,shade,unit,coat,export_variants
from trees import card,tint,axis,ANGLE

# Radius of patch, height, blade width, number of clumps and summer colour.
GRASSES={
    'BentGrass':(.63,.31,.014,11,0x91a353),
    'BlueFescue':(.44,.33,.018,8,0x719483),
    'RyeTuft':(.61,.56,.027,13,0x889745),
    'GoldOats':(.77,.74,.018,12,0xcbad68),
    'Sedge':(.59,.54,.035,11,0x778c39),
    'MoorGrass':(.67,.49,.022,12,0xb0a85d),
    'SeaGrass':(.83,.84,.023,11,0xb7ae7c),
    'Reed':(.78,1.24,.032,11,0xad9a53),
    'Bracken':(.54,.48,.039,9,0x4b772e),
    'DuneGrass':(.54,.37,.017,11,0xc3a062),
    'Steppe':(.72,.61,.025,11,0xd9b366),
    'HeatherGrass':(.77,.34,.017,12,0x8d9359),
    'CreepingGrass':(.86,.19,.029,17,0x888f44),
    'Clover':(.61,.17,.038,13,0x51823f),
    'DitchGrass':(.72,.64,.025,11,0x75883e),
    'Fallow':(.73,.86,.021,13,0xb7a258),
}
SHRUBS={
    'Boxwood':(.87,.87,11,0xacc192),
    'Manzanita':(1.47,1.65,4,0xadb7af),
    'Hawthorn':(1.66,1.82,14,0xe1e1e2),
    'Hazel':(1.29,2.18,5,0xd6d9ac),
    'JuniperBush':(1.54,.82,0,0xc4cecc),
    'RockRose':(.92,.74,14,0xffdcbb),
    'Fern':(.93,.94,10,0xd4eaa4),
    'WoodFern':(.68,.58,10,0xd4cdaf),
    'Sage':(.77,.83,8,0xd6dcd6),
    'Chamise':(1.22,1.12,3,0xe9daad),
    'Bramble':(1.23,1.01,6,0xa5b786),
    'Briar':(1.07,1.37,15,0xa5a896),
    'Spirea':(1.24,1.46,7,0xf4aa85),
    'Yucca':(.81,1.25,9,0xbdca87),
}
FLOWERS={
    'Poppy':(.457,0xf24d26,5,.047),
    'Daisy':(.312,0xfff9e6,11,.033),
    'Cornflower':(.554,0x6c8bfb,8,.034),
    'Buttercup':(.241,0xffd338,5,.029),
    'Cosmos':(.521,0xef9dc2,8,.036),
    'Lupine':(.72,0x935bbf,5,.049),
    'Lavender':(.556,0xa881e9,5,.028),
    'Yarrow':(.422,0xf7edc5,6,.024),
    'Sunflower':(1.374,0xffbd1f,15,.107),
    'Fireweed':(.861,0xd65097,5,.046),
}

def herb(color,ao=1):
    return coat(color,.74,.0,ao=ao,slot='Leaves')

def ribbon(m,p,height,reach,d,w,col,tip=.018,flex=1,gravity=1.):
    # Bend along the neutral axis. The small fold gives blades a bright
    # edge and a dark face even under a high sun.
    right=V((-d.y,d.x,0))
    root=p-Z*.015
    rings=[]
    for t in ((0,.42,.77,1.) if not m.lod else (0.,1.)):
        b=root+Z*height*(t+.174*gravity*sin(t*pi))+d*reach*t**1.74
        spread=w*(.67+.42*sin(t*pi))*(1-min(1.,t**3)*(1-tip))
        rings.append((b-right*spread,b+right*spread,t))
    for i,((left,right,t),(a,b,q)) in enumerate(zip(rings,rings[1:])):
        m.poly((left,right,b,a),shade(col,(.61+.59*q) if not m.lod else .91),
               weights=(t*flex,t*flex,q*flex,q*flex))

def meadow(m,name):
    radius,height,width,count,color=GRASSES[name]
    reed=name in ('GoldOats','SeaGrass','Reed','Fallow','MoorGrass','Steppe','RyeTuft')
    clover=name=='Clover'
    r=Random(172+list(GRASSES).index(name)*151)
    locations=[(axis(j*ANGLE)*r.uniform(.01,radius),r.uniform(.65,1.262)) for j in range(count)]
    for j,(p,density) in enumerate(locations):
        h=height*density
        if m.lod:
            cell=13 if reed else 12
            card(m,cell,p-Z*.052,p+Z*(h*1.28)+X*.077,max(.632,h*1.442),
                 axis(j*ANGLE),tint(0xd6d89b if reed else 0xbac4a0,.94),stiff=.01)
            continue
        tone=shade(herb(color,.85),r.uniform(.874,1.16))
        for k in range(11):
            a=r.random()*TAU
            f=axis(a)
            scale=r.uniform(.46,1.16)
            root=p+axis(r.random()*TAU)*r.uniform(0,.143)
            reach=height*r.uniform(.226,.94)*(1.4-.67*scale)
            if clover:
                q=root+f*.117+Z*height*scale
                m.poly((root,root+X*.006,q),herb(0x829432),weights=(0,0,.55))
                for i in range(3):
                    v=axis(a+i*TAU/3)
                    b=axis(a+i*TAU/3+pi*.5)
                    m.poly([q,q+v*.03+b*.032+Z*.015,q+v*.067+Z*.023,q+v*.03-b*.032+Z*.015],
                           shade(tone,.84+.14*i),Z,weights=(.55,.67,.74,.67))
            else:
                ribbon(m,root,h*scale,reach,f,width*r.uniform(.59,1.018),tone)
            if reed and k%6==1:
                q=root+f*reach*.53+Z*h*(1.27+.15*scale)
                stalk=axis(a+pi/2)
                m.poly([root,root+stalk*.009,q+stalk*.005,q],tone,weights=(0,0,1,1))
                top=herb(0xdac083)
                for i in range(6):
                    s=axis(a+i*ANGLE)
                    base=q-Z*(.022*i)
                    m.poly((base,base+Z*.036+s*.013,base+Z*.061+s*.021),
                           top,weights=(.91,1.,1.))

def shrub(m,name):
    radius,h,cell,color=SHRUBS[name]
    rand=Random(451+list(SHRUBS).index(name)*53)
    count=8 if m.lod else 31
    for i in range(count):
        a=i*ANGLE
        fraction=(i+.5)/count
        d=axis(a)
        w=axis(a+pi/2)
        root=axis(a+.235)*rand.uniform(.021,.167)*radius-Z*.082
        tip=d*radius*fraction**.51+Z*h*(1.-.713*fraction**1.81)*rand.uniform(.91,1.135)
        knee=root.lerp(tip,.435)+Z*h*.128
        if name=='Yucca':
            start=Z*.19
            m.poly((start,start.lerp(tip,.6)+w*.053,tip,start.lerp(tip,.6)-w*.053),
                   shade(herb(0x71813e),rand.uniform(.739,1.22)),weights=(0,.2,.556,.2))
            m.poly([root,root+w*.05,tip],herb(0x647a42),weights=(0,0,.6))
            continue
        if cell==10:
            card(m,cell,root,tip,radius*.711,w,tint(color,rand.uniform(.892,1.143)),.256*h,.79,0,.96)
            continue
        if not m.lod:
            m.tube([root-Z*.17,knee,tip],[.033,.019,.0038],coat(0x54412b,.91,slot='Bark'),4)
        for j in range(1 if m.lod else 3):
            sign=1 if j%2 else -1
            scale=1.17 if m.lod else .839
            p=root if m.lod else knee.lerp(root,j*.346)
            b=tip+w*radius*.226*sign*j*.72-Z*h*.16*j
            v=w+Z*sign*rand.uniform(.06,.787)
            card(m,cell,p,b,scale*(radius+h)*.684,v,tint(color,rand.uniform(.796,1.15),ao=.834),
                 .051,.89,.075 if not m.lod else 0.,.785)

def bloom(m,name):
    h,color,n,radius=FLOWERS[name]
    rand=Random(495+list(FLOWERS).index(name)*95)
    stem=herb(0x557021,.91)
    spike=name in ('Lupine','Lavender','Fireweed')
    for i in range(7 if m.lod else 14):
        d=axis(i*ANGLE)
        p=axis(rand.uniform(0,TAU))*rand.uniform(.022,.572)-Z*.037
        q=p+Z*h*rand.uniform(.73,1.267)+d*.173
        v=axis(i*ANGLE+pi/2)
        m.poly([p,p+v*.013,q+v*.006,q],stem,weights=(0,0,.635,.635))
        col=shade(herb(color),rand.uniform(.769,1.134))
        if m.lod:
            m.poly((q-v*radius*1.46,q+d*radius*1.46,q+v*radius*1.46,
                    q+Z*(.162 if spike else .046)-d*radius),col,weights=(.69,)*4)
            continue
        for j in range(4):
            s=p.lerp(q,.156+j*.162)
            edge=axis(i+j*ANGLE)
            ribbon(m,s,h*.238,h*.331,edge,.026 if h<1. else .064,
                   shade(stem,1+.12*j),flex=.69)
        if spike:
            for k in range(17):
                a=k*ANGLE
                head=q-Z*h*.021*k
                w=axis(a+pi*.5)*radius*.453
                link=axis(a)*radius*(.45+k*.047)
                m.poly((head,head+link+w,head+1.32*link+Z*.027,head+link-w),
                       shade(col,rand.uniform(.83,1.27)),weights=(.65,)*4)
        else:
            center=herb(0x623116 if name=='Sunflower' else 0xe7ac31)
            core=[]
            for j in range(n):
                a=j*TAU/n
                offset=(axis(a)+Z*.51*cos(a)) *radius
                w=axis(a+pi/2)*radius*(.78 if n<=6 else .288)
                s=q+offset*.693
                tip=q+offset+Z*radius*rand.uniform(.23,.55)
                core.append(q+offset*.384+Z*.008)
                m.poly((q,s+w,tip,s-w),shade(col,rand.uniform(.924,1.131)),weights=(.65,)*4)
            m.poly(core,center,Z,weights=(.65,)*n)

MODELS={}
for family,fn in ((GRASSES,meadow),(SHRUBS,shrub),(FLOWERS,bloom)):
    MODELS.update({name:(partial(fn,name=name),2) for name in family})
if __name__=='__main__':
    export_variants('Ground',MODELS,sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ())
