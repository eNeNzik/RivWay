"""Plant habits for a survey parcel, in metres at real scale.

These are rooted solids or folded ribbons. Every leaflet, petal and spike
on a plant gets the same survey coordinate and matching flex at its joint.
Clusters follow different moisture and light niches within one parcel.
"""
from math import cos, sin, pi, sqrt
from random import Random
from kit import V, Z, TAU

# Each community has ground cover, taller companions and scattered accents.
# The first two columns dominate. In fields the grain still forms rows.
COMMUNITIES = {
    'Forest':    ('moss wood_sorrel ivy', 'lady_fern bracken bilberry', 'foxglove strawberry wood_anemone'),
    'Meadow':    ('clover plantain buttercup', 'daisy yarrow sorrel', 'cornflower chicory vetch'),
    'Alpine':    ('moss stonecrop saxifrage', 'bilberry heather', 'lupine gentian yarrow'),
    'Snow':      ('lichen gravelwort', 'saxifrage stonecrop', 'gentian'),
    'Scree':     ('lichen moss stonecrop', 'juniper heather', 'saxifrage yarrow'),
    'Reeds':     ('marsh_clover mint', 'cattail rush horsetail', 'iris loosestrife meadowsweet'),
    'Strand':    ('sea_kale sea_thrift', 'saltbush sand_sedge', 'sea_holly sea_thrift'),
    'Barley':    ('chickweed clover', 'brome oat', 'poppy cornflower chamomile'),
    'Orchard':   ('clover ground_ivy dandelion', 'chamomile vetch', 'poppy wild_mustard chicory'),
    'Badlands':  ('stonecrop gravelwort', 'agave sage rabbitbrush', 'yucca desert_poppy'),
    'Sand':      ('gravelwort sand_sedge', 'agave sage saltbush', 'yucca desert_poppy'),
    'Common':    ('clover ground_ivy plantain', 'daisy dandelion', 'chicory chamomile'),
    'Verge':     ('clover plantain moss', 'sorrel vetch yarrow', 'daisy thistle buttercup'),
    'Gravel':    ('gravelwort stonecrop', 'sage rabbitbrush', 'desert_poppy sand_sedge'),
    'Roadcut':   ('moss ivy lichen', 'bracken heather juniper', 'foxglove saxifrage'),
    'Saltgrass': ('sea_thrift sea_kale gravelwort', 'saltbush sand_sedge', 'sea_holly chamomile')
}
# Height, leaf breadth, bend, yaw range, blade count and associated grasses.
# Select several species per patch, rather than just recolouring a blade.
GRASS = {
    'bent':   (.91,.79,1.31,.43, 10,(0x708632,0x8e9d42,0xa2a954)),
    'fescue': (.78,.58, .69,.42, 14,(0x526b4a,0x78927b,0x628353)),
    'oat':    (1.28,.83,.74,.26, 8,(0xb69e48,0x988941,0xbcad65)),
    'tuft':   (.86,1.37,1.46,.51,9,(0x53642d,0x648332,0x90a353)),
    'sedge':  (1.18,1.25,1.06,.37,10,(0x748d39,0x516133,0x74904a)),
    'reed':   (1.36,1.09,.50,.12,7,(0xb1a45d,0x927c31,0x82913e)),
    'rye':    (1.12,.85,.77,.23,11,(0x90a244,0x7d9643,0xb3b45c)),
    'needle': (.62,.67, .48,.29,11,(0x848842,0x80794b,0xafa160)),
    'wheat':  (1.03,1.16,.43,.12,9,(0xcdac57,0xe2bd78,0xb39149)),
    'steppe': (1.05,.95,1.29,.29,8,(0xb09749,0xb0a06a,0x90833e)),
    'lyme':   (1.17,1.34, .87,.46,9,(0x899864,0x898c55,0xb3a664)),
    'brome':  (1.31,.71,.78,.42,8,(0x7e8a35,0xb2a655,0x929745))
}
BANDS = {
    'Meadow':'bent rye oat brome tuft', 'Forest':'tuft sedge bent fescue',
    'Alpine':'fescue needle tuft brome', 'Snow':'needle fescue',
    'Scree':'needle fescue steppe', 'Reeds':'reed sedge sedge bent',
    'Strand':'lyme needle steppe', 'Orchard':'rye rye bent tuft brome',
    'Barley':'wheat wheat wheat oat brome', 'Badlands':'needle steppe oat',
    'Sand':'steppe needle lyme', 'Common':'bent rye tuft',
    'Verge':'bent rye oat fescue brome', 'Gravel':'steppe needle oat',
    'Roadcut':'needle fescue bent tuft', 'Saltgrass':'lyme steppe sedge'
}
# Companion groups per 100 m², independent of the small blade lattice.
DENSITY = dict(Meadow=93,Forest=133,Alpine=87,Snow=17,Scree=46,Reeds=77,Strand=48,
               Barley=28,Orchard=72,Badlands=41,Sand=24,Common=92,
               Verge=152,Gravel=73,Roadcut=144,Saltgrass=84)


