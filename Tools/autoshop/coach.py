"""Shared sports-car body stations. Engine coordinates in metres, +X forward.
All axle, track, wheel and contact dimensions come from the driving code.
The profiles describe the roof rails, bonnet and haunches, not physical stats.
"""
from collections import namedtuple
import csv
import re
from math import sin,cos,pi,sqrt,atan2,exp,copysign
from kit import ROOT,V,X,Y,Z,TAU,unit,coat,shade

def finish(color,rough=.421,metal=0.,emit=0.,ao=1.,tile=.934):
    return coat(color,rough,metal,emit,ao,'Coach',tile)

enamel_text=finish(0x141d28,.364)
paint=coat(0x288fdf,.213,.41,slot='Paint')
glass=coat(0x38526a,.094,.112,ao=.857,slot='Glazing')
lens=coat(0xc0ddf3,.082,.139,ao=.144,slot='Glazing')
lamp=coat(0xff0b1d,.184,.183,1.473,slot='Lamp')
ice=coat(0xe7f9ff,.171,.142,1.446,slot='Ice')
chrome=finish(0xe1e9ec,.134,.931)
metal=finish(0xa4abb1,.259,.838)
steel=finish(0x535d69,.262,.781)
bronze=finish(0xb99f7d,.23,.722)
rubber=finish(0x16191d,.683,ao=.651)
cut=finish(0x07090c,.73,ao=.156)
piano=finish(0x10151c,.149,.47)
smoke=finish(0x23303a,.22,.546)
carbon=finish(0x24292f,.314,.426,-1.,tile=.558)
trim=finish(0x242931,.451,.125)
scarlet=finish(0xb51818,.237,.157)
ruby=finish(0x870318,.184,.127,.14)
refl=finish(0xdee5e9,.142,.646,.183)
mirror=finish(0xaec6db,.058,.926)
pearl=finish(0xe6e2da,.339,.061)
indicator=finish(0xf79519,.143,.182,.327)
violet=finish(0x6fbffb,.264,.152,.627)
bottle=finish(0x15854e,.29,.165)
limette=finish(0xc3fe47,.282,.093)

ROAD=ROOT/'Source/RivWay'
Shape=namedtuple('Shape','name half width axle track tyre roof tint')
Style=namedtuple('Style','tail rear brow screen rail nose deck cowl hood hip flare waist corner pinch')
# rear glass foot, roof start and finish, wiper line, roof width ratio,
# centre line elevations, shoulder, arch crowns and bumper corner radii.
STYLES={
    'Challenger':(-1.688,-1.01, .166, .828,.735,.869,1.069,.985,.947,1.006, .962,.962,.092,.012),
    'M4':        (-1.859,-.786, .196, .973,.718,.756, .974,.923,.851, .942, .886,.889,.142,.032),
    'GT3':       (-1.757,-.610, .219, .948,.681,.499, .811,.866,.681, .823, .859,.809,.281,.064),
    'RS5':       (-1.913,-.963, .219,1.025,.746,.789, .981,.926,.834, .948, .91, .903,.137,.024),
    'Stingray':  (-1.754,-.648, .327,1.258,.629,.501, .961,.853,.617, .864, .813,.798,.211,.083),
    'Huayra':    (-1.721,-.605, .407,1.272,.578,.488, .897,.809,.654, .837, .819,.742,.238,.092),
    'F8':        (-1.817,-.571, .287,1.309,.631,.487, .921,.796,.606, .861, .788,.738,.243,.086),
    'M750':      (-1.711,-.534, .360,1.247,.591,.512, .872,.811,.664, .857, .812,.758,.270,.102),
    'Chiron':    (-1.962,-.627, .319,1.124,.638,.612, .807,.809,.673, .840, .822,.799,.215,.064),
    'Revuelto':  (-1.924,-.609, .334,1.489,.607,.426, .847,.763,.579, .812, .811,.742,.184,.077),
    'Charger':   (-1.875,-1.074,.338,1.055,.734,.821,1.025,.974,.897, .977, .945,.908,.108,.018),
    'M5':        (-1.826,-1.187,.284,1.103,.766,.807,1.023,.949,.879, .966, .94, .939,.147,.017),
    'Panamera':  (-2.073,-1.052,.310,1.106,.711,.643, .941,.901,.765, .942, .901,.865,.253,.025),
    'RS6':       (-2.313,-1.769,.332,1.193,.757,.812,1.062,.98, .878, .981, .938,.936,.146,.018),
    'ZR1':       (-1.803,-.886, .076, .914,.674,.554, .927,.874,.668, .898, .839,.795,.192,.061),
    'Utopia':    (-1.734,-.617, .298,1.181,.566,.554, .84, .771,.626, .842, .82, .737,.248,.103),
    'F812':      (-1.913,-1.014,-.136,.677,.677,.551, .923,.887,.736, .881, .86, .804,.225,.058),
    'Senna':     (-1.690,-.512, .356,1.261,.568,.509, .837,.832,.624, .861, .819,.751,.194,.098),
    'Divo':      (-1.846,-.672, .331,1.093,.641,.533, .876,.812,.678, .845, .827,.793,.213,.071),
    'STO':       (-1.796,-.526, .263,1.378,.599,.49,  .831,.796,.593, .814, .816,.758,.197,.05),
    'Saloon':    (-1.832,-1.023,.434,1.203,.76,.747,.965,.932,.884,.942,.917,.901,.185,.021),
    'Hatch':     (-1.956,-1.549,.436,1.161,.753,.714,.963,.933,.856,.936,.902,.884,.149,.016),
    'Wagon':     (-2.256,-1.846,.497,1.193,.792,.866,1.056,1.01,.972,1.023,.997,.982,.177,.017),
}

