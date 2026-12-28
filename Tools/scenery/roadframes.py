"""Ten-metre bays of road protection for RivWay.
The driving lane is to local -Y, the shoulder outside the barrier is at +Y.
All fixtures seat directly on the same contact line as the driving model.
"""
from pathlib import Path
import sys
from random import Random
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import X,Y,Z,pi,sin,cos,export_variants,coat,shade

zinc=coat(0x959da0,.362,.491)
silver=coat(0xcaccc1,.329,.563)
steel=coat(0x526269,.384,.572)
dark=coat(0x2a373f,.56,.614)
grime=coat(0x353535,.792)
stone=coat(0x948f7b,.857,slot='Crag',tile=1.65)
brick=coat(0x615c52,.814,slot='Crag')
asphalt=coat(0x818788,.886)
ivory=coat(0xdacfb5,.714)
slab=coat(0xa69f8f,.756)
lid=coat(0xafa99b,.687)
strip=coat(0xe8e1d4,.711)
ochre=coat(0xdf9922,.538)
red=coat(0xb03121,.5)
wood=coat(0x85603f,.846)
endgrain=coat(0x674731,.923)
iron=coat(0x26333b,.398,.556)
white=coat(0xe5e6d8,.3,.121,.293,slot='EnamelSign')
orange=coat(0xf59721,.3,.164,.277,slot='EnamelSign')
jet=coat(0x232b35,.412,.253)

def beam(m,profile,material,length=10.092):
    # Closed extrusions avoid light leaking through the undersides.
    m.sheet([[(x,y,z) for y,z in profile] for x in (length*.5,-length*.5)],
            material,ring=True,cap=True,smooth=False)

def stud(m,x,y,z,r=.022):
    m.cylinder((x,y,z),r,.043,silver,6,Y)
    m.cylinder((x,y+.016,z),r*1.59,.014,steel,8,Y)

def rack(m,x,high,reverse=False):
    if m.lod==2: return
    m.box((x,0.,high),(.137,.183,.112),dark,.016)
    for s in (-1,1):
        plate=orange if (s>0)!=reverse else white
        m.box((x+s*.076,0.,high),(.018,.154,.078),plate)
    if m.lod==0:
        m.box((x,0.,high-.064),(.191,.219,.035),steel)

def guard(m,inside=False):
    if m.lod==2:
        m.box((0,0,.6),(10.117,.164,.427),zinc)
        for x in (-3.71,-1.23,1.23,3.71):
            m.box((x,.094,.143),(.183,.147,.524),steel)
        return
    # Zinc-plated W beam with rolled lips, splice, carriage bolts and
    # recessed steel posts. Lower and upper folds pick up the sun.
    face=[(-.006,.402),(-.092,.458),(-.124,.521),(-.078,.575),
          (-.003,.631),(-.089,.684),(-.124,.742),(-.079,.801),(.004,.836)]
    if not m.lod:
        face=[(.076,.424),(.043,.392)]+face+[(.047,.833),(.078,.804)]
    profile=face+[(y+.033,z) for y,z in reversed(face)]
    beam(m,profile,zinc)
    for i in range(4):
        x=2.5*i-3.75
        m.box((x,.124,.193),(.16,.165,1.178),steel)
        if not m.lod:
            for y in (.036,.209):
                m.box((x,y,.201),(.222,.044,1.182),zinc)
            m.box((x,.103,.331),(.27,.192,.066),dark)
            m.box((x,.098,.726),(.253,.271,.047),steel)
            stud(m,x,-.122,.741,.028)
            stud(m,x,-.122,.507,.028)
            if inside:
                m.box((x,.12,.077),(.418,.431,.157),slab,.021)
    if not m.lod:
        for j in range(len(face)-1):
            m.poly([(-4.23,face[j][0]-.008,face[j][1]),
                    (-3.93,face[j][0]-.008,face[j][1]),
                    (-3.93,face[j+1][0]-.008,face[j+1][1]),
                    (-4.23,face[j+1][0]-.008,face[j+1][1])],shade(zinc,1.12),-Y)
        for x in (-4.162,-3.989):
            for z in (.516,.747): stud(m,x,-.132,z)
    rack(m,-3.75,.927)
    if inside:
        m.box((0.,.042,.129),(10.08,.365,.324),slab)
        m.box((0.,-.146,.177),(10.067,.027,.122),strip)
        if not m.lod:
            for i in range(4):
                m.box((2.5*i-4.51,-.166,.162),(.612,.026,.152),dark)

