"""Moulded shells and deck equipment shared by the four local boats.
Lengths are in metres from transom (-X) to stem (+X). Z=0 is the loaded
waterline. The deck and the splines that carry the rails are generated
from the same stations as the topsides.
"""
from math import pi,cos,sin,sqrt
from random import Random
from kit import X,Y,Z,V,TAU,civil,shade
from steelwork import steel,silver,iron,dark,zinc,paint,white,bolt
from wharf import (beacon_lamp,cleat,lifebuoy,hawser,fishbox,mint,marine,glass,
                   rubber,ceramic,railing,copper,plank,pine,larch,hemp,canvas,buoy,lacquer,signal)

teak=civil(2,0xb38f60,.683,tile=1.461)
varnish=civil(2,0xa26f42,.337,.127,tile=1.543)
sole=civil(0,0x354048,.683,.369,tile=2.124)
brass=civil(0,0xb1924b,.261,.674,tile=1.349)
antifoul=civil(3,0x802e24,.563,.223,tile=2.363)
cream=civil(3,0xd6d1b9,.451,.145,tile=2.194)
gelcoat=civil(3,0xf4eee3,.234,.138,tile=1.984)
sky=civil(3,0x266287,.332,.264,tile=2.291)
navy=civil(3,0x172f46,.377,.294,tile=2.746)
navlight=civil(0,0x36f497,.183,.173,1.371)
chain=civil(0,0x735340,.548,.51,tile=.864)
ocean=civil(3,0x214560,.434,.213,tile=2.121)
net=civil(2,0x59694d,.748,tile=1.469)
dacron=civil(3,0xf3edda,.717,.019,tile=2.528)
webbing=civil(2,0xe1dac2,.619,tile=2.017)

