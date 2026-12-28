"""Fine meadow, understory and scree meshes for the virtual geometry path.

The small plants of an island plot live in UV space. Every grass blade
gets its own planting coordinate, even inside a tussock. It therefore
lands on the correct triangle on a steep side slope. Colour, bend and
seed type are shared within a patch instead of changing every blade.
"""
from pathlib import Path
from math import sin,cos,sqrt,pi
from functools import partial
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import V,Z,TAU,export_variants
from sward import Mat,RECIPES,LEAVES
from herbarium import Colonies,direction,colour,mix,habit

# Numbers of perennial crowns and low ground shoots per m2, probability
# of a flowering stem on the principal tuft, colonies per base unit, grit.
MIXES={
    'Meadow':   (19.,79.,.149,2.86,2.17),
    'Forest':   (15.,71.,.127,3.49,2.71),
    'Alpine':   (17.,72.,.087,3.11,3.17),
    'Snow':     ( 6.,18.,.031,3.33,3.96),
    'Scree':    (11.,37.,.074,3.77,3.81),
    'Reeds':    (16.,74.,.192,2.88,2.64),
    'Strand':   (13.,39.,.072,2.83,2.48),
    'Orchard':  (18.,82.,.114,2.62,3.13),
    'Barley':   (21.,63.,.589,2.15,2.66),
    'Badlands': (12.,33.,.113,3.82,4.23),
    'Sand':     ( 7.,21.,.093,3.76,4.47),
    'Common':   (20.,82.,.054,2.38,2.17),
    'Verge':    (37.,128.,.188,5.15,4.42),
    'Gravel':   (22.,61.,.153,5.34,4.57),
    'Roadcut':  (34.,124.,.119,5.38,4.31),
    'Saltgrass':(31.,95.,.117,4.27,4.46),
}

