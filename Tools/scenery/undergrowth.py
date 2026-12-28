"""Small island plants, roadside meadow clumps and forest-floor dressing."""
from pathlib import Path
import sys
from functools import partial
from math import sin,cos,sqrt,pi
from random import Random
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import Kit,TAU,V,X,Y,Z,shade,unit,coat,export_variants
from trees import card,tint,axis,ANGLE,extent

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
    'Sage':(.77,.83,15,0xb5c2c1),
    'Chamise':(1.22,1.12,3,0xe9daad),
    'Bramble':(1.23,1.01,6,0xa5b786),
    'Briar':(1.07,1.37,15,0xa5a896),
    'Spirea':(1.24,1.46,14,0xdfcfb3),
    'Yucca':(.81,1.25,9,0xbdca87),
}
FLOWERS={
    'Poppy':(.391,0xef4022,4,.033),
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

def herb(color,ao=1.,kind=0.):
    # The second finish coordinate distinguishes blades with botanical
    # UVs from stems and seed heads, which use only vertex pigment.
    return coat(color,.74,float(kind>0.),glow=kind,ao=ao,slot='Leaves')


def stalk(m,path,radius,finish,flex=.72,base=.0,sides=4):
    # Hollow stems have a round cross section. Weight every row with
    # the local bend amount so attached branches move together.
    points=list(map(V,path))
    cols=sides if not m.lod else 3
    path_length=len(points)-1
    old=None
    tangent=None
    for i,p in enumerate(points):
        t=i/path_length
        direction=unit(points[min(path_length,i+1)]-points[max(0,i-1)])
        if tangent is None:
            tangent=unit(direction.cross(X if abs(direction.x)<.858 else Y))
        else:
            tangent=unit(tangent-direction*tangent.dot(direction))
        width=direction.cross(tangent)
        r=radius*(1.-.52*t)
        ring=m.points([p+r*(cos(TAU*j/cols)*tangent+sin(TAU*j/cols)*width) for j in range(cols)])
        if old:
            a,b=base+(flex-base)*(i-1)/path_length,base+(flex-base)*t
            for j in range(cols):
                k=(j+1)%cols
                m.face([old[j],old[k],ring[k],ring[j]],shade(finish,.764+.28*t),
                       smooth=True,uv=((j/cols,(i-1)/path_length),((j+1)/cols,(i-1)/path_length),
                                       ((j+1)/cols,t),(j/cols,t)),weights=(a,a,b,b))
        old=ring


def blade(m,root,tip,width,side,tone,bow,up=Z,flex=1.,base=0.,fold=.31,twist=.22,shape='grass',n=None):
    # One parametric blade serves for flat filaments, ribbed grasses,
    # clover leaflets and cupped floret petals. Profiles are half widths.
    high=m.lod==0
    axis_u=unit(tip-root)
    side=unit(side-axis_u*axis_u.dot(side))
    if side.length_squared<.05: side=unit(axis_u.cross(X if abs(axis_u.x)<.72 else Y))
    normal=unit(axis_u.cross(side))
    if normal.dot(up)<0.: normal=-normal
    if not n: n=5 if high else 3
    if shape=='petal': count=4 if high else 2
    elif shape=='clover': count=4 if high else 2
    else: count=2 if high else 1
    fine=getattr(m,'fine',False)
    if fine:
        n+=3 if shape in ('leaf','petal','lance','clover') else 2
        count=6 if shape=='petal' else 4 if shape!='grass' else 2
    finish=tone._replace(metal=1.,glow=.57 if shape=='petal' else .16 if shape=='grass' else .343)
    nodes=[]
    for i in range(n+1):
        t=i/n
        if shape=='petal':
            spread=(.132+.902*sin(t*2.41)**.73)*(1.-.22*t**15)
        elif shape=='clover':
            spread=.085+.942*sin(t*2.512)**.693
        elif shape=='leaf':
            spread=.047+sin(t*pi)**.837*(1.12-.198*t)
        elif shape=='lance':
            spread=(1.-.664*t)*(.767+.603*sin(t*pi))*(1.-.969*t**5)
        else:
            spread=(.63+.42*sin(t*pi))*(1.-.981*t**2.41)
        row=[]
        for j in range(count+1):
            x=2.*j/count-1.
            notch=0.
            if shape=='clover': notch=(1.-abs(x))*.151*t**8+.273*abs(x)**3*t**7
            if shape=='petal': notch=(x*x*.107+.043*(1.-abs(x)))*t**6
            p=root.lerp(tip,t-notch)+bow*sin(pi*t)
            sine=sin(t*twist)
            slant=side*cos(t*twist)+normal*sine
            folded=abs(x)*fold*(.583+.437*sin(pi*t))
            p+=(slant*x+normal*folded)*width*spread
            if fine:
                # Fine serration on leaves, vein down the centre, slightly
                # scalloped tips to the corolla. All rows share the wind.
                taper=sin(pi*t)
                if shape=='leaf':
                    p+=slant*x*abs(x)**2*width*taper*(.073 if i%2 else -.043)
                    p+=normal*width*taper*(.147*abs(x)**1.7-.069*(1.-abs(x))**3)
                if shape=='petal':
                    p+=normal*width*(t**3)*(.041*cos(11*x)+.137*sin(7*x+t*2.))
                if shape=='lance':
                    p+=normal*width*(.23*x*x-.092)*taper
            row.append(p)
        nodes.append(m.points(row))
    for i in range(n):
        a=i/n
        b=(i+1)/n
        lo=base+(flex-base)*a
        hi=base+(flex-base)*b
        for j in range(count):
            light=.704+.386*b if shape=='grass' else .771+.304*b
            light*=.935+.137*(j+.5)/count
            if shape=='clover' and i==n-2: light*=1.151
            if fine:
                if shape in ('leaf','lance') and abs((j+.5)/count-.5)<.251: light*=1.083
                if shape=='petal': light*=.836+.271*b+.067*sin(17*j)
                if shape=='grass': light*=.74+.343*b
            uv=((j/count,a),((j+1)/count,a),((j+1)/count,b),(j/count,b))
            ids=(nodes[i][j],nodes[i][j+1],nodes[i+1][j+1],nodes[i+1][j])
            m.face(ids,shade(finish,light),normal,True,uv,weights=(lo,lo,hi,hi))


def seed(m,p,q,r,color,flex=.741,detail=5):
    # A spindle with a folded highlight. It is smaller than a floret.
    d=unit(q-p)
    right=unit(d.cross(X if abs(d.x)<.88 else Y))
    front=d.cross(right)
    high=not m.lod
    n=detail if high else 3
    a,b=m.points([p,q])
    mid=p.lerp(q,.548)
    row=m.points([mid+r*(right*cos(TAU*j/n)+front*sin(TAU*j/n)) for j in range(n)])
    for j in range(n):
        k=(j+1)%n
        low,high=(j/n,.5),((j+1)/n,.5)
        m.face([a,row[k],row[j]],shade(color,.917),smooth=True,
               uv=(((j+.5)/n,0.),high,low),weights=(flex,)*3)
        m.face([b,row[j],row[k]],shade(color,1.093),smooth=True,
               uv=(((j+.5)/n,1.),low,high),weights=(flex,)*3)


def panicle(m,p,d,h,name,rand,grass):
    reed=name in ('Reed','SeaGrass','MoorGrass')
    compact=name in ('RyeTuft','Fallow','Steppe')
    gold=name=='GoldOats'
    t=rand.uniform(1.13,1.53)*h
    lean=rand.uniform(.092,.293)
    tip=p+(Z+d*lean)*t
    high=not m.lod
    stem=shade(grass,1.118)
    head=herb(0xc2a46b if compact else 0xa48258 if reed else 0xe7bd6d)
    if name=='Reed': head=herb(0x92704d)
    def at(q):
        return p+Z*t*q+d*lean*t*q*q
    stalk(m,[at(s) for s in (0.,.355,.778,1.)],max(.0012,h*.0039),stem,.944)
    arms=17 if reed else 11 if compact else 8
    if not high: arms=5
    for i in range(arms):
        f=i/(arms-1)
        angle=i*ANGLE+rand.uniform(-.421,.394)
        q=.767+f*.213
        start=at(q)
        out=axis(angle)
        reach=(.021 if compact else .082 if reed else .126)*t*(1.-f*.676)
        end=start+out*reach+Z*h*rand.uniform(.034,.073)
        radius=.0041 if compact else .005 if reed else .0063
        tone=shade(head,rand.uniform(.791,1.186))
        if compact or not high:
            seed(m,start,end,radius*(1. if high else 1.65),tone,.913,4)
            if high:
                m.poly([end-out*.0017,end+out*.0017,end+Z*.049+out*.021],
                       shade(tone,1.18),weights=(.918,.918,.956))
            continue
        mid=start.lerp(end,.547)+Z*min(.017,(end-start).length*.356)
        stalk(m,[start,mid,end],.00119,stem,.932,.871,3)
        if gold:
            target=end-Z*.041+out*.012
            seed(m,end,target,.0052,tone,.931)
            seed(m,end,target+Z*.009+d*.011,.0059,shade(tone,.842),.933)
        else:
            for sign in (-1.,1.):
                v=out*.018+Z*.041+d*sign*.012
                seed(m,end,end+v,radius,tone,.942,4)
                m.poly((end-d*.002,end+d*.002,end+v*1.61),shade(tone,1.196),weights=(.933,)*3)


def trifoliate(m,p,d,h,rand):
    end=p+Z*h+d*h*.383
    stalk(m,[p,end-Z*h*.29-d*.018,end],.00189,herb(0x557329),.517,0.,3)
    shade0=rand.uniform(.835,1.136)
    a=rand.random()*TAU
    for i in range(3):
        v=axis(a+i*TAU/3)
        radius=rand.uniform(.032,.049)
        q=end+(v+Z*rand.uniform(-.177,.438))*radius
        blade(m,end,q,radius*.46,Z.cross(v),shade(herb(0x4c7937),shade0+.047*i),Z*.006,
              base=.517,flex=.722,fold=.317,twist=.153,shape='clover',n=5 if not m.lod else 3)


def fern(m,p,a,h,reach,col,lateral=1.):
    # Opposed pinnae narrow toward the end of a bent, tapering rachis.
    d=axis(a)
    w=axis(a+pi*.5)
    def curve(t):
        return p+Z*h*(t+.34*sin(pi*t))+d*reach*(.43*t+.57*t**2)+w*(.052*sin(4.212*t)*reach)
    fine=getattr(m,'fine',False)
    count=31 if fine else 21 if not m.lod else 11
    stalk(m,[curve(k/9) for k in range(10)],.0057*h+.0021,shade(col,.701),.887,0.,4)
    for i in range(count):
        for side in (-1,1):
            t=.207+.756*i/(count-1)+.007*side
            v=curve(t)
            growth=.27*lateral*max(h,reach)*(.296+.778*sin((t-.11)*pi))*(1.-.837*t)
            target=v+(w*side+d*(.26+.56*t)+Z*(.237*t-.169))*growth
            right=(d-Z*.06)*growth
            weight=.887*t
            leaf=shade(col,.857+.221*t+.076*sin(i*1.836))
            if not m.lod:
                blade(m,v,target,growth*.167,right,leaf,Z*.014,base=weight,
                      flex=min(.979,weight+.158),fold=-.195,shape='leaf',n=4)
                for k in range(3):
                    u=.171+k*.239
                    node=v.lerp(target,u)+Z*(.014*sin(u*pi))
                    for sign in (-1,1):
                        tip=node+right*sign*(.247-u*.109)+w*growth*side*.127
                        m.poly([node-w*growth*.057,node+w*growth*.057,tip],shade(leaf,1.+sign*.066),Z,
                               weights=(weight,weight,weight+.133))
            else:
                m.poly([v,v.lerp(target,.417)+right*.201,target,v.lerp(target,.439)-right*.201],
                       leaf,Z,weights=(weight,weight+.05,weight+.126,weight+.05))


def meadow(m,name):
    radius,height,width,count,color=GRASSES[name]
    reed=name in ('GoldOats','SeaGrass','Reed','Fallow','MoorGrass','Steppe','RyeTuft')
    clover=name=='Clover'
    r=Random(172+list(GRASSES).index(name)*151)
    fine=getattr(m,'fine',False)
    if fine:
        if not clover and name!='Bracken': count+=7
        # Measured half width of a blade, not the width of the tussock.
        width*=.414 if name not in ('Reed','Sedge','BlueFescue') else .596
    spots=[(axis(j*ANGLE)*r.uniform(.021,radius),r.uniform(.595,1.227)) for j in range(count)]
    for j,(p,density) in enumerate(spots):
        h=height*density
        rand=Random(271091+j*73+list(GRASSES).index(name)*157)
        base=herb(color,.849)
        if name=='Bracken':
            for i in range(2):
                fern(m,p-Z*.063,j*ANGLE+i*2.27,h*(1.-.271*i),h*rand.uniform(.676,1.127),
                     shade(base,rand.uniform(.813,1.248)),1.196)
            continue
        blades=(21 if not m.lod else 8)
        if clover: blades=13 if fine else 8 if not m.lod else 4
        elif fine: blades=54 if reed else 63
        for k in range(blades):
            a=k*ANGLE+rand.uniform(-.362,.442)+j*ANGLE
            f=axis(a)
            scale=rand.uniform(.42,1.143)
            root=p+axis(rand.random()*TAU)*rand.uniform(0,.122)-Z*.048
            reach=h*rand.uniform(.137,.771)*(1.341-.592*scale)
            if fine: reach*=.927
            if clover:
                trifoliate(m,root,f,h*scale,rand)
                continue
            dry=rand.random()<(.19 if reed else .073)
            col=shade(herb(0xb79458 if dry else color,.813),rand.uniform(.799,1.207))
            curl=rand.uniform(-.019,.015)*h
            tip=root+Z*(h*scale)+f*reach
            if dry:
                tip-=Z*h*scale*.417
            breadth=width*rand.uniform(.308,.611)*(1.23 if m.lod else 1.)
            arc=rand.uniform(.079,.194)*h
            blade(m,root,tip,breadth,Z.cross(f),col,Z*arc-f*reach*.243+Z.cross(f)*curl,
                  fold=.389,twist=rand.uniform(-1.17,1.17),n=6 if not m.lod else 3)
        if reed:
            head=m.inflorescence if fine else panicle
            head(m,p-Z*.037,axis(j*ANGLE),h,name,rand,base)
            if j%2==0 and not m.lod:
                head(m,p+axis(j*ANGLE)*.068-Z*.044,axis(j*ANGLE+2.412),h*.871,name,rand,base)
        if name=='HeatherGrass' and not m.lod:
            mid=p+Z*(h*1.39)
            stalk(m,[p-Z*.037,mid],.002,herb(0x614d32),.74)
            for i in range(14):
                point=mid-Z*(i*.008)
                seed(m,point,point+axis(i*ANGLE)*.016+Z*.008,.007,herb(0xb96f93),.769,5)



def wildflower(m,q,up,radius,n,pigment,name,weight,rand):
    sun=name=='Sunflower'
    poppy=name=='Poppy'
    daisy=name in ('Daisy','Cornflower')
    high=not m.lod and (name!='Yarrow' or getattr(m,'species',None)=='Yarrow')
    core=herb(0x552b19 if sun else 0x272035 if poppy else 0x3e4485 if name=='Cornflower' else 0xf2b32a)
    z=unit(up)
    side=unit(z.cross(X if abs(z.x)<.83 else Y))
    f=side.cross(z)
    phase=rand.random()*TAU
    r=radius
    def ray(a):
        return side*cos(a)+f*sin(a)
    # Each ring grows from the calyx. The petals bend back behind the disc
    # on a sunflower but curl upward into a broad cup on a poppy.
    for j in range(n):
        a=phase+TAU*j/n+rand.uniform(-.084,.084)
        d=ray(a)
        reach=r*rand.uniform(.87,1.09)
        s=.493 if poppy else .121 if sun or daisy else .229
        rise=r*(s+rand.uniform(-.133,.176))
        width=r*(.883 if poppy else .161 if sun else .164 if daisy else 3.61/n)
        end=q+d*reach+z*rise
        tone=shade(pigment,rand.uniform(.901,1.132))
        if not high:
            m.poly((q,q+(d*.431+z*.127)*r-ray(a+pi*.5)*width,end,
                    q+(d*.431+z*.127)*r+ray(a+pi*.5)*width),tone,z,weights=(weight,)*4)
            continue
        curved=z*r*(-.116 if poppy else .149 if sun else -.049)
        start=q+d*r*(.193 if sun else .077)
        blade(m,start,end,width,ray(a+pi*.5),tone,curved,z,weight+.058,weight,
              .379 if poppy else .223,rand.uniform(-.35,.42),'petal',6 if sun or poppy else 4)
        if sun:
            d=ray(a+pi/n)
            center=q-z*.014+d*radius*.61
            blade(m,q-z*.017,center+z*.009,width*.634,z.cross(d),herb(0x597135),
                  -z*.016,z,weight,weight,.22,.09,'leaf',4)
        if j%2==0:
            start=q-z*r*.211
            seed(m,start,q+d*r*.24-z*r*.042,r*.074,herb(0x657d3b),weight,4)
    radius=r*(.429 if sun else .207 if poppy else .283)
    cap=q+z*radius*.568
    ring=26 if sun and high else (13 if high else 6)
    row=m.points([q+ray(phase+k*TAU/ring)*radius+z*radius*.167 for k in range(ring)])
    center=m.points([cap])[0]
    foot=m.points([q-z*radius*.69])[0]
    for k in range(ring):
        j=(k+1)%ring
        m.face((row[k],center,row[j]),core,z,True,weights=(weight,)*3)
        m.face((row[j],foot,row[k]),herb(0x4a652b),-z,True,weights=(weight,)*3)
    if not high: return
    # Golden-angle phyllotaxis of the seeds, a fringe of pollen-bearing tips.
    count=113 if sun else (29 if poppy else 15)
    if getattr(m,'fine',False): count=int(count*2.267)
    for k in range(count):
        t=sqrt((k+.5)/count)
        a=phase+k*ANGLE
        arm=ray(a)
        v=cap+(arm-z*.43)*radius*t-z*radius*.126
        height=radius*(.264+rand.random()*.184)
        width=radius*(.104 if sun else .132)
        col=herb(0x352327 if sun else 0xa5a445 if poppy else 0xffcf32)
        if t>.821:
            col=herb(0xce7e29 if sun else 0x322133 if poppy else 0xef9324)
        seed(m,v,v+(z+.137*arm)*height,width,shade(col,rand.uniform(.781,1.223)),weight,4)


def yucca(m,radius,h,r):
    dry=herb(0x896036)
    stem=herb(0x615230)
    stalk(m,[-Z*.18,Z*.043,Z*.236],.108,stem,.091,0.,10)
    count=115 if getattr(m,'fine',False) else 62 if not m.lod else 29
    for i in range(count):
        f=i/(count-1)
        a=i*ANGLE
        d=axis(a)
        width=radius*r.uniform(.031,.064)
        root=Z*(.077+f*.128)+d*.036
        length=h*(1.-.788*(1.-f)**1.45)*r.uniform(.82,1.118)
        reach=radius*(1.-f**1.916)*r.uniform(.813,1.152)
        tip=root+Z*(length-.239)+d*reach
        tone=shade(dry if f<.113 else herb(0x829560),r.uniform(.792,1.14))
        side=Z.cross(d)
        bow=(Z*reach-d*length)*(.114+.062*cos(a*1.13))
        blade(m,root,tip,width,side,tone,bow,d,.614,.097,.569,.384*sin(a),'lance',9 if not m.lod else 4)
        if not m.lod:
            end=tip+(tip-root)*.022
            seed(m,tip-(tip-root)*.033,end,.0023,herb(0x9c632e),.615,4)


def shrub(m,name):
    radius,h,cell,color=SHRUBS[name]
    rand=Random(451+list(SHRUBS).index(name)*53)
    if name=='Yucca':
        yucca(m,radius,h,rand)
        return
    if cell==10:
        for i in range(15 if not m.lod else 9):
            a=i*ANGLE
            f=(i+.21)/(15 if not m.lod else 9)
            root=axis(a)*rand.uniform(.0,.173)-Z*.071
            fern(m,root,a,h*rand.uniform(.913,1.113)*(1.-.787*f**2.11),
                 radius*rand.uniform(.84,1.197)*(.121+.875*f**.52),
                 shade(herb(0x498638 if name=='Fern' else 0x6b8839),rand.uniform(.79,1.24)),1.34)
        return

    # Bark and stems form the actual forks. A fan of fine leaf sprays
    # fills the interior. Individual sun leaves project out of the silhouette.
    berry=name in ('Briar','Bramble','Hawthorn','Manzanita')
    pink=name in ('Spirea','Sage')
    bloom=name in ('RockRose','Hawthorn','Chamise') or pink
    compact=name=='Boxwood'
    base=herb(0x8b402e if name=='Manzanita' else 0x63442c,.89)
    leaf=herb({'Boxwood':0x527035,'Sage':0x829481,'JuniperBush':0x3e654c,
               'Manzanita':0x73936f,'Chamise':0x8b843c}.get(name,0x6b892e))
    # Give a leaf spray two axes perpendicular to its branch. Width must
    # track shoot length. Otherwise a spray becomes a razor-thin diagonal
    # when the direction of a low fork is nearly tangent to the canopy.
    leaflet_sizes={'Boxwood':(.037,.447),'Hazel':(.128,.387),'Manzanita':(.081,.297),
                   'Bramble':(.073,.372),'Briar':(.072,.316),'RockRose':(.059,.346),
                   'Chamise':(.067,.165),'Sage':(.078,.274),'Spirea':(.068,.39),
                   'Hawthorn':(.084,.469),'JuniperBush':(.072,.123)}
    size,aspect=leaflet_sizes[name]
    total=38 if compact else 29
    for i in range(total):
        a=i*ANGLE+rand.uniform(-.167,.174)
        f=(i+.64)/total
        crown=(1.-.707*f**(3.57 if compact else 2.174))*rand.uniform(.919,1.081)
        if name=='Bramble': crown*=.93+.19*cos(a*1.17)
        d=axis(a)
        w=axis(a+pi/2)
        root=axis(a+.235)*rand.uniform(.021,.212)*radius-Z*.119
        tip=d*radius*f**.587+Z*h*crown
        knee=root.lerp(tip,.393)+Z*h*.087+d*radius*.044
        twig=knee.lerp(tip,.507)+w*rand.uniform(-.114,.129)
        shape=(root,knee,twig,tip)
        r=Random(i*859+8151+list(SHRUBS).index(name)*67)
        stalk(m,shape,r.uniform(.008,.017)*radius,base,.663,0.,5)
        for k in range(5):
            side=1. if k%2==0 else -1.
            origin=twig if k<2 else knee
            weight=.442 if k<2 else .221
            if k==4:
                origin=root.lerp(knee,.793)
                weight=.174
            v=axis(a+side*r.uniform(.736,1.594))
            axis_leaf=v+Z*r.uniform(-.076,.261)
            end=origin.lerp(tip,.931 if k<2 else (.651 if k<4 else .373))
            end+=axis_leaf*r.uniform(.141,.337)*radius+d*r.uniform(-.097,.114)*radius
            if k>=2: end+=Z*r.uniform(-.096,.078)*h
            length=(end-origin).length
            aim=unit(end-origin)
            u=unit(aim.cross(X if abs(aim.x)<.849 else Y))
            b=aim.cross(u)
            angle=r.uniform(.0,TAU)
            normal=u*cos(angle)+b*sin(angle)
            tint0=tint(color,r.uniform(.899,1.144),ao=.866)
            breadth=min(.614*(radius+h),length*1.497)
            if m.lod:
                if name=='Spirea' and k==1:
                    for j in range(6):
                        center=end+Z*.036+axis(j*ANGLE)*.039
                        seed(m,center,center+Z*.026,.028,herb(0xc94e86),.763,4)
                card(m,cell,origin,end,breadth*1.13,normal,tint0,.03,.826,weight,.836)
                if k in (0,2,4):
                    card(m,cell,origin,end,breadth*.846,aim.cross(normal),tint0,.0,.852,weight,.836)
                continue
            mid=origin.lerp(end,.493)+Z*r.uniform(-.033,.076)
            stem=shade(base,r.uniform(.91,1.152))
            stalk(m,[origin,mid,end],.0049*radius+.001,stem,.74,weight,3)
            # Fine sprays are shorter than the leading shoot. Exposed
            # leaves, forks, buds and thorns are individual geometry.
            for j in range(2):
                start=origin.lerp(mid,r.uniform(.132,.931))
                offset=aim.cross(normal)*(.29 if j else -.319)
                stop=start.lerp(end,r.uniform(.61,.96))+offset*length
                fan=unit((stop-start).cross(aim.cross(normal) if not j else normal))
                if getattr(m,'fine',False):
                    m.spray(m,cell,start,stop,fan,leaf,base,weight+(.74-weight)*.227,
                            tint0,size,aspect,name,k,i,j)
                else:
                    card(m,cell,start,stop,breadth*.773,fan,tint0,.028,.807,
                         weight+(.74-weight)*.227,.804)
            for j in range(13 if not compact else 14):
                t=.154+j*.063
                joint=origin.lerp(mid,t*2.) if t<.5 else mid.lerp(end,(t-.5)*2.)
                q=weight+(.74-weight)*t
                phase=a+j*ANGLE+r.uniform(-.214,.318)
                arm=u*cos(phase)+b*sin(phase)
                direction=unit(arm+aim*r.uniform(.26,1.43)+Z*r.uniform(-.281,.326))
                unit_len=size*r.uniform(.72,1.393)
                cross=unit(Z.cross(direction))
                target=joint+direction*unit_len
                blade(m,joint,target,unit_len*aspect,cross,shade(leaf,r.uniform(.843,1.273)),
                      Z*unit_len*r.uniform(.082,.186),Z,q+.129,q,.263,
                      r.uniform(-.619,.664),'leaf',3 if not compact else 2)
                if j%4==1:
                    joint2=joint.lerp(target,.264)+Z*unit_len*.057
                    target2=joint2+(direction*.513+cross*.783)*unit_len
                    blade(m,joint2,target2,unit_len*aspect*.837,direction,shade(leaf,r.uniform(.927,1.233)),
                          Z*unit_len*.181,Z,q+.167,q+.042,.265,-.317,'leaf',3)
                if berry and j%4==3:
                    seed(m,joint,joint+arm*.026-aim*.017,.0038,shade(base,1.249),q,4)
            if berry and r.random()<.36:
                for j in range(6):
                    q=end+axis(a+j*ANGLE)*.018-Z*r.uniform(.011,.033)
                    c=0x372038 if name=='Bramble' else 0xba3123
                    seed(m,q-Z*.014,q+Z*.015,.013,shade(herb(c),r.uniform(.79,1.17)),.762,7)
            if bloom and r.random()<.425:
                c=herb(0xed91bc if pink else 0xf8e8c5)
                if name=='Spirea':
                    spread=r.uniform(.033,.076)
                    for j in range(15):
                        t=sqrt((j+.42)/15)
                        across=axis(a+j*ANGLE)
                        q=end+across*spread*t+Z*(.069-.031*t*t)
                        stalk(m,[end,q],.0016,stem,.794,.74,3)
                        seed(m,q-Z*.005,q+Z*.011,.011,herb(0xc84885),.789,5)
                        if j%3==0:
                            wildflower(m,q,Z+across*.517,.012,5,c,'Yarrow',.786,r)
                else:
                    wildflower(m,end,Z+d,.039 if name=='RockRose' else .025,5,c,'Yarrow',.746,r)


def bloom(m,name):
    h,color,n,radius=FLOWERS[name]
    rand=Random(495+list(FLOWERS).index(name)*95)
    spike=name in ('Lupine','Lavender','Fireweed')
    sun=name=='Sunflower'
    stem=herb(0x53792e if sun else 0x709031,.91)
    for i in range(7 if sun else 14):
        a=i*ANGLE
        d=axis(a)
        p=axis(rand.uniform(0,TAU))*rand.uniform(.022,.59)-Z*.048
        height=h*rand.uniform(.764,1.286)
        reach=(d*rand.uniform(.117,.332)+axis(a+.94)*.112)*height
        def curve(t):
            return p+Z*(t*height)+reach*(t*t)+axis(a-.795)*(height*.042*sin(pi*t))
        q=curve(1.)
        v=Z.cross(d)
        tint0=shade(herb(color),rand.uniform(.816,1.17))
        r=Random(1685+i*128)
        stalk(m,[curve(t) for t in (0.,.268,.583,.814,1.)],.012 if sun else .0027,stem,.731,0.,6 if sun else 4)
        count=9 if sun or spike else 6
        for j in range(count if not m.lod else count//2):
            t=.162+.59*j/count
            if spike: t*=.79
            start=curve(t)
            length=r.uniform(.128,.371)*height*(1.-.48*t)
            direction=axis(a+j*ANGLE)
            down=height>.93
            edge=direction+Z*r.uniform(-.41 if down else .0,.379 if down else .616)
            width=length*(.331 if sun else .094 if spike else .191)
            blade(m,start,start+edge*length,width,Z.cross(direction),shade(stem,r.uniform(.823,1.263)),
                  Z*length*(.229 if down else .183),Z,.732*t+.18,.732*t,.249,.333,
                  'leaf' if sun else 'lance',6 if not m.lod else 3)
        if spike:
            # A raceme of individual flowers with a tapered unopened tip.
            num=33 if name=='Lavender' else 25 if name=='Lupine' else 18
            if m.lod: num=11
            for k in range(num):
                f=(k+.52)/num
                t=.644+.35*f
                head=curve(t)
                arm=axis(a+k*ANGLE)
                edge=Z.cross(arm)
                r0=radius*(1.-f**2*.641)
                link=arm*r0*(.69 if name=='Lupine' else .972)
                lip=head+link+Z*r0*.696
                col=shade(tint0,r.uniform(.834,1.221))
                w=.731*t
                seed(m,head,lip,r0*(.478 if m.lod else .264),col,w,5)
                if m.lod: continue
                for side in (-1,1):
                    start=head.lerp(lip,.392)
                    tip=lip+edge*r0*.291*side+Z*r0*.289
                    blade(m,start,tip,r0*.291,edge,shade(col,1.117 if side>0 else .961),
                          arm*r0*.234,arm,w+.061,w,.334,.471*side,'petal',3)
                seed(m,lip,lip+arm*r0*.165+Z*r0*.078,r0*.088,herb(0xeedec9),w,4)
        elif name=='Yarrow':
            for j in range(8 if not m.lod else 4):
                offset=axis(j*ANGLE)*r.uniform(.021,.061)
                start=curve(.865)
                end=q+offset-Z*r.uniform(0.,.021)
                stalk(m,[start,end],.00159,stem,.741,.632,3)
                wildflower(m,end,Z+offset*5.,radius*r.uniform(.49,.88),n,tint0,name,.742,r)
        else:
            up=Z*(.497 if sun else 1.)+(X*.859+d*.419 if sun else d*r.uniform(.364,1.07))
            wildflower(m,q,up,radius,n,tint0,name,.739,r)


SPECIES={}
for family,fn in ((GRASSES,meadow),(SHRUBS,shrub),(FLOWERS,bloom)):
    SPECIES.update({name:partial(fn,name=name) for name in family})


def recipe(m,name):
    if m.lod<2:
        SPECIES[name](m)
        if m.lod==1:
            detail=Kit()
            SPECIES[name](detail)
            top=max(p.z for p in detail.vertices)
            ratio=top/max(p.z for p in m.vertices)
            for p in m.vertices:
                if p.z>0: p.z*=ratio
        return
    detail=Kit()
    SPECIES[name](detail)
    z,w=extent(detail)
    top=max(p.z for p in detail.vertices)
    low=min(p.z for p in detail.vertices)
    # The projected area, hue, sunlight and root height stay consistent
    # while the near geometry disappears. Crop transparent sides and
    # bend the top view back toward the roots on all four edges.
    index=list(SPECIES).index(name)
    for i,(along,up) in enumerate(((X,Z),(-Y,Z),(X,-Y))):
        cell=index+i*len(SPECIES)
        def uv(a,b):
            return ((cell%16+a)/16.,(cell//16+1.-b)/8.)
        level=i==2
        facing=up.cross(along)
        origin=Z*(top*.36 if level else z)
        def interval(axis):
            shift=z if axis==Z else 0.
            bottom=min(q.dot(axis) for q in detail.vertices)
            highest=max(q.dot(axis) for q in detail.vertices)
            return (max(.003,.488+(bottom-shift)/w),min(.997,.512+(highest-shift)/w))
        x0,x1=interval(along)
        y0,y1=interval(up)
        rows=[]
        for y in range(3):
            row=[]
            for x in range(3):
                a=x0+(x1-x0)*x*.5
                b=y0+(y1-y0)*y*.5
                depth=.078*w*(1-abs(1-x)) if not level else top*(.218-.269*(abs(1-y)+abs(1-x)))
                p=origin+along*w*(a-.5)+up*w*(b-.5)+facing*depth
                row.append((m.points([p])[0],uv(a,b),min(.792,max(.0,(p.z-low)*.794/(top-low)))))
            rows.append(row)
        for y in range(2):
            for x in range(2):
                polygon=[rows[y][x],rows[y][x+1],rows[y+1][x+1],rows[y+1][x]]
                ids,coords,weights=zip(*polygon)
                m.face(ids,coat(0xffffff,slot='Meadow'),smooth=True,uv=coords,weights=weights)


MODELS={name:(partial(recipe,name=name),3) for name in SPECIES}
if __name__=='__main__':
    export_variants('Ground',MODELS,sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ())
