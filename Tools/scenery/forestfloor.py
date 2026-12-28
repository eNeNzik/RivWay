"""Small-scale forest floor, tree remains and accumulations of debris."""
from math import sin,cos,pi,sqrt
from random import Random
from kit import V,X,Y,Z,TAU,unit,coat,shade
from trees import axis,ANGLE,ring_tube
from quarry import mineral,ellipsoid,counts,GRANITE,SLATE,MOSS,WET
from undergrowth import blade,herb,seed


def chips(m,name):
    r=Random(412+sum(map(ord,name))*619)
    moss=name=='MossPatch'
    cairn=name=='Cairn'
    talus=name=='Talus'
    gravel=name=='Gravel'
    palette=(0x696258,0x7b7268,0x7e7971,0x9a9389,0x6d655a)
    if cairn:
        elevation=-.026
        for j in range(8):
            a=.352*(1.-.101*j)
            h=.101*(1.-.097*j)
            phase=.735+j*ANGLE
            c=axis(phase)*a*.116+Z*(elevation+h*.839)
            colour=mineral(r.choice(palette),SLATE,r.uniform(.862,1.216))
            ellipsoid(m,c,(a,a*.738,h),colour,j*37+11,counts(m,15,7,4,2),2.91,phase,
                      r.uniform(-.038,.069),r.uniform(-.054,.049),.851,rounding=.166)
            elevation+=1.538*h
    for j in range(119 if not moss else 31):
        t=(j+.618)/119
        a=ANGLE*j+r.uniform(-.18,.197)
        f=r.uniform(.311,.957)
        size=(.793-.683*sqrt(t))*r.uniform(.079,.281)
        if talus:
            size*=2.16
            reach=1.14*f
        elif cairn:
            size*=.38
            reach=.29+.39*f
        elif gravel:
            size*=.53
            reach=.876*f
        elif moss:
            size*=1.271
            reach=.817*f
        else:
            reach=.914*f
        d=axis(a)
        if moss: h=size*r.uniform(.353,.732)
        elif talus: h=size*r.uniform(.352,.951)
        elif gravel: h=size*r.uniform(.318,.761)
        else: h=size*r.uniform(.329,.486)
        width=size*r.uniform(.473,1.091)
        orientation=r.random()*TAU
        p=d*reach+Z*.089*h
        material=mineral(r.choice(palette),SLATE if talus else WET if name=='Shingle' else GRANITE,
                         r.uniform(.785,1.271),r.uniform(.772,1.))
        if moss:
            material=mineral(r.choice((0x536533,0x80773b,0x798033,0x64733a)),MOSS,r.uniform(.826,1.128))
        if j>counts(m,118,53,18): continue
        n=counts(m,7,4,2) if j<17 else counts(m,4,2,1)
        ellipsoid(m,p,(size,width,h),material,j*29+771,n,4.71 if talus else 2.374,orientation,
                  tilt=sin(a)*.153,rough=1.369 if talus else .597,rounding=.128)
        if moss and not m.lod:
            # Short stalks and sporophyte heads follow the domed mat.
            for k in range(29):
                u=axis(k*ANGLE)
                rise=.48+.365*sin(k*2.127)
                q=p+u*min(size,width)*r.uniform(.03,.469)+Z*h*.796
                tip=q+Z*rise*.077+u*.007
                stalk=herb(0x667230)
                m.poly((q,q+X*.003,tip),stalk)
                seed(m,tip-Z*.004,tip+Z*.009+u*.007,.0026,herb(0x949351),.038,4)


