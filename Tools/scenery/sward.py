"""Rooted undergrowth for the 16 m survey grid and the narrow road shoulders.

Each blade and pebble has a root in the local parameter space of the ground,
plus the offsets of every vertex from that root. The shader maps the root to
one triangle of the survey. Height and wind are applied after this mapping.
"""
from functools import partial
from math import cos, sin, pi, sqrt
from pathlib import Path
from random import Random
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import V,Z,TAU,Finish,export_variants
from herbarium import Colonies,habit,mix,direction,colour

# Species groups share their growth habit and some colours, but differ in
# height, tuft spacing, leaf width, exposed gravel, and flowering density.
# height, gap, blade, fraction of tufts, gravel per square metre, palette
RECIPES={
    'Meadow':  (.42,.345,.023,.98,.74, (0x78823b,0x66732f,0xaab15b,0x8e9643,0xb8a458)),
    'Forest':  (.35,.352,.033,.88,1.23,(0x344d29,0x4f692f,0x718435,0x698542,0x365927)),
    'Alpine':  (.31,.373,.026,.82,2.98,(0x546737,0x7c8242,0x728254,0xaa995a,0x647441)),
    'Snow':    (.18,.474,.021,.24,5.41,(0x86907c,0x80785a,0xb9aa82,0x998759,0x9c9966)),
    'Scree':   (.29,.416,.028,.46,6.32,(0x556642,0x666e31,0x90925f,0x7c833f,0x9e8e54)),
    'Reeds':   (.81,.346,.033,.91,1.12,(0x5f692b,0x657637,0xa0a246,0x9e8646,0xb69e4b)),
    'Strand':  (.38,.476,.024,.47,6.67,(0x797543,0x979751,0xb0a061,0xcead70,0xb1a66a)),
    'Orchard': (.55,.327,.033,1.0,.43,(0x7b9237,0x95a340,0x577222,0x617c28,0xb2bc4e)),
    'Barley':  (.84,.335,.024,1.0,.38,(0x998037,0xcba952,0xe2ba56,0xe7be6b,0x8a8636)),
    'Badlands':(.39,.442,.022,.53,4.29,(0x958348,0xb1944e,0x877036,0xc4b075,0xc0984e)),
    'Sand':    (.34,.524,.026,.31,2.49,(0xc9ab6a,0xc5a34b,0xeac98b,0xb39455,0xae8041)),
    'Common':  (.19,.328,.028,.99,.28, (0x526d32,0x6f8a37,0x789642,0x8a9949,0x739534)),
    'Verge':   (.39,.234,.022,.98,2.89,(0x466328,0x6f7f35,0x95a550,0x91a249,0xcdaf67)),
    'Gravel':  (.32,.268,.022,.62,7.93,(0x9a883c,0xc0a15b,0xa58751,0x9f9745,0x807b41)),
    'Roadcut': (.34,.239,.027,.79,6.71,(0x52602e,0x647733,0x809952,0x88904a,0x9c884c)),
    'Saltgrass':(.45,.273,.022,.79,5.13,(0x706e37,0xadb859,0xc2af57,0xcdaa68,0x849249))
}
EDGES=('Verge','Gravel','Roadcut','Saltgrass')
FARMS=('Orchard','Barley')
ARID=('Gravel','Badlands','Sand')
FLINT=(0x787466,0x82705b,0xb5a181,0x565952,0x746553,0x8e8a7b,0x645646)
SHALE=(0x434444,0x575857,0x5b5c5e,0x6c7170,0x70706d,0x878889,0xaca79b)
IRON=(0x995439,0xaa7347,0xb56037,0xb9825d,0xde9e74,0xe4af71,0x935f3c)
SHELL=(0xbf9770,0xdebc89,0xd8c7ab,0x79766e,0x8f775a,0xbca88a,0xe4cba6)
LEAVES=(0x805832,0x90652e,0x8a7135,0x9f6437,0xad8739,0x7e4e2a,0x554b26)
BLOSSOMS=(0xf1dd97,0xfacd38,0xbf5732,0xf3eac2,0x8874b1,0xd5ccab)