class ColonyBank(Colonies):
    def cushion(self,key):
        # A colony of lobed cushions, each planted on its own triangle.
        # The lower rim penetrates the soil and the spores follow the
        # local moss surface, including on a steep scree face.
        r=self.r
        q=self.mat
        lichen=key=='lichen'
        wide=self.scale*r.uniform(.126,.291)
        pigment=r.choice((0x918e67,0xa99c62,0x8b8966)) if lichen else r.choice(
            (0x5b6334,0x666c31,0x546a34,0x46582f))
        px,py=q.base.x,q.base.y
        n=9 if lichen else 11
        group=r.randint(5,9)
        for j in range(group):
            pos=direction(j*2.39996)*wide*(j/group)**.571
            q.anchor(px+pos.x,py+pos.y)
            size=wide*r.uniform(.392,.726)*(1.-.531*j/group)
            up=size*(r.uniform(.093,.211) if lichen else r.uniform(.236,.556))
            y=r.uniform(.476,1.071)
            tint=colour(pigment,r.uniform(.829,1.166))
            seed=j*.461
            rim=[]
            for i in range(n):
                t=(i+r.uniform(-.181,.182))*TAU/n
                rim.append(V((cos(t),sin(t)*y,0.))*size*(.908+.133*sin(3.*t+seed)+r.uniform(-.08,.112)))
            centre=q.base
            low=self.m.points(centre+v*1.057-Z*max(.052,size*.619) for v in rim)
            foot=self.m.points(centre+v+Z*up*r.uniform(.027,.194) for v in rim)
            top=[centre+v*r.uniform(.429,.78)+Z*up*r.uniform(.579,.964) for v in rim]
            brow=self.m.points(top)
            mid=centre+Z*up
            peak,=self.m.points((mid,))
            for i in range(n):
                def paint(level):
                    return self.coat(colour(tint,r.uniform(.891,1.121)*level),.926)
                self.m.face((low[i-1],low[i],foot[i],foot[i-1]),paint(.638),smooth=True)
                self.m.face((foot[i-1],foot[i],brow[i],brow[i-1]),paint(.876),smooth=True)
                self.m.face((brow[i-1],brow[i],peak),paint(1.082),Z,smooth=True)
                if lichen or i%2: continue
                origin=mid.lerp(top[i],r.uniform(.33,.977))-Z*.004
                d=direction(i*2.39996)*r.uniform(.002,.008)
                side=d.cross(Z)
                end=origin+Z*r.uniform(.009,.048)+side
                for a in (d,side):
                    self.m.poly((origin-a,origin+a,end),paint(1.339),weights=(0.,0.,.047))
            self.m.face(low[::-1],self.coat(colour(tint,.472),.926))
        q.plant(px,py)

    def blade(self,start,end,width,axis,c,curve=.18,root=0.,tip=.78,rounder=False):
        # Preserve a thin ridge and a curved tip even for the longer desert
        # blades. Tiny leaflets use the short path to avoid excess overdraw.
        d=end-start
        if d.length<.136 or width<.009:
            return super().blade(start,end,width,axis,c,curve,root,tip,rounder)
        rows=7 if d.length>.263 else 4
        normal=d.cross(axis).normalized()
        if normal.z<0.: normal=-normal
        bend=curve*d.length
        twist=sin(d.x*37.-d.y*33.+c*.017)*.621
        previous=None
        for i in range(rows+1):
            t=i/rows
            stem=start+d*t+Z*(bend*sin(pi*t)+(.027 if rounder else .013)*d.length*t*t*(1.-t))
            u=axis*cos(twist*t)+normal*sin(twist*t)
            profile=(.028+sin(pi*t)**.716) if rounder else (.601+.41*sin(pi*t))*(1.-.963*t**2.396)
            w=width*profile
            edge=stem+normal*w*(.274 if rounder else .461)
            row=self.m.points((edge-u*w,stem,edge+u*w))
            b=root+(tip-root)*t
            if previous:
                for j in (0,1):
                    mat=self.coat(colour(c,(.731+.387*t)*(.921+j*.143)))
                    self.m.face((previous[j],previous[j+1],row[j+1],row[j]),
                        mat,normal,True,weights=(a,a,b,b))
            a=b
            previous=row

    def populate(self):
        q=self.mat
        super().populate(MIXES[q.name][3],1.061 if q.edge else .937)