def bracket(m,p,a,size,index):
    # Shelf fungus has a broad attachment under the bark and a cream,
    # scalloped leading edge, with rings of darker mature growth.
    bands=counts(m,17,9,5)
    arc=counts(m,26,12,7)
    tip=axis(a)
    out=Z.cross(tip)
    d=V(p)
    rings=[]
    shades=[]
    phase=index*2.329
    for j in range(bands+1):
        t=j/bands
        y=.019+.987*t
        points=[]
        for k in range(arc+1):
            f=(k/arc-.5)*pi*1.377
            wave=1.+.051*sin(f*5.17+phase)+.034*sin(f*11.42-phase)
            u=(.752*cos(f)+.262)*y
            v=sin(f)*1.218*y
            z=.096+(.312-.43*t)*(.467+.517*cos(f*.734))+.071*sin(f*3.6+phase)*t
            points.append(d+size*((tip*u+out*v)*wave+Z*z))
        rings.append(m.points(points))
        shades.append(shade(coat(0x984a28),.862+.132*sin(t*23.+phase)+.12*t))
    for j in range(bands):
        finish=coat(0xe6ba85) if j==bands-1 else shades[j]
        for k in range(arc):
            m.face((rings[j][k],rings[j+1][k],rings[j+1][k+1],rings[j][k+1]),finish,Z,True)
    bottom=coat(0xb68a57)
    belly=m.points([d-Z*size*.247+tip*size*.159])[0]
    for k in range(arc):
        m.face((belly,rings[-1][k+1],rings[-1][k]),bottom,-Z,True)
    for k in (0,arc):
        for j in range(bands):
            m.face((belly,rings[j][k],rings[j+1][k]),bottom,out*(1 if k else -1))
    for k in range(arc):
        m.face((belly,rings[0][k],rings[0][k+1]),bottom,-tip)


def bracket_group(m):
    r=Random(49924)
    for i in range(17):
        h=.573+i*.081+r.uniform(-.062,.053)
        a=i*.727+.317*sin(i*1.971)
        size=r.uniform(.096,.204)
        if i%2==1 and m.lod==2: continue
        bracket(m,axis(a)*(.361-.019*h)+Z*h,a,size,i)


def crosscut(m,c,d,radius,shade0,count,rand,broken=False):
    # Saw lines, sapwood and dark checks on the end grain of a bole.
    up=unit(d)
    x=unit(up.cross(X if abs(up.x)<.79 else Y))
    y=up.cross(x)
    bark=shade(shade0,.752)
    sap=coat(0xcd9d66,.78,slot='Bark',tile=1.3)
    heart=coat(0x906442,.874,slot='Bark',tile=1.8)
    radial=[x*cos(i*TAU/count)+y*sin(i*TAU/count) for i in range(count)]
    heights=[rand.uniform(-.021,.019) for i in range(count)]
    def rim(k,s):
        phase=k*TAU/count
        return 1.+.044*sin(phase*4+.33*s)+.073*sin(phase*7-.371)*s
    def point(k,t):
        return (c+up*(.0037+radius*(.017+.034*t+.039*sin(t*7)+t*heights[k]))+
                radius*(t*rim(k,t)*radial[k]+x*.077*(1.-t)))
    prev=[]
    bands=counts(m,23,11,4)
    core=m.points([point(0,0.)])[0]
    for i in range(bands):
        t=(i+1)/bands
        row=m.points([point(k,t) for k in range(count)])
        col=shade(heart,.71+.426*t+.127*sin(i*3.429))
        if t>.706: col=shade(sap,.929+.127*sin(i*2.617))
        if t>.893: col=bark
        for k in range(count):
            j=(k+1)%count
            if prev:
                m.face((prev[k],row[k],row[j],prev[j]),col,up)
            else:
                m.face((core,row[k],row[j]),col,up)
        prev=row
    if m.lod>1: return
    for j in range(counts(m,13,6)):
        k=rand.randrange(count)
        d=radial[k]
        w=unit(up.cross(d))
        a=point(k,rand.uniform(.193,.656))+up*radius*.085
        b=point((k+1)%count,.726)+up*radius*.061
        tip=point(k,.941)+up*radius*.071
        line=coat(0x422c22,.871,slot='Bark')
        m.poly((a,b-w*radius*.019,tip,b+w*radius*.019),line,up)
        if broken or j%4==0:
            start=c+d*radius*.815-up*radius*.156
            pointy=point(k,.865)+up*radius*rand.uniform(.157,.913 if broken else .311)
            side=w*radius*rand.uniform(.04,.161)
            ring_tube(m,[start,start.lerp(pointy,.71),pointy],[side.length,side.length*.513,
                      .0029],shade(sap,rand.uniform(.66,1.011)),6,.649)


