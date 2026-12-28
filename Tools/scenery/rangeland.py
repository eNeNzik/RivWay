"""Hardy scrub and farm implements. All pivots are at the ground.
Regenerate via Blender, then import_world.py Rural. Metres, local +X
follows the furrow or stone course and Z is the natural vertical.
"""
import sys
from math import sin,cos,pi,sqrt
from random import Random
from pathlib import Path
from functools import partial
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import X,Y,Z,V,TAU,coat,civil,unit,shade,export_variants
from trees import axis,ANGLE,ring_tube
from undergrowth import herb,blade,stalk,seed
from quarry import mineral,ellipsoid,counts,GRANITE,MOSS,SLATE

def steps(m,a,b,c,d=3): return (a,b,c,d)[m.lod]

def spine(m,o,d,length,tone):
    n=unit(d.cross(X if abs(d.x)<.883 else Y))*length*.071
    s=d.cross(n)
    a,b,c=o+n,o-n+s,o-s
    tip=o+d*length
    for p,q in ((a,b),(b,c),(c,a)):
        m.poly((p,q,tip),tone)

def column(m,path,width,tint,seednum):
    r=Random(seednum)
    z0=path[-1]
    # A rounded end with the ribs closing over a crown of young spines.
    for i in range(1,steps(m,6,4,2,1)+1):
        theta=1.513*i/steps(m,6,4,2,1)
        path.append(z0+Z*(sin(theta)*width))
    before=len(path)-steps(m,6,4,2,1)
    flutes=13 if width>.213 else 10
    factor=steps(m,6,3,1,1)
    n=flutes*factor if m.lod<3 else 6
    rings=[]
    tang=X.copy()
    for j,p in enumerate(path):
        d=unit(path[min(j+1,len(path)-1)]-path[max(0,j-1)])
        if j==0 and abs(tang.dot(d))>.86: tang=Y.copy()
        tang=unit(tang-d*d.dot(tang))
        second=d.cross(tang)
        rr=width*(1+.053*sin(2.33*p.z))
        if j>=before: rr*=cos(1.513*(j-before+1)/steps(m,6,4,2,1))
        row=[]
        for i in range(n):
            theta=TAU*i/n+.026*sin(.824*j)
            vec=tang*cos(theta)+second*sin(theta)
            fold=(.961+.072*cos(flutes*theta)+.014*sin(j*.364+theta*7.17))
            point=p+vec*rr*fold
            row.append(point)
            if m.lod or i%factor or j%2 or point.z<.034: continue
            centre=point-vec*.003
            seed(m,centre,point+vec*.009,.009,herb(0xada475),.0,4)
            for k in range(4):
                a=k*ANGLE+r.uniform(-.18,.18)
                n1=unit(vec+d*(.688*cos(a))+vec.cross(d)*(.758*sin(a)))
                spine(m,point,n1,r.uniform(.014,.054),herb(0xe1d4a2))
        rings.append(row)
    def hue(j,i):
        dark=.81+.185*cos((i+.433)*TAU/factor) if factor>1 else .96
        return shade(tint,dark*(.884+.199*j/len(path))*(.944+.096*sin(.4*j+.17*i)))
    m.sheet(rings,hue,ring=True,cap=True)