def cap(m):
    # The negative-X end is the rounded terminal. Match either end with
    # a 180-degree rotation. The short box covers the crown of the rail.
    m.box((.149,.0,.619),(.78,.312,.515),zinc,.057)
    m.box((-.324,0.,.625),(.266,.441,.649),ochre,.077)
    m.box((-.463,0.,.627),(.038,.399,.55),dark,.018)
    for z in (.483,.678):
        m.poly([(-.491,-.18,z-.073),(-.491,.18,z+.068),
                (-.491,.18,z+.176),(-.491,-.18,z+.034)],orange,-X)
    m.box((.187,.058,.235),(.336,.163,.793),endgrain,.018)
    if not m.lod:
        m.box((.162,.0,.347),(.564,.314,.038),iron)
        for z in (.485,.739):
            stud(m,.132,-.16,z,.025)
            stud(m,.436,-.16,z,.025)

def parapet(m):
    base=[(-.304,-.296),(-.304,.195),(-.171,.539),(-.117,1.067),
          (-.086,1.129),(.194,1.129),(.251,.967),(.338,-.298)]
    beam(m,base,ivory)
    m.box((0,.043,1.16),(10.128,.314,.072),ochre)
    if m.lod>=2: return
    for x in (-4.18,1.064):
        with m.local((x,0,0)):
            for j in range(4):
                a,b=base[j],base[j+1]
                m.poly([(-.022,a[0]-.004,a[1]),(.022,a[0]-.004,a[1]),
                        (.022,b[0]-.004,b[1]),(-.022,b[0]-.004,b[1])],grime,-Y)
        m.box((x+.667,-.307,.083),(.724,.043,.112),dark)
        if not m.lod:
            for i in range(6):
                m.box((x+.402+i*.102,-.331,.081),(.036,.025,.113),steel)
            for h,y in ((.438,-.209),(.93,-.136)):
                for dx in (.311,4.217):
                    m.cylinder((x+min(dx,3.587),y,h),.037,.019,steel,8,Y)
    m.box((0,.318,.111),(10.09,.112,.139),dark)
    rack(m,1.454,1.272,True)

def coast(m):
    # Salt-weathered cap, recessed joints, scuppers and paired reflective tiles.
    beam(m,[(-.257,-.192),(-.259,.111),(-.213,.658),(-.172,.693),
            (.193,.694),(.261,-.189)],slab)
    m.box((0.,0.,.749),(10.113,.526,.134),ivory,.031)
    if m.lod>=2: return
    for x in (-3.25,.0,3.25):
        m.box((x,.0,.38),(.469,.594,.917),lid,.026)
        m.box((x,.0,.838),(.509,.632,.134),ivory,.028)
        if not m.lod:
            m.box((x,-.302,.592),(.476,.047,.051),strip)
            for h in (.219,.376):
                m.cylinder((x,-.304,h),.033,.029,steel,8,Y)
    for x in (-4.37,1.71):
        m.box((x,-.262,.096),(.727,.036,.122),grime)
        m.box((x,-.239,.316),(.037,.056,.673),asphalt)
    rack(m,0,.979,True)

def boards(m):
    for i in (0,1):
        h=.458+i*.473
        m.box((0,0,h),(10.146,.151,.194),shade(wood,.92+.094*i),.018)
        if not m.lod:
            m.box((0,-.067,h+.089),(10.098,.032,.021),shade(wood,1.29))
            for k in (0,1,2):
                m.box((.49*k-3.71,-.077,h+.029*k),(.675+k*.441,.009,.009),endgrain)
    for j in range(4):
        x=(j-1.5)*2.5
        m.box((x,.163,.372),(.216,.207,1.706),endgrain,.022)
        if m.lod<2:
            m.box((x,.164,1.185),(.245,.231,.066),shade(wood,1.24),.016)
        if m.lod==0:
            m.box((x,.172,.047),(.246,.241,.306),grime,.021)
            for z in (.458,.931):
                stud(m,x,-.087,z,.026)
                m.box((x,.146,z),(.243,.239,.063),steel)
    if m.lod<2:
        m.box((1.249,-.091,.934),(.447,.033,.177),ivory)
        m.box((1.252,-.119,.934),(.396,.038,.113),orange)

