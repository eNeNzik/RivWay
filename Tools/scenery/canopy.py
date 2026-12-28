"""Detailed high resolution tree sources for High and Ultra.

Run in Blender like trees.py, before import_detail.py in Unreal. Inherit
the exact trunk, shape and forks of each of the sixteen existing trees.
Replace each large masked branch with a branching woody leader, individual
leaves or needles, and tiny translucent sprays on the youngest shoots.
The base models and all of their authored distance levels remain unchanged.
"""
import sys
from functools import partial
from pathlib import Path
from math import sin,cos,pi
from random import Random
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import V,X,Y,Z,TAU,unit,coat,shade,channel,export_variants
from trees import Tree,card,axis,TREES,ANGLE
from arbor import blade

# New growth and mature needles; length, thickness and fall of each spur.
NEEDLES={
    'Fir':     (0x2f5c32,0x6b8a3f,.073,.0084,.101),
    'Spruce':  (0x284f41,0x649270,.067,.0081,.237),
    'Cedar':   (0x386035,0x779650,.062,.0094,.042),
    'Larch':   (0x7c872b,0xdeb34a,.065,.0068,.114),
    'Pine':    (0x495f2c,0x748f40,.119,.0073,-.03),
    'Redwood': (0x2f522e,0x658342,.069,.0084,.069),
    'Juniper': (0x37523d,0x659467,.061,.0083,.08),
    'Cypress': (0x29492a,0x778942,.054,.0097,-.126),
}
# Mature colour, young leaf, centre length, half-width and fall.
LEAVES={
    'Oak':    (0x496126,0x92a345,.166,.325,.178),
    'Birch':  (0x758c2d,0xcac452,.101,.396,.224),
    'Maple':  (0x8e6926,0xd8822d,.168,.516,.247),
    'Aspen':  (0x839038,0xe0b444,.113,.421,.229),
    'Beech':  (0x45682c,0x9bac50,.157,.305,.159),
    'Willow': (0x638033,0xb2be58,.148,.123,.514),
    'Alder':  (0x3c6629,0x7b9d43,.139,.369,.185),
}

def mix(a,b,t):
    t=max(.0,min(t,1.))
    return sum(round((x+(y-x)*t)*255)<<k for x,y,k in zip(channel(a),channel(b),(16,8,0)))

def ortho(d,v):
    w=v-d*v.dot(d)
    if w.length<.0001: w=d.cross(X if abs(d.x)<.81 else Y)
    return unit(w)

def plane(d,w):
    normal=d.cross(w)
    return -normal if normal.z<0. else normal

# Width and distance along the midrib. Samples wind anticlockwise
# around the petiole so that each lobe can fold out of the leaf plane.
MARGINS={
    'Maple': ((.368,.023),(.852,-.018),(.631,.267),(1.061,.443),(.765,.476),
              (.825,.661),(.292,.553),(.316,.804),(.151,.747)),
    'Oak':   ((.218,.082),(.582,.088),(.465,.221),(.862,.254),(.651,.346),
              (.969,.429),(.742,.521),(1.002,.656),(.553,.667),(.717,.825),(.343,.865)),
    'Birch': ((.356,.039),(.789,.146),(.947,.387),(.782,.566),(.829,.636),(.566,.733)),
    'Aspen': ((.388,.021),(.789,.193),(.981,.393),(.913,.612),(.594,.833),(.212,.927)),
    'Beech': ((.396,.137),(.713,.269),(.924,.473),(.839,.638),(.516,.789),(.291,.888)),
    'Willow':((.584,.163),(.988,.349),(.847,.588),(.532,.793)),
    'Alder': ((.623,.097),(.882,.257),(.953,.536),(.819,.782),(.678,.892),(.293,.991)),
}