class Mould:
    def __init__(self,m,length,beam,freeboard,draft,paint,boot,deck,*,block=False,dinghy=False):
        self.length,self.beam=length,beam
        self.freeboard,self.draft=freeboard,draft
        self.block,self.open=block,dinghy
        self.rail=min(.071,.021*beam)
        self.n=(62 if block else 52,30,14)[m.lod]
        self.edges=[]
        self.finish=paint
        self.deck=deck
        self.finish_hull(m,paint,boot)
        if dinghy: self.bilge(m)
        else: self.cover(m)

    def point(self,u,k):
        """Surface at the rail. More stations at the forefoot reduce
        faceting where the side turns quickly into the bow."""
        f=max(0.,2*u-1)
        a=max(0.,1-2*u)
        if self.block:
            fore=max(0.,(u-.664)/.336)
            taper=1.-.993*fore**3.461
            rise=.319*fore**2.25
            stern=.164*a**6
        else:
            taper=1.-.986*u**4.842
            rise=.321*f**2.19
            stern=(.317 if self.open else .171)*a**2.5
        y=k*self.beam*.5*taper*(1.-stern)
        z=self.freeboard*(1.+rise+(.064 if self.block else .183)*a*a)
        return V(((u-.5)*self.length,y,z))

    def edge(self,x,k):
        return self.point(min(1.,max(0.,.5+x/self.length)),k)

    def at(self,x,k,h=0):
        a=self.edge(x,1.)
        return V((x,k*a.y,a.z+h))

    def frame(self,u,k):
        p=self.point(u,k)
        # A squared stern is cut away below its boot-topping. The forefoot
        # joins the keel aft of the swept stem. Heights below water follow
        # the draft, independent of the rise of the sheer.
        b=u**(9.149 if self.block else 6.377)
        a=(1.-u)**5.36
        d=self.draft*(1.-.126*a-.218*b)
        z=p.z
        x=self.length
        shape=[(-d,.113,.042),(-.914*d,.522,.044),(-.671*d,.761,.048),
               (-.312*d,.881,.051),(-.116*d,.916,.056),(0.,.932,.061),
               (.106*z,.949,.056),(.152*z,.953,.055),(.722*z,.985,.029),
               (.839*z,.995,.018),(.851*z,1.006,.016),(.931*z,1.007,.011),
               (.948*z,1.,.009),(z,1.,.0)]
        return [V((p.x+x*((.026*a*(1.-h/z))-(q*b)),p.y*w,h)) for h,w,q in shape]

    def finish_hull(self,m,paint,boot):
        n=self.n
        near=not m.lod
        for k in (-1,1):
            rows=[self.frame(i/n,k) for i in range(n+1)]
            tones=[antifoul]*5+[boot,gelcoat,paint,paint,zinc,rubber,zinc,gelcoat]
            if m.lod==2:
                rows=[[row[j] for j in (0,2,5,7,10,13)] for row in rows]
                tones=[antifoul,antifoul,boot,paint,cream]
            m.sheet(rows,lambda i,j:tones[j],Y*k,smooth=True)
            upper=[row[-1] for row in rows]
            self.edges.append(upper)
            for j,side in [(0,-1),(-1,1)]:
                for i in range(len(rows[j])-1):
                    a,b=rows[j][i:i+2]
                    m.poly([a,b,(b.x,0,b.z),(a.x,0,a.z)],tones[i],X*side)
            for i in range(n):
                a,b=rows[i][0],rows[i+1][0]
                m.poly([a,b,(b.x,0,b.z),(a.x,0,a.z)],antifoul,-Z)
            if m.lod>=2: continue
            m.tube(upper,self.rail,varnish if self.open else zinc,9 if near else 6)
            m.tube([row[11] for row in rows],self.rail*.612,iron,7)
            if near:
                m.tube([row[7] for row in rows],self.rail*.356,shade(boot,.814),6)
                for j in (4,9):
                    m.tube([row[j] for row in rows],self.rail*.216,shade(tones[j],.841),6)
                if not self.open:
                    for j in range(2,n-4,4):
                        a=rows[j][8]
                        with m.local(a,yaw=(upper[j+1]-upper[j-1]).to_2d().angle_signed(V((1,0)))):
                            m.box((0,0,0),(self.rail*4.94,self.rail*1.256,self.rail*1.39),steel,.012)
                            m.box((0,k*self.rail*.527,-.003),(self.rail*3.76,self.rail*.646,self.rail*.823),dark,.011)
        for j in (-1,0):
            a,b=[g[j] for g in self.edges]
            m.beam(a,b,self.rail*2,self.rail*1.9,plank if self.open else steel)

    def bilge(self,m):
        # Recessed cockpit between transom and foredeck, with lapstrake
        # planking and steam-bent transverse timbers.
        n=self.n
        for k in (-1,1):
            rows=[]
            for i in range(n+1):
                p=self.point(i/n,k)
                q=p-Y*(p.y*.102)
                w=.116+.019*cos(i*pi*2/n)
                row=[p,q,q-Y*(.024*p.y)-Z*.048,V((p.x,.757*p.y,w+.104)),
                     V((p.x,.603*p.y,w)),V((p.x,0,w))]
                rows.append(row)
            m.sheet(rows,lambda i,j:(varnish,larch,plank,pine,self.deck)[j],lambda i,j:Z if j in (0,4) else -Y*k+Z,False)
            if m.lod>=2: continue
            for i in range(2,n-1,4 if not m.lod else 3):
                m.tube(rows[i][1:],.032,varnish,6)
            for y in (.13,.27,.41,.56):
                m.tube([V((p[4].x,p[1].y*y,p[4].z+.017)) for p in rows],.011,larch,6)
            if not m.lod:
                for h in (.314,.54,.716):
                    m.tube([row[7].lerp(row[9],h) for row in (self.frame(j/n,k) for j in range(n+1))],
                           .012,cream,6)
        m.box((-self.length*.492,0,.317),(.079,1.037,.491),plank,.026)
        row=self.n-6 if not m.lod else self.n-(4 if m.lod==1 else 2)
        for j in range(row,self.n):
            m.poly([self.edges[0][j],self.edges[1][j],self.edges[1][j+1],self.edges[0][j+1]],varnish,Z)

    def cover(self,m):
        # Crown the deck and follow the sheer with continuous outer seams.
        rows=[]
        for i in range(self.n+1):
            a,b=self.edges[0][i],self.edges[1][i]
            rows.append([a,a.lerp(b,.031),a.lerp(b,.5)+Z*self.rail*.36,a.lerp(b,.969),b])
        m.sheet(rows,lambda i,j:self.deck if j in (1,2) else shade(self.deck,.841),Z,False)
        if not m.lod:
            for k in (-1,1):
                for j in (.061,.18,.33,.461,.625,.77,.912):
                    seam=[self.point(i/self.n,k*j)+Z*(self.rail*(.364-.335*j)) for i in range(self.n+1)]
                    m.tube(seam,self.rail*.123,shade(self.deck,.561),5)
                for j in range(3):
                    pos=self.at(self.length*(-.43+.371*j),.877*k)
                    cleat(m,pos,self.rail*14.,painted=silver)

    def lifelines(self,m,height,post):
        if m.lod>=2: return
        for curve in self.edges:
            stride=(2 if self.block else 4) if not m.lod else (2 if self.block else 3)
            for i in range(0,self.n,stride):
                p=curve[i]
                m.cylinder(p+Z*(height*.5),post,height,zinc,7)
                if not m.lod:
                    m.cylinder(p+Z*height*.054,post*1.64,height*.108,steel,8)
            m.tube([p+Z*height for p in curve],post,steel,7)
            if not m.lod:
                m.tube([p+Z*height*.52 for p in curve],post*.57,zinc,5)
        a,b=(curve[0] for curve in self.edges)
        m.beam(a+Z*height,b+Z*height,post*1.9,post*1.67,zinc)
        m.cylinder(self.edges[0][-1]+Z*height*.5,post*1.332,height,zinc,7)

def prop(m,p,r):
    """Hub with three twisted blade surfaces and return faces."""
    with m.local(p,scale=(r,)*3):
        m.lathe((0,0,0),X,[(-.464,.09),(-.314,.216),(.3,.21),(.549,.141)],brass,14,True)
        for i in range(3):
            with m.local(roll=i*TAU/3.):
                rows=[]
                for j in range(7):
                    f=j/6
                    w=.061+.156*sqrt(sin(f*pi))
                    twist=.103+.4*f
                    row=[]
                    for h,k in ((w,.039),(w,-.026),(-w,-.031),(-w,.036)):
                        row.append((h*cos(twist)+k*sin(twist),.144+f*.858,.162*f+h*sin(twist)-k*cos(twist)))
                    rows.append(row)
                m.sheet(rows,brass,smooth=True,ring=True,cap=True)