def path(m):
    # A 46 cm high continuous granite seat at the sidewalk edge. There
    # is a solid stone face at bumper height between every pair of posts.
    # The street's walking surface is .196 m above the carriageway.
    wall=coat(0x928c7e,.86,slot='Crag',tile=1.42)
    finish=coat(0xc7bfa9,.78,slot='Crag',tile=1.08)
    if m.lod==2:
        m.box((0,.231,.314),(10.12,.476,.557),wall)
        m.box((0,.225,.632),(10.12,.523,.104),finish)
        m.box((0,.221,1.116),(10.12,.083,.074),iron)
        for j in range(4):
            m.box(((j-1.5)*2.5,.216,.926),(.169,.175,.61),iron)
        return
    m.box((0,.241,.296),(10.128,.444,.558),brick)
    # Two staggered courses, sawn cap, shadow gap and forged handrail.
    for j in range(8):
        x=-4.375+j*1.25
        m.box((x,.23,.326),(1.238,.473,.294),shade(wall,1.02+.076*sin(j*8.3)),.013)
        m.box((x,.223,.601),(1.238,.541,.14),shade(finish,.96+.071*cos(j*4.2)),.017)
        if not m.lod:
            m.box((x,.231,.504),(1.247,.483,.043),slab)
            m.box((x,.23,.543),(1.248,.522,.029),dark)
            if j%3==1:
                m.box((x,-.017,.303),(.384,.039,.132),grime,.007)
                for k in range(-3,4):
                    m.box((x+k*.044,-.042,.3),(.013,.026,.132),iron)
    m.box((0,.218,1.112),(10.115,.072,.064),iron,.016)
    m.box((0,.218,.751),(10.115,.054,.045),iron,.011)
    for j in range(4):
        x=(j-1.5)*2.5
        n=9 if m.lod else 12
        m.cylinder((x,.218,.699),.137,.075,dark,n)
        m.lathe((x,.218,0.),Z,[(.712,.111),(.783,.092),(.824,.067),
             (1.088,.065),(1.114,.093),(1.186,.078),(1.204,.028)],iron,n,True)
        m.cylinder((x,.218,1.05),.079,.057,orange if j==2 else white,n)
        for k in (-1,1):
            m.box((x+.612*k,.218,.931),(.039,.057,.342),iron)
        if m.lod: continue
        for z,r in ((.733,.118),(.822,.085),(1.132,.103)):
            m.cylinder((x,.218,z),r,.026,silver,n)
        for k in (-1,1):
            for side in (-1,1):
                m.cylinder((x+.093*k,.218+.093*side,.732),.018,.029,steel,6)
        # Small cast rosettes and vertical pickets. Keep gaps open so
        # the establishments behind this balustrade remain visible.
        for k in (-3,-2,-1,1,2,3):
            m.box((x+.304*k,.218,.932),(.024,.027,.345),iron)
            if abs(k)==2:
                m.box((x+.304*k,.218,.932),(.112,.06,.112),shade(steel,.919),.019,pitch=.7854)

def dry(m,name):
    base=0x897e6c if name=='Lime' else 0x726e67
    stone=coat(base,.844,slot='Crag',tile=1.57)
    if m.lod==2:
        beam(m,[(-.196,-.226),(-.169,.828),(.422,.869),(.497,-.233)],stone)
        m.box((0,.134,.905),(10.179,.592,.162),shade(stone,1.28))
        return
    rand=Random(base)
    m.box((0,.181,.218),(10.115,.587,1.327),shade(brick,.783))
    # Each stone gets its own staggered joint and bevel, avoiding a repeating
    # bitmap. The rubble core covers the gaps between weathered surface blocks.
    for j in range(4):
        length=-5.058
        while length<5.057:
            w=rand.uniform(.413,.926) if j<3 else rand.uniform(.545,1.221)
            w=min(5.058-length,w)
            if 5.058-length-w<.371: w=5.058-length
            top=j==3
            rgb=shade(stone,rand.uniform(.813,1.243)*(1.097 if top else 1))
            raiseBy=rand.uniform(-.015,.017)
            x=length+w*.5
            z=.153+j*.243+raiseBy
            near=rand.uniform(-.061,.079)
            if m.lod==0:
                m.box((x,(.134 if top else -.119)+near*.469,z),
                    (w-.012,.759 if top else .196,.241+rand.uniform(-.029,.018)),rgb,
                    rand.uniform(.021,.053),yaw=near*.17,pitch=near*.463,roll=near*.36)
                if not top and rand.random()>.7:
                    m.ellipse((x,-.206,z-.06),(.117,.024,.053),shade(rgb,.843),6,3)
            else:
                m.box((x,.142+near*.274,z),(w-.012,.763 if top else .671,.218),rgb)
            length+=w