def leaf_fan(m,key,serial,base,stem,side,up,tint,sun,f,g,short):
    """A cupped blade with a raised centre, real lobes and a drooping tip."""
    outline=MARGINS[key]
    # Smaller, still unfolding oak and maple leaves have fewer lobes.
    if short and key in ('Oak','Maple'):
        outline=((.383,.077),(.869,.242),(.644,.353),(.917,.591),(.519,.667),(.604,.801))
        stem=stem*.916
        side=side*.814
    profile=[(0.,0.),*outline,(0.,.952 if key=='Alder' else 1.),
             *((-a,b) for a,b in reversed(outline))]
    n=len(profile)
    size=stem.length
    phase=serial*2.399963
    bend=(.084+.063*sin(phase)) * size
    twist=.137*cos(phase*.237)
    tone=mix(tint,0x823929,.12+.119*sin(serial*.071)) if key=='Maple' else tint
    paint=coat(tone,.685,metal=1.,glow=.377 if key=='Maple' else .327,
               ao=.761+.216*sun,slot='Leaves')
    pts=[]
    tex=[]
    flex=[]
    for i,(a,b) in enumerate(profile):
        a*=1.+.036*sin(phase+1.83*i)
        top=.61*bend*sin(pi*b)+(.062*b*b+twist*a*b+.028*cos(1.64*i+phase)*a)*size
        pts.append(base+stem*b+side*a+up*(top-.122*size*b*b*b))
        tex.append((.5+.436*a,b))
        flex.append(f+(g-f)*max(.0,min(1.,b)))
    ids=m.points(pts)
    pivot,=m.points([base+stem*.419+up*bend])
    for k,i in enumerate(ids):
        m.face((pivot,ids[k-1],i),paint,up,True,((.5,.419),tex[k-1],tex[k]),
               (f+(g-f)*.419,flex[k-1],flex[k]))


