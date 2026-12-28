"""Generate sculpted trunks, roots, layered branches and crossed LODs.
The same seed generates both the near tree and the foliage silhouette bake.
"""
import sys
from pathlib import Path
from random import Random
from math import sqrt,pi,cos,sin
from functools import partial
sys.path.insert(0,str(Path(__file__).resolve().parent))
import arbor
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
    'Birch':0xcfcabe,'Aspen':0xaaa993,'Redwood':0x754a36,'Pine':0x795742,
    'Oak':0x787065,'Larch':0x715442,'Spruce':0x5e5044,'Alder':0x665a49,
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

def ring_tube(m,points,radii,finish,n,knots=0.,buttress=False):
    # Parallel transport prevents bark from rotating abruptly at the elbow.
    # Unwrap the seam explicitly at +circumference on the final face.
    tangent=unit(points[1]-points[0])
    u=unit(tangent.cross(X if abs(tangent.x)<.817 else Z))
    radial=[(cos(i*TAU/n),sin(i*TAU/n)) for i in range(n)]
    repeats=max(1,round(TAU*radii[1]/1.53))
    arcs=[]
    axis=[]
    length=0.
    for i,(p,s) in enumerate(zip(points,radii)):
        if i: length+=(p-points[i-1]).length
        t=unit(points[min(i+1,len(points)-1)]-points[max(i-1,0)])
        u=unit(u-t*u.dot(t))
        v=t.cross(u)
        row=[]
        for j,(r,q) in enumerate(radial):
            f=j/n*TAU+.113*length
            waves=(sin(6*f-.039*length)*.051+sin(3*f)*.066+cos(f*11.3)*.045)
            flute=0.
            if buttress:
                waves+=.024*sin(15*f-.489*length)+.016*cos(f*19+.624*length)+.021*sin(5*f+2.19*length)
                flute=.227*max(.0,1.-length*.53)*max(0.,cos(8.*f))**2
            radius=s*(1.+waves*knots+flute)
            row.append(p+radius*(u*r+v*q))
        arcs.append(m.points(row))
        axis.append(length/max(.17,min(3.47,8.6*radii[1])) if not buttress else length*.326)
    for i,(a,b) in enumerate(zip(arcs,arcs[1:])):
        for j in range(n):
            k=(j+1)%n
            p,q=axis[i:i+2]
            u0,u1=j*repeats/n,(j+1)*repeats/n
            pigment=finish(i,j) if callable(finish) else finish
            m.face((a[j],a[k],b[k],b[j]),pigment,smooth=True,
                   uv=((u0,p),(u1,p),(u1,q),(u0,q)))
    cap=finish(0,0) if callable(finish) else finish
    # A dense cap triangulated across its diameter can contain slivers
    # with a dead tangent after UV quantisation. Fan around the true core.
    for end in (0,-1):
        mid=m.points([points[end]])[0]
        def cut(k):
            x,y=radial[k]
            return (.5+.475*x,.5+.475*y)
        for j in range(n):
            k=(j+1)%n
            a,b=(j,k) if end else (k,j)
            m.face((mid,arcs[end][a],arcs[end][b]),cap,uv=((.5,.5),cut(a),cut(b)))
    return arcs