def skiff(m):
    boat=Mould(m,4.75,1.72,.447,.269,gelcoat,marine,teak,dinghy=True)
    for j,x in enumerate((-1.714,-.524,.726)):
        q=boat.edge(x,1)
        z=q.z-.109
        m.box((x,0,z),(.317,1.682*q.y,.059),varnish,.014)
        for k in (-1,1):
            m.box((x,k*q.y*.714,z-.068),(.289,.097,.126),larch,.012)
            if not m.lod:
                for a in (-.09,.09):
                    bolt(m,(x+a,k*q.y*.729,z+.026),Z,.011,brass)
    # Two sculls ashore, leathered at the locks.
    for k in (-1,1):
        m.cylinder((-.405,k*.83,.509),.027,.147,copper,10)
        m.torus((-.405,k*.83,.618),X,.064,.014,copper,14,6)
        if m.lod<2:
            with m.local((-.192,k*.414,.422),yaw=-k*.116,pitch=-.025):
                m.cylinder((.23,0,0),.026,1.828,pine,10,X)
                m.cylinder((.373,0,0),.031,.287,plank,10,X)
                m.cylinder((1.009,0,0),.029,.188,rubber,10,X)
                m.lathe((-.643,0,0),-X,[(0,.023),(.119,.072),(.572,.106),(.602,.094)],teak,
                        14,True,.223,radial=Y)
    # Water-cooled outboard, tiller grip, mounting cheeks and fuel line.
    with m.local((-2.436,0,.45)):
        m.box((-.093,0,.108),(.329,.347,.379),navy,.089)
        m.box((-.094,0,.151),(.337,.351,.039),cream,.016)
        m.box((-.068,0,-.273),(.18,.184,.512),iron,.052)
        m.box((-.094,0,-.471),(.342,.216,.044),steel,.012)
        m.lathe((-.059,0,-.595),X,[(-.169,.079),(.074,.078),(.214,.023)],iron,12,True)
        m.box((-.077,0,-.595),(.213,.073,.421),iron,.026)
        if m.lod<2:
            prop(m,(-.274,0,-.593),.134)
            m.tube([(-.043,-.129,.006),(.073,-.199,.081),(.391,-.294,.166)],.027,rubber,9)
            for s in (-1,1):
                m.box((.053,.147*s,.004),(.241,.081,.207),steel,.021)
                bolt(m,(.052,.193*s,.019),Y*s,.027,brass)
        if not m.lod:
            m.tube([(0,.082,.017),(.201,.263,.178),(.34,.362,.119),(.364,.379,-.164),
                    (.604,.272,-.213),(.623,.104,-.269)],.016,rubber,7)
            m.box((.419,.259,-.236),(.273,.293,.187),lacquer,.043)
    if m.lod<2:
        with m.local((.073,-.037,.145),scale=(.511,)*3):
            hawser(m,(0,0,0),.314,5)
        cleat(m,(2.091,0,.516),.414)
        m.box((1.239,0,.261),(.319,.381,.221),mint,.026)
        m.box((1.239,0,.371),(.351,.389,.041),cream,.013)
        m.torus((1.24,-.006,.39),Y,.089,.012,zinc,14,6)