class FineTree(Tree):
    def __init__(self,m,name):
        super().__init__(m,name)
        self.buds=0
        self.blades=0
        self.stems=0
        self.trim=coat(0x544432,.81,ao=.869,slot='Leaves')
        self.young=coat(0x7b7138,.746,ao=.915,slot='Leaves')
        self.key=Random(self.seed+61107)
        self.check=0.

    def stemlet(self,a,b,side,diameter,low,high,twig=False):
        m=self.mesh
        d=unit(b-a)
        if d.length<.95: return
        axis=ortho(d,side)
        width=axis*(diameter*.5)
        top=d.cross(width)
        material=self.young if twig else self.trim
        if twig:
            # Two intersecting tapered facets, each less than 9 mm wide.
            for w in (width,top):
                m.poly((a-w,a+w,b+w*.324,b-w*.324),material,
                     uv=((0.,0.),(1.,0.),(1.,1.),(0.,1.)),weights=(low,low,high,high))
        else:
            points=(width,top*.866-width*.5,-top*.866-width*.5)
            l=m.points(a+v for v in points)
            r=m.points(b+v*.516 for v in points)
            for j in range(3):
                k=(j+1)%3
                m.face((l[j],l[k],r[k],r[j]),material,smooth=True,
                       uv=((0.,0.),(1.,0.),(1.,1.),(0.,1.)),weights=(low,low,high,high))
        self.stems+=1

    def flush(self,p,q,w,side,col,a,b):
        # Flecks of fresh growth remain individually masked, never a
        # whole bough. The custom mesh uses the base three material slots.
        d=q-p
        size=d.length
        if size<.004: return
        end=p+d*min(1.,.246/size)
        width=min(.167,w)
        self.check=max(self.check,(end-p).length,width)
        card(self.mesh,self.cell,p,end,width,side,col,.009,.839,a,b)

    def spray(self,p,q,w,axis_b,col,arc=0.,curl=.093,start=.14,flex=.843,steps=3,cell=None):
        r=self.key
        d=unit(q-p)
        if d.length<.9: return
        v=ortho(d,axis_b)
        up=plane(d,v)
        self.buds+=1
        # The endpoints follow the same branch positions on all presets.
        def at(t):
            return p.lerp(q,t)+Z*(arc*sin(pi*t))
        size=(q-p).length
        if self.buds==1:
            self.flush(at(.539),at(.857),w*.429,v,col,start,flex)
        middle=at(.511)
        radius=min(.036,.011*size+.005)
        motion=(start+flex)*.449
        self.stemlet(p,middle,v,radius,start,motion)
        self.stemlet(middle,q,v,radius*.526,motion,flex)
        if self.name in NEEDLES:
            self.spines(at,size,d,v,up,w,col,r,start,flex)
        elif self.name=='Willow':
            self.whip(at,size,d,v,up,w,col,r,start,flex)
        else:
            self.shoots(at,size,d,v,up,w,col,r,start,flex)

    def spines(self,at,size,d,v,up,w,col,r,start,flex):
        # Third-order laterals. Alternate pairs for true fir, radial
        # fascicles for pine and young larch, draped fingers for spruce.
        old,fresh,reach,wide,fall=NEEDLES[self.name]
        seed=r.random()*TAU
        sun=r.uniform(.097,.527)
        pine=self.name in ('Pine','Larch')
        flat=self.name in ('Cedar','Redwood','Fir')
        count=max(3,min(21,int(3.86+7.06*size)))
        for j in range(count):
            side=1 if j%2 else -1
            t=(j+r.uniform(.318,.691))/count
            origin=at(t)
            arm=w*r.uniform(.207,.486)*(1.-t*.68)
            arm=max(.032,min(arm*1.12,.924))
            tang=v*side+up*r.uniform(-.431,.417)
            if pine:
                angle=seed+j*ANGLE
                tang=v*cos(angle)+up*sin(angle)
            turn=unit(d*(.43+.469*t)+tang+Z*(r.uniform(-.153,.139)-fall))
            cross=ortho(turn,up if pine else d)
            out=plane(turn,cross)
            end=origin+turn*arm
            a=start+(flex-start)*t
            b=min(.94,a+r.uniform(.147,.319))
            self.stemlet(origin,end,cross,min(.008,.003+.011*arm),a,b,True)
            count2=min(32,int((8.3 if flat else 8.8)+arm*(22. if pine else 31.)))
            initial=seed+j*ANGLE
            value=mix(old,fresh,sun+.241*t+r.uniform(-.252,.191))
            for k in range(count2):
                t2=(k+r.uniform(.07,.86))/count2
                heel=origin.lerp(end,t2)
                angle=initial+k*ANGLE
                if flat: angle=(pi if k%2 else .0)+r.uniform(-.571,.601)
                spoke=cross*cos(angle)+out*sin(angle)
                leg=cross*sin(angle)-out*cos(angle)
                long=reach*r.uniform(.747,1.361)*min(1.26,.812+arm*1.22)
                width=wide*r.uniform(.56,1.067)
                line=unit(turn*(.442+.681*t2)+spoke+r.uniform(-.196,.306)*Z)
                tip=heel+line*long
                across=leg*width
                u=a+(b-a)*t2
                h=min(1.,u+.134)
                paint=coat(mix(value,fresh,r.uniform(.066,.289)*t2),.718,metal=1.,
                           glow=.119,ao=.76+.193*t2,slot='Leaves')
                if k%6==0:
                    center=(tip+heel)*.5+spoke*(.091*long)
                    self.mesh.poly((heel,center-across,tip,center+across),paint,spoke,
                        uv=((.5,0.),(0.,.479),(.5,1.),(1.,.479)),weights=(u,u,h,h))
                else:
                    self.mesh.poly((heel-across*.638,heel+across*.638,tip),paint,spoke,
                        uv=((0.,0.),(1.,0.),(.5,1.)),weights=(u,u,h))
                self.blades+=1
            # A mature lateral also carries whorls of short, overlapping
            # side shoots along its length. Their axes turn with the bud,
            # so the foliage has depth even when seen edge-on. The actual
            # needles continue out beyond the little inner sprays.
            extra=min(7,max(2,int(2.83+arm*7.1)))
            if self.name=='Larch': extra=max(2,extra-1)
            for k in range(extra):
                u=(k+.5)/extra
                joint=origin.lerp(end,u)
                phi=initial+ANGLE*k if not flat else (pi if k%2 else 0.)+.591*sin(initial+k)
                radial=cross*cos(phi)+out*sin(phi)
                lateral=unit(turn*(.181+.85*u)+radial-Z*fall*.556)
                across=ortho(lateral,turn+out*(.77*sin(initial+2.15*k)))
                size3=.202+.042*sin(initial+1.873*k)
                tint=shade(col,.873+.164*u+.053*sin(phi))
                low=a+(b-a)*u
                self.flush(joint,joint+lateral*size3,.163,across,tint,low,min(1.,low+.135))
            # The final centimetres carry tiny sprays of new needles.
            # They are bounded independently from the size of the branch.
            size2=min(.218,arm*.731+.082)
            self.flush(end-turn*(arm*.381),end+turn*size2*.736,min(.152,arm*.821+.047),
                       cross+out*r.uniform(-.731,.719),col,(a+b)*.5,min(1.,b+.153))

    def leaves(self,origin,d,v,up,r,sun,base,tips,short=False):
        old,fresh,length,aspect,fall=LEAVES[self.name]
        length*=r.uniform(.691,1.254)
        tint=mix(old,fresh,.471*sun+.447*r.random())
        facing=unit(.79*d+v*r.uniform(-.411,.436)+up*r.uniform(-.23,.191)-Z*fall)
        across=ortho(facing,v+up*r.uniform(-.71,.641))*length*aspect
        norm=plane(facing,unit(across))
        line=facing*length
        r.random()  # keep the seeded attachment pattern stable
        leaf_fan(self.mesh,self.name,self.blades,origin,line,across,norm,tint,sun,base,tips,short)
        self.blades+=1

    def shoots(self,at,size,d,v,up,w,col,r,start,flex):
        length=LEAVES[self.name][2]
        count=max(5,min(12,int(4.413+size*2.047)))
        light=r.uniform(.064,.689)
        for j in range(count):
            t=(j+r.uniform(.231,.823))/count
            side=-1. if j%2 else 1.
            root=at(t)
            reach=min(1.12,w*r.uniform(.211,.526))*(1.-.429*t)
            arm=unit(d*(.26+.641*t)+v*side+up*r.uniform(-.739,.536))
            s=ortho(arm,d+up*r.uniform(-1.,1.))
            n=plane(arm,s)
            tip=root+arm*reach
            a=start+(flex-start)*t
            b=min(.982,a+r.uniform(.19,.434))
            self.stemlet(root,tip,s,min(.008,.003+.009*reach),a,b,True)
            amount=max(.17,min(1.,.613*light+.337*t+.181*r.random()))
            # The short internodes at the end of a twig carry paired
            # leaves. Each blade gets its own roll, camber and petiole.
            turns=min(11,max(4,int(2.73+reach/(length*.551))))
            for k in range(turns):
                q=(k+.371)/turns
                turn=s*(1. if k&1 else -1.)
                lean=n*r.uniform(-.413,.53)
                z=root.lerp(tip,q)
                shoot=unit(arm*(.21+.728*q)+turn+lean)
                attach=a+(b-a)*q
                top=min(1.,attach+r.uniform(.093,.216))
                self.leaves(z,shoot,arm,n,r,amount,attach,top,short=(k%3==0))
            self.leaves(tip,arm,s,n,r,amount,b,1.)
            if j%4==1:
                self.flush(tip-arm*.069,tip+arm*.134,.128,s,col,b,1.)

    def whip(self,at,size,d,v,up,w,col,r,start,flex):
        # Pendulous willow shoots bend under their own weight. Alternate
        # slender leaf blades along the free length, down to the last bud.
        count=max(9,int(size*7.83))
        old=at(0.)
        for i in range(count):
            t=(i+1)/count
            pt=at(t)+v*(sin(t*pi*2.12)*.093)
            a=start+(flex-start)*(t-1./count)
            b=start+(flex-start)*t
            self.stemlet(old,pt,v,.0067-.0042*t,a,b,True)
            side=1. if i&1 else -1.
            axis=unit(v*side+up*r.uniform(-1.,1.)-Z*.518)
            if i%4==2:
                tip=pt+axis*r.uniform(.151,.304)
                self.stemlet(pt,tip,up,.006,b,min(.976,b+.156),True)
                self.flush(pt,tip,.126,up,col,b,1.)
                for j in range(3):
                    self.leaves(pt.lerp(tip,(j+1)/3.),axis,up,d,r,t,b,1.,True)
            self.leaves(pt,axis,up,d,r,t,b,1.,True)
            old=pt

    def palm(self):
        super().palm()
        # Extra new fronds stand above the old fan. Each has a raised
        # crease along the midrib, folded leaflets and fine torn ends.
        for i in range(11):
            r=self.key
            q=i/10
            d=axis((i+.437)*ANGLE)
            side=Z.cross(d)
            start=self.stem(.919+.069*q)
            span=self.crown*(.893-.731*q)
            lift=-1.37+3.588*q
            def arc(t):
                return start+d*(t*span)+Z*(t*lift+(1.527-.739*q)*sin(t*pi))
            for j in range(15):
                self.stemlet(arc(j/15),arc((j+1)/15),side,.054-j*.00316,.013*j,.013*(j+1))
            for sign in (-1.,1.):
                for j in range(53):
                    t=.113+j*.01657
                    origin=arc(t)
                    reach=sin(t*pi)**.644*r.uniform(.538,.968)*(1.-.441*q)
                    end=origin+side*(reach*sign)+d*(.172+.471*t)-Z*reach*r.uniform(.232,.822)
                    blade(self.mesh,origin,end,d*r.uniform(.016,.039),Z*(.116*reach),
                          mix(0x384d17,0xa7b94a,r.uniform(.12,.815)),.192,.931)
                    self.blades+=1

def build(m,name):
    t=FineTree(m,name)
    t.grow()
    assert t.check<.247
    assert t.blades>1000 and t.stems>100
    print('RIVWAY CROWN',name,t.blades,'blades',t.stems,'stems',
          sum(len(f)-2 for f in m.faces),'triangles',flush=True)

if __name__=='__main__':
    tasks={name:(partial(build,name=name),1) for name in TREES}
    only=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    export_variants('Canopy',tasks,only)