CIVIL=('Saloon','Hatch','Wagon')
ESTATES=('Wagon','Hatch','RS6')
SALOONS=('Charger','M5','RS5','RS6','Panamera','Wagon','Saloon')
FRONT_ENGINE=('Challenger','Charger','M4','M5','RS5','RS6','Panamera','ZR1','F812')
MID_ENGINE=('Stingray','F8','Senna','M750','Chiron','Divo','Utopia','Revuelto','STO')
MUSCLE=('Challenger','Charger')
WEDGES=('Revuelto','STO')
TRACK=('GT3','Senna','ZR1','F812','STO','Divo')
GLASS_ROOF=('Senna','M750','Utopia','F8','Divo')

def read():
    defs=(ROAD/'VehicleContact.h').read_text(encoding='utf-8')
    def dimension(kind):
        row=re.search(r'Half'+kind+r'Cm\[.+?\]=\{(.+?)\};',defs,re.S)
        return [float(k)*.01 for k in row.group(1).split(',')]
    lengths,widths=dimension('Length'),dimension('Width')
    garage=(ROAD/'Garage.h').read_text(encoding='utf-8')
    palette=[int(x,16) for x in re.search(r'Paints\[\]=\{([^}]+)',garage)[1].split(',')]
    data={}
    for line in garage.splitlines():
        if line.lstrip().startswith('{"'):
            row=next(csv.reader([line.strip().strip(',{}')]))
            if len(row)==19:
                data[row[2]]=(*map(float,row[10:14]),palette[int(row[14])])
    assert len(data)==20
    data.update(Saloon=(2.76,1.54,.335,1.45,0x506594),Hatch=(2.56,1.52,.32,1.48,0xb9b5b1),
                Wagon=(2.82,1.61,.35,1.66,0x3b4c39))
    assert list(STYLES)==list(data) and len(lengths)==len(widths)==len(data)
    result={}
    for i,(name,(wb,track,r,h,color)) in enumerate(data.items()):
        result[name]=Shape(name,lengths[i],widths[i]-.008,wb*.5,track*.5,r,h,color)
    return result
FRAMES=read()

def clamp(x,lo=0.,hi=1.):
    return max(lo,min(x,hi))

def smooth(t):
    t=clamp(t)
    return t*t*(3-2*t)

def mix(x,y,t):
    return x+(y-x)*t

def seq(n,a=0,b=1):
    return [mix(a,b,i/n) for i in range(n+1)]

def curve(x,knots):
    # Monotone cubic Hermite sampling. Flat extrema never grow extra lips.
    def slope(i):
        a,b=knots[i:i+2]
        return (b[1]-a[1])/(b[0]-a[0])
    def derivative(i):
        if i==0: return slope(0)
        if i==len(knots)-1: return slope(i-1)
        a,b=slope(i-1),slope(i)
        return 0 if a*b<=0 else 2*a*b/(a+b)
    if x<=knots[0][0]: return knots[0][1]
    for i in range(1,len(knots)):
        a,u=knots[i-1]
        b,v=knots[i]
        if x<=b:
            p=(x-a)/(b-a)
            return mix(u,v,smooth(p))+(b-a)*p*(1-p)*((1-p)*derivative(i-1)-p*derivative(i))
    return knots[-1][1]