def direction(a):
    return V((cos(a),sin(a),0.))


def colour(rgb,brightness):
    return sum(max(1,min(255,round(((rgb>>k)&255)*brightness)))<<k for k in (0,8,16))


def mix(a,b,t):
    return sum(round((((a>>k)&255)*(1-t)+((b>>k)&255)*t))<<k for k in (0,8,16))


def habit(name,r,x,y):
    species=BANDS[name].split()
    patch=sin(x*.79+y*.446)+sin(y*1.84+cos(x*.42))
    # A patch of like plants with some self-seeded interlopers.
    t=.5+.197*patch+r.uniform(-.21,.21)
    key=species[min(len(species)-1,max(0,int(t*len(species))))]
    return GRASS[key]


class Colonies:
    def __init__(self,mat):
        self.mat=mat
        self.m=mat.m
        self.n=mat.n
        self.r=Random(715921+list(COMMUNITIES).index(mat.name)*17891)
        self.bank=mat.edge
        self.tallies={}
        self.follow=.315 if self.bank else .191
        self.seed=direction(self.r.random()*TAU)

    def coat(self,c,follow=None):
        return self.mat.finish(c,self.follow if follow is None else follow)

    def strip(self,a,b,width,c,root=0.,tip=.78,side=None):
        if side is None:
            d=(b-a).normalized()
            side=d.cross(self.seed)
            if side.length_squared<.02: side=d.cross(Z)
            side.normalize()
        w=side*width
        self.m.poly((a-w,a+w,b+w*.51,b-w*.51),self.coat(c),weights=(root,root,tip,tip))

    def blade(self,start,end,width,axis,c,curve=.18,root=0.,tip=.78,rounder=False):
        # Separate faces along the midrib catch different sky and sun
        # colours. Bend along the length and tip, never billboard.
        d=end-start
        rib=start+d*.527+Z*(curve*d.length)
        span=axis*width
        if self.n>=1:
            self.m.poly((start,rib+span,end,rib-span),self.coat(c),Z,
                        weights=(root,(root+tip)*.5,tip,(root+tip)*.5))
            return
        mid=(root+tip)*.5
        a=start
        b=rib-span
        g=rib+span
        m=rib+Z*width*.237
        bend=end*.81+rib*.19-Z*(width*.168)
        h=span*(.716 if rounder else .402)
        u,v,t,l,o,p,q=self.m.points((a,b,m,g,bend-h,bend+h,end))
        co=self.coat(c)
        shade=self.coat(colour(c,.836))
        self.m.face((u,v,t),shade,Z,weights=(root,mid,mid))
        self.m.face((u,t,l),co,Z,weights=(root,mid,mid))
        self.m.face((v,o,q,t),shade,Z,weights=(mid,tip,tip,mid))
        self.m.face((t,q,p,l),co,Z,weights=(mid,tip,tip,mid))

    def reed(self,key):
        r=self.r
        brown=key=='cattail'
        h=self.scale*r.uniform(.82,1.49)*(1.29 if brown else .89)
        top=self.base+Z*h+self.seed*h*.065
        self.strip(self.base,top,.008*self.scale,0x596627,0.,.934)
        for j in range((3 if self.n else 7) if key!='horsetail' else 4):
            angle=j*2.399
            d=direction(angle)
            stem=.137+j*.081
            foot=self.base.lerp(top,stem)
            width=(.006 if key=='horsetail' else .014)*self.scale
            tip=foot+(d*r.uniform(.111,.39)+Z*r.uniform(.068,.533))*h
            self.blade(foot,tip,width,d.cross(Z),r.choice((0x576923,0x6e7931,0x829538)),
                       .155,stem*.935,min(.914,stem+.277))
        if brown:
            # Ribbed cylinder around a stem with a distinct bare tip.
            down=top-Z*(h*.224)
            for i in range(6 if not self.n else 3):
                a=direction(i*TAU/(6 if not self.n else 3))*.021*self.scale
                b=direction((i+1)*TAU/(6 if not self.n else 3))*.021*self.scale
                self.m.poly((down+a,down+b,top+b*.78,top+a*.78),
                    self.coat(r.choice((0x744023,0x865637,0x5e3c1d))),weights=(.76,.76,.934,.934))
            self.strip(top,top+Z*h*.064,.0038,0x793c1d,.934,.992)

    def fern(self,key):
        r=self.r
        h=self.scale*(.55 if key=='lady_fern' else .438)
        angle=r.random()*TAU
        for j in range(3 if self.n else 5):
            d=direction(angle+j*2.399)
            n=d.cross(Z)
            size=h*r.uniform(.79,1.22)
            tint=r.choice((0x456c28,0x548135,0x658637,0x719436))
            def frond(t):
                return self.base+(d*(t*(.536+.614*t))+Z*(1.746*t-1.172*t*t))*size
            self.strip(frond(0.),frond(.5),.006,0x708d37,0.,.471,n)
            self.strip(frond(.5),frond(1.),.004,tint,.471,.851,n)
            count=4 if self.n else (9 if key=='lady_fern' else 7)
            for k in range(count):
                t=.162+.831*k/count
                joint=frond(t)
                breadth=(.294-.146*t)*sin(.384+2.67*t)*size
                for side in (-1,1):
                    x=n*side
                    target=joint+(x+d*(.114+.516*t)+Z*r.uniform(-.26,.276))*breadth
                    wide=(d-Z*.252)*(.093 if not self.n else .216)*breadth
                    flex=.885*t
                    m=(joint+target)*.5+Z*breadth*.12
                    self.m.poly((joint,m-wide,target,m+wide),self.coat(colour(tint,r.uniform(.87,1.13))),
                                Z,weights=(flex,flex+.035,flex+.079,flex+.035))

    def shamrock(self,key):
        r=self.r
        h=self.scale*r.uniform(.121,.216)
        tints=(0x567f2a,0x588238,0x437128,0x658e46) if key!='wood_sorrel' else (0x567c25,0x87ad32,0x5d8e2c)
        for j in range(2 if self.n else 4):
            d=direction(j*2.399)
            crown=self.base+(d*r.uniform(.136,.62)+Z*r.uniform(.61,1.29))*h
            self.strip(self.base,crown,.0027,0x668339,0.,.239)
            for k in range(3):
                leaf=direction(2.0944*k+j)
                size=h*r.uniform(.202,.351)
                tip=crown+(leaf+Z*r.uniform(-.135,.259))*size
                self.blade(crown,tip,size*.462,leaf.cross(Z),r.choice(tints),.083,.239,.341,True)

    def cushion(self,key):
        # Lichen, small rosettes and moss hummocks hug the tilted rock.
        r=self.r
        wide=self.scale*r.uniform(.18,.399)
        c=r.choice((0x878659,0x9c9854,0xa7a276)) if key=='lichen' else r.choice((0x495e20,0x657329,0x53712c))
        self.follow=.931
        centre=self.mat.base+Z*(wide*.08)
        n=5 if self.n else 9
        edge=[direction(i*TAU/n)*wide*r.uniform(.738,1.24) for i in range(n)]
        mid=centre+Z*wide*.266
        rim=[centre+d*.662+Z*wide*r.uniform(.042,.207) for d in edge]
        for j in range(n):
            c1=colour(c,r.uniform(.928,1.134))
            self.m.poly((rim[j-1],rim[j],mid),self.coat(c1),Z)
            self.m.poly((centre+edge[j-1]-Z*.073,centre+edge[j]-Z*.073,rim[j],rim[j-1]),
                        self.coat(colour(c1,.837)),Z)
            if self.n or key=='lichen': continue
            origin=rim[j].lerp(mid,r.random())
            for k in range(3):
                d=direction(j+k*2.394)
                self.m.poly((origin-d*.011,origin+d*.011,origin+d*.014+Z*r.uniform(.022,.047)),
                            self.coat(colour(c,1.18)),weights=(0.,0.,.101))

    def spike(self,key):
        r=self.r
        high,petals={
            'foxglove':(.84,(0xb54782,0xe398a9,0xe9cadc)),
            'lupine':(.81,(0x744094,0x734fbf,0x6863bf)),
            'loosestrife':(.91,(0xca5e94,0xab3568)),
            'heather':(.36,(0xb2799b,0xd097b1)),
            'vetch':(.39,(0x6c5ab8,0x9c77d7)),
            'yucca':(.83,(0xebecca,0xded5ab,0xfdf7d8)),
            'oat':(.92,(0xe5be75,0xc29043)),
            'brome':(.86,(0xb79d52,0xcdaf71))
        }[key]
        h=self.scale*high
        head=self.base+(self.seed*.176+Z)*h
        self.strip(self.base,head,.0043*self.scale,0x607035,0.,.92)
        angle=r.random()*TAU
        for j in range(3 if self.n else 8):
            u=j/(3 if self.n else 8)
            along=direction(angle+j*2.399)
            n=along.cross(Z)
            t=.577+.431*u
            p=self.base.lerp(head,t)
            length=h*(.094-.054*u)
            tip=p+(along*.9+Z*(-.461 if key=='foxglove' else .79))*length
            tint=r.choice(petals)
            self.blade(p,tip,length*.29,n,tint,.119,.91*t,.91*t+.057,True)
            if key=='foxglove' or key=='lupine':
                above=Z*length*.26
                self.m.poly((p+above*.16,tip+above+along*length*.211,tip+n*length*.392,tip-above),
                        self.coat(colour(tint,1.192)),weights=(t*.91,)*4)

    def bloom(self,key):
        r=self.r
        # Outer petals, central disc, petal count and height in metres.
        flower,core,count,h={
            'wood_anemone':(0xf7f3ed,0xf9c441,6,.249),'strawberry':(0xeeeadd,0xeec553,5,.197),
            'buttercup':(0xffce21,0xe89412,5,.363),'daisy':(0xfaf5da,0xffb50c,11,.432),
            'yarrow':(0xe4d2b1,0xd49c42,6,.574),'cornflower':(0x496bdd,0x46498b,9,.611),
            'chicory':(0x92b4ff,0xb7d4ff,13,.592),'gentian':(0x566dbc,0x948a63,5,.188),
            'iris':(0x8562d2,0xf4c152,6,.658),'meadowsweet':(0xf7f1c6,0xe7c89a,6,.639),
            'sea_thrift':(0xea91b2,0xe1b8b3,6,.244),'poppy':(0xe1361c,0x301f26,4,.628),
            'chamomile':(0xf7efcf,0xe7ac1f,9,.376),'desert_poppy':(0xfd930f,0xcf5f0a,5,.283),
            'wild_mustard':(0xf5d62e,0xeeb323,4,.472),'dandelion':(0xffcf03,0xf8a310,13,.247),
            'thistle':(0xa44f95,0xd88dbe,9,.558),'saxifrage':(0xe9d8cc,0xf1a435,5,.212),
            'sea_holly':(0x728cb6,0x677594,8,.419)
        }[key]
        terminal=self.base+(Z+self.seed*.341)*(h*self.scale)
        self.strip(self.base,terminal,.0031*self.scale,0x64752b,0.,.89)
        clusters=1 if self.n or key not in ('yarrow','meadowsweet','wild_mustard') else 5
        for k in range(clusters):
            p=terminal
            if k:
                p=terminal+direction(k*2.399)*.047-Z*r.uniform(.004,.02)
                self.strip(terminal-Z*.061,p,.0014,0x899134,.765,.89)
            petals=min(4,count) if self.n else count
            radius=self.scale*r.uniform(.033,.055)*(.482 if clusters>1 else 1.)
            if key in ('poppy','iris','desert_poppy'): radius*=1.263
            if key=='dandelion': radius*=.627
            cupped=key in ('sea_thrift','iris','poppy','gentian','thistle','sea_holly','desert_poppy')
            for j in range(petals):
                d=direction(j*TAU/petals)
                n=d.cross(Z)*(pi*radius/petals)
                w=radius*((.381 if cupped else -.115)+r.uniform(-.114,.215))
                a=p+d*radius*.213
                b=p+d*radius*r.uniform(.816,1.112)+Z*w
                c=colour(flower,r.uniform(.843,1.079))
                self.m.poly((a-n*.173,b-n*.729,b+n*.729,a+n*.173),self.coat(c),Z,
                            weights=(.89,.89,.89,.89))
                if self.n: continue
                self.m.poly((b-n*.729,b+n*.729,b+d*radius*.174+Z*radius*.078),
                            self.coat(colour(c,1.087)),Z,weights=(.89,)*3)
            heart=p+Z*(radius*.067)
            disk=[heart+direction(j*TAU/6)*radius*.33 for j in range(6)]
            self.m.poly(disk,self.coat(core),Z,weights=(.89,)*6)

    def rosette(self,key):
        r=self.r
        # Fleshy, waxy leaves on exposed rock, contrasting with soft,
        # drooping spring greens below trees and alongside watercourses.
        kind={
            'stonecrop':(.146,.235,.411,0x7e894f),
            'gravelwort':(.129,.082,.692,0x887333),
            'agave':(.42,.141,.87,0x708264),
            'yucca':(.36,.047,1.611,0x7f924d),
            'sea_kale':(.289,.389,.32,0x548368),
            'sea_holly':(.27,.142,.59,0x678b82),
            'sand_sedge':(.306,.044,1.17,0xab9c62),
            'ground_ivy':(.196,.271,.227,0x4d812e),
            'ivy':(.271,.291,.283,0x49702b),
            'sorrel':(.262,.257,.61,0x617c28),
            'chickweed':(.143,.276,.31,0x76913c),
            'plantain':(.244,.206,.443,0x5d7927),
            'iris':(.229,.083,1.542,0x587533),
            'dandelion':(.194,.137,.256,0x5a7723),
            'foxglove':(.226,.232,.37,0x436526),
            'gentian':(.153,.181,.21,0x507222)
        }
        radius,width,rise,pigment=kind.get(key,(.167,.16,.461,0x577630))
        point=key in ('agave','yucca','sand_sedge','iris','sea_holly','gravelwort')
        angle=r.random()*TAU
        n=4 if self.n else 11 if point else 7
        for j in range(n):
            d=direction(angle+j*2.399)
            side=d.cross(Z)
            u=j/n
            s=radius*self.scale*r.uniform(.74,1.138)
            a=(1.14-.769*u)
            end=self.base+(d*a+Z*(rise*(.57+u*u*r.uniform(1.,2.))))*s
            c=colour(pigment,r.uniform(.822,1.251))
            flex=.127 if point else .316
            curve=.031 if point else .186
            self.blade(self.base,end,s*width,side,c,curve,0.,flex,not point)

    def shrub(self,key):
        r=self.r
        height,leaf,spread,tint={
            'rabbitbrush':(.432,.023,1.12,0xa89558),
            'sage':(.331,.049,1.17,0x879170),
            'saltbush':(.419,.068,1.412,0x71835b),
            'mint':(.364,.058,.604,0x69923b),
            'juniper':(.387,.043,1.334,0x4a663d),
            'bilberry':(.419,.065,.791,0x496225)
        }[key]
        for j in range(3 if self.n else 6):
            d=direction(2.399*j)
            stem=self.base+(d*spread*r.uniform(.172,.86)+Z*r.uniform(.471,1.236))*height*self.scale
            self.strip(self.base,stem,.0048,0x625030,0.,.583)
            n=4 if self.n else 8
            for k in range(n):
                u=.324+.623*k/n
                base=self.base.lerp(stem,u)
                axis=direction(j+k*2.399)
                length=leaf*self.scale*r.uniform(.871,1.629)
                tip=base+(axis+Z*.5)*length
                self.blade(base,tip,.382*length,axis.cross(Z),colour(tint,r.uniform(.797,1.26)),
                           .089,u*.583,u*.583+.096,True)

    def plant(self,x,y,key,scale):
        self.mat.plant(x,y)
        self.base=self.mat.base-Z*.031
        self.seed=direction(self.r.random()*TAU)
        self.follow=.376 if self.bank else .191
        self.scale=scale
        self.tallies[key]=self.tallies.get(key,0)+1
        if key in ('lady_fern','bracken'): self.fern(key)
        elif key in ('moss','lichen'): self.cushion(key)
        elif key in ('clover','marsh_clover','wood_sorrel'): self.shamrock(key)
        elif key in ('rush','cattail','horsetail'): self.reed(key)
        elif key in ('juniper','mint','sage','rabbitbrush','saltbush','bilberry'): self.shrub(key)
        else:
            self.rosette(key)
            if key in ('heather','foxglove','loosestrife','vetch','lupine','yucca','brome','oat'):
                self.spike(key)
            elif key not in ('stonecrop','gravelwort','agave','ground_ivy','ivy','plantain',
                             'sorrel','sea_kale','sand_sedge','chickweed'):
                self.bloom(key)

    def populate(self,abundance=1.,spread=1.):
        if self.n>1: return
        p=self.mat
        r=self.r
        taxa=COMMUNITIES[p.name]
        count=max(11,int(DENSITY[p.name]*p.scale*.01*abundance*(.476 if self.n else 1.)))
        # A core, satellites and occasional strays. Do not leave any
        # species tied to a line across the parcel or to a biome boundary.
        drift=r.uniform(.46,2.593)
        i=0
        while i<count:
            cx=r.uniform(.019,.981)
            cy=r.uniform(.014,.986)
            g=sin(cx*7.72+drift)+sin(cy*12.8+cx*4.97)
            pick=r.random()+g*.124
            family=taxa[0 if pick<.511 else 1 if pick<.856 else 2].split()
            key=r.choice(family)
            many=r.randint(2,6) if pick<.636 else r.randint(1,4)
            if key in ('lady_fern','bracken','juniper','yucca'): many=min(2,many)
            size=r.uniform(.707,1.35)*(.81 if p.edge else 1.)*spread
            for j in range(min(many,count-i)):
                f=direction(j*2.399+drift)*(sqrt(j)*r.uniform(.166,.615))
                x=(cx-.5)*p.w+f.x
                y=(cy-.5)*p.h+f.y
                if abs(x)>.499*p.w or abs(y)>.49*p.h: continue
                toe=min(1.,max(.223,.237+3.18*(y/p.h+.5))) if p.edge else 1.
                self.plant(x,y,key,size*r.uniform(.678,1.148)*toe)
                i+=1
        if not self.n:
            print('RIVWAY GROUNDCOVER',p.name,len(self.tallies),'habits',sum(self.tallies.values()),
                  'plants',','.join(sorted(self.tallies)))