class FineMat(Mat):
    companions=ColonyBank
    def __init__(self,m,name):
        super().__init__(m,name)
        self.crowns,self.lawn,self.spikes,self.clusters,self.chips=MIXES[name]
        self.gravel=self.name in ('Gravel','Scree','Snow','Badlands','Roadcut','Alpine')
        self.tall=self.name in ('Reeds','Barley','Orchard','Verge')
        self.narrow=self.name in ('Meadow','Forest','Orchard','Verge','Alpine','Common')
        self.blades=self.heads=self.stones=0

    def anchor(self,x,y):
        # Wrap the jitter from an edge clump onto the opposite edge.
        # Clamping instead produces a conspicuous line of rooted shoots.
        self.plant((x+.5*self.w)%self.w-.5*self.w,(y+.5*self.h)%self.h-.5*self.h)

    def thread(self,height,width,reach,theta,tint,short=False):
        r=self.rng
        m=self.m
        d=direction(theta)
        n=d.cross(Z)
        fall=r.uniform(.036,.313)+reach*.287
        bend=d*(height*reach)
        sway=n*(height*r.uniform(-.137,.125))
        twist=r.uniform(-1.205,1.235)
        face=r.uniform(-.72,.67)
        origin=self.base-Z*(.019 if short else .027)
        follow=.726 if short else .283 if self.edge else (.074 if self.farm else .182)
        finish=self.finish(tint,follow)
        k=2 if short else 5 if self.edge else 4
        low=None
        flex=0.
        for i in range(k):
            t=(i/k)**.919
            # Drooping tips, raised blades near their foot, a slight twist.
            center=origin+Z*(height*t*(1.18-fall*t*t))+bend*(t*(.13+.87*t))+sway*t
            roll=face+twist*t
            offset=(n*cos(roll)+d*sin(roll))*(width*(1.-.29*t-.51*t*t))
            a,b=m.points((center-offset,center+offset))
            weight=t*t*(.45 if short else 1.)
            if low:
                m.face((*low,b,a),finish,smooth=True,weights=(flex,flex,weight,weight))
            flex=weight
            low=(a,b)
        tip,=m.points((origin+Z*(height*(1.18-fall))+bend+sway,))
        m.face((*low,tip),finish,smooth=True,weights=(flex,flex,.573 if short else 1.))
        self.blades+=1

    def plume(self,tint,height,theta,awn):
        # Pair thin bracts on a nodding rachis; hare's-tail,
        # barley and wild oat each have a different seed silhouette.
        r=self.rng
        d=direction(theta)
        n=Z.cross(d)
        top=self.base+Z*height+d*(height*r.uniform(.064,.312))
        stem=top-Z*(height*.106)-d*(height*.172)
        root=self.base-Z*.043
        size=.0029 if self.edge else .0034
        for u in (d,n):
            w=u*size
            self.m.poly((root-w,root+w,stem+w*.74,stem-w*.74),self.finish(tint),
                        weights=(0.,0.,.693,.693))
            self.m.poly((stem-w*.74,stem+w*.74,top+w*.52,top-w*.52),self.finish(tint),
                        weights=(.693,.693,.927,.927))
        tone=mix(r.choice((0xb2904a,0xc4af69,0xb38343,0xc7ac6f,0xe0c382)),tint,.321)
        lobes=r.randint(8,13) if awn else r.randint(5,8)
        for i in range(lobes):
            x=(i+.43)/lobes
            foot=stem.lerp(top,x)
            axis=direction(theta+i*2.399)
            s=axis.cross(Z)
            length=height*r.uniform(.027,.057)
            q=length*(axis*(.544 if awn else 1.132)+Z*(1. if awn else .363))
            end=foot+q
            h=foot+q*.57+Z*(length*.096)
            span=s*min(.005,length*.193)
            paint=self.finish(colour(tone,r.uniform(.82,1.054)))
            a=.693+x*.234
            b=min(.974,a+.029)
            self.m.poly((foot,h-span,end,h+span),paint,weights=(a,b,b,b))
            if awn or self.edge:
                tip=end+q*r.uniform(.736,1.471)
                self.m.poly((end-span*.31,end+span*.31,tip),paint,weights=(b,b,b+.018))
        self.heads+=1

    def patch(self,u,v,short):
        r=self.rng
        x=(u-.5)*self.w
        y=(v-.5)*self.h
        wave=sin(.929*x+.774*y+sin(1.927*y))+.61*cos(1.789*y-1.013*x)
        skirt=min(1.,.628+v*2.368) if self.edge else 1.
        lush=self.density+.105*wave+(.083 if short else .023)
        if not self.farm and r.random()>lush: return
        scale,breadth,bend,spread,blades,colours=habit(self.name,r,x,y)
        tint=mix(r.choice(self.palette),r.choice(colours),r.uniform(.349,.784))
        # Inland fields alternate sun-bleached patches with younger grass.
        old=.093+.182*max(.0,wave)+.053*sin(x+y*.417)
        tint=mix(tint,0xac8b4f if self.arid or self.farm else 0xaa9659,old)
        if self.name in ('Alpine','Meadow','Forest','Verge','Common'):
            tint=mix(tint,r.choice((0x42642e,0x516832,0x7c913e,0x8e933f)),.376 if wave<.7 else .103)
        height=self.height*r.uniform(.639,1.162)*(1.+wave*.139)*skirt
        height=min(height*scale,1.2 if self.tall else .832)
        count=3 if short else blades+3
        phase=r.random()*TAU
        for j in range(count):
            angle=phase+j*2.3999632+r.uniform(-spread,spread)
            radius=r.uniform(.002,.079) if not short else r.uniform(.002,.046)
            self.anchor(x+cos(angle)*radius,y+sin(angle)*radius)
            reaching=r.uniform(.19,.925)*bend
            if self.name=='Reeds' or self.farm: reaching*=.469
            if short: reaching=r.uniform(.481,1.06)
            h=height*r.uniform(.553,1.237)*(1.-.205*reaching)
            if short: h=min(.221,h*.581)
            # Several low blades splay over the bed; the centre stays upright.
            if not short and j%5==1:
                reaching=min(1.134,reaching*1.42+.132)
                h*=.738
            width=self.width*breadth*r.uniform(.139,.337)
            if short: width*=1.461 if self.narrow else 1.238
            color=colour(tint,r.uniform(.694,1.028) if short else r.uniform(.882,1.166))
            self.thread(max(.078,h),max(.00194,width),reaching,angle,color,short)
        if short: return
        if r.random()<self.spikes:
            self.anchor(x,y)
            self.plume(tint,height*r.uniform(1.067,1.337),phase,self.farm or r.random()<.32)
        if self.narrow and r.random()<(.198 if self.name=='Forest' else .065):
            self.anchor(x,y)
            self.broad(r.uniform(.115,.257)*skirt,tint)

    def talus(self):
        # Elongated drifts of broken stone. Grading runs from the biggest
        # mineral at the centre to small grit, lichen and leaf litter.
        r=self.rng
        target=int(self.scale*self.grit*self.chips)
        while self.stones<target:
            c=r.choice(self.grains)
            a=direction(r.random()*TAU)
            b=a.cross(Z)
            core=V((r.uniform(-.5,.5)*self.w,r.uniform(-.5,.5)*self.h,0.))
            radius=r.uniform(.132,.412) if self.gravel else r.uniform(.065,.257)
            if self.name in ('Barley','Verge','Common','Orchard'): radius*=.334
            elif self.edge: radius*=.537
            elif self.name=='Strand': radius*=.629
            count=r.randint(3,16)
            for j in range(count):
                t=j/count
                pos=core+(a*r.uniform(-1.614,2.771)+b*r.uniform(-1.1,.984))*radius*(t*3.)
                self.anchor(pos.x,pos.y)
                size=radius*r.uniform(.37,.985)*(.993-.86*sqrt(t))
                self.shard(max(.017,size),colour(c,r.uniform(.719,1.163)))
                self.stones+=1
        if self.name in ('Forest','Meadow','Roadcut','Verge','Alpine','Orchard','Common'):
            for _ in range(int(self.scale*(2.64 if self.name=='Forest' else .624))):
                x,y=r.random()*self.w,r.random()*self.h
                count=r.randint(2,7)
                for j in range(count):
                    self.anchor(x+r.uniform(-.39,.389),y+r.uniform(-.26,.284))
                    self.broad(r.uniform(.066,.191),r.choice(LEAVES),True)

    def populate(self):
        r=self.rng
        for density,short in ((self.crowns,False),(self.lawn,True)):
            step=1/sqrt(density)
            rows=round(self.h/step)
            cols=round(self.w/step)
            jitter=.113 if self.farm and not short else .481
            for j in range(rows):
                for i in range(cols):
                    u=(i+.5+r.uniform(-.479,.479))/cols
                    v=(j+.5+r.uniform(-jitter,jitter))/rows
                    self.patch(u,v,short)
        self.companions(self).populate()
        self.talus()
        print('RIVWAY BED',self.name,self.blades,'blades',self.heads,'panicles',self.stones,
              'stones',sum(len(f)-2 for f in self.m.faces),'triangles',flush=True)

def grow(m,name):
    FineMat(m,name).populate()

if __name__=='__main__':
    assert MIXES.keys()==RECIPES.keys()
    only=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    export_variants('Sward',{name:(partial(grow,name=name),1) for name in MIXES},only)