class Tree:
    def __init__(self,m,name):
        self.mesh,self.lod,self.name=m,m.lod,name
        self.seed=350714+list(TREES).index(name)*57089
        self.kind,self.h,self.crown,self.r,self.base,self.cell,self.levels,self.hue=TREES[name]
        self.shape=Random(self.seed)
        self.phase=self.shape.random()*TAU
        self.side=axis(self.phase)
        self.back=Z.cross(self.side)
        self.lean=self.shape.uniform(.015,.041)
        if self.kind in ('scrub','oak','willow','palm'): self.lean*=2.06
        if self.kind in ('column','spire'): self.lean*=.449
        if name=='Redwood': self.lean*=.493
        self.pale=self.kind in ('birch','aspen')
        style=(.21 if self.pale else .43 if self.kind=='palm' else .66 if name=='Redwood' else
               .097 if self.cell>=4 else 0.)
        tone=BARK.get(name,0x655443)
        self.wood=coat(tone,.87,glow=style,slot='Bark',tile=1.62)
        self.twigs=coat(0x74604b,.783,glow=.92,slot='Bark',tile=.56)

    def stem(self,t):
        height=self.h*self.lean
        s=t*(.962+.38*sin(t*4.61)+.124*cos(t*13.75))
        k=t*sin(t*7.23)*.373
        return Z*self.h*t + (self.side*s+self.back*k)*height

    def size(self,t):
        if self.kind=='palm':
            return self.r*(.944-.292*t+.49*max(0.,1.-8*t)+.193*max(0.,1.-abs(t-.91)*15))
        return self.r*(max(.016,(1.-t)*(.978-.262*t))+.379*max(0.,1.-14.*t))

    def bole(self):
        m=self.mesh
        radius=self.r
        depth=-min(radius*2.12,1.03)/self.h
        dense=self.lod==0
        n=(56 if self.r>.46 else 43,18,8)[self.lod]
        count=(min(94,max(64,round(self.h*4.659))),18,6)[self.lod]
        levels=[depth,0.]+[.016+.984*(i/count)**1.27 for i in range(count+1)]
        def bark(i,j):
            t=levels[i]
            value=.931+.043*sin(j*7.138)+.023*cos(j*1.036+2.681*i)
            dark=(.777+.283*min(1.,max(0.,t)*14.))
            return shade(self.wood,value*dark)
        rings=ring_tube(m,[self.stem(t) for t in levels],[self.size(t) for t in levels],
                        bark,n,.311 if self.kind=='palm' else 1.,True)
        if dense: arbor.plates(self,rings,levels)
        if self.lod>=2: return
        # Structural roots flare below the collar. Each ends below ground.
        rand=Random(self.seed+9)
        for j in range(9):
            theta=TAU*j/9+rand.uniform(-.196,.174)
            d=axis(theta)
            side=axis(theta+pi*.5)*rand.uniform(-.187,.227)
            k=radius*rand.uniform(.73,1.128)
            if self.kind=='palm': k*=.56
            end=d*k*3.03+side*k*2.21-Z*min(.36,k*.84)
            root=[self.stem(.009)+d*radius*.561+Z*k,
                  d*radius*.971+Z*k*.49,d*k*1.704+side*k+Z*k*.266,
                  d*k*2.383+side*k*1.17-Z*k*.06,end]
            widths=[.49*k,.523*k,.314*k,.227*k,.027*k]
            if dense:
                ring_tube(m,root,widths,shade(self.wood,.834),8,.9)
                tip=end+axis(theta+.531)*(.711*k)-Z*.233
                m.tube([root[2],tip.lerp(root[2],.412)+Z*.062,tip],[.177*k,.085*k,.003],self.wood,5)
            else:
                m.tube(root[::2],widths[::2],self.wood,5)
        # Lenticels on silver skins, old frond collars on a palm.
        if self.pale or self.kind=='palm':
            palm=self.kind=='palm'
            count=(103 if self.pale else 49) if dense else (17 if self.pale else 24)
            for j in range(count):
                t=.019+(.898 if palm else .752)*(j+rand.uniform(-.18,.18))/count
                a=rand.random()*TAU
                steps=(18 if dense else 9) if palm else 6
                # Torn leaf bases form short interrupted arcs around the
                # palm. Complete rings only occur on the older collars.
                reach=(TAU if j%4==0 else TAU*(.56+.37*sin(j*2.973)**2)) if palm else rand.uniform(.339,1.522)
                r=self.size(t)
                points=[]
                for k in range(steps+1):
                    u=k/steps
                    angle=a+reach*u
                    d=axis(angle)
                    points.append(self.stem(t)+d*r*1.043+Z*(.012*sin(angle*2.91+j)+.004*cos(8*u)))
                if palm:
                    m.tube(points,[.023*(.39+.61*sin(pi*k/steps)**.491) for k in range(steps+1)],
                           shade(self.wood,.68+.129*cos(j*.83)),5 if dense else 3)
                else:
                    w=rand.uniform(.006,.018)
                    m.tube(points,[w*(.21+.993*sin(pi*i/steps)) for i in range(steps+1)],
                           shade(self.wood,rand.uniform(.143,.473)),4)
            if palm and dense:
                for j in range(74):
                    t=.782+j*.00259
                    d=axis(ANGLE*j)
                    side=Z.cross(d)
                    p=self.stem(t)+d*self.size(t)*.786
                    end=p+d*rand.uniform(.082,.218)+Z*rand.uniform(.147,.293)
                    m.tube([p,end.lerp(p,.42)+d*.039,end],[.086,.073,.035],shade(self.wood,rand.uniform(.61,.98)),6)
        if self.kind=='palm' or not dense: return
        # Broken-off shaded branches. A ridge wraps each cut and the end
        # exposes the lighter heartwood of an old snag.
        for j in range(14):
            a=j*ANGLE+rand.uniform(-.221,.174)
            t=.052+rand.random()*min(.685,self.base+.37)
            d=unit(axis(a)+Z*rand.uniform(-.163,.746))
            v=unit(Z.cross(d))
            w=d.cross(v)
            r=self.size(t)
            s=min(.099,r*rand.uniform(.098,.289))
            p=self.stem(t)
            shoulder=p+d*r*.943
            q=shoulder+d*(s*rand.uniform(.85,4.57))+Z*s*.714
            m.tube([p,shoulder,q],[s*1.68,s*1.147,s*.618],shade(self.wood,.791),8)
            m.cylinder(q+d*.002,s*.589,.004,coat(0x836242,.88,glow=.94,slot='Bark'),10,d)
            rim=[]
            for k in range(14):
                u=k*TAU/13
                rim.append(shoulder+(v*cos(u)+w*sin(u)*1.418)*s*1.332+d*s*.172)
            m.tube(rim,s*.271,shade(self.wood,1.06),5)
        if self.cell<4 and self.base>.17:
            for j in range(11):
                t=self.base*(.433+j*.051)+rand.uniform(-.031,.018)
                p=self.stem(t)
                d=axis(ANGLE*j+1.)
                u=Z.cross(d)
                l=self.crown*rand.uniform(.122,.319)
                q=p+d*(self.size(t)+.308*l)+Z*l*.074
                end=q+(d-Z*.311+u*.153)*l*.717
                m.tube([p,q,end],[.062,.038,.008],self.wood,6)
                m.tube([q,q.lerp(end,.415)+u*l*.287-Z*.089],[.021,.006],self.twigs,4)

    def spray(self,p,q,w,axis_b,col,arc=0.,curl=.093,start=.14,flex=.843,steps=3,cell=None):
        # A folded twig has a central rib and rolled edges. Both halves
        # share the same vertices. Curvature keeps glints off a flat sheet.
        m=self.mesh
        index=self.cell if cell is None else cell
        span=q-p
        d=unit(span)
        right=unit(axis_b-d*d.dot(axis_b))
        if right.length<.01: right=unit(d.cross(X if abs(d.x)<.91 else Z))
        up=d.cross(right)
        if up.z<0.: up=-up
        detailed=self.lod==0
        n=steps if detailed else 2 if self.lod==1 else 1
        across=2 if detailed else 1
        if self.kind=='palm' and self.lod==2:
            # Preserve the lifted arch and folded sides of a long frond.
            # A single quad lost the arch and went edge-on in a chase view.
            n,across=4,2
        rows=[]
        for i in range(n+1):
            t=i/n
            turn=right+up*(sin(pi*t)*.136+t*.197)
            x=p+span*t+Z*(arc*sin(pi*t))
            row=[]
            for j in range(across+1):
                f=2.*j/across-1.
                v=x+turn*(w*(.5-.061*t)*f)-up*(abs(f)*curl*w*(.44+.553*sin(pi*t)))
                row.append(v)
            rows.append(m.points(row))
        def uv(j,i):
            u=j/across
            v=i/n
            return ((index%4+.006+.988*u)*.25,(index//4+.994-.988*v)*.25)
        for i in range(n):
            t=(i+.5)/n
            pigment=shade(col,.836+.261*t)
            a=start+(flex-start)*i/n
            b=start+(flex-start)*(i+1)/n
            for j in range(across):
                ids=(rows[i][j],rows[i][j+1],rows[i+1][j+1],rows[i+1][j])
                st=(uv(j,i),uv(j+1,i),uv(j+1,i+1),uv(j,i+1))
                m.face(ids,pigment,up,True,st,(a,a,b,b))

    def cone(self,p,down,rand):
        if self.lod: return
        # Spirals of small bracts, 8-15 cm, attached to a woody pendant.
        m=self.mesh
        length=rand.uniform(.073,.147)
        radius=length*rand.uniform(.148,.23)
        d=unit(down)
        tangent=unit(d.cross(X))
        rear=d.cross(tangent)
        skin=coat(0x795437,.879,glow=.953,slot='Bark',tile=.156)
        a=p+d*.024
        m.tube([p-d*.013,a],[.0031,.006],self.twigs,5)
        m.tube([a+d*t*length for t in (0.,.26,.73,.98)],[.008,radius,radius*.856,.005],skin,8)
        for i in range(46):
            turn=i*ANGLE
            radial=tangent*cos(turn)+rear*sin(turn)
            side=d.cross(radial)*radius*.367
            t=i/46
            collar=radius*(.594+.418*sin(pi*t))*(1.-.315*t)
            base=a+d*(length*t)+radial*collar*.86
            tip=base+d*(length*.142)+radial*collar*.526
            top=tip+radial*.002+d*.003
            finish=shade(skin,rand.uniform(.971,1.324))
            m.poly((base-side*.5,tip-side,top,tip+side,base+side*.5),finish,radial)

    def evergreen(self):
        m=self.mesh
        outer=self.kind
        spruce=outer=='weep'
        cedar=outer=='flat'
        column=outer=='column'
        pine=outer=='crown'
        red=self.name=='Redwood'
        larch=self.name=='Larch'
        n=self.levels
        for i in range(n):
            rand=Random(self.seed+1021*(i+1))
            k=i/(n-1)
            t=self.base+(.974-self.base)*k
            w=(1.-.947*k)**.732
            if cedar: w=(1.-.764*k)*(.998+.188*cos(k*9.02))
            if pine: w=sin(.791+2.313*k)**.627
            if column: w=(.624+.452*sin(.28+k*pi))*(1.-k**6*.71)
            if outer=='scrub': w=(.82+.48*sin(.54+k*3.066))*(1.-.673*k)
            if red: w=(1.-.901*k)**.81
            if larch: w=(1.-.886*k)**.913
            w*=self.crown*(.937+.084*cos(1.431*i)+rand.uniform(-.037,.051))
            count=max(4,round((7.34 if spruce else 6.41)-1.97*k))
            for j in range(count):
                rng=Random(self.seed+239089*i+9719*j)
                if j>=3 and rng.random()<.109+.087*sin(i*2.113): continue
                a=i*ANGLE+TAU*j/count+rng.uniform(-.228,.227)
                d=axis(a)
                side=Z.cross(d)
                t0=t+rng.uniform(-.014,.014)
                p=self.stem(t0)
                l=w*rng.uniform(.813,1.201)*(.982+.137*sin(a+5.11*t)+.063*cos(3*a-6.2*t))
                if column: l*=.83
                rise={'weep':-.229,'column':1.11,'flat':.028,'crown':.419,
                      'cone':-.125,'spire':-.059,'scrub':.18}.get(outer,-.11)
                rise+=(.303 if not column else .062)*k+rng.uniform(-.083,.099)
                droop=l*(.057 if cedar else .092 if pine else .138 if spruce else .121)
                off=rng.uniform(-.151,.15)*l
                end=p+d*l+Z*(l*rise)+side*off
                if column: end.z=min(self.h*1.005,end.z)
                def position(t):
                    return p.lerp(end,t)-Z*droop*sin(pi*t)+side*(off*.34*sin(TAU*t))
                if self.lod!=2:
                    thick=min(self.size(t0)*.65,max(.016,l*.031 if not pine else l*.043))
                    steps=5 if self.lod==0 else 3
                    ring_tube(m,[position(a/steps) for a in range(steps+1)],
                              [thick*(1.-.919*(a/steps)**1.08) for a in range(steps+1)],
                              self.wood,7 if self.lod==0 else 4,.533)
                hue=tint(self.hue,(.839+.214*k)*rng.uniform(.883,1.174),ao=.782+.161*k)
                # An older inner tier remains in the shade. Vary its
                # inclination independently of the fine terminal shoots.
                if not (pine or column) or k>.66:
                    density=1.24 if spruce or larch or outer=='cone' else 1.
                    for flank in (-1.,1.):
                        young=(i+j)%3==0
                        angle=sin(j*1.23+i*4.337)*.214
                        tilt=(.411 if young else -.69)+angle
                        aim=position(.876+angle*.4)+side*(flank*.162*l)
                        aim+=Z*l*(tilt*.247-(.19 if spruce else 0.))
                        wing=side+Z*(flank*(.46+.81*abs(tilt)))
                        self.spray(position(.104),aim,max(.421,.781*l*density),wing,
                                   shade(hue,.891+.101*flank),-droop*.84,.121,.092,.678,steps=2)
                if self.lod==2:
                    for facing in (-1.,1.):
                        tip=end+side*(.101*facing*l)+Z*(.014*l if not spruce else -.14*l)
                        blade=side+Z*(facing*(.866 if not column else .421))
                        if column: blade=side+d*(facing*.39)
                        self.spray(p,tip,max(.519,l*1.195),blade,hue,-droop,.0,.16,.6)
                    continue
                # Several drooping secondary boughs, with upward young
                # lateral shoots. Never share a random stream with the LOD.
                fans=4 if l>.817 else 3
                if column: fans=3
                for index in range(fans):
                    for flank in (-1,1):
                        pick=Random(self.seed+167329*i+5447*j+113*index+9*flank)
                        u=.132+.658*index/(fans-1)+pick.uniform(-.053,.052)
                        origin=position(u)
                        span=l*(1.-.553*u)*pick.uniform(.312,.497)
                        span=max(.163,span)
                        at=pick.uniform(.511,1.174)
                        tilted=d*cos(at)+side*(flank*sin(at))
                        h=pick.uniform(-.044,.257)+rise*.639
                        if spruce: h-=pick.uniform(.194,.46)
                        if column: h+=.536
                        if larch: h-=.156
                        stop=origin+(tilted+Z*h)*span
                        if column: stop.z=min(stop.z,self.h*1.019)
                        elbow=origin.lerp(stop,.59)-Z*(span*pick.uniform(.067,.161))
                        wing=Z.cross(tilted)+Z*flank*pick.uniform(-.779,.86)
                        if column: wing=side+d*flank*.251
                        leafy=shade(hue,pick.uniform(.923,1.159))
                        if not self.lod:
                            r=max(.0038,.0151*span)
                            m.tube([origin,elbow,stop],[r,r*.72,.0031],self.twigs,4)
                            self.spray(origin,stop,span*1.079,wing,leafy,-span*.101,
                                       curl=.117,start=.07+.13*u,flex=.685+.126*k)
                            hang=pick.uniform(.373,.727) if spruce else pick.uniform(.112,.35)
                            flick=elbow+span*(d*pick.uniform(.298,.55)+side*flank*.261-Z*hang)
                            if column: flick=elbow+span*(d*.27+side*flank*.284+Z*.831)
                            self.spray(elbow,flick,span*.68,side+Z*(flank*.296),
                                       shade(leafy,.956),-span*.042,.134,.33,.98,steps=2)
                            if index==fans-1 or (index==1 and j%3==0):
                                arbor.spur(self,elbow,stop,self.seed+27397*i+137*j+13*flank+index)
                            if index==1 and ((17*i+j+flank)%23==0) and not column:
                                self.cone(elbow,Z*(-1)+d*.279,pick)
                        else:
                            self.spray(position(max(0.,u-.095)),stop.lerp(origin,-.094),span*1.471,
                                       wing,leafy,-span*.143,.0,.196,.79)
                tip=end+(d*.78+Z*(.36+.371*k))*min(.57,.099*l+.181)
                for flank in (-1,1):
                    q=tip+side*(.069*flank*l)
                    self.spray(position(.491),q,max(.33,.447*l),side+Z*flank*.683,
                               shade(hue,1.044),-droop*.399,.137,.31,.914)
        for j in range(16):
            a=j*ANGLE
            t=j/15
            start=self.stem(.925+t*.07)
            end=self.stem(.955+t*.059)+axis(a)*(.446-.375*t)
            end+=Z*(.289-.124*t)
            self.spray(start,end,.534-.286*t,axis(a+pi*.5)+Z*.471,
                       tint(self.hue,1.149),.014,.081,.227,.927,steps=2)

    def leaf(self,p,direction,width,pigment):
        # Opaque terminal leaves have actual folded margins and midribs.
        left=unit(direction.cross(Z))
        if self.kind in ('birch','aspen'): width*=.687
        for i in range(3):
            u=i*.29
            base=p+direction*u
            angle=(i-1)*.951
            offset=direction*cos(angle)+left*(direction.length*sin(angle))
            lateral=unit(offset.cross(Z))
            arbor.blade(self.mesh,base,base+offset,lateral*(width*(.741+.18*i)),
                        Z*(.0129+.003*i),pigment,.181,.663+.1*i,
                        7 if self.kind=='oak' else 5 if self.kind=='maple' else 0)

    def deciduous(self):
        m,kind,h=self.mesh,self.kind,self.h
        oak=kind=='oak'
        willow=kind=='willow'
        tall=kind in ('birch','aspen')
        count=self.levels
        for j in range(count):
            u=j/count
            rng=Random(self.seed+20171*j)
            angle=j*ANGLE+self.phase+rng.uniform(-.217,.194)
            d=axis(angle)
            tangent=Z.cross(d)
            t=self.base+(.872-self.base)*u
            p=self.stem(t)
            strength=(sin(.76+2.341*u)**.692)*rng.uniform(.735,1.001)
            span=self.crown*strength
            if tall: span*=.861
            rise=h*(.216-.127*u)*rng.uniform(.717,1.227)
            if oak: rise*=.547
            if willow: rise*=1.094
            if tall: rise*=1.164
            b=p+d*(span*.577)+Z*rise+tangent*rng.uniform(-.364,.382)
            width=self.size(t)*rng.uniform(.361,.565)
            if tall: width*=.79
            radius=max(.031,width)
            knot=p.lerp(b,.294)+Z*span*.128+tangent*(.107*span)
            elbow=p.lerp(b,.613)+Z*span*.025-tangent*(.029*span)
            branch=shade(self.wood,rng.uniform(.852,1.061))
            if self.lod<2:
                ring_tube(m,[p,knot,elbow,b],[radius*1.17,radius*.838,radius*.754,radius*.396],
                          branch,10 if not self.lod else 5,.76)
            else:
                m.tube([p,knot,b],[radius,radius*.75,radius*.265],branch,4)
            for j2 in range(-1,2):
                score=Random(self.seed+110781*j+701*j2)
                from_pt=b if not j2 else elbow
                side=tangent*j2
                spread=(d*(.388-.156*abs(j2))+side*.311)*span
                spread+=Z*score.uniform(.337,1.192)
                end=from_pt+spread
                shoulder=from_pt+spread*.498+Z*score.uniform(-.277,.363)+tangent*score.uniform(-.371,.273)
                if self.lod!=2:
                    ring_tube(m,[from_pt,shoulder,end],[radius*.488,radius*.286,.013],self.wood,6 if not self.lod else 4,.33)
                size=max(.947,min(2.28,self.crown*.419))*score.uniform(.891,1.157)*(1.-u*.155)
                if tall: size*=.883
                if oak: size*=1.105
                if willow: size*=.938
                broad=not (tall or willow)
                color=tint(self.hue,score.uniform(.823,1.167)*(.899+.107*u),ao=.843+.083*u)
                forks=6 if broad else 5
                if self.lod==2:
                    for q in range(5):
                        turn=axis(angle+q*ANGLE+.73*j2)
                        tip=end+(turn+Z*(.437+.711*cos(q*ANGLE)))*size
                        if willow and q<4: tip=end+turn*size*.857-Z*size*1.77
                        self.spray(shoulder.lerp(end,.619),tip,size*1.936,Z.cross(turn)+Z*.423,color)
                    continue
                for k in range(forks):
                    rand=Random(self.seed+11339*j+2391*j2+271*k)
                    azimuth=angle+1.045*j2+ANGLE*k
                    up=axis(azimuth)
                    normal=Z.cross(up)
                    leader=shoulder.lerp(end,.677) if k%3==0 else end
                    arc=rand.uniform(-.381,1.071)
                    if tall: arc-=.233
                    if k==0: arc=.847
                    if willow: arc=rand.uniform(.06,.627)
                    reach=size*rand.uniform(.582,.897)
                    distal=leader+up*reach+Z*(arc*reach)
                    mid=leader.lerp(distal,.52)+normal*size*.127+Z*size*.101
                    if not self.lod:
                        m.tube([leader,mid,distal],[.019,.014,.0047],self.twigs,4)
                    growth=shade(color,rand.uniform(.892,1.171)*(.944+.094*arc))
                    if willow:
                        for f in range(3 if self.lod else 5):
                            offset=normal*rand.uniform(-.329,.331)
                            root=distal+offset+up*rand.uniform(-.224,.172)
                            v=root+Z*rand.uniform(-3.981,-1.709)+up*rand.uniform(.357,1.07)
                            v.z=max(v.z,.262)
                            if not self.lod:
                                if f in (0,3):
                                    arbor.willow(self,root,v,up,normal,self.seed+10000*j+1000*j2+71*k+f)
                                ring_tube(m,[distal,root+Z*.031,root.lerp(v,.421)+up*.264-Z*.032],
                                          [.0098,.0073,.0031],self.twigs,4)
                            self.spray(root,v,rand.uniform(.523,1.01)*(1.31 if self.lod else 1.),
                                       normal+up*rand.uniform(-.77,.711),growth,.331,.103,.361,.989,steps=5)
                    else:
                        for f in (-1,0,1):
                            shoot=up*(.413 if f else .591)+normal*f*.418
                            extension=Z*rand.uniform(-.309,.545)
                            if tall: extension-=Z*.173
                            tip=distal+(shoot+extension)*size
                            side=normal-up*(f*.71)+Z*rand.uniform(-.864,.957)
                            direction=tip-mid
                            w=direction.length*rand.uniform(.984,1.21)
                            if self.lod: w*=1.12
                            if not self.lod and f!=0:
                                node=distal.lerp(mid,.437)
                                arm=node.lerp(tip,.681)+Z*.093
                                m.tube([node,arm,tip],[.0104,.006,.0022],self.twigs,4)
                            self.spray(mid,tip,w,side,shade(growth,rand.uniform(.947,1.111)),.153*size,
                                       .144,.154,.882,steps=3 if not f else 2)
                        if self.lod==0:
                            self.spray(distal,distal+up*(size*.328)+Z*size*.562,size*.683,
                                       normal+Z*.369,growth,.089,.141,.32,.994,steps=2)
                            # Sparse forked twigs carry leaf clusters with
                            # individual bends, on the lit terminal growth.
                            tip=distal+up*size*.548+normal*.173+Z*.161
                            m.tube([distal,tip],[.0061,.0021],self.twigs,4)
                            for branch in (-1.,1.):
                                start=distal.lerp(tip,.822 if branch>0. else .74)
                                hue=0xc56f28 if self.name=='Maple' else 0x80924b if oak else 0x809a53
                                self.leaf(start,up*.089+normal*.112*branch-Z*.036,.043,hue)
        for i in range(17):
            d=axis(i*ANGLE)
            self.spray(self.stem(.857),self.stem(.957)+d*self.crown*.266+Z*.542,
                       self.crown*.361,Z.cross(d)+Z*.308,tint(self.hue,1.088),.217,.097,.17,.917)

    def palm(self):
        m=self.mesh
        for i in range(self.levels):
            t=i/(self.levels-1)
            rng=Random(self.seed+i*219)
            azimuth=i*ANGLE
            d=axis(azimuth)
            w=Z.cross(d)
            p=self.stem(.881+.119*t)
            span=self.crown*(1.-.662*t*t)*rng.uniform(.884,1.044)
            tip=p+d*span+Z*(-2.748+5.37*t)+w*rng.uniform(-.311,.293)
            arch=1.627-.776*t
            def curve(q):
                return p.lerp(tip,q)+Z*(sin(q*pi)*arch)
            leaf=tint(0xb4a564 if i<=2 else self.hue,.921+.156*t)
            if self.lod==2:
                self.spray(p,tip,2.38-.722*t,w,leaf,arch,.215)
                # Sparse, hanging leaflets carry the bottom edge between
                # subpixel samples. Give each a different cut and droop.
                for j in range(5):
                    a=.208+j*.149
                    stem=curve(a)
                    for side in (-1.,1.):
                        reach=sin(a*pi)**.55*(1.02-.327*t)*rng.uniform(.79,1.036)
                        tail=stem+w*(side*reach)+d*(.215+.597*a)-Z*(reach*rng.uniform(.483,1.23))
                        m.poly([stem-d*.073,stem+d*.071,tail],coat(0x638242,slot='Leaves'),Z,
                               weights=(.193,.232,.913))
            else:
                support=[curve(k/9) for k in range(10)]
                m.tube(support,[.071-.063*k/9 for k in range(10)],self.wood,7 if not self.lod else 4)
                if self.lod: self.spray(p,tip,2.26-.711*t,w,leaf,arch,.18)
                width=1.067-.338*t
                count=55 if not self.lod else 11
                for j in range(count):
                    q=.132+.827*j/(count-1)
                    bend=sin(q*pi)**.542*width
                    for side in (-1.,1.):
                        root=curve(q+.00279*side)
                        length=bend*rng.uniform(.781,1.054)
                        end=root+side*w*length+d*(.241+.644*q)-Z*length*rng.uniform(.257,1.071)
                        mid=root.lerp(end,.414)+Z*.097
                        if not self.lod:
                            b=.0361*(1.-.277*t)*rng.uniform(.81,1.16)
                            anchor=Z*.014+mid
                            tone=shade(coat(0x978444 if i<3 else 0x648446,.667,slot='Leaves'),
                                       (.769+.351*t)*rng.uniform(.784,1.193))
                            for sign in (-1.,1.):
                                m.poly((root,root+sign*d*b,mid+sign*d*b,anchor),tone,Z,weights=(.194,.21,.531,.483))
                                m.poly((anchor,mid+sign*d*b,end),tone,Z,weights=(.483,.531,.933))
                        else:
                            m.poly([root-d*.046,root+d*.042,end],coat(0x678347,slot='Leaves'),Z,weights=(.27,.27,.872))
        if self.lod<2:
            for j in range(18):
                d=axis(j*ANGLE)
                p=self.stem(.911)+d*(.242+.088*(j%3))-Z*(.102*(j%5))
                m.tube([self.stem(.937),p],[.022,.011],self.wood,4)
                m.ellipse(p,(.109,.127,.152),shade(self.wood,.747+.136*(j%3)),9 if not self.lod else 6,5)

    def grow(self):
        self.bole()
        if self.kind=='palm':
            self.palm()
        elif self.cell<4:
            self.evergreen()
        else:
            self.deciduous()


def grow(m,name):
    Tree(m,name).grow()

def extent(m):
    top=max(p.z for p in m.vertices)
    bottom=min(p.z for p in m.vertices)
    width=max(2*max(max(abs(p.x),abs(p.y)) for p in m.vertices),top-bottom)
    return (top+bottom)*.5,width*1.052

def recipe(m,name):
    if m.lod<3:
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
        # Bend the projection close to the trunk, letting neighbouring
        # leaves receive light at differing angles even in the last LOD.
        facing=Z.cross(d)
        rows=[]
        for y in range(5):
            row=[]
            for x in range(4):
                offset=(x/3-.5)*w
                depth=sin(pi*y/4)*(.042-.077*abs(x-1.5))
                row.append(p+d*offset+Z*w*(y/4-.5)+facing*w*depth)
            rows.append(m.points(row))
        for y in range(4):
            for x in range(3):
                indices=(rows[y][x],rows[y][x+1],rows[y+1][x+1],rows[y+1][x])
                coords=(uv(x/3,1-y/4),uv((x+1)/3,1-y/4),uv((x+1)/3,1-(y+1)/4),uv(x/3,1-(y+1)/4))
                m.face(indices,coat(0xffffff,slot='Crown'),smooth=True,uv=coords,
                       weights=(y*.099,y*.099,(y+1)*.099,(y+1)*.099))

if __name__=='__main__':
    recipes={n:(partial(recipe,name=n),4) for n in TREES}
    export_variants('Trees',recipes,sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ())