def cacti(m,form):
    r=Random(456)
    if form=='BarrelCactus':
        for i in range(4):
            h=(.586,.351,.428,.22)[i]
            at=axis(i*ANGLE)*(.39 if i else 0.)
            amount=steps(m,9,5,3,2)
            column(m,[at+Z*(-.145+(h+.145)*k/amount) for k in range(amount+1)],h*.471,
                   herb((0x84983e,0x748744,0x627a3a,0x9a9f46)[i]),i*737)
            if m.lod>1: continue
            for j in range(7):
                p=at+axis(j*ANGLE)*h*.197+Z*(h*1.391)
                for k in range(7 if not m.lod else 3):
                    d=axis(k*ANGLE)
                    blade(m,p,p+d*.041+Z*.063,.017,Z.cross(d),herb(0xeab437),
                          Z*.033,flex=.069,shape='lance',n=3 if not m.lod else 1)
        return
    h=6.46
    def centre(t): return Z*t+X*(.054*sin(t*.694))+Y*.031*t
    n=steps(m,57,24,10,5)
    column(m,[centre(-.478+(h+.478)*j/n) for j in range(n+1)],.262,herb(0x688148),4451)
    for j,(bottom,length,rise,w) in enumerate(((2.14,1.197,2.412,.216),(3.625,1.224,2.103,.198),
                                                (2.981,.837,1.13,.16),(4.711,.765,.694,.145))):
        r=Random(719+j*431)
        d=axis(.371+j*ANGLE)
        start=centre(bottom)
        bend=steps(m,9,5,3,2)
        chain=[start+length*d*(.012+.946*sin(pi*.5*t/bend))+Z*.629*(1.-cos(pi*.5*t/bend))
               for t in range(bend+1)]
        elbow=chain[-1]
        count=max(1,round(steps(m,8,4,2,1)*rise))
        for i in range(1,count+1):
            t=i/count
            chain.append(elbow+Z*(rise*t)+d*(.076*sin(t*2.9))+d.cross(Z)*.104*t)
        column(m,chain,w,shade(herb(0x698649),.897+.041*j),4535+j)
        if m.lod>1: continue
        for k in range(5):
            point=chain[-1]+axis(k*ANGLE)*.088-Z*.078
            seed(m,point,point+Z*r.uniform(.072,.114),.037,herb(0xc85433),.081,6)

def spikes(m,base,up,size,r,fruit=False):
    u=unit(up.cross(X if abs(up.x)<.847 else Y))
    v=up.cross(u)
    count=steps(m,127,39,16,8)
    for j in range(count):
        frac=j/count
        a=ANGLE*j
        n=u*cos(a)+v*sin(a)
        side=up.cross(n)
        t=.131+frac*2.067
        start=base+up*(.119-.183*frac)+n*.038
        length=size*r.uniform(.332,.582)*(1.-.169*frac)
        tip=start+(up*cos(t)+n*sin(t))*length
        dry=frac>.757
        tone=herb(r.choice((0x807047,0x928062,0x59452a)) if dry else
                  r.choice((0x839441,0x6e7f4a,0x5f7847,0x879859,0x7b8847)))
        if m.lod>=2:
            w=side*size*(.066 if m.lod==2 else .102)
            m.poly((start-w,start+w,tip),tone,weights=(.021,.021,.672))
        else:
            blade(m,start,tip,size*(.0214 if not m.lod else .04),side,tone,
                  up*length*.169+n*length*.077,flex=.52,base=.019,fold=.636,
                  twist=.389,shape='lance',n=5 if not m.lod else 2)
        if not m.lod and not dry:
            seed(m,tip-(tip-start)*.046,tip,.0032,herb(0xb4ad6c),.513,3)
    if fruit and m.lod<=1:
        stalk(m,[base,base+up*.153,base+up*.773],.019,herb(0x6a743a),.424)
        for j in range(36 if not m.lod else 9):
            direction=axis(j*ANGLE)
            f=(j+.2)/(36 if not m.lod else 9)
            p=base+up*(.279+f*.477)
            q=p+direction*(.167-.119*f)-up*.068
            seed(m,p,q,.027 if not m.lod else .044,herb(0xe5d8ae),.327,6)

