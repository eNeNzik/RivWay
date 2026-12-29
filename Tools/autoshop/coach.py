"""Shared sports-car body stations. Engine coordinates in metres, +X forward.
All axle, track, wheel and contact dimensions come from the driving code.
The profiles describe the roof rails, bonnet and haunches, not physical stats.
"""
from collections import namedtuple
import csv
import re
from math import sin,cos,pi,sqrt,atan2,exp,copysign
from kit import ROOT,V,X,Y,Z,TAU,unit,coat,shade
from loft import Spline
import gt3

DESIGNS={key:module for module in (gt3,) for key in module.PROFILES}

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
    'GT3':       (-1.686,-.643, .178, .914,.663,.481, .813,.866,.74, .847, .856,.817,.201,.041),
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
    'Corolla':   (-1.731,-0.958,0.203,1.224,0.715,0.741,0.961,0.895,0.808,0.933,0.841,0.893,0.202,0.017),
    'Clio':      (-1.876,-1.392,0.324,1.174,0.713,0.733,0.946,0.894,0.792,0.95,0.854,0.916,0.224,0.031),
    'Octavia':   (-2.201,-1.77,0.257,1.19,0.761,0.82,1.006,0.922,0.874,0.967,0.913,0.962,0.136,0.012),
    'Maverick':  (-1.1,-0.942,0.438,1.255,0.801,1.022,1.16,1.136,1.071,1.137,1.104,1.12,0.096,0.005),
    'E450':      (-1.872,-1.072,0.278,1.091,0.721,0.783,0.961,0.923,0.871,0.941,0.911,0.927,0.179,0.014),
    'CRV':       (-2.103,-1.513,0.358,1.307,0.768,0.893,1.052,1.061,0.964,1.136,1.045,1.083,0.186,0.021),
    'Leaf':      (-2.104,-1.478,0.345,1.327,0.736,0.714,1.034,0.898,0.806,1.012,0.916,0.94,0.259,0.021),
    'Golf':      (-1.959,-1.526,0.307,1.167,0.739,0.762,0.95,0.913,0.866,0.942,0.911,0.933,0.148,0.012),
    'Soul':      (-1.982,-1.799,0.467,1.218,0.825,0.872,1.035,0.956,0.894,1.03,0.938,0.984,0.123,0.011),
    'ZAZ':       (-1.114,-0.879,0.414,0.877,0.826,0.768,0.862,0.864,0.835,0.869,0.815,0.847,0.121,0.01),
}

CIVIL=tuple(STYLES)[20:]
ESTATES=('Clio','Octavia','CRV','Leaf','Golf','Soul','RS6')
SALOONS=('Charger','M5','RS5','RS6','Panamera')+tuple(n for n in CIVIL if n!='ZAZ')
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
    for line in (ROAD/'CivilFleet.h').read_text(encoding='utf-8').splitlines():
        if line.lstrip().startswith('{"'):
            row=next(csv.reader([line.strip().strip(',{}')]))
            data[row[2]]=(*map(float,row[4:8]),palette[int(row[8])])
    assert len(data)==30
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

def tyre_half(f):
    # Physical half-section at the bead, before normalising to 34 cm.
    if f.name=='ZAZ': return .0825
    return clamp(f.width-f.track-.008,.099*f.tyre/.34,.153*f.tyre/.34)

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