def sail(m,head,tack,clew,amount,jib=False):
    """Broadseam shape, separate luff binding, batten pockets, sun strip,
    clew plates and reinforcement tapes. Fabric curves downwind to +Y."""
    n=(28,14,6)[m.lod]
    def cloth(u,v):
        p=tack.lerp(clew,u).lerp(head,v)
        full=sin(pi*u)*(1.126-.252*u)
        p.y+=amount*full*(1.-v)**1.23*(1.+.387*sin(pi*v))
        p.z-=sin(pi*u)*.137*(1.-v)
        p.x+=(-.245 if not jib else .113)*u*sin(pi*v)
        return p
    def colour(i,j):
        if not j or not i: return sky
        if j==n-1: return marine
        if .626<=i/n<.706: return lacquer
        if i%5==0: return canvas
        return dacron
    for side in (-1,1):
        clothside=Y*(side*.008)
        grid=[[cloth(i/n,j/n)+clothside for i in range(n+1)] for j in range(n)]
        ids=m.sheet(grid,colour,Y*side,True)
        top=m.points([head+clothside])[0]
        for i in range(n):
            m.face((ids[-1][i],ids[-1][i+1],top),dacron,Y*side,True)
    if m.lod>=2: return
    m.tube([cloth(1.,j/n) for j in range(n+1)],.024,marine,6)
    m.tube([cloth(i/n,0.) for i in range(n+1)],.029,navy,7)
    m.tube([head,tack],.032,cream,6)
    if m.lod: return
    for i in range(1,10):
        h=i/10.
        for k in (-1,1):
            seam=[cloth(j/n,h)+Y*(.011*k) for j in range(n+1)]
            m.tube(seam,.009,webbing if i%3 else copper,5)
    for i in (2,4,6,8):
        seam=[cloth(j/n,i/10) for j in range(n//2,n+1)]
        m.tube(seam,.031,cream,6)
    for c in (head,tack,clew):
        m.torus(c,Y,.057,.019,brass,14,6)
    for i in range(1,9):
        p=cloth(i/10,.177)
        m.tube([p,p+V((-.057,.117,-.087)),p+V((-.244,.136,-.183))],.011,lacquer,5)

def winch(m,p,s=1.):
    with m.local(p,scale=(s,)*3):
        m.lathe((0,0,0),Z,[(0.,.144),(.043,.152),(.078,.121),(.106,.093),(.202,.093),
                (.238,.117),(.272,.12),(.287,.066)],zinc,19 if not m.lod else 9,True)
        if not m.lod:
            for i in range(5): m.torus((0,0,.111+.022*i),Z,.097,.013,hemp,18,6)
            m.cylinder((0,0,.296),.071,.026,iron,10)
            m.cylinder((0,0,.313),.029,.023,copper,7)

def wheel(m,p,r,mat=varnish):
    with m.local(p,scale=(r,)*3):
        m.cylinder((0,0,0),.207,.249,brass,12,X)
        m.cylinder((.124,0,0),.144,.137,zinc,12,X)
        m.torus((0,0,0),X,1.,.052,mat,32,8)
        for i in range(7):
            a=i*TAU/7.
            m.beam((0,0,0),(0,cos(a),sin(a)),.043,.052,silver)

def hatch(m,p,w,h):
    with m.local(p):
        m.box((0,0,.038),(w,h,.084),zinc,.026)
        m.box((0,0,.086),(w-.13,h-.121,.041),glass,.019)
        if not m.lod:
            for s in (-1,1):
                m.cylinder((.5*w-.076,.321*h*s,.132),.022,.156,silver,8,Y)
                m.box((-.5*w+.079,s*.296*h,.126),(.101,.027,.041),rubber,.012)
                bolt(m,(-w*.5+.038,.41*h*s,.088),Z,.016,zinc)

def sloop(m):
    boat=Mould(m,12.41,3.886,.972,1.111,navy,lacquer,teak)
    boat.lifelines(m,.671,.019)
    n=(26,14,8)[m.lod]
    # Coaming and coachroof follow a second, tapered mould. An inclined
    # band of glazing is split into six lights on each side.
    for k in (-1,1):
        rows=[]
        for i in range(n+1):
            t=i/n
            x=-3.153+6.491*t
            w=k*(1.315-.14*(1-t)**5-.537*t**4)
            z=.954+.056*(1-t)
            rows.append([(x,w,z-.038),(x,.99*w,z+.291),(x-.142*t,.972*w,z+.349),
                         (x-.407*t,.837*w,z+.612),(x-.434*t,.861*w,z+.641),
                         (x-.447*t,.841*w,z+.714),(x-.447*t,0,z+.783)])
        def finish(i,j):
            if j!=2: return (gelcoat,cream,gelcoat,cream,gelcoat,gelcoat)[j]
            return gelcoat if i==0 or i>n-3 else glass
        m.sheet(rows,finish,lambda i,j:Z if j==5 else k*Y+Z,True)
        for i,h in ((0,-1),(-1,1)):
            for j in range(5):
                a,b=rows[i][j:j+2]
                m.poly([a,b,(b[0],0,b[2]),(a[0],0,a[2])],cream,h*X)
            m.poly([rows[i][5],rows[i][6],(rows[i][5][0],0,rows[i][5][2])],gelcoat,h*X)
        m.box((-4.488,.913*k,1.214),(2.267,.491,.347),cream,.103)
        m.box((-4.481,.891*k,1.398),(2.257,.479,.123),canvas,.041)
        if m.lod<2:
            for i in range(2,n-1,5 if not m.lod else 3):
                a,b=(V(p) for p in rows[i][2:4])
                m.beam(a,b,.043,.034,zinc)
            m.tube([V(row[4]) for row in rows],.022,steel,6)
            # Shrouds terminate at deck plates. Two diamond spreaders.
            for h,r in ((7.316,1.312),(11.451,.802)):
                m.tube([(.45,0,h),(.302,k*r,h+.131)],.047,zinc,8)
            base=boat.at(.079,.957*k)
            m.tube([base,(.302,k*1.312,7.447),(.302,k*.802,11.582),(.451,0,15.039)],.013,steel,6)
            m.tube([boat.at(-.621,k*.913),(.3,k*1.312,7.439),(.457,0,11.301)],.014,steel,6)
            m.tube([(.45,0,15.037),(-6.117,k*.863,1.189)],.016,zinc,6)
            m.box((-.437,k*1.63,1.039),(.617,.152,.073),steel,.023)
            winch(m,(-3.621,1.347*k,1.193))
            m.box((-3.693,1.351*k,1.128),(.62,.48,.214),gelcoat,.041)
            if not m.lod:
                for i in range(3):
                    x=-1.246+i*.821
                    y=boat.edge(x,k).y
                    m.tube([(x,y*.991,1.611),(x,y,1.229),(x,y*1.017,1.141)],.014,hemp,6)
                    m.lathe((x,y*1.032,.837),Z,[(-.323,.045),(-.27,.123),(.251,.132),(.314,.054)],cream,14,True)
                    for z in (.559,1.056):
                        m.torus((x,y*1.032,z),Z,.118,.016,sky,14,5)
                for j in range(2):
                    y=k*(.471+j*.223)
                    m.tube([(.452,.081*k,2.883),(.469,y,1.764),(-2.59,y,1.783),
                            (-2.968,y,1.717),(-3.563,1.338*k,1.384)],.013,hemp if j else marine,6)
                p=boat.at(4.911,.87*k,.557)
                m.box(p,(.267,.094,.091),navlight if k>0 else signal,.032)
    m.lathe((.451,0,1.637),Z,[(0,.119),(.209,.098),(9.992,.079),(13.628,.069)],zinc,15,True)
    m.cylinder((-1.942,0,2.819),.089,4.867,marine,14,X)
    a,b,c=V((.421,0,15.117)),V((.42,0,2.893)),V((-4.424,0,2.884))
    sail(m,a,b,c,1.083)
    sail(m,V((.62,.066,13.776)),V((5.78,.06,1.913)),V((1.359,.066,2.73)),.857,True)
    if m.lod==2: return
    m.tube([a,(6.12,0,1.4)],.019,zinc,6)
    m.tube([c,(-4.24,0,1.147)],.024,hemp,6)
    m.tube([(.427,0,1.882),(-1.626,0,2.808)],.038,steel,7)
    m.box((-3.158,0,1.462),(.097,.936,.63),varnish,.046)
    m.box((-3.228,0,1.462),(.072,.741,.521),glass,.017)
    m.box((-3.292,0,1.481),(.037,.727,.043),teak)
    for j in range(3): m.box((-3.229-.114*j,0,1.513-.153*j),(.163,.613,.051),varnish,.009)
    hatch(m,(-1.64,0,1.743),.92,.71)
    hatch(m,(1.581,0,1.718),.801,.769)
    hatch(m,(3.941,0,.994),.794,.717)
    for k in (-1,1):
        x=-5.451
        y=k*.737
        m.cylinder((x,y,1.398),.123,.704,cream,14)
        m.box((x,y,1.679),(.24,.347,.247),steel,.043)
        wheel(m,(x-.147,y,1.632),.424,iron)
        m.cylinder((x,y,1.836),.091,.093,navy,12)
        m.ellipse((x,y,1.89),(.071,.071,.067),glass,12,5)
        m.tube([(-6.149,y,1.213),(-6.31,y,1.687),(-6.32,.447*k,1.747)],.022,zinc,6)
    lifebuoy(m,(-6.26,-.772,1.695),-pi*.5,.229)
    m.box((-6.278,0,.779),(.534,1.969,.147),gelcoat,.043)
    if not m.lod:
        for k in (-1,1):
            m.tube([(-6.408,k*.277,-.172),(-6.404,k*.277,.857),(-6.316,k*.277,1.244),
                    (-6.184,k*.277,1.282)],.019,silver,7)
        for j in range(4):
            m.cylinder((-6.407,0,-.077+j*.219),.021,.574,silver,8,Y)
        for j in range(9):
            a=2.887+j*1.326
            m.cylinder((.45,0,a),.113,.078,steel,12)
        for x in (-2.357,-.6,5.561):
            a=boat.at(x,-.897,.057)
            m.tube([a,boat.at(x,.899,.047)],.021,zinc,7)
        # Boot-stripe fasteners, keel ballast and stern steering blade.
        m.box((-.311,0,-1.031),(1.451,.214,.412),antifoul,.079)
        m.ellipse((-.577,0,-1.249),(1.161,.187,.157),iron,17,8)
        m.box((-5.587,0,-.698),(.481,.147,1.087),navy,.051,pitch=.121)
    beacon_lamp(m,(.451,0,15.241))

def drum(m,p,scale=1.,cargo=hemp):
    # The trawl winches stand on bolted A-frames. The central net is
    # wound on a continuous helix to avoid overlapping toroids.
    with m.local(p,scale=(scale,)*3):
        n=(28,14,9)[m.lod]
        m.cylinder((0,0,.742),.492,1.793,chain,n,Y)
        for k in (-1,1):
            x=.881*k
            m.cylinder((0,x,.747),.652,.107,steel,n,Y,.026)
            m.cylinder((0,x*1.196,.747),.227,.403,sole,n,Y,.027)
            m.cylinder((0,x*1.361,.747),.116,.19,brass,n,Y,.017)
            m.box((0,x*1.16,.028),(1.169,.263,.256),iron,.023)
            for s in (-1,1):
                m.beam((s*.473,x*1.172,0.),(0.,x*1.172,.766),.111,.16,paint,.024)
            if not m.lod:
                for j in range(12):
                    a=j*TAU/12.
                    bolt(m,(.573*cos(a),x*1.059,.747+.573*sin(a)),Y*k,.024,silver)
                m.torus((0,x*1.049,.747),Y,.398,.021,iron,n,6)
        if m.lod: return
        coils=[]
        for j in range(17*n+1):
            y=-.793+1.586*j/(17.*n)
            h=TAU*j/n
            r=.513+.011*sin(.617*j)
            coils.append((r*cos(h),y,.747+r*sin(h)))
        m.tube(coils,.051,cargo,6)

def radome(m,p,r=.482):
    with m.local(p,scale=(r,)*3):
        m.lathe((0,0,0),Z,[(0,.37),(.182,.441),(.374,.917),(.51,1.),(1.251,.938),
                (1.429,.716),(1.534,.461),(1.552,.053)],gelcoat,22 if not m.lod else 11,True)
        if m.lod<2:
            m.cylinder((0,0,.598),.998,.071,marine,18)
            m.torus((0,0,.387),Z,.928,.041,zinc,18,6)

def trawler(m):
    boat=Mould(m,17.464,5.246,1.339,1.246,sky,antifoul,plank)
    boat.lifelines(m,.713,.036)
    near=not m.lod
    mid=m.lod<2
    # Chart room, cabin sole, outward inclined weather screens.
    m.box((1.852,0,2.074),(4.667,3.713,1.531),cream,.107)
    m.box((1.784,0,2.851),(4.984,3.949,.178),ocean,.036)
    m.box((1.684,0,3.122),(4.054,3.348,.513),gelcoat,.053)
    m.box((1.684,0,3.612),(3.969,3.316,1.012),dark,.047)
    m.box((1.674,0,4.133),(4.624,4.076,.193),gelcoat,.053)
    m.box((1.674,0,4.276),(4.669,4.129,.116),marine,.029)
    for k in (-1,1):
        with m.local((1.657,k*1.731,3.61),roll=-k*.129):
            m.box((0,0,0),(4.171,.149,1.032),cream,.029)
            for j in range(4):
                x=-1.503+j*1.013
                m.box((x,k*.064,.023),(.928,.092,.851),glass,.037)
                if near:
                    m.box((x,k*.121,.416),(.933,.049,.043),zinc)
                    m.box((x,k*.135,-.361),(.923,.043,.041),steel)
        with m.local((1.664+2.066*k,0,3.56),pitch=k*.166):
            m.box((0,0,0),(.144,3.632,.99),cream,.029)
            for j in range(4):
                y=-1.32+.884*j
                m.box((.066*k,y,.024),(.101,.768,.89),glass,.021)
                if near:
                    m.beam((k*.16,y-.193,.392),(k*.161,y+.186,-.213),.013,.018,rubber)
                    m.beam((k*.149,y+.229,.131),(k*.151,y+.116,-.347),.026,.019,iron)
        m.box((1.553,k*2.067,4.236),(.479,.223,.303),railing,.042)
        m.box((1.643,k*2.172,4.227),(.256,.082,.174),signal if k<0 else navlight,.029)
        for j in range(3):
            x=3.42-j*1.077
            m.cylinder((x,k*1.879,2.261),.214,.173,copper,16,Y)
            m.cylinder((x,k*1.965,2.261),.164,.053,glass,16,Y)
            if near:
                m.torus((x,k*1.986,2.261),Y,.172,.017,brass,17,7)
                for side in (-1,1):
                    m.cylinder((x+side*.194,k*1.957,2.261),.023,.141,silver,7)
        if mid:
            m.box((.344,k*1.933,2.096),(.723,.107,1.327),marine,.038)
            m.box((.344,k*1.999,2.387),(.501,.048,.552),glass,.029)
            m.box((.137,k*2.014,1.986),(.197,.074,.041),zinc,.011)
            m.cylinder((1.757,k*1.896,1.543),.047,4.396,iron,9,X)
            m.tube([(-.43,1.982*k,4.417),(-.196,1.982*k,4.811),
                    (3.751,1.982*k,4.811),(3.878,1.982*k,4.312)],.031,zinc,7)
            for x in (-.287,.737,1.763,2.787,3.784):
                m.cylinder((x,k*1.981,4.551),.03,.517,steel,7)
            # Fenders hang clear of the piles at full pitch and roll.
            for x in (-5.36,-2.611,.022,2.894):
                a=boat.edge(x,k)
                y=a.y+k*.013
                m.torus((x,y,1.013),Y,.364,.104,rubber,22,8)
                m.tube([(x,a.y*1.014,1.417),(x-.142,a.y*.984,a.z+.636)],.031,hemp,6)
                if near: m.torus((x,y+k*.101,1.013),Y,.364,.011,shade(rubber,1.402),21,6)
    m.box((-.997,1.171,3.572),(.746,.743,4.261),iron,.098)
    m.box((-.997,1.171,5.407),(.753,.752,.416),antifoul,.043)
    m.cylinder((-.964,1.171,5.982),.261,.846,iron,12)
    m.cylinder((-.964,1.171,6.371),.279,.109,rubber,15)
    # Main gantry, trawl blocks and cargo cover in the lee of the bridge.
    for k in (-1,1):
        y=2.071*k
        m.beam((-6.391,y,1.528),(-6.943,y,5.721),.223,.304,paint,.029)
        m.beam((-5.068,y,1.432),(-6.901,y,5.013),.169,.193,paint,.021)
        if mid:
            m.tube([(-6.944,y,5.531),(-2.298,y,3.521),(.023,1.863*k,4.312)],.028,steel,6)
            m.tube([(-6.928,y,5.591),(-7.17,y,3.516),(-6.331,y,1.591)],.045,rubber,6)
            m.tube([(-5.861,.784*k,2.711),(-6.996,1.366*k,5.473),(-7.924,1.213*k,2.059)],.031,hemp,6)
            for x in (-6.411,-5.03):
                m.box((x,y,1.536),(.531,.377,.347),iron,.027)
            m.cylinder((-6.989,k*1.367,5.473),.26,.166,iron,13,Y)
            m.cylinder((-6.973,k*1.481,5.473),.169,.106,steel,13,Y)
            for j in range(3): fishbox(m,(-3.673+.956*j,k*1.049,1.391),mint if j else paint,.978)
            if near:
                for j in range(3):
                    bolt(m,(-6.943,y+k*.167,5.608-j*.124),Y*k,.029,iron)
                for a in (.047,3.728):
                    m.box((a-.306,k*2.042,4.867),(.336,.157,.244),iron,.024)
                    m.box((a-.301,k*2.122,4.871),(.277,.061,.17),white,.019)
                m.tube([(-4.63,.173*k,1.401),(-4.791,.573*k,1.517),
                        (-4.996,.816*k,2.011),(-5.343,.816*k,2.43)],.037,hemp,7)
    m.beam((-6.964,-2.233,5.731),(-6.964,2.233,5.731),.298,.254,paint)
    m.tube([(1.215,0,4.263),(.976,0,7.917)],.121,zinc,10)
    m.box((1.017,0,7.02),(.171,2.348,.167),zinc)
    radome(m,(2.038,.724,4.326))
    beacon_lamp(m,(.961,0,7.836))
    drum(m,(-5.838,0,1.479),1.143,net)
    drum(m,(5.672,0,1.426),.912)
    if not mid: return
    lifebuoy(m,(-.51,-.969,2.274),-pi*.5,.324)
    lifebuoy(m,(-.584,-1.913,2.307),0,.337)
    for k in (-1,1):
        m.tube([(.953,0,7.641),(2.947,k*1.728,4.321)],.021,steel,6)
        m.tube([(3.471,.871*k,4.316),(3.543,.856*k,5.358)],.032,zinc,6)
        m.tube([(.477,1.352*k,4.261),(.422,1.396*k,6.542)],.016,iron,7)
        m.box((1.051,1.161*k,7.128),(.197,.163,.166),white,.023)
        radome(m,(2.904,1.154*k,4.31),.241)
    if not near: return
    for i in range(3):
        x=-2.949-.547*i
        m.tube([(x,1.956,1.571),(x+.032,1.864,1.941),(x+.053,1.82,2.159)],.026,zinc,6)
        m.ellipse((x,1.941,1.554),(.173,.174,.248),buoy,14,8)
    for s in (-1,1):
        m.cylinder((-.746,.286*s,2.961),.042,3.063,steel,9)
    for j in range(10):
        m.cylinder((-.746,0,1.686+.293*j),.026,.576,zinc,8,Y)
    for j in range(6):
        m.cylinder((-.967,1.171,4.611+.151*j),.428,.049,steel,12)
    m.torus((-.964,1.171,6.411),Z,.251,.023,steel,16,6)
    m.box((4.269,0,2.456),(.187,2.831,.611),marine,.057)
    m.sign((4.371,0,2.481),'ALTA  18',.309,cream,2.361,pi*.5,True)
    hawser(m,(-7.64,.671,1.583),.334)
    for k in (-1,1):
        m.box((-1.777,1.113*k,2.167),(.934,.847,.156),canvas,.037)
    m.cylinder((-7.427,0,-.746),.086,1.271,brass,12,X)
    prop(m,(-8.137,0,-.766),.463)
    m.box((-8.482,0,-.612),(.449,.094,1.136),antifoul,.073,pitch=.028)

def container(m,p,colour,side,end,top):
    """ISO box with a 20 ft nominal slot. Emphasise corrugation on
    exposed sides only. Webs and door rods use real offsets."""
    with m.local(p):
        m.box((0,0,0),(6.058,2.438,2.591),colour,.037 if m.lod<2 else 0.)
        if m.lod>=2: return
        paint=shade(colour,.849)
        if side:
            y=1.231*side
            for s in (-1,1):
                m.box((0,y,1.241*s),(6.063,.087,.133),paint)
                m.box((2.921*s,y,0),(.133,.089,2.482),paint)
            if not m.lod:
                for i in range(17):
                    x=-2.691+i*.336
                    m.box((x,y,0),(.144,.062,2.351),shade(colour,.913))
                m.box((-2.466,1.279*side,.776),(.649,.031,.453),gelcoat)
                for j in range(3):
                    m.box((-2.613+.16*j,side*1.308,.77),(.066,.037,.337),marine)
        if top and not m.lod:
            for i in range(13):
                x=-2.76+i*.46
                m.box((x,0,1.317),(.209,2.18,.043),shade(colour,.928))
        if not end: return
        for s in (-1,1):
            m.box((end*3.036,s*.593,0),(.041,1.128,2.32),paint)
            if m.lod: continue
            for t in (-1,1):
                m.box((end*3.045,s*1.107,t*1.186),(.139,.214,.186),iron)
                m.cylinder((end*3.084,s*(.582+t*.31),0),.033,2.27,silver,6)
                m.box((end*3.14,s*(.544+t*.302),-.447),(.041,.316,.052),steel)
            for j in range(4):
                m.box((end*3.08,s*1.113,-.991+.661*j),(.117,.196,.088),zinc)

def cargo_crane(m,p):
    with m.local(p):
        m.cylinder((0,0,4.189),.613,8.424,cream,12)
        m.cylinder((0,0,8.327),1.343,.362,paint,14)
        m.box((0,0,9.337),(2.487,1.837,1.967),paint,.141)
        m.box((-.441,-.991,9.793),(1.343,1.271,1.609),marine,.144)
        m.box((-.453,-.992,10.038),(1.351,1.286,.713),glass,.121)
        m.box((-.453,-.991,10.613),(1.482,1.417,.154),cream)
        m.beam((-.697,0,9.156),(-14.64,0,9.811),.547,.691,paint)
        m.beam((-.697,0,9.612),(-14.28,0,10.729),.229,.241,paint)
        m.beam((.304,0,9.512),(.146,0,13.524),.394,.69,paint)
        if m.lod>=2: return
        for i in range(8):
            x=-1.37-i*1.624
            m.beam((x,0,9.16+.079*i),(x-.821,0,9.807+.13*i),.151,.172,paint)
        for s in (-1,1):
            m.tube([(1.21,.718*s,10.164),(.22,.144*s,13.527),
                    (-14.459,.147*s,10.636),(-14.49,.151*s,9.064)],.036,iron,5)
        m.cylinder((-14.451,0,10.328),.447,.727,steel,12,Y)
        m.box((-14.478,0,8.925),(.343,.311,.574),dark,.039)
        if m.lod: return
        for x in (-.89,.938): m.cylinder((x,0,8.926),.279,2.114,steel,10,Y)
        for z in (2.017,4.269,6.911,8.191): m.torus((0,0,z),Z,.629,.071,zinc,16,5)
        for k in (-1,1): m.cylinder((.692,.271*k,4.451),.042,8.844,zinc,7)
        for j in range(20): m.cylinder((.691,0,.224+.402*j),.032,.59,zinc,6,Y)

def freighter(m):
    boat=Mould(m,103.,17.526,4.511,5.617,ocean,antifoul,sole,block=True)
    boat.lifelines(m,.969,.063)
    mid=m.lod<2
    near=not m.lod
    # A stepped accommodation block aft, exhaust trunks, open kingposts,
    # navigation bridge, two outboard davits and enclosed rescue craft.
    m.box((-36.88,0,7.821),(11.317,14.071,7.121),cream,.167)
    m.box((-35.76,0,11.788),(7.86,11.49,4.312),gelcoat,.119)
    m.box((-35.43,0,14.216),(8.73,18.88,1.839),glass,.162)
    m.box((-35.43,0,15.216),(9.1,19.17,.411),cream,.123)
    m.box((-35.43,0,13.219),(9.326,19.671,.436),gelcoat,.116)
    m.box((-36.88,0,11.371),(11.431,14.732,.267),marine,.107)
    for j in range(13):
        m.box((-31.063,j*1.497-8.982,14.222),(.191,.122,1.891),cream,pitch=.079)
        if mid:
            m.box((-39.802,j*1.497-8.982,14.219),(.174,.163,1.813),cream)
            m.box((-31.167,j*.937-5.622,7.912),(.171,.451,.663),glass)
    for k in (-1,1):
        m.box((-41.802,4.613*k,13.228),(3.151,2.137,9.026),antifoul,.197,pitch=-.18)
        m.box((-42.663,4.613*k,17.446),(3.225,2.174,1.871),rubber,.156,pitch=-.18)
        for z in (7.619,10.211,12.138):
            y=7.052 if z<11 else 5.801
            for i in range(5):
                x=-39.621+1.663*i
                m.box((x,k*y,z),(.787,.151,.613),glass,.034)
                if near: m.box((x,k*y,z-.351),(.897,.279,.097),silver)
        if not mid: continue
        for i in range(6):
            m.box((-39.014+i*1.431,k*9.447,14.164),(.151,.147,1.837),cream)
        for i in range(4):
            m.cylinder((-43.639+.642*i,k*4.613,18.522),.244,.793,sole,9)
        for x in (-38.681,-33.221):
            m.beam((x,k*6.883,11.348),(x,k*8.153,11.826),.319,.309,iron)
            m.beam((x,k*7.312,9.422),(x,k*8.153,11.826),.237,.218,zinc)
            m.tube([(x,k*8.176,11.813),(x,k*8.26,9.557)],.045,steel,6)
        with m.local((-36.014,8.021*k,9.059)):
            m.lathe((0,0,0),X,[(-2.941,.14),(-2.67,.817),(-1.513,.922),(1.747,.931),
                     (2.741,.716),(3.014,.131)],buoy,16,True)
            m.box((.13,.117*k,.647),(2.628,1.21,.921),buoy,.151)
            m.box((.411,.721*k,.772),(1.883,.151,.467),glass,.067)
            m.box((.034,.886*k,-.026),(4.087,.127,.164),cream)
        m.box((-35.771,k*9.621,14.437),(.691,.33,.412),navlight if k>0 else signal,.032)
        radome(m,(-36.81,k*6.453,15.423),1.018)
        for x in (-39.472,-32.713):
            m.beam((x,k*6.443,11.27),(x,k*8.519,13.161),.473,.417,cream)
        for j in range(6):
            m.beam((-38.824+j*1.321,k*7.061,11.339),
                   (-38.824+j*1.321,k*7.061,12.213),.062,.062,silver)
        m.cylinder((-35.52,k*7.061,12.204),.061,6.741,zinc,7,X)
    r=Random(735)
    palette=(mint,sky,marine,antifoul,lacquer,paint,cream,navy)
    heights={(i,j):2+(1 if r.random()<.49 else 0)
             for i in range(10) for j in range(-2,3) if not(i==9 and abs(j)>1)}
    for (i,j),tiers in heights.items():
        x=-26.55+6.211*i
        y=j*2.568
        m.box((x,y,4.814),(6.106,2.543,.613),iron,.031)
        for t in range(tiers):
            side=1 if heights.get((i,j+1),0)<=t else -1 if heights.get((i,j-1),0)<=t else 0
            end=1 if heights.get((i+1,j),0)<=t else -1 if heights.get((i-1,j),0)<=t else 0
            container(m,(x,y,6.419+2.611*t),r.choice(palette),side,end,t==tiers-1)
    # Two parked derricks and anchor windlasses forward.
    cargo_crane(m,(-5.923,-7.171,4.571))
    cargo_crane(m,(22.194,7.19,4.571))
    for x in (-35.,38.31):
        h=15.4 if x<0 else 4.711
        m.lathe((x,0,h),Z,[(0,.327),(8.667,.139)],gelcoat,12,True)
        m.box((x,0,h+6.373),(.287,5.672,.269),cream)
        beacon_lamp(m,(x,0,h+8.639))
        if mid:
            for k in (-1,1):
                m.tube([(x-2.6,k*4.411,h),(x,0,h+7.892)],.051,steel,6)
                m.cylinder((x,2.681*k,h+6.894),.074,.894,zinc,7)
    if not mid: return
    for k in (-1,1):
        drum(m,(41.63,2.181*k,4.913),1.134,chain)
        for i in range(4):
            a=boat.at(-46.513+i*2.427,k*.947,.027)
            cleat(m,a,1.76)
        for x in (-48.43,-46.813,43.417,45.376):
            a=boat.edge(x,k)
            b=a-Z*1.62-Y*(k*.19)
            m.cylinder(b, .52,.411,iron,14,Y)
            m.torus(b+Y*(k*.201),Y,.349,.133,zinc,15,5)
        if near:
            for i in range(8):
                x=-26.17+i*7.213
                a=boat.edge(x,k)
                m.box((a.x,a.y-.744*k,4.679),(.942,.577,.387),cream,.048)
                m.beam(a-Y*k*.5,a-Y*k*.837+Z*.91,.093,.089,iron)
            for i in range(6):
                m.cylinder((-49.673+i*1.317,k*3.676,5.423),.211,1.442,steel,10)
        # A short signal yard must stay above the container cranes.
        m.tube([(-35.,0,22.941),(-30.571,k*4.473,15.26)],.061,zinc,6)
    if not near: return
    m.box((-42.724,0,9.627),(.518,7.393,1.723),marine,.089)
    m.sign((-43.004,0,9.738),'S  E  R  R  A',.713,gelcoat,6.689,-pi*.5,True)
    m.cylinder((-47.926,0,-3.163),.294,6.727,chain,14,X)
    prop(m,(-51.667,0,-3.162),1.853)
    m.box((-53.491,0,-2.428),(1.359,.366,4.464),antifoul,.131)
    for j in range(4):
        m.cylinder((-43.744-.591*j,0,4.917),.161,5.163,zinc,13,Y)

VESSELS={'Skiff':(skiff,3),'Sloop':(sloop,3),'Trawler':(trawler,3),'Freighter':(freighter,3)}