def stones(m,seed,tone):
    # Embed every small stone in a deep irregular basal course. Both levels
    # of detail use identical centres and heights on the same local datum.
    shape=Random(seed)
    rand=Random(seed+134)
    n=5 if m.lod else 9
    rock=coat(tone,.829,slot='Crag',tile=1.14)
    for i in range(11):
        x=-4.537+i*.9+shape.uniform(-.183,.189)
        w=shape.uniform(.392,.972)
        h=shape.uniform(.22,1.253)*(.72+.323*cos(i*.851+seed))
        y=shape.uniform(.39,.845)
        skew=shape.uniform(-.085,.083)
        rows=[]
        for j,(level,r) in enumerate(((-.399,.811),(.0,1.),(.682,.73),(.931,.265))):
            row=[]
            for k in range(n):
                angle=2.*pi*k/n
                rad=r*rand.uniform(.851,1.116)
                z=h*(level+.119*rand.random()) if j else -.531
                row.append((x+w*cos(angle)*rad+skew*j,y+.376*sin(angle)*rad+.041*j,z))
            rows.append(row)
        f=shade(rock,rand.uniform(.661,1.281))
        m.sheet(rows,lambda j,k:shade(f,.815+rand.random()*.251),smooth=False,ring=True,cap=True)
    if not m.lod:
        for i in range(38):
            scale=rand.uniform(.063,.203)
            m.ellipse((rand.uniform(-4.87,4.76),rand.uniform(.171,.719),rand.uniform(-.04,.051)),
                      (scale*1.543,scale,scale),shade(rock,rand.uniform(.633,1.453)),6,3)

# All variants are cut from the same nominal 14 m wide lot. The contact
# edge is outside the asset. Each ledge is built from tilted rock beds.
FACES={
    'Schist':(0x5e625e,211,0),
    'Fold':(0x6e706b,748,1),
    'Chalk':(0xa2957e,251,0),
    'Gneiss':(0x8d8374,611,1),
    'Mesa':(0xb96244,414,2),
    'DuneRock':(0x9d5536,51,1),
    'Banded':(0xa87356,219,0),
    'LavaRock':(0x514e49,222,1),
}

def block(m,rand,rgb,loc,dim,rotation,tilt,corners,rough,mound=False):
    width,depth,height=dim
    cx,cy,cz=loc
    count=corners if m.lod==0 else max(6,corners-6)
    if mound:
        levels=[(-.71,.72),(-.37,.98),(-.03,1.08),(.15,1.02),(.39,.91),(.51,.663),(.566,.33)]
    else:
        levels=[(-.57,.758),(-.414,.971),(-.091,1.024),(.257,.991),(.436,.891),(.528,.749)]
    if m.lod: levels=levels[::2]+([levels[-1]] if len(levels)%2==0 else [])
    def base(j):
        a=(j+rand.uniform(-.163,.163))*2*pi/count
        def corner(v):
            return (-1 if v<0 else 1.)*abs(v)**(.425 if mound else .573)
        return corner(cos(a))*rand.uniform(.853,1.143),corner(sin(a))*rand.uniform(.828,1.155)
    shape=[base(j) for j in range(count)]
    tint=coat(rgb,.866,slot='Crag')
    tone=rand.uniform(.914,1.123)
    rows=[]
    for z,rad in levels:
        row=[]
        for i,(u,v) in enumerate(shape):
            k=rad+.167*rough*sin(u*3.31+z*1.87+v*2.657)
            px=width*(u*.5*k+.084*z*rough+.031*sin(z*6+v))
            py=depth*(v*.5*k+.061*z-.059*rough*cos(z*5+u))
            h=cz+z*height+tilt*px-.081*py+.057*rough*height*sin(i*.87+u+z*.341)
            x=cx+px*cos(rotation)-py*sin(rotation)
            y=cy+py*cos(rotation)+px*sin(rotation)
            row.append((x,max(.038,y),h))
        rows.append(row)
    def surface(i,j):
        colour=(.78 if i==0 else .93 if i==1 else 1.021)*tone
        return shade(tint,colour*(.924+.125*rand.random()))
    for i in range(len(rows)-1):
        for j in range(count):
            k=(j+1)%count
            a,b=rows[i][j],rows[i][k]
            c,d=rows[i+1][k],rows[i+1][j]
            shade0=surface(i,j)
            # Vary the cleavage direction on inclined plates.
            if (i+j)%3:
                m.poly((a,b,c),shade0)
                m.poly((c,d,a),shade(shade0,rand.uniform(.943,1.047)))
            else:
                m.poly((a,b,d),shade0)
                m.poly((b,c,d),shade(shade0,rand.uniform(.957,1.077)))
    for ring,s in ((rows[0],-1),(rows[-1],1)):
        pivot=(cx,cy,cz+height*(.547 if s>0 else -.581))
        for j in range(count):
            m.poly([pivot,ring[j],ring[(j+1)%count]],shade(tint,tone*.938),Z*s)