def joshua(m,dry=False):
    r=Random(4912 if dry else 3873)
    bark=coat(0x826652 if dry else 0x67513a,.917,glow=.953,slot='Bark',tile=.872)
    phase=.213 if dry else 1.327
    angle=axis(phase)
    height=9.681 if dry else 4.744
    def centre(t):
        return angle*(.356*t+.148*sin(4.7*t))+.21*angle.cross(Z)*sin(6.7*t)+Z*t*height
    slices=steps(m,26,14,8,4)
    levels=[-.117]+[(j/slices)**1.11 for j in range(slices+1)]
    nr=steps(m,28,13,7,5)
    ring_tube(m,[centre(t) for t in levels],
              [.269*(1.-(.892 if dry else .637)*max(0.,t)**.727) for t in levels],bark,nr,1.164,True)
    if m.lod<2:
        for j in range(9):
            d=axis(j*ANGLE)
            p=d*.113
            tip=d*r.uniform(.618,.989)-Z*.384
            ring_tube(m,[p+Z*.435,p+Z*.094+d*.115,tip*.716+Z*.14,tip],
                      [.078,.156,.093,.039],shade(bark,.743),8,.618)
    if not dry:
        spikes(m,centre(1.),Z,1.163,r,True)
    # Each arm leans away from the trunk before turning up to a new rosette.
    for i in range(11 if dry else 7):
        r=Random(5361+i*241)
        d=axis(ANGLE*i+phase)
        start=centre(.186+i*(.071 if dry else .105))
        h=r.uniform(.79,2.22) if dry else r.uniform(1.14,2.233)
        extent=r.uniform(1.76,3.17) if dry else r.uniform(.819,1.772)
        if i>5: extent*=.765
        tip=start+Z*h+d*extent
        elbow=start+d*(.52*extent)+Z*h*(.416 if dry else .136)+d.cross(Z)*r.uniform(-.25,.217)
        knee=elbow.lerp(tip,.582)+d*.126
        if dry and i%4==2: tip.z-=.661
        path=[start,elbow,knee,tip]
        f=1.-i*.047
        ring_tube(m,path,[v*f for v in ((.127,.094,.068,.016) if dry else (.156,.114,.106,.093))],
                  shade(bark,1.+.083*sin(i)),steps(m,17,8,5,3),.771)
        if not dry:
            spikes(m,tip,unit(tip-knee),r.uniform(.806,1.309),r,i%3==1)
            if not m.lod:
                # A dead hanging grass skirt, below each live crown.
                for j in range(47):
                    along=axis(j*ANGLE+i)
                    root=tip-Z*r.uniform(.073,.379)
                    end=root+along*r.uniform(.093,.24)-Z*r.uniform(.121,.454)
                    blade(m,root,end,.022,along.cross(Z),herb(r.choice((0x6e4e34,0x976c3d,0x866245))),
                          along*.081,flex=.311,shape='lance',n=4)
        forks=3 if dry else int(i in (0,2,4))
        for j in range(forks):
            r=Random(2048+j*811+i*14533)
            arm=unit(d*.31+d.cross(Z)*(-1)**j+Z*(.16+.316*j))
            a=elbow.lerp(knee,j*.343)
            b=a+arm*r.uniform(.381,.747)
            c=b+Z*r.uniform(.273,.896)+d*.24
            if m.lod>1 and j>0: continue
            ring_tube(m,[a,b,c],[.063,.046,.016 if dry else .048],bark,steps(m,10,6,3,3),.846)
            if not dry: spikes(m,c,unit(c-b),.818,r)
            elif m.lod<2:
                for k in range(6 if not m.lod else 2):
                    foot=a.lerp(b,(k+.5)/6.)
                    head=foot+axis(j*.98+k*ANGLE)*.493+Z*r.uniform(-.28,.718)
                    fork=foot.lerp(head,.682)-Z*.1
                    m.tube([foot,fork,head],[.018,.013,.003],bark,4)
                    if not m.lod: m.tube([fork,fork+intercept(head-fork)],[.012,.002],bark,4)

def intercept(d):
    return V((-d.y,d.x,d.z*.761))

def pear(m):
    r=Random(3791)
    for j in range(7):
        d=axis(j*ANGLE)
        side=Z.cross(d)
        colour=herb((0x678258,0x759358,0x718343,0x548461)[j%4])
        n=steps(m,28,12,7,5)
        foot=Z*(-.174)+d*.034
        for k in range(4 if j%2==1 else 3):
            a=unit(Z+d*r.uniform(.133,.97)+side*r.uniform(-.339,.397))
            width=r.uniform(.114,.172)
            rad=unit(a.cross(side))
            p=foot+a*.193
            m.lathe(p,a,[(-.223,.014),(-.129,width*.698),(.014,width),(.121,width*.873),
                          (.189,width*.481),(.205,.016)],shade(colour,1.+.064*k),n,True,.347,True,side)
            foot=p+a*.166
            if not m.lod:
                for i in range(28):
                    t=(i/28.-.5)*.302
                    x=sin(i*ANGLE)*width*.661
                    fade=sqrt(max(0.,1.-x*x/width**2-t*t/.046))
                    for sign in (-1,1):
                        u=p+side*x+a*t+rad*(width*.294*fade*sign)
                        spine(m,u,unit(rad*sign+a*.39),.028,herb(0xe6bf79))
            if k>1 and r.random()>.217:
                for s in (1,-1):
                    q=p+a*.168+side*s*.064
                    if m.lod<2: seed(m,q,q+Z*.093,.038,herb(0xad3b48),.035,6)