def circle(n):
    return [i*TAU/n for i in range(n)]

def bezier(a,b,c,d,n):
    a,b,c,d=map(V,(a,b,c,d))
    return [a*(1-t)**3+b*(3*t*(1-t)**2)+c*(3*(1-t)*t*t)+d*t**3 for t in seq(n)]

def perimeter(points,n=1,rounding=0):
    pts=list(map(V,points))
    result=[]
    for i,p in enumerate(pts):
        a=pts[i-1]
        b=pts[(i+1)%len(pts)]
        first,last=p.lerp(a,rounding),p.lerp(b,rounding)
        if rounding:
            for t in seq(4)[:-1]:
                result.append(first*(1-t)**2+p*2*t*(1-t)+last*t*t)
        result.extend(last.lerp(b.lerp(p,rounding),q) for q in seq(n)[:-1])
    return result

def loop(m,pts,r,mat,n=6):
    # Re-use the same centreline and tangent at the seam.
    line=[V(p) for p in pts]
    if len(line)>2 and (line[0]-line[-1]).length<.0001:
        line.pop()
    rings=[]
    for i,p in enumerate(line):
        d=unit(line[(i+1)%len(line)]-line[i-1])
        v=unit(d.cross(Z if abs(d.z)<.97 else Y))
        if rings:
            v=unit(axis-d*axis.dot(d))
            if v.length<.05:
                v=unit(d.cross(X if abs(d.x)<.73 else Z))
        axis=v
        u=d.cross(v)
        rings.append([p+v*(r*cos(a))+u*(r*sin(a)) for a in circle(n)])
    m.sheet(rings,mat,ring=True,wrap=True)