def dead_tree(m,name):
    wood=coat(0x786757 if name=='Driftwood' else 0x554334,.867,slot='Bark')
    weather=coat(0x958270,.841,slot='Bark')
    r=Random(78293)
    if name in ('Stump','Snag'):
        snag=name=='Snag'
        height=6.081 if snag else .748
        n=counts(m,41,19,9)
        rings=counts(m,20,11,5)
        def crown(t):
            f=max(.0,t-.241)
            return Z*(height*t)+X*(f*.118+.03*sin(t*14.)*f)+Y*.157*f*f
        def radius(t):
            return .411+.187*max(0.,1.-t*(10.2 if snag else 2.742))**2-.156*t
        path=[crown(-.057)-Z*.311]+[crown(k/rings) for k in range(rings+1)]
        sizes=[.723]+[radius(k/rings) for k in range(rings+1)]
        def trunk(i,j):
            return shade(wood,.721+.392*i/rings+.084*sin(j*1.219))
        ring_tube(m,path,sizes,trunk,n,1.089,True)
        crosscut(m,path[-1],unit(path[-1]-path[-2]),sizes[-1]*1.079,wood,n,r,snag)
        for i in range(11):
            a=i*ANGLE+r.uniform(-.283,.264)
            d=axis(a)
            side=axis(a+pi*.5)
            length=r.uniform(.679,1.394)
            start=d*.319+Z*r.uniform(.229,.39)
            mid=d*.666*length+Z*.138
            end=d*length+side*.193-Z*.113
            branch=[start,start.lerp(mid,.423)+side*.067,mid,mid.lerp(end,.66),end]
            ring_tube(m,branch,[.177,.168,.129,.079,.032],shade(wood,r.uniform(.729,1.057)),
                      counts(m,11,7,4),1.316)
            if i%3==0 and m.lod<2:
                ring_tube(m,[mid,end-side*.407+Z*.136,end-side*.719],[.084,.053,.026],
                          wood,counts(m,8,5),1.218)
        if snag:
            for j in range(19):
                t=.251+j*.0367
                a=j*ANGLE
                p=crown(t)
                d=axis(a)
                side=Z.cross(d)
                span=r.uniform(.43,2.146)*(1.-.227*t)
                elbow=p+d*span*.637+Z*r.uniform(-.079,.492)
                tip=p+d*span+side*r.uniform(-.341,.327)+Z*r.uniform(.313,1.334)
                tone=shade(wood,r.uniform(.893,1.136))
                ring_tube(m,[p,elbow,elbow.lerp(tip,.395)+side*.138,tip],
                          [.119,.076,.041,.016],tone,counts(m,9,6,4),1.254)
                if m.lod<2:
                    for k in range(2):
                        half=elbow.lerp(tip,.433*k)
                        fork=half+d*r.uniform(.097,.517)+side*(k-.5)*.877+Z*r.uniform(-.18,.411)
                        ring_tube(m,[half,half.lerp(fork,.791)-Z*.113,fork],
                                  [.033,.018,.009],tone,counts(m,7,4),1.1)
        return
    pile=name=='BranchPile'
    drift=name=='Driftwood'
    for j in range(19 if pile else 1):
        r=Random(7245+j*106)
        radius=r.uniform(.012,.043) if pile else .171 if drift else .321
        length=r.uniform(.51,1.519) if pile else 2.396 if drift else 4.883
        p=Z*radius*.837
        if pile: p+=Y*r.uniform(-.421,.368)+X*r.uniform(-.176,.19)+Z*(.011+.079*j/19)
        d=axis(r.uniform(-.47,.386) if pile else .094)
        normal=unit(d.cross(Z))
        n=counts(m,8,6,4) if pile else counts(m,37,18,8)
        def line(t):
            h=(.084 if drift else .039)*sin(4.6*t)*length
            return p+d*length*(t-.5)+normal*h+Z*(radius*.27*sin(3.71*t))
        slices=counts(m,5,4,3) if pile else counts(m,19,10,4)
        path=[line(i/slices) for i in range(slices+1)]
        sizes=[radius*(1.-i/slices*.286) for i in range(slices+1)]
        skin=weather if drift else shade(wood,r.uniform(.894,1.136))
        ring_tube(m,path,sizes,skin,n,1.08)
        if not pile:
            for k,s in ((0,1),(-1,-2)):
                crosscut(m,path[k],unit(path[k]-path[s]),sizes[k]*1.068,skin,n,r,drift)
        for i in range(3 if pile else 9):
            t=.093+i*(.253 if pile else .099)
            base=line(t)
            right=normal*(1 if i%2==0 else -1)
            direction=unit(right+Z*r.uniform(.159,1.729)+d*r.uniform(-.871,.473))
            size=radius*r.uniform(1.174,2.568)
            elbow=base+direction*size*.759
            tip=base+direction*size+d*radius*.42
            ring_tube(m,[base,elbow,tip],[radius*.376,radius*.232,radius*.139],
                      shade(skin,r.uniform(.807,1.109)),counts(m,11,7,4),1.24)
            if not pile and not m.lod:
                ring_tube(m,[elbow,elbow+Z*.109,elbow+Z*.176+right*.124],
                          [.035,.021,.009],skin,6,.937)


