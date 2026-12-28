"""Ten-metre bays of road protection for RivWay.
The driving lane is to local -Y, the shoulder outside the barrier is at +Y.
All fixtures seat directly on the same contact line as the driving model.
"""
from pathlib import Path
import sys
from random import Random
sys.path.insert(0,str(Path(__file__).resolve().parent))
from quarry import mineral,counts,ellipsoid,LIME,IRON,SLATE,cliff,FORMATIONS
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
        m.box((0,-.013,.621),(10.117,.223,.427),zinc)
        if inside:
            m.box((0.,.042,.129),(10.08,.409,.324),slab)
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
    for x in (-3.25,.0,3.25):
        m.box((x,.0,.38),(.469,.594,.917),lid,.026)
        m.box((x,.0,.838),(.509,.632,.134),ivory,.028)
        if not m.lod:
            m.box((x,-.302,.592),(.476,.047,.051),strip)
            for h in (.219,.376):
                m.cylinder((x,-.304,h),.033,.029,steel,8,Y)
    if m.lod>=2: return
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
        beam(m,[(-.229,-.226),(-.213,.828),(.422,.869),(.497,-.233)],stone,10.114)
        m.box((0,.134,.905),(10.13,.735,.162),shade(stone,1.28))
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
    # Talus aprons have a buried root. Vary slab thickness, angle of
    # repose, oxidation and the sizes of fragments beneath the main blocks.
    r=Random(seed)
    kind=SLATE if seed==63310 else IRON if seed==41427 else LIME
    stone=mineral(tone,kind)
    for j in range(12):
        x=-4.494+j*.817+r.uniform(-.191,.177)
        w=r.uniform(.422,.91)
        h=r.uniform(.43,1.051)*(.901+.234*cos(j*.851+seed))
        y=r.uniform(.566,.832)
        z=h*.46-.31
        color=shade(stone,r.uniform(.782,1.173))
        ellipsoid(m,(x,y,z),(w,.405,.437+h*.52),color,seed+j,counts(m,9,5,3,2),3.754,
                  r.uniform(-.151,.161),tilt=r.uniform(-.38,.332),pitch=.691,
                  rough=1.319,minimum=.154)
    for j in range(39):
        rad=r.uniform(.093,.373)
        x=r.uniform(-4.678,4.734)
        h=r.uniform(.751,1.572)*rad
        y=r.uniform(.322,.651)
        if m.lod<3:
            ellipsoid(m,(x,y,.017+.493*(y-.352)),(1.381*rad,rad*.821,h),
                      shade(stone,r.uniform(.66,1.27)),seed*21+j,counts(m,5,3,1),4.631,
                      r.uniform(-.399,.407),r.uniform(-.716,.572),pitch=.33,minimum=.102)
    if m.lod>1: return
    for j in range(98 if not m.lod else 32):
        scale=r.uniform(.042,.139)
        x=r.uniform(-4.73,4.641)
        y=r.uniform(.23,.761)
        ellipsoid(m,(x,y,-.007+.41*(y-.362)),(scale*1.418,scale,scale*.713),
                  shade(stone,r.uniform(.631,1.224)),seed*37+j,counts(m,3,2),2.978,
                  r.uniform(-1.324,1.292),pitch=.319,minimum=.137)

ASSETS={
    'WBeam':(lambda m:guard(m,False),3),'BoreRail':(lambda m:guard(m,True),3),
    'RailCap':(cap,2),'Parapet':(parapet,3),'SeaWall':(coast,3),
    'FieldFence':(boards,3),'Bollards':(path,3),
    'LimeWall':(lambda m:dry(m,'Lime'),3),'SlateWall':(lambda m:dry(m,'Slate'),3),
    'Scree':(lambda m:stones(m,76981,0x948f7b),4),
    'RedScree':(lambda m:stones(m,41427,0xac664c),4),
    'ShaleScree':(lambda m:stones(m,63310,0x736c64),4),
}
for rock in FORMATIONS:
    if not rock.endswith('Cut'):
        ASSETS[rock]=(lambda m,rock=rock:cliff(m,rock),4)
if __name__=='__main__':
    export_variants('Edges',ASSETS,sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ())