def brush(m):
    r=Random(3841)
    for i in range(19):
        d=axis(i*ANGLE)
        top=Z*r.uniform(.91,2.113)+d*r.uniform(.317,.92)
        def at(t): return d*(.082+.377*sin(t*2.44))*t+top*t+Z*(-.139)
        n=steps(m,15,8,5,3)
        stalk(m,[at(j/n) for j in range(n+1)],.021,herb(0x5c6437),.288)
        if m.lod>=2 and i%3: continue
        for j in range(steps(m,42,17,6,1)):
            f=.194+j*.802/steps(m,42,17,6,1)
            foot=at(f)
            arm=axis(j*ANGLE+i)
            if f<.879:
                if m.lod>=2: continue
                end=foot+arm*.049+Z*.025
                blade(m,foot,end,.011,arm.cross(Z),herb(0x899537),Z*.011,
                      base=f*.288,flex=.351,shape='lance',n=3 if not m.lod else 1)
            else:
                end=foot+arm*.061+Z*.032
                seed(m,foot,end,.014,herb(0xde522b),.315,5 if not m.lod else 3)

def bale(m):
    """Stubble ends and a coiled core under coir binding bands."""
    r=Random(46229)
    straw=coat(0xc69b56,.917,tile=.28)
    bind=coat(0x806843,.796,tile=.18)
    o=Z*.734
    cols=steps(m,86,36,16,10)
    def radial(a): return Y*cos(a)+Z*sin(a)
    skin=[]
    width=steps(m,18,9,3,2)
    for j in range(width+1):
        t=j/width
        row=[]
        for i in range(cols):
            a=i*TAU/cols
            dist=.748+.017*sin(a*13.13)+.019*sin(a*4.733+t*2.871)+r.uniform(-.016,.011)
            x=t*1.426-.713
            if j==0 or j==width:
                dist-=.026
                x+=r.uniform(-.029,.029)
            row.append(o+X*x+radial(a)*dist)
        skin.append(row)
    m.sheet(skin,lambda i,j:shade(straw,r.uniform(.77,1.164)),ring=True,smooth=True)
    for side in (-1,1):
        centre=o+X*(.713*side)
        end=skin[0 if side<0 else -1]
        rings=steps(m,25,9,3,1)
        for j in range(1,rings+1):
            s=j/rings
            rim=[centre.lerp(pt,s) for pt in end] if j==rings else [
                centre.lerp(pt,s)+X*side*(.019*sin(i*.418+j*.61)+.018*sin(j*2.788))
                for i,pt in enumerate(end)]
            if j==1: m.poly(rim,shade(straw,.76),X*side)
            else:
                m.sheet((previous,rim),lambda a,b:shade(straw,r.uniform(.76,1.077)),out=X*side,ring=True)
            previous=rim
        if m.lod>=2: continue
        spiral=steps(m,1536,284,0)
        old=None
        for j in range(spiral):
            t=j/spiral
            v=radial(t*TAU*17.)
            p=centre+v*(.022+.664*t)+X*(.029*side)
            pair=(p,p+v*.008)
            if old: m.poly((old[0],old[1],pair[1],pair[0]),shade(straw,.617),X*side)
            old=pair
    for i in range(4):
        centre=o+X*(-.566+i*.374)
        if m.lod<2:
            m.torus(centre,X,.765,.0063,bind,cols,steps(m,6,3,3))
        else:
            m.lathe(centre,X,[(-.014,.776),(.014,.776)],bind,cols)
    for i in range(steps(m,3371,437,0)):
        a=r.uniform(0.,TAU)
        normal=radial(a)
        edge=normal.cross(X)
        s=r.uniform(.031,.189)
        tint=shade(straw,r.uniform(.637,1.274))
        if i%3:
            foot=o+normal*.72+X*r.uniform(-.719,.719)
            tip=foot+normal*r.uniform(.039,.093)+edge*s
            vector=X
        else:
            side=r.choice((-1,1))
            foot=o+X*(side*.697)+normal*r.uniform(.014,.691)
            vector=normal
            tip=foot+edge*s+X*(side*r.uniform(.027,.091))
        d=vector*(.0041 if not m.lod else .01)
        m.poly((foot-d,foot+d,tip+d*.031,tip-d*.29),tint)