def ledge(m,name):
    tint,seed,layout=FACES[name]
    shape=Random(seed)
    # Detail RNG is independent of block dimensions, so the silhouette
    # agrees between near and distant LODs.
    detail=Random(seed*17)
    slope=shape.uniform(-.305,.226)
    def b(x,y,z,w,d,h,s=None,rounded=False):
        args=(shape.uniform(-.237,.237),slope if s is None else s,shape.randint(11,17),shape.uniform(.58,1.146))
        block(m,detail,tint,(x,y,z+x*slope*.65),(w,d,h),*args,mound=rounded)
    b(0,6.962,1.592,16.57,9.863,12.337,rounded=True)
    if layout==0: # bent strata interlocked with a steeply dipping foot
        for k in range(5):
            x=shape.uniform(-1.81,1.81)
            b(x,3.363+.67*k,-.58+2.445*k,shape.uniform(11.239,15.146),
              shape.uniform(6.378,8.743),shape.uniform(3.31,4.8),s=slope+.081*sin(k*1.37))
        for side in (-1,1):
            b(4.312*side,3.724,1.461,5.571,6.512,8.123,s=-.419*side)
    elif layout==1: # parting planes and a broken talus fan
        for j in range(4):
            x=4.239*(j-1.5)
            b(x,4.949,shape.uniform(1.734,3.746),shape.uniform(5.763,8.74),
              8.735,shape.uniform(11.931,16.891),s=shape.uniform(-.637,.626),rounded=True)
        b(1.437,5.04,6.738,9.237,5.374,5.181,s=-.359)
    else: # oxidised slabs over a recessed seam
        for k in range(8):
            b(shape.uniform(-1.385,1.2),4.879+.21*k,-2.96+k*1.893,shape.uniform(12.4,16.38),
              8.267+(k%3)*.65,shape.uniform(2.145,2.83),s=slope*.53)
    for j in range(5):
        x=shape.uniform(-6.33,6.33)
        r=shape.uniform(.856,2.846)
        b(x,1.124+r*.338,.84+r*.16,2.451*r,1.693*r,r*2.112,rounded=True)
    if m.lod: return
    for i in range(18):
        x=shape.uniform(-7.,7.)
        r=shape.uniform(.241,.943)
        h=shape.uniform(.15,1.771)
        b(x,1.231+r*.12,h,2.144*r,1.878*r,1.614*r,rounded=True)

ASSETS={
    'WBeam':(lambda m:guard(m,False),3),'BoreRail':(lambda m:guard(m,True),3),
    'RailCap':(cap,2),'Parapet':(parapet,3),'SeaWall':(coast,3),
    'FieldFence':(boards,3),'Bollards':(path,3),
    'LimeWall':(lambda m:dry(m,'Lime'),3),'SlateWall':(lambda m:dry(m,'Slate'),3),
    'Scree':(lambda m:stones(m,76981,0x948f7b),2),
    'RedScree':(lambda m:stones(m,41427,0xac664c),2),
    'ShaleScree':(lambda m:stones(m,63310,0x736c64),2),
}
for rock in FACES:
    ASSETS[rock]=(lambda m,rock=rock:ledge(m,rock),2)
if __name__=='__main__':
    export_variants('Edges',ASSETS,sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ())