# B-pillar station, rear shut line and glass track on four-door
# bodywork. On the coupes the door meets its only divider directly.
SIDE_LIGHTS={
    'Challenger':(-.533,-.533,.869), 'Charger':(-.274,-1.294,.865),
    'M4':(-.597,-.597,.864), 'M5':(-.239,-1.266,.871),
    'GT3':(-.532,-.532,.831), 'Panamera':(-.303,-1.314,.848),
    'RS5':(-.246,-1.258,.861), 'RS6':(-.223,-1.332,.876),
}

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
        self.pressed=self.civil and name not in ('Maverick','ZAZ')
        self.four=name in SALOONS
        self.wagon=name in ESTATES
        self.long=name in FRONT_ENGINE or self.civil
        self.sharp=name in WEDGES
        self.open=name=='Huayra'
        self.wide=not self.civil and (name in MID_ENGINE or name in ('F812','ZR1','Huayra'))
        self.ground=.193 if self.civil else .112 if self.sharp else .142
        if self.civil:
            self.ground=.246 if name in ('Maverick','CRV') else .219 if name=='ZAZ' else .171 if name=='Clio' else .19
        self.inboard=f.track-tyre_half(f)-.022
        self.arch=f.tyre+(.049 if self.civil else .036)
        self.belt=.893 if self.pressed else .835 if self.civil else .806 if self.long else .773
        self.shoulder=.852 if self.long else .811
        self.center=(s.rear+s.brow)*.5
        self.seat=clamp(self.center+.027,-.49,.029) if not self.wagon else -.043
        if self.civil:
            self.seat={'Maverick':.045,'ZAZ':-.175,'E450':-.167,
                       'Corolla':-.135,'Clio':-.117,'Leaf':-.103}.get(name,-.075)
        self.back=self.seat-.384
        if self.civil:
            # Belt-line position of the B pillar and the aft door cut, in
            # metres from axle midpoint. Hatchbacks have a fixed quarter light.
            self.post,self.door_end={
                'Corolla':(-.261,-1.218),'Clio':(-.236,-1.117),
                'Octavia':(-.264,-1.302),'Maverick':(-.133,-.974),
                'E450':(-.241,-1.366),'CRV':(-.218,-1.267),
                'Leaf':(-.227,-1.203),'Golf':(-.228,-1.199),
                'Soul':(-.193,-1.112),'ZAZ':(-.142,-.142)
            }[name]
        self.fitted_side=self.civil or name in SIDE_LIGHTS
        if name in SIDE_LIGHTS:
            self.post,self.door_end,self.belt=SIDE_LIGHTS[name]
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
        if name=='ZAZ':
            self.belt=.894
            self.ridge=[(-self.L,.854),(-1.568,.894),(-self.a,.898),
                        (-.511,.879),(.21,.877),(self.a,.868),(1.621,.853),(self.L,.807)]
            self.widths=[(-self.L,.654),(-self.L+.164,.717),(-self.a,.742),(.0,.741),
                         (self.a,.743),(1.708,.712),(self.L,.658)]
            self.chord=[(-self.L,.847),(-1.603,.882),(-1.073,.872),
                        (.13,.872),(.875,.864),(1.295,.844),(1.68,.799),(self.L,.766)]
        self.section=None
        if name in DESIGNS:
            self.section=p=DESIGNS[name].PROFILES[name]
            x=(-self.L,.24-self.L,-self.a,-.5*self.a,0.,.55*self.a,self.a,self.L-.36,self.L)
            self.spine=Spline(x,p.spine)
            self.shoulders=Spline(x,p.shoulder)
            self.inset=Spline(x,p.inset)
            self.flank=Spline((0.,.2,.45,.7,.86,1.),p.flank)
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
        if self.section:
            # Keep the arch spring points exact. The two skirt returns
            # are outside the tyre and supported by parallel edge loops.
            xs=[-self.L,self.L,s.tail,s.screen,self.back,s.rear,s.brow,0.]
            for k in (-1,1):
                n=self.steps(20,17,12,8)
                xs.extend(self.a*k+self.arch*cos(pi*j/n) for j in range(n+1))
                xs.extend(self.a*k+(self.arch+.009)*d for d in (-1,1))
                if self.middle:
                    xs.extend(k*(self.L-d) for d in (.014,.043,.091))
            for x in seq(self.steps(55,47,29,17),-self.L,self.L):
                if min(abs(x-v) for v in xs)>.029:
                    xs.append(x)
            return sorted(set(xs))
        xs=[-self.L,self.L,s.tail,s.screen,self.back,s.rear,s.brow,0.]
        if self.name=='Maverick':
            xs.extend([-2.382,-1.202])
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
        if self.section:
            return self.W-self.inset(x)
        return curve(x,self.widths)

    def arcs(self,x):
        k=abs(abs(x)-self.a)
        if k>self.arch+.00001:
            return self.ground
        return self.r+sqrt(max(0.,self.arch**2-k*k))

    def wrap(self,x):
        # Use one projected coordinate on the hood and bumper. An eased
        # cubic alone folds back on itself on short front overhangs.
        k=clamp((abs(x)-self.a-self.arch)/(self.L-self.a-self.arch))
        return .861*k+.139*smooth(k)

    def nose(self,x,t):
        # The bumper wraps around the ends of the car. Inner stations at
        # the wheel openings stay fixed in X as their half-width changes.
        u=abs(t)
        if self.section:
            reach=self.style.corner if x>0 else self.section.aft*.001
            # A progressive plan-view return avoids a pinched shoulder
            # where the side and bumper change direction.
            span=self.L-self.a-self.arch
            sweep=min(reach,.61*span)*(.29*u*u+.71*u**4)
            v=clamp((abs(x)-self.a-self.arch)/span)
            return x-copysign((sweep+self.roundover(x))*v*v*(1.72-.72*v),x)
        entry=self.a+self.arch+.018
        a=smooth((abs(x)-entry)/(self.L-entry))
        shape=u**(3.25 if self.sharp else 3.7)+.271*u*u*(1.-u)
        reach=self.style.corner if x>0 else (.174 if self.name!='M750' else .238)
        if self.pressed:
            a=self.wrap(x)
            reach=min(reach,.57*(self.L-self.a-self.arch))
            shape=.697*u**4.17+.303*u*u
        # The crown rounds down over the return. An extra lip on the
        # bumper carries its highlight to the side instead of a sharp edge.
        return x-copysign(a*(shape*reach+self.roundover(x)),x)

    def roundover(self,x):
        return .017 if self.sharp else .034 if x>0 else .024

    def apron(self,k,h):
        lip=self.roundover(k)
        if self.section:
            chin=.067 if k>0 else .119
            return lip*sqrt(max(0.,1-h**12))-chin*(1-h)**3
        # A road car has a short vertical bumper return. The larger
        # undercut at the back leaves room for the sports diffuser.
        cutaway=(.082 if k>0 else .055 if self.civil else .157)*(1.-h)**2
        if self.pressed:
            # A soft radius under the chin, a crease at the rub strip
            # and a small inset below the edge of the bonnet.
            limit=.86*(self.L-self.a-self.arch)-min(
                self.style.corner if k>0 else .174,.57*(self.L-self.a-self.arch))
            # The raised bumper lip still needs to cover a low roadside
            # kerb. Round the skid plate back under the car more gently.
            cutaway=min(limit,.142 if k>0 else .126)*(1.-h)**3.06
            return lip*max(0,1.-h**8)**.58-cutaway+.028*sin(pi*h)**2-.023*exp(-((h-.786)/.089)**2)
        if k>0 and self.sharp:
            cutaway-=.035*(1.-h)*sin(pi*h)
        if k<0 and self.wide:
            cutaway+=.032*sin(pi*h)**2
        return lip*(1.-(1.-sqrt(max(.0,1-h*h)))**5)-cutaway+.011*sin(2*pi*(h-.461))*(1-h)

    def tuck(self,k,h):
        if self.pressed:
            return 1.-(.102 if k>0 else .121)*(1.-h)**3.35+.019*sin(pi*h)**2
        return 1.-(.046 if k>0 else .056)*(1-h)**3

    def height(self,x,t):
        u=abs(t)
        if self.section:
            p=self.section
            h=self.spine(x)
            rising=smooth((u-p.start)/(p.end-p.start))
            crest=self.shoulders(x)
            # The bonnet's transverse section flows up to the two wing
            # crowns. A continuous rolled shoulder meets the side panel.
            z=mix(h,crest,rising)
            z-=.006*u*u*(1-rising)
            radius=p.turn*.001
            roll=clamp((u-p.end)/(1-p.end))
            z-=radius*(1-sqrt(max(0.,1-roll*roll)))
            return z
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
        if self.section:
            # Cut the arch out of a complete section. Using the wheel
            # opening as the datum used to squeeze every crease to a point.
            z=mix(floor,top,t)
            q=(z-self.ground)/(top-self.ground)
            end=smooth(self.wrap(x))
            direction=1 if x>0 else -1
            px=self.nose(x,1.)+direction*self.apron(direction,q)*end
            py=w*mix(1.,self.tuck(direction,q),end)-self.flank(q)*(1-end)
            return V((px,(py+extra)*k,z))
        reach=smooth((self.a-self.arch-abs(x))/.267)
        fold=exp(-((t-.258)/.174)**2)
        waist=(.017 if self.long else .028)*reach*fold
        sculpt=0
        if not self.long:
            shift=.7-t
            peak=-.589+.489*shift
            sculpt=reach*.063*exp(-((x-peak)/.361)**2-((t-.53)/.307)**2)
        end=self.wrap(x) if self.pressed else smooth((abs(x)-self.a-self.arch)/(self.L-self.a-self.arch))
        direction=1 if x>0 else -1
        hip=.019 if self.civil else .031
        delta=(.013*sin(t*pi)-hip*(1-t)**4-waist-sculpt+.007*exp(-((t-.762)/.066)**2))
        if self.pressed:
            # The stamped sweep below the beltline and a rounded rocker
            # carry through the rear arch and into the bumper.
            ratio=(mix(floor,top,t)-self.ground)/(top-self.ground)
            waistline=.803-.119*clamp(x*.444+.5)
            flare=self.name in ('Leaf','CRV','Clio','Soul')
            delta+=.016*sin(pi*t)-.035*(1.-ratio)**5
            delta-=.026*reach*exp(-((ratio-waistline+.213)/.169)**2)
            delta+=.008*exp(-((ratio-waistline)/.044)**2)
            if flare:
                delta+=.014*exp(-((abs(x)-self.a)/.334)**2)*sin(pi*t)
                delta-=.023*exp(-((ratio-.248-.191*smooth(-x))/.164)**2)*reach
        if self.name in MUSCLE:
            # Full-length shoulder crease and a small waist below it.
            delta+=reach*(.012*exp(-((t-.76)/.042)**2)-.018*exp(-((t-.554)/.137)**2))
        if self.wide:
            delta-=reach*.038*exp(-((t-.266)/.229)**2-((x+.481)/.75)**2)
        delta*=min(1.,(top-floor)*4.41)*(1-end)
        if self.name=='ZAZ':
            delta*=.55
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
        if self.section:
            back,front,camber,barrel=self.section.roof
            aft=1-2*a
            h=self.frame.roof-.001*((back if aft>0 else front)*aft**2+
                                     camber*(.62*u*u+.38*u**6))
            w=self.W*s.rail+.001*barrel*(1-aft*aft)+.011*(1-a)
            return V((x+(.06-.129*a)*u*u,t*w,h))
        h=self.frame.roof-(.024+.018*(not self.sharp))*(2*a-1)**2
        w=self.W*(s.rail+.032*sin(pi*a)+.018*(1-a))
        if self.name in ('Clio','Leaf','CRV','Golf','Corolla'):
            # A descending roofline, most pronounced over the rear seat
            # of the Clio. Keep the crown over the front seats.
            fall={'Clio':.053,'Leaf':.047,'CRV':.039,'Corolla':.041,'Golf':.026}[self.name]
            h-=fall*(1.-smooth(a/.74))
        if self.name=='ZAZ':
            h=self.frame.roof-.025*(2*a-1)**6-.014*u*u-.039*u**8
        else:
            h-=.037*u*u+.018*u**6
        return V((x+(.066-.147*a)*u**2,t*w,h))

    def screen_at(self,t,q,front=True):
        # Glass has double curvature between the header and cowl. Side
        # panels reuse its exact boundary rather than approximating a pillar.
        s=self.style
        a=self.glass_foot(s.screen if front else s.tail,t)
        b=self.crown(s.brow if front else s.rear,t)
        v=a.lerp(b,q)
        if self.section and not (not front and self.name in MID_ENGINE):
            # Hermite interpolation of the glass tangent at the roof
            # header prevents the double hump on the fastbacks.
            rise=b.z-a.z
            drop=self.section.roof[int(front)]*.001
            slope=min(1.02*rise,4*drop*abs(b.x-a.x)/(s.brow-s.rear))
            foot=rise*(1.28 if front else .77 if self.name in ('GT3','Panamera') else 1.07)
            v.z+=q*(1-q)*((foot-rise)*(1-q)+(rise-slope)*q)
            v.y+=.008*t*4*q*(1-q)
            return v
        bow=sin(pi*q)
        v.z+=bow*(.017 if self.name=='ZAZ' else .025 if self.sharp else .066 if not self.long else .049)
        if not front and self.name in ('GT3','Panamera'):
            v.z+=bow*.031*q
        v.x+=bow*(1 if front else -1)*(.037-.014*abs(t))
        v.y+=t*bow*.011
        return v