def duff(m,name):
    pine=name=='Pinecones'
    needles=name=='Needles'
    for j in range(counts(m,14,11,8) if pine else counts(m,147,69,26)):
        r=Random(j*592+8614)
        a=r.uniform(.0,TAU)
        d=axis(a)
        normal=Z.cross(d)
        p=axis(j*ANGLE)*r.uniform(.041,.724)+Z*r.uniform(.006,.022)
        if pine:
            length=r.uniform(.079,.173)
            radius=length*r.uniform(.197,.269)
            p.z=radius*1.26
            p-=d*length*.5
            finish=coat(0x734524,.78,slot='Bark',tile=.217)
            ring_tube(m,[p+d*length*t for t in (-.061,.143,.583,.951,1.041)],
                      [radius*z for z in (.121,.713,.823,.41,.171)],finish,counts(m,12,8,6),.488)
            if m.lod==2: continue
            num=counts(m,67,24)
            for k in range(num):
                t=(k+.5)/num
                direction=Z*cos(k*ANGLE)+normal*sin(k*ANGLE)
                shoulder=unit(d.cross(direction))
                shaft=p+d*length*t
                ring=radius*(.521+.462*sin((t+.157)*2.79))
                base=shaft+direction*ring*.553
                end=base+d*length*.076+direction*ring*.87
                lit=shade(finish,r.uniform(.896,1.216))
                w=shoulder*ring*(.284 if not m.lod else .466)
                back=end+d*length*.037-direction*ring*.138
                m.poly((base-w*.579,end-w,back,end+w,base+w*.579),lit,direction)
                if not m.lod:
                    knot=end+direction*ring*.069-d*.003
                    m.poly((end-w,back,end+w,knot),shade(lit,1.216),direction)
                    m.poly((end-w,knot,end+w,base),shade(lit,.773),-d)
            continue
        pigment=herb(r.choice((0xa46f28,0x73441e,0x7a6026,0x704128,0x85491f,0xc9842b)))
        length=r.uniform(.047,.157)
        if needles:
            for k in range(4 if not m.lod else 2):
                u=axis(a+.162*k)
                reach=length*r.uniform(.641,1.194)
                mid=p+u*reach*.562+Z*.013
                target=p+u*reach+Z*.002
                w=Z.cross(u)*.00167
                m.poly((p-w,p+w,mid+w,mid-w),pigment,Z)
                m.poly((mid-w,mid+w,target),shade(pigment,.823),Z)
                if not m.lod:
                    m.poly((p,mid-w,mid+Z*.002),shade(pigment,1.182),Z)
            continue
        tip=p+d*length+Z*r.uniform(-.008,.037)
        width=length*r.uniform(.144,.381)
        bow=Z*r.uniform(-.003,.024)+normal*length*r.uniform(-.094,.096)
        blade(m,p,tip,width,normal,pigment,bow,Z,.037,.0,-.293,r.uniform(-.937,.857),
              'leaf',counts(m,6,4,2))
        if m.lod: continue
        # Exposed petioles and a curled, darkened central vein.
        wood=shade(pigment,.741)
        petiole=p-d*length*.254-Z*.003
        crest=p.lerp(tip,.5)+bow+Z*.002
        m.poly((petiole-normal*.0019,petiole+normal*.0019,crest+normal*.001,crest-normal*.001),wood,Z)
        m.poly((crest-normal*.001,crest+normal*.001,tip),wood,Z)
        for k in range(4):
            t=.261+k*.149
            at=p.lerp(tip,t)+bow*sin(t*pi)
            for sign in (-1,1):
                u=normal*sign
                end=at+u*width*(.5+.501*sin(t*pi))+d*length*.164-Z*width*.273
                m.poly((at,at+d*length*.19+u*width*.517,end,at+u*width*.376),pigment,Z)


def floor(m,name):
    if name in ('Shingle','Talus','Gravel','Cairn','MossPatch'):
        chips(m,name)
    elif name in ('Stump','Snag','Log','Driftwood','BranchPile'):
        dead_tree(m,name)
    elif name=='ShelfFungi':
        bracket_group(m)
    else:
        duff(m,name)