class Mat:
    companions=Colonies

    def __init__(self,m,name):
        self.m=m
        self.name=name
        self.height,self.step,self.width,self.density,self.grit,self.palette=RECIPES[name]
        self.n=m.lod
        self.edge=name in EDGES
        self.farm=name in FARMS
        self.arid=name in ARID
        self.rng=Random(4817+list(RECIPES).index(name)*337)
        self.w,self.h=m.patch_size=(12.,3.5) if self.edge else (16.,16.)
        self.scale=self.w*self.h
        self.roots=(0.,0.)
        self.base=V((0.,0.,0.))
        self.grains=(IRON if name in ('Gravel','Badlands') else SHELL if name in ('Sand','Strand','Saltgrass')
            else SHALE if name in ('Snow','Scree','Roadcut','Alpine') else FLINT)

    def plant(self,x,y):
        self.base=V((x,y,0.))
        self.roots=(x/self.w+.5,y/self.h+.5)

    def finish(self,rgb,follow=.13):
        return Finish(rgb,*self.roots,0.,follow,'Sward')

    def tuft(self,height,tint,sprout):
        r=self.rng
        hscale,breadth,curvature,yaw,number,hues=habit(self.name,r,self.base.x,self.base.y)
        tint=mix(tint,r.choice(hues),r.uniform(.242,.684))
        height*=hscale
        count=(number,min(6,number),5,4,2)[self.n]
        face=self.m.face
        thick=self.width*breadth*(.88,1.36,3.42,7.43,13.)[self.n]
        angle=r.random()*TAU
        for j in range(count):
            theta=angle+j*2.399963+r.uniform(-yaw,yaw)
            axis=direction(theta)
            side=direction(theta+pi*.5)
            bend=r.uniform(.122,.314) if self.farm else r.uniform(.144,.815)
            if self.name in ('Reeds','Barley'): bend*=.504
            bend*=curvature
            h=height*r.uniform(.47,1.19)*(1.07-.351*bend)
            if self.n>1: h*=1.11
            lean=axis*(h*bend)+V((.058*h,.012*h,0.))
            half=side*(thick*r.uniform(.23,.61))
            foot=self.base+axis*(r.uniform(.01,.116)+(.19 if self.n>=2 else 0.))-Z*(.041+.07*bend)
            end=foot+Z*(h+.047)+lean
            f=self.finish(colour(tint,r.uniform(.784,1.173)),.042 if self.farm else .237)
            if self.n==0:
                twist=axis*r.uniform(-.92,.92)*thick
                bottom=foot+lean*.112+Z*(h*.432+.064*bend*h)
                shoulder=foot+lean*.464+Z*(h*.81+.026+.289*bend*h)
                q=half*.798+twist*.42
                k=half*.524+twist*.71
                a,b,c,d,e,g,t=self.m.points((foot-half,foot+half,bottom-q,bottom+q,
                                             shoulder-k,shoulder+k,end))
                face((a,b,d,c),f,smooth=True,weights=(0.,0.,.221,.221))
                face((c,d,g,e),f,smooth=True,weights=(.221,.221,.648,.648))
                face((e,g,t),f,smooth=True,weights=(.648,.648,1.))
            elif self.n==1:
                mid=foot+lean*.31+Z*(h*.71)
                a,b,c,d,t=self.m.points((foot-half,foot+half,mid-half*.72,mid+half*.72,end))
                face((a,b,d,c),f,smooth=True,weights=(0.,0.,.51,.51))
                face((c,d,t),f,smooth=True,weights=(.51,.51,1.))
            else:
                self.m.poly((foot-half,foot+half,end),f,weights=(0.,0.,1.))
        if self.n>1 or not sprout: return
        # A seed spike, awned head of grain or the disk and petals of a
        # meadow flower. Their roots move together, even on a cliff.
        axis=direction(r.random()*TAU)
        side=direction(r.random()*TAU)
        root=self.base-Z*.036
        top=root+Z*(height*r.uniform(.99,1.29))+(axis+V((.34,0.,0.)))*height*.172
        size=side*(.006 if self.n==0 else .01)
        self.m.poly((root-size,root+size,top+size*.6,top-size*.6),self.finish(tint),
                    weights=(0.,0.,.879,.879))
        if self.name in ('Meadow','Verge','Common','Roadcut','Alpine','Forest'):
            bloom=self.finish(r.choice(BLOSSOMS))
            width=r.uniform(.017,.041)
            for j in range(6 if not self.n else 3):
                e=direction(j*TAU/(6 if not self.n else 3))
                z=e.cross(Z)*(.47*width)
                tip=top+(e+Z*r.uniform(-.14,.5))*width
                self.m.poly((top-z*.24,top+z*.24,tip+z*.681,tip-z*.675),bloom,
                            weights=(.882,.882,.879,.879))
            c=top+Z*.004
            self.m.poly(tuple(c+direction(j*pi*.5)*width*.39 for j in range(4)),
                        self.finish(0xeaa329),weights=(.882,)*4)
        else:
            tone=self.finish(r.choice((0xe4c075,0xdbac50,0xcfab63,0xc09a60)))
            for j in range(7 if not self.n else 3):
                p=top-Z*(j*.012)
                q=direction(j*2.399)
                tip=p+(q*.026+Z*.037)
                w=q.cross(Z)*.007
                self.m.poly((p-w,p+w,tip+Z*.012),tone,weights=(.88,)*3)

    def shard(self,scale,c):
        r=self.rng
        m=self.m
        a=r.random()*TAU
        axis=direction(a)*scale
        side=direction(a+pi*.5)*scale*r.uniform(.311,1.087)
        up=Z*scale*r.uniform(.193,.829)
        # Partly buried ellipsoids with broken upper rims and a blunt or
        # chipped edge. Anchor the local +Z to the normal of the soil.
        f=self.finish(c,1.)
        strata=self.finish(colour(c,r.uniform(.683,.854)),1.)
        n=r.randint(5,8) if not self.n else (0,5,4,3,3)[self.n]
        angles=[(i+r.uniform(-.18,.18))*TAU/n for i in range(n)]
        rim=[(axis*cos(t)+side*sin(t))*r.uniform(.68,1.152) for t in angles]
        base=m.points([self.base+u-up*.42 for u in rim])
        top,=m.points((self.base+up+axis*r.uniform(-.38,.329),))
        if not self.n:
            cap=m.points([self.base+v*r.uniform(.51,.926)+up*r.uniform(.37,.87) for v in rim])
            for i in range(n):
                m.face((base[i-1],base[i],cap[i],cap[i-1]),strata if i%3 else f,smooth=i%4!=0)
                m.face((cap[i-1],cap[i],top),f,smooth=i%3!=0)
        else:
            for i in range(n):
                m.face((base[i-1],base[i],top),f)
        # Close small stones too, so the underside of a lip never vanishes.
        m.face(base[::-1],f)

    def broad(self,length,c,dried=False):
        # Fold each leaf along its rib, taper to a point and angle
        # neighbouring petioles independently of the vein.
        r=self.rng
        m=self.m
        root=self.base-Z*(.009 if dried else .03)
        a=r.random()*TAU
        for i in range(1 if dried else 6):
            t=a+i*2.399
            d=direction(t)
            n=d.cross(Z)
            s=length*r.uniform(.577,1.083)
            width=n*s*(.24 if dried else .174)
            height=.083 if dried else r.uniform(.63,1.18)
            middle=root+(d*.47+Z*(height*.81))*s
            tip=root+(d+Z*height)*s
            a0,b0,c0,d0,t0=m.points((root,middle-width,middle+Z*.057*s,middle+width,tip))
            pigment=colour(c,r.uniform(.83,1.12))
            leaf=self.finish(pigment,.982 if dried else .34)
            other=self.finish(colour(pigment,.899),.982 if dried else .34)
            flex=(0.,.02,.01,.032) if dried else (0.,.33,.81,.39)
            m.face((a0,b0,t0,c0),leaf,Z,weights=flex)
            m.face((a0,c0,t0,d0),other,Z,weights=flex)

    def populate(self):
        r=self.rng
        lod=self.n
        pitch=self.step*(1.,1.497,2.517,4.43,7.29)[lod]
        rows=max(1,round(self.h/pitch))
        cols=max(2,round(self.w/pitch))
        for j in range(rows):
            for i in range(cols):
                u=(i+.5+r.uniform(-.448,.448))/cols
                v=(j+.5+r.uniform(-.096 if self.farm else -.45,.096 if self.farm else .45))/rows
                # A denser, shorter row at the edge of the gravel.
                toe=min(1.,v*3.18+.238) if self.edge else 1.
                x,y=(u-.5)*self.w,(v-.5)*self.h
                wave=sin(1.51*x+.729*y+sin(1.5*y))+.69*sin(2.03*y-.74*x)
                if not self.farm and r.random()>self.density+.18*wave:
                    continue
                self.plant(x,y)
                tint=r.choice(self.palette)
                grow=r.uniform(.68,1.26)*(1.+wave*.17)*toe
                h=self.height*grow*(1.,1.,1.07,1.146,1.37)[lod]
                bloom=r.random()<(.496 if self.name=='Barley' else .115)
                self.tuft(h,tint,bloom)
                if lod==0 and self.name in ('Forest','Meadow','Common','Orchard','Verge','Roadcut'):
                    if r.random()<(.48 if self.name=='Forest' else .173):
                        self.broad(r.uniform(.127,.381)*toe,r.choice(self.palette))
        self.companions(self).populate()
        # Sidings and cliff faces retain solid stones in every detail level.
        # In woods add fallen leaves in between the upright fronds.
        count=int(self.scale*self.grit*(1.,.413,.139,.043,.013)[lod])
        for _ in range(count):
            self.plant(r.uniform(-.5,.5)*self.w,r.uniform(-.5,.5)*self.h)
            coarse=self.name in ('Scree','Snow','Badlands','Roadcut')
            dia=.052 if self.edge else .101
            if coarse: dia*=1.827
            elif self.name in ('Common','Orchard','Barley','Verge'): dia*=.42
            size=(.142+1.486*r.random()**1.92)*dia*(1.,1.36,2.6,3.79,4.97)[lod]
            self.shard(size,r.choice(self.grains))
            if not lod and self.name in ('Forest','Verge','Meadow','Common','Alpine','Roadcut'):
                for _ in range(4):
                    self.plant(r.uniform(-.5,.5)*self.w,r.uniform(-.5,.5)*self.h)
                    self.broad(r.uniform(.09,.257),r.choice(LEAVES),True)
        # A dry low density patch should still have a readable far silhouette.
        if len(self.m.faces)<6:
            self.plant(.1,.17)
            self.tuft(.29,self.palette[0],False)
            self.shard(.16,self.grains[0])

def build(name,m):
    Mat(m,name).populate()

if __name__=='__main__':
    only=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    export_variants('Cover',{name:(partial(build,name),5) for name in RECIPES},only)