def stone_course(m):
    r=Random(8535)
    palette=(0x95846d,0x726d5f,0x918a74,0x766d63,0x958d78,0x807969)
    if m.lod==3:
        m.box((0,0,.401),(5.992,.516,1.059),coat(0x807362,.89))
        return
    for j in range(5):
        count=(7,9,10,11,16)[j]
        spans=[-3.]+[-3.+i*6./count+r.uniform(-.121,.106) for i in range(1,count)]+[3.]
        for i,(a,b) in enumerate(zip(spans,spans[1:])):
            stone=V(((a+b)*.5,r.uniform(-.057,.057),(j-.14)*.231))
            angle=r.uniform(-.087,.076)
            dims=((b-a)*.553,.377-.027*j,.162 if j!=4 else .197)
            colour=mineral(r.choice(palette),SLATE if i%3 else GRANITE,r.uniform(.81,1.127))
            ellipsoid(m,stone,dims,colour,i+937*j,steps(m,8,4,2),5.73,angle,
                      r.uniform(-.106,.113),r.uniform(-.077,.086),.57,rounding=.067)
    if m.lod<2:
        for i in range(steps(m,77,21,0)):
            p=X*r.uniform(-2.98,2.98)+Y*r.choice((-1,1))*r.uniform(.283,.445)
            if i%2: p.z=.071
            s=r.uniform(.058,.194)
            ellipsoid(m,p,(s,s*.79,s*.71),mineral(r.choice(palette),MOSS,.894),4411+i,
                      steps(m,4,2,1),3.972,r.uniform(-.7,.7))