class Coach:
    def __init__(self,m,name):
        self.m=m
        self.lod=m.lod
        self.near=self.lod==0
        self.middle=self.lod<2
        self.frame=f=FRAMES[name]
        self.style=s=Style(*STYLES[name])
        self.name=name
        self.L,self.W,self.a,self.r=f.half,f.width,f.axle,f.tyre
        self.civil=name in CIVIL
        self.four=name in SALOONS
        self.wagon=name in ESTATES
        self.long=name in FRONT_ENGINE or self.civil
        self.sharp=name in WEDGES
        self.open=name=='Huayra'
        self.wide=not self.civil and (name in MID_ENGINE or name in ('F812','ZR1','Huayra'))
        self.ground=.193 if self.civil else .112 if self.sharp else .142
        self.arch=f.tyre+(.049 if self.civil else .036)
        self.belt=.835 if self.civil else .806 if self.long else .773
        self.shoulder=.852 if self.long else .811
        self.center=(s.rear+s.brow)*.5
        self.seat=clamp(self.center+.027,-.49,.029) if not self.wagon else -.043
        self.back=self.seat-.384
        self.paint=paint._replace(rgb=f.tint)
        self.chord=[(-self.L,s.deck),(-self.L*.86,s.deck+.044),(-self.a,s.hip+.043),
                    (-.53,s.hip+.021),(.15,s.cowl),(self.a*.692,mix(s.hood,s.cowl,.585)),
                    (self.a,s.hood),(self.L*.826,mix(s.hood,s.nose,.39)),(self.L,s.nose)]
        self.ridge=[(-self.L,s.deck-.014),(-self.L*.834,max(s.deck+.036,s.hip+.035)),
                    (-self.a,max(s.hip+.06,s.flare+.042)),(-.619,s.hip+.012),
                    (.143,s.waist+.009),(.765,s.waist), (self.a,s.flare),
                    (self.L*.822,mix(s.flare,s.nose,.221)),(self.L,s.nose+.03)]
        assert all(l[0]<r[0] for l,r in zip(self.ridge,self.ridge[1:]))
        self.widths=[(-self.L,self.W-(.139 if self.name=='M750' else .111)),
                     (-self.L+.176,self.W-.046),(-self.a,self.W),(-.64,self.W-s.pinch*.58),
                     (.03,self.W-s.pinch),(.561,self.W-s.pinch*.64),
                     (self.a,self.W-.011),(self.L-.342,self.W-.046),
                     (self.L,self.W-(.167 if self.wide else .146 if not self.civil else .118))]
        self.ring=self.stations()
        assert self.frame.track+self.r*.28 < self.W+.034
        beacon=(self.center,0,f.roof-.008)
        if name in ('Senna','STO'):
            # Leave the roof intake behind the light bar unobstructed.
            beacon=(.119,0,self.crown(.119,0).z-.003)
        if self.open:
            beacon=(self.back-.204,0,f.roof-.064)
        m.socket('Beacon',beacon)
        m.socket('Pushbar',(self.L-.115,0,.127))
        for i,(x,y) in enumerate(((self.a,-f.track),(self.a,f.track),(-self.a,-f.track),(-self.a,f.track))):
            m.socket('Axle'+str(i),(x,y,self.r))

    def steps(self,a,b,c,d=None):
        return (a,b,c,d or max(3,c//2))[self.lod]

    def stations(self):
        s=self.style
        xs=[-self.L,self.L,s.tail,s.screen,self.back,s.rear,s.brow,0.]
        for k in (-1,1):
            if self.middle:
                xs.extend(k*(self.L-j) for j in ([.006,.018,.038,.068,.114] if self.near else [.027,.091]))
            # Explicit end stations keep the wheel openings round on all LODs.
            for j in range(self.steps(32,18,12,8)+1):
                xs.append(self.a*k+self.arch*cos(pi*j/self.steps(32,18,12,8)))
            for i in (-1,1):
                xs.append(self.a*k+(self.arch+.011)*i)
        for i in seq(self.steps(75,43,24,15),-self.L,self.L):
            if min(abs(i-x) for x in xs)>.016:
                xs.append(i)
        return sorted(set(xs))

    def width(self,x):
        return curve(x,self.widths)

    def arcs(self,x):
        k=abs(abs(x)-self.a)
        if k>self.arch+.00001:
            return self.ground
        return self.r+sqrt(max(0.,self.arch**2-k*k))

    def nose(self,x,t):
        # The bumper wraps around the ends of the car. Inner stations at
        # the wheel openings stay fixed in X as their half-width changes.
        u=abs(t)
        entry=self.a+self.arch+.018
        a=smooth((abs(x)-entry)/(self.L-entry))
        shape=u**(3.25 if self.sharp else 3.7)+.271*u*u*(1.-u)
        reach=self.style.corner if x>0 else (.174 if self.name!='M750' else .238)
        # The crown rounds down over the return. An extra lip on the
        # bumper carries its highlight to the side instead of a sharp edge.
        return x-copysign(a*(shape*reach+self.roundover(x)),x)

    def roundover(self,x):
        return .017 if self.sharp else .034 if x>0 else .024

    def apron(self,k,h):
        lip=self.roundover(k)
        cutaway=(.082 if k>0 else .157)*(1.-h)**2
        if k>0 and self.sharp:
            cutaway-=.035*(1.-h)*sin(pi*h)
        if k<0 and self.wide:
            cutaway+=.032*sin(pi*h)**2
        return lip*(1.-(1.-sqrt(max(.0,1-h*h)))**5)-cutaway+.011*sin(2*pi*(h-.461))*(1-h)

    def tuck(self,k,h):
        return 1.-(.046 if k>0 else .056)*(1-h)**3

    def height(self,x,t):
        u=abs(t)
        s=self.style
        centre=curve(x,self.chord)
        crest=curve(x,self.ridge)
        if self.name in FRONT_ENGINE:
            centre+=.041*smooth((x-.573)/.49)*smooth((self.L-x)/.838)*(1-smooth((u-.251)/.105))
        if self.name in ('Divo','Senna','M750','Revuelto'):
            centre-=.061*smooth((x-.983)/.51)*smooth((self.L-x)/.383)*exp(-((u-.386)/.139)**2)
        radius=.14 if self.sharp else .194
        drop=.041 if self.sharp else (.056 if not self.civil else .047)
        shoulder=smooth((u-(.63 if self.sharp else .411))/(.846-(.63 if self.sharp else .411)))
        chamfer=max(0,(u-(1-radius))/radius)
        high=max(crest,self.arcs(x)+drop+.026)
        z=mix(centre,high,shoulder)-.0095*u*u
        z+=.013*sin(pi*min(1.,u*1.161))*exp(-((u-.717)/.228)**2)
        if self.sharp:
            z-=.017*max(0.,1.-abs(u-.503)*10.)*smooth((x-.74)/.824)
        inset=self.L-abs(x)
        turn=self.roundover(x)
        z+=turn*sqrt(max(0.,1-max(0.,1-inset/(turn*1.89))**2))*smooth((.45-inset)/.39)
        # The headlamp pockets follow the swept outer skin in world
        # coordinates. Interpolating between the bonnet and a tall wheel
        # arch across the lens itself would turn its normal inwards.
        if x>self.a and self.name not in MUSCLE+('M4','M5','RS5','RS6')+CIVIL:
            span=self.L-self.a
            bugatti=self.name in ('Divo','Chiron')
            shoulder_in=.158 if bugatti else .284 if self.sharp else .336
            edge=.397 if bugatti else .614
            footprint=smooth((u-shoulder_in)/(edge-shoulder_in))*smooth((span-inset)/.372)
            # Use the *swept* nose here, including its setback at the
            # corner. A small fall towards the wing aims the outer prism.
            run=clamp((self.L-self.nose(x,u))/span)
            height=s.nose+(s.flare-s.nose)*run*(1.691-.691*run)
            lens_seat=height+.02-.084*(u-.678)-.026*(u-.678)**2
            z=mix(z,max(lens_seat,self.arcs(x)+drop+.026),footprint)
        return z-drop*chamfer**2.16

    def top(self,x,t,up=0.):
        return V((self.nose(x,t),t*self.width(x),self.height(x,t)+up))

    def side(self,x,t,k=1,extra=0.):
        # t is fraction from the sill or wheel arch to the shoulder.
        w=self.width(x)
        floor=self.arcs(x)
        top=self.height(x,1)
        reach=smooth((self.a-self.arch-abs(x))/.267)
        fold=exp(-((t-.258)/.174)**2)
        waist=(.017 if self.long else .028)*reach*fold
        sculpt=0
        if not self.long:
            shift=.7-t
            peak=-.589+.489*shift
            sculpt=reach*.063*exp(-((x-peak)/.361)**2-((t-.53)/.307)**2)
        end=smooth((abs(x)-self.a-self.arch)/(self.L-self.a-self.arch))
        direction=1 if x>0 else -1
        hip=.019 if self.civil else .031
        delta=(.013*sin(t*pi)-hip*(1-t)**4-waist-sculpt+.007*exp(-((t-.762)/.066)**2))
        if self.name in MUSCLE:
            # Full-length shoulder crease and a small waist below it.
            delta+=reach*(.012*exp(-((t-.76)/.042)**2)-.018*exp(-((t-.554)/.137)**2))
        if self.wide:
            delta-=reach*.038*exp(-((t-.266)/.229)**2-((x+.481)/.75)**2)
        delta*=min(1.,(top-floor)*4.41)*(1-end)
        px=self.nose(x,1.)+direction*self.apron(direction,t)*end
        py=w*mix(1.,self.tuck(direction,t),end)+delta+extra
        return V((px,py*k,mix(floor,top,t)))

    def face(self,k,y,z,out=0.):
        t=y/self.width(k*self.L)
        high=self.height(k*self.L,t)
        height=clamp((z-self.ground)/(high-self.ground))
        return V((self.nose(k*self.L,t)+k*(out+self.apron(k,height)),y*self.tuck(k,height),z))

    def glass_foot(self,x,k):
        return self.top(x,k*self.belt)

    def crown(self,x,t):
        s=self.style
        u=abs(t)
        a=(x-s.rear)/(s.brow-s.rear)
        h=self.frame.roof-(.024+.018*(not self.sharp))*(2*a-1)**2
        w=self.W*(s.rail+.032*sin(pi*a)+.018*(1-a))
        h-=.037*u*u+.018*u**6
        return V((x+(.066-.147*a)*u**2,t*w,h))

    def screen_at(self,t,q,front=True):
        # Glass has double curvature between the header and cowl. Side
        # panels reuse its exact boundary rather than approximating a pillar.
        s=self.style
        a=self.glass_foot(s.screen if front else s.tail,t)
        b=self.crown(s.brow if front else s.rear,t)
        v=a.lerp(b,q)
        bow=sin(pi*q)
        v.z+=bow*(.025 if self.sharp else .066 if not self.long else .049)
        if not front and self.name in ('GT3','Panamera'):
            v.z+=bow*.031*q
        v.x+=bow*(1 if front else -1)*(.037-.014*abs(t))
        v.y+=t*bow*.011
        return v