def trellis(m):
    """The vine's primary arms follow the wire. New shoots fold around it."""
    r=Random(1372)
    wood=civil(-2,0x776249,.821)
    iron=coat(0x767778,.465,.73)
    bark=coat(0x61442d,.853,glow=.879,slot='Bark',tile=.73)
    for x in (-3.871,0.,3.871):
        m.cylinder((x,0,.632),.063,2.431,wood,steps(m,14,7,4),bevel=.012 if not m.lod else 0.)
        if m.lod<2:
            m.beam((x,-.233,1.516),(x,.233,1.516),.061,.069,wood,.008)
            for y in (-.194,.194):
                m.torus((x,y,1.576),X,.034,.0081,iron,9,4)
    if m.lod<3:
        for y,z in ((0.,.605),(0.,1.092),(-.194,1.573),(.194,1.573)):
            m.cylinder((0,y,z),.008,7.748,iron,steps(m,6,4,3),X)
    for i in range(6):
        foot=X*(-3.19+1.275*i)-Z*.22
        joint=foot+Z*.46+X*.147
        knee=joint+Z*.382-X*.133
        origin=knee+Z*.171
        ring_tube(m,[foot,joint,knee,origin],[.058,.043,.04,.031],bark,steps(m,11,5,4,3),.975)
        for s in (-1,1):
            out=X*s
            points=[origin,origin+out*.293,origin+out*.658+Z*.14]
            ring_tube(m,points,[.029,.022,.013],bark,steps(m,6,4,3,3),.812)
            for j in range(steps(m,6,4,3,2)):
                r=Random(13921+(s+1)*731+i*113+j*7431)
                t=(j+.5)/steps(m,6,4,3,2)
                root=origin.lerp(points[-1],t)-Z*.053
                end=root+Z*r.uniform(.618,1.047)+Y*((-1)**j*r.uniform(.144,.38))+out*.137
                mid=root.lerp(end,.498)+X*r.uniform(-.138,.157)
                if m.lod<2: stalk(m,[root,mid,end],.0086,herb(0x698032),.253)
                count=steps(m,14,8,4,2)
                for k in range(count):
                    f=(k+.33)/count
                    anchor=root.lerp(mid,f*2.) if f<.5 else mid.lerp(end,f*2.-1.)
                    d=axis(k*ANGLE+j*.736)
                    size=r.uniform(.157,.286) if m.lod<2 else r.uniform(.293,.45)
                    tip=anchor+d*size+Z*size*r.uniform(-.656,.683)
                    tint=herb(r.choice((0x526636,0x6e7c33,0x708731,0x87923a,0x788c42)))
                    if m.lod<2:
                        blade(m,anchor,tip,size*.436,Z.cross(d),tint,Z*.062,flex=.477,
                              base=.167*f,twist=.46,shape='leaf',n=5 if not m.lod else 2)
                    else:
                        side=Z.cross(d)*size*.431
                        m.poly((anchor,anchor.lerp(tip,.4)-side,tip,anchor.lerp(tip,.441)+side),
                               tint,weights=(.0,.197,.471,.182))
                if m.lod or j%3: continue
                centre=root+Y*(.237*(-1)**j)+Z*.261
                stalk(m,[mid,centre,centre-Z*.186],.005,herb(0x625330),.087)
                for k in range(29):
                    f=k/29.
                    berry=centre+axis(k*ANGLE)*(.044*(1.-f*.744))-Z*.181*f
                    tone=herb(r.choice((0x43223c,0x3d2535,0x562c39,0x71545d)))
                    m.ellipse(berry,(.017,.018,.022),tone,6,4)

zinc=coat(0xadb0a6,.483,.762)
oxide=coat(0x834735,.662,.397)
iron=coat(0x514f46,.539,.669)
copper=coat(0xb4764d,.527,.703)
bricks=civil(1,0xaca592,.848)
umber=civil(2,0x7c6046,.837)
rubber=coat(0x27282a,.881)

def wind_pump(m):
    """Galvanised farm pump. Gear at y = -.823 and z = 10.547 m."""
    def rail(x,y,t):
        width=1.548-1.337*t
        return V((x*width,y*width,10.293*t-.17))
    for x in (-1,1):
        for y in (-1,1):
            at=rail(x,y,0.)
            m.box(at,(.511,.511,.986),bricks,.039)
            m.box(at+Z*.512,(.387,.387,.065),iron,.017)
            m.beam(at,rail(x,y,1.),.101,.101,zinc,.012)
            if m.lod<2:
                for j in (-1,1):
                    m.cylinder(at+Z*.576+X*(.126*j),.026,.087,iron,6)
    for x in (-1,1):
        for y in (-1,1):
            for j in range(5):
                a,b=j*.2,(j+1)*.2
                opposite=(-x,y) if x==y else (x,-y)
                m.beam(rail(x,y,b),rail(*opposite,b),.068,.069,iron,.004)
                m.beam(rail(x,y,a),rail(*opposite,b),.048,.049,zinc,.004)
                if m.lod<2:
                    m.beam(rail(x,y,b),rail(*opposite,a),.046,.047,oxide,.004)
                    bolt=rail(x,y,b)
                    m.cylinder(bolt,.119,.027,iron,7,axis=X*x if x==y else Y*y)
    if m.lod<2:
        for x in (-.238,.238):
            m.beam((x,-1.611,.071),(x,-.48,9.195),.038,.044,iron)
        for j in range(31):
            t=j/31.
            m.cylinder((0.,-1.611+1.131*t,.301+t*8.767),.022,.514,zinc,7,X)
        m.cylinder((0,0,4.863),.079,10.032,oxide,10)
        m.cylinder((0,0,.749),.189,1.471,zinc,14)
        m.tube([(0.,0.,1.214),(0.,1.871,1.214),(0.,2.075,1.047),(0.,2.075,.857)],.072,iron)
        for sign in (-1,1):
            m.box((sign*.58,-.16,9.314),(.064,1.111,.082),iron,.011)
            for y in (-.747,.448):
                m.beam((sign*.58,y,9.316),(0.,0.,8.327),.061,.068,zinc,.008)
        for j in range(8):
            m.box((0,-.69+.156*j,9.387),(1.374,.144,.074),shade(umber,1.+.094*sin(j)),.008)
        # Trough and cracked stone plinth under the outlet.
        m.lathe((0,2.17,.186),Z,[(-.302,.64),(.231,.746),(.267,.733),(.264,.667),
                    (.158,.638),(-.202,.591)],zinc,28,True,1.394,radial=Y)
        m.cylinder((0,2.17,.12),.441,.033,iron,19)
    m.cylinder((0,0,10.231),.21,.749,iron,steps(m,24,12,6,4))
    o=Z*10.547
    m.ellipse(o,(.37,.446,.351),oxide,steps(m,24,12,7,4),steps(m,14,6,4,3))
    m.cylinder(o-Y*.533,.083,.866,zinc,steps(m,17,9,6,4),Y)
    m.beam(o,o+Y*3.815,.087,.081,iron,.013)
    for side in (-1,1):
        m.beam(o+Y*.237,o+Y*3.292+Z*(side*.724),.047,.042,zinc)
    tail=[(1.933,.063),(2.872,.882),(4.286,.736),(4.011,.127),(4.104,-.321),
          (4.266,-.747),(2.91,-.781),(1.966,-.316)]
    m.sheet([[o+Y*y+Z*z+X*x for y,z in tail] for x in (-.036,.036)],oxide,smooth=False,ring=True,cap=True)
    for side in (-1,1):
        m.box(o+Y*3.18+X*(.044*side),( .018,1.67,.217),zinc)
    if not m.lod:
        for y in (2.931,3.77):
            m.box(o+Y*y,(.144,.043,1.507),iron,.013)

def windwheel(m):
    m.cylinder((0,0,0),.243,.251,oxide,steps(m,32,18,8,6),Y,.02)
    m.cylinder((0,-.139,0),.113,.084,zinc,steps(m,24,9,5,4),Y,.012)
    for radius in (.571,1.42,2.043):
        if m.lod==3: continue
        m.torus((0,.033,0),Y,radius,.026,iron,steps(m,84,36,23,13),steps(m,6,3,3,3))
    for j in range(18):
        a=j*TAU/18.
        out=X*sin(a)+Z*cos(a)
        chord=X*cos(a)-Z*sin(a)
        colour=shade(zinc,.865+.132*sin(a*4.342))
        if j%3==1:
            m.beam((0.,.017,0.),out*2.078+Y*.037,.038,.038,iron)
        cross=steps(m,8,4,2,1)
        for k,(u,v) in enumerate(((.551,1.923),(1.923,2.027))):
            profile=[]
            for t in (u,v):
                profile.append([out*t+chord*((i/cross-.5)*t*.313)+
                              Y*(.246*(i/cross-.5)*t+.047*sin(i*pi/cross)-.071) for i in range(cross+1)])
            m.sheet(profile,oxide if k else colour)
            m.sheet([row[::-1] for row in profile],oxide if k else colour)
        if not m.lod:
            for s in (-1,1):
                anchor=out*1.428+chord*(.131*s)
                m.tube([anchor+Y*.038,anchor-Y*(.046-.102*s)],.018,iron,6)

STOCK={
    'WindPump':(wind_pump,4),
    'PumpRotor':(windwheel,3),
    'HayRoll':(bale,3),
    'FieldWall':(stone_course,4),
    'GrapeTrellis':(trellis,4),
    'JoshuaTree':(joshua,4),
    'SilverSnag':(partial(joshua,dry=True),4),
    'Saguaro':(partial(cacti,form='Saguaro'),4),
    'BarrelCactus':(partial(cacti,form='BarrelCactus'),3),
    'PricklyPear':(pear,3),
    'Ocotillo':(brush,3),
}

if __name__=='__main__':
    only=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    export_variants('Rural',STOCK,only)
