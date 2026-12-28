"""Ten-metre bays of road protection for RivWay.
The driving lane is to local -Y, the shoulder outside the barrier is at +Y.
All fixtures seat directly on the same contact line as the driving model.
"""
from pathlib import Path
import sys
from random import Random
from math import atan2
sys.path.insert(0,str(Path(__file__).resolve().parent))
from quarry import mineral,counts,ellipsoid,LIME,IRON,SLATE,cliff,FORMATIONS
from kit import X,Y,Z,pi,sin,cos,export_variants,coat,shade

from steelwork import (zinc,silver,steel,dark,iron,slab,wood,upright,seam,
                       white,orange,red,paint,chalk,bolt,scupper,cross_section,
                       reflector)
from kit import civil
from frontages import ENTRANCES

grime=civil(1,0x393639,.792)
brick=coat(0x615c52,.814,slot='Crag')
asphalt=civil(1,0x818788,.886)
ivory=civil(1,0xc6bfad,.768,tile=2.59)
lid=civil(1,0xaaa697,.729,tile=2.33)
strip=civil(3,0xe8e1d4,.671,tile=1.13)
ochre=civil(3,0xde9723,.541,tile=1.23)
endgrain=civil(-2,0x714c33,.866,tile=2.22)

def beam(m,profile,material,length=10.092):
    cross_section(m,profile,material,length)

def fold(m,lap=False):
    # Two crowns, a recessed bolt seat and rolled return edges. All the
    # bends are in section, so a rail can follow a clipped junction without
    # scaling the height of its flutes or the pitch of its steel hardware.
    face=[(.062,.407),(.027,.394),(.0,.401),(-.091,.457),(-.12,.499),
          (-.122,.521),(-.078,.576),(-.008,.62),(-.008,.644),
          (-.088,.695),(-.122,.735),(-.122,.749),(-.082,.794),(.002,.827),
          (.038,.834),(.07,.817)]
    if m.lod==0:
        face=[(.087,.429),(.088,.416),(.082,.404),(.066,.394),(.041,.39),
              (.012,.394),(-.016,.406),(-.097,.456),(-.114,.479),
              (-.122,.497),(-.124,.519),(-.115,.538),(-.085,.568),
              (-.022,.608),(-.009,.621),(-.007,.636),(-.014,.648),
              (-.033,.661),(-.088,.693),(-.111,.713),(-.123,.732),
              (-.124,.747),(-.119,.763),(-.093,.788),(-.025,.816),
              (.005,.829),(.03,.836),(.059,.832),(.076,.82),(.082,.802)]
    # Keep the thickness normal to the web. End caps are narrow strips
    # between paired folds. A single concave n-gon may be tessellated
    # across the empty valleys when the FBX is cooked for a distant LOD.
    def inward(a,b):
        dy,dz=b[0]-a[0],b[1]-a[1]
        l=(dy*dy+dz*dz)**.5
        return dz/l,-dy/l
    def off(j,dist):
        y,z=face[j]
        p=inward(face[j-1],face[j]) if j else inward(*face[:2])
        q=inward(face[j],face[j+1]) if j+1<len(face) else inward(*face[-2:])
        k=dist/(1.+p[0]*q[0]+p[1]*q[1])
        return y+k*(p[0]+q[0]),z+k*(p[1]+q[1])
    depth=-.0077 if lap else 0.
    front=[off(j,depth) for j in range(len(face))]
    back=[off(j,depth+.0082) for j in range(len(face))]
    full=front+back[::-1]
    def weather(i,j):
        if j>=len(face): return shade(steel,1.037)
        if j==len(face)-1: return silver
        return shade(zinc,(1.062 if lap else 1.)*(1.089 if face[j+1][0]>face[j][0] else .956))
    length=.393 if lap else 10.092
    grid=m.sheet([[(x,y,z) for y,z in full] for x in (length*.5,-length*.5)],
                 weather,ring=True,cap=False,smooth=False)
    for i,row in enumerate(grid):
        for j in range(len(face)-1):
            m.face((row[j],row[j+1],row[-2-j],row[-1-j]),steel,X if i==0 else -X)
    return front

def guard(m,inside=False):
    if m.lod==2:
        beam(m,[(-.089,.413),(-.124,.517),(-.059,.626),(-.124,.742),
                (-.05,.834),(.089,.834),(.089,.413)],zinc,10.092)
    else:
        fold(m)
    if not inside: return
    beam(m,[(-.159,-.062),(-.159,.262),(-.143,.287),(.194,.287),
            (.219,.269),(.219,-.062)],slab,10.083)
    if m.lod>=2: return
    m.box((0.,-.16,.214),(10.075,.008,.069),strip)
    for j in range(3):
        scupper(m,-3.43+j*3.43,-.158,.106,.571,.129,8)
        m.box((-2.71+j*3.43,-.158,.114),(.016,.009,.298),grime)

def upright_guard(m,splice=False):
    # The post is perpendicular to the local running surface. The web,
    # overlapping fishplate and block stay full scale on short road sections.
    if m.lod>=2:
        m.box((0,.122,.218),(.156,.17,1.151),steel)
        if splice: m.box((0,0,.894),(.105,.13,.143),orange)
        return
    m.box((0,.132,.191),(.014,.187,1.192),shade(steel,.927))
    for y in (.045,.22):
        m.box((0,y,.191),(.156,.016,1.192),steel)
    m.box((0,.019,.59),(.155,.046,.332),dark,.008)
    if splice:
        lip=fold(m,True)
        reflector(m,0,.831)
    else:
        m.box((0,.013,.635),(.103,.035,.103),steel)
    # The button sits down inside the middle valley, not on top of a crest.
    seat=-.019 if splice else -.009
    m.box((0,seat,.632),(.102,.01,.047),shade(steel,.964),.004)
    bolt(m,(0,seat-.006,.632),-Y,.016,button=True)
    if m.lod: return
    m.box((0,.133,.786),(.163,.201,.009),zinc,.004)
    for y in (.056,.212):
        for side in (-1,1):
            m.box((side*.009,y,.247),(.008,.009,1.05),shade(zinc,.74))
    for h in (.456,.747):
        m.box((0,.044,h),(.204,.036,.057),zinc,.006)
        for sign in (-1,1): bolt(m,(sign*.074,.063,h),Y,.012,nut=True)
    m.box((0,.134,.048),(.183,.197,.125),shade(iron,.812),.012)
    for a in (-1,1):
        m.box((a*.066,.132,.779),(.014,.171,.014),silver,.002)
    if not splice: return
    for s in (-1,1):
        for j in (7,11,17,23):
            # The slotted hole and its washer follow each local slope.
            ya,za=lip[j]
            yb,zb=lip[j+1]
            with m.local((s*.124,(ya+yb)*.5,(za+zb)*.5),roll=-atan2(yb-ya,zb-za)):
                m.box((0,.0004,0),(.063,.0041,.024),dark,.0017)
                bolt(m,(0,0,0),-Y,.014,button=True)
    for k in range(3):
        m.box((.178,-.021,.621+.01*k),(.016,.004,.003),dark)

def cap(m):
    # Energy-absorbing terminal with a sliding extrusion, cable keeper
    # and a folded high visibility nose. Reversible at both ends of a run.
    m.box((.149,.0,.619),(.78,.312,.515),zinc,.047)
    m.box((-.324,0.,.625),(.266,.441,.64),paint,.056)
    m.box((-.463,0.,.627),(.038,.399,.55),dark,.013)
    for z in (.483,.678):
        m.poly([(-.491,-.18,z-.073),(-.491,.18,z+.068),
                (-.491,.18,z+.176),(-.491,-.18,z+.034)],orange,-X)
    m.box((.187,.051,.235),(.293,.183,.793),endgrain,.018)
    if m.lod>=2: return
    m.box((.162,.0,.347),(.564,.314,.038),iron,.006)
    for s in (-1,1):
        for z in (.408,.608,.832):
            m.box((.147,s*.156,z),(.779,.015,.039),steel,.004)
        for x in (.076,.432):
            for z in (.48,.753):
                bolt(m,(x,s*.158,z),Y*s,.019,nut=True)
        m.box((-.331,s*.217,.625),(.133,.017,.267),iron,.009)
        m.box((-.331,s*.226,.626),(.111,.009,.229),orange,.004)
        if m.lod: continue
        for z in (.483,.735):
            m.box((.146,s*.156,z),(.717,.009,.011),shade(silver,1.091))
        m.box((-.168,s*.156,.608),(.085,.021,.544),shade(steel,.78),.006)
        for z in (.434,.61,.804):
            bolt(m,(-.17,s*.169,z),Y*s,.015)
        m.box((-.47,s*.18,.625),(.04,.025,.563),paint,.006)
        for z in (.392,.863): bolt(m,(-.491,s*.173,z),-X,.013,button=True)
        m.beam((.075,s*.091,.088),(.421,s*.092,.352),.027,.025,iron)
        m.box((-.338,s*.219,.452),(.114,.011,.047),chalk,.002)
    if m.lod: return
    m.box((.192,0,.884),(.635,.267,.027),steel,.004)
    for h in (.102,.281): bolt(m,(.182,-.044,h),-Y,.027,nut=True)
    for x in (-.04,.397):
        for s in (-1,1): bolt(m,(x,s*.082,.894),Z,.014)
    m.box((-.311,0.,.943),(.224,.331,.014),ochre,.006)
    m.box((-.307,0.,.95),(.101,.263,.007),dark)
    for j in range(5):
        m.box((-.338+j*.015,0.,.954),(.007,.19,.0025),shade(chalk,.721))

def median(m):
    # Independent 4.6 m dividers on the flat of the service slip roads.
    # Curved shoulders sit clear of the dispenser island along both sides.
    profile=[(-.206,-.124),(-.231,.109),(-.229,.188),(-.186,.389),
             (-.178,.772),(-.222,.797),(-.225,.875),(-.177,.905),
             (.177,.905),(.225,.875),(.222,.797),(.178,.772),
             (.186,.389),(.229,.188),(.231,.109),(.206,-.124)]
    cross_section(m,profile,slab,4.742)
    for s in (-1,1):
        m.box((0,s*.2,.597),(4.673,.073,.179),iron)
        m.box((0,s*.236,.607),(4.659,.004,.099),chalk)
        if m.lod>=2: continue
        m.box((0,s*.218,.833),(4.674,.026,.051),zinc,.007)
        for j in range(4):
            x=-1.782+j*1.181
            m.box((x,s*.238,.607),(.687,.005,.092),paint)
            if not m.lod:
                m.box((x,s*.177,.748),(.893,.018,.023),shade(slab,.75))
                for sign in (-1,1):
                    bolt(m,(x+.413*sign,s*.236,.623),Y*s,.014,button=True)
                    m.cylinder((x+.319*sign,s*.196,.329),.025,.023,grime,12,Y)
        if m.lod: continue
        for x in (-1.117,1.117):
            with m.local((x,0,0),0 if s<0 else pi):
                scupper(m,0,-.227,.126,.49,.077,7)
    if m.lod==0:
        for x in (-1.84,0,1.84):
            m.box((x,0,.908),(.542,.272,.017),steel,.006)
            for k in (-1,1):
                bolt(m,(x+k*.206,0,.917),Z,.014)

def median_cap(m):
    m.box((0,0,.496),(.275,.501,1.075),iron,.031)
    m.box((0,0,1.037),(.299,.51,.126),paint,.021)
    if m.lod>=2: return
    for s in (-1,1):
        m.box((0,s*.247,.593),(.209,.021,.712),zinc,.009)
        m.box((0,s*.257,.815),(.146,.013,.153),dark,.007)
        m.box((0,s*.265,.817),(.121,.008,.118),orange,.003)
        if m.lod: continue
        for h in (.337,.696,.919):
            bolt(m,(0,s*.255,h),Y*s,.018)
        m.box((s*.14,0,.961),(.022,.41,.062),steel,.005)
        for j in range(3):
            m.box((s*.151,-.113+j*.113,1.041),(.008,.063,.064),white,.003)
        m.box((0,s*.25,.134),(.227,.016,.094),steel,.007)
    if not m.lod:
        m.box((0,0,1.104),(.161,.391,.009),iron,.004)
        for i in (-1,1):
            bolt(m,(0,i*.126,1.109),Z,.014)

def parapet(m,plain=False):
    # A cast Jersey profile. The lower flare reaches the tyre much sooner
    # than the upper rim reaches a mirror. RoadSolids has three contours.
    base=[(-.304,-.296),(-.304,.183),(-.299,.209),(-.177,.521),
          (-.171,.546),(-.117,1.059),(-.102,1.106),(-.079,1.129),
          (.178,1.129),(.203,1.104),(.251,.967),(.338,-.298)]
    beam(m,base,ivory)
    beam(m,[(-.115,1.124),(-.115,1.174),(-.095,1.196),
            (.173,1.196),(.2,1.169),(.2,1.123)],ochre,10.128)
    if plain or m.lod>=2: return
    for x in (-4.18,1.064):
        # Expansion line over both the lift and the coping.
        for j in range(len(base)-1):
            a,b=base[j],base[j+1]
            dy,dz=b[0]-a[0],b[1]-a[1]
            r=.004/(dy*dy+dz*dz)**.5
            y,z=-dz*r,dy*r
            m.poly([(x-.012,a[0]+y,a[1]+z),(x+.012,a[0]+y,a[1]+z),
                    (x+.012,b[0]+y,b[1]+z),(x-.012,b[0]+y,b[1]+z)],seam,(0,y,z))
        m.box((x,.042,1.171),(.024,.318,.061),shade(steel,.793))
        scupper(m,x+.674,-.308,.099,.634,.133,11)
        if m.lod: continue
        for h,y,slope in ((.432,-.215,.376),(.881,-.137,.105)):
            for dx in (.261,1.649,3.132,3.675):
                with m.local((x+dx,y,h),roll=-slope):
                    m.cylinder((0,0,0),.034,.012,shade(slab,.77),14,Y)
                    m.cylinder((0,-.007,0),.03,.009,shade(slab,1.083),16,Y)
                    m.cylinder((0,-.012,0),.011,.005,grime,10,Y)
        # Galvanized splice plate recessed on the traffic side.
        m.box((x,-.157,.742),(.348,.018,.147),steel,.006,roll=-.107)
        m.box((x,-.17,.739),(.036,.011,.139),seam,roll=-.107)
        for dx in (-.116,.116):
            for z in (-.032,.032):
                bolt(m,(x+dx,-.168+z*.107,.74+z),-Y,.014,nut=True)
        with m.local((x+.991,0,0)):
            reflector(m,0.,1.192,True)
    m.box((0,.318,.111),(10.09,.112,.139),dark)
    if m.lod: return
    for y,z in ((-.286,.242),(-.165,.639),(-.122,1.062)):
        m.box((0,y,z),(10.075,.008,.009),shade(ivory,.848))
    m.box((.024,-.134,.976),(1.379,.011,.054),strip)
    for k in range(12):
        m.box(((k-5.5)*.112,-.14,.977),(.042,.005,.046),paint)

def coast(m,plain=False):
    # Coping, pilasters and grates are measured at their widest point.
    # A narrow bronze rail carries mooring rings on the seaward face.
    beam(m,[(-.257,-.192),(-.259,.111),(-.213,.658),(-.172,.693),
            (.193,.694),(.261,-.189)],slab)
    beam(m,[(-.262,.677),(-.263,.778),(-.222,.816),(.229,.816),
            (.263,.783),(.263,.677)],ivory,10.113)
    if plain: return
    for j,x in enumerate((-3.25,.0,3.25)):
        m.box((x,.0,.38),(.469,.594,.917),lid,.026)
        m.box((x,.0,.838),(.509,.632,.134),ivory,.028)
        if m.lod: continue
        for z in (.152,.438,.572):
            m.box((x,-.293,z),(.469,.018,.016),shade(slab,.721))
        m.box((x,-.302,.62),(.472,.031,.052),strip)
        m.box((x,-.299,.369),(.151,.02,.33),steel,.008)
        for h in (.245,.488):
            bolt(m,(x,-.308,h),-Y,.016,phase=.02*j,nut=True)
        m.cylinder((x,-.311,.372),.046,.029,zinc,16,Y,.006)
        m.cylinder((x,-.327,.372),.029,.012,dark,12,Y)
        m.box((x,.296,.542),(.207,.053,.237),iron,.017)
        m.torus((x,.361,.533),Y,.074,.018,steel,18,7)
    if m.lod>=2: return
    for x in (-4.37,-1.546,1.71,4.273):
        scupper(m,x,-.256,.096,.665,.131)
        with m.local((x,0,.396),roll=-.084):
            m.box((0,-.237,0),(.024,.017,.58),grime)
        m.box((x,0,.748),(.021,.532,.144),shade(slab,.702))
    reflector(m,0,.9,True)
    if not m.lod:
        for z,y in ((.218,-.252),(.404,-.236),(.583,-.221)):
            m.box((0,y,z),(10.062,.009,.008),shade(lid,.833))
        for q in (-1,1):
            m.box((0,q*.264,.717),(10.074,.011,.022),shade(slab,.787))
            m.box((0,q*.261,.778),(10.044,.011,.008),shade(ivory,1.092))

def boards(m):
    # Split boards with a splint and a galvanised strap around the posts.
    for i in (0,1):
        h=.458+i*.473
        tint=shade(wood,.973+.063*i)
        beam(m,[(-.076,h-.079),(-.075,h+.083),(-.059,h+.097),
                (.065,h+.097),(.076,h+.083),(.075,h-.076),(.06,h-.097),
                (-.057,h-.097)],tint,10.146)
        if m.lod: continue
        m.box((0,-.067,h+.089),(10.098,.032,.015),shade(wood,1.23))
        # Deeper weather cracks and bark retained on the underside.
        rand=Random(i+2502)
        for k in range(11):
            a=rand.uniform(-4.832,4.15)
            z=h+rand.uniform(-.064,.061)
            w=rand.uniform(.113,.557)
            m.poly([(a,-.077,z),(a+w*.558,-.078,z+.009),(a+w,-.077,z-.009),
                    (a+w*.463,-.0775,z-.003)],shade(wood,rand.uniform(.39,.67)),-Y)
    for j in range(4):
        x=(j-1.5)*2.5
        m.box((x,.163,.372),(.216,.207,1.706),shade(endgrain,.97+.033*j),.019)
        if m.lod>=2: continue
        m.box((x,.164,1.186),(.239,.238,.067),shade(wood,1.182),.011)
        m.box((x,.164,1.224),(.206,.207,.025),shade(wood,1.071),.007)
        for z in (.458,.931):
            m.box((x,.164,z),(.247,.236,.062),steel,.003)
            m.box((x,-.077,z),(.158,.011,.172),shade(steel,.87),.005)
            bolt(m,(x,-.083,z),-Y,.021,button=True)
            if not m.lod:
                bolt(m,(x,.286,z),Y,.016,nut=True)
                for side in (-1,1):
                    m.box((x+side*.053,-.083,z),(.015,.007,.122),zinc,.003)
                    m.cylinder((x+side*.126,.178,z),.016,.013,iron,8,X)
        if m.lod: continue
        m.box((x,.172,.048),(.239,.233,.291),shade(grime,1.127),.016)
        m.box((x,.172,.173),(.242,.235,.036),steel,.008)
        for k in (-1,1):
            m.box((x+k*.103,.157,.76),(.01,.007,.443),shade(endgrain,.696))
            bolt(m,(x+.064*k,.161,1.228),Z,.012,button=True)
    if m.lod<2:
        m.box((1.249,-.095,.934),(.383,.021,.166),ivory,.008)
        m.box((1.252,-.108,.934),(.292,.014,.095),orange,.006)
        if m.lod==0:
            for k in (-1,1):
                bolt(m,(1.249+k*.167,-.106,.934),-Y,.01)
                m.box((1.249+k*.094,-.117,.934),(.009,.004,.094),shade(orange,.74))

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
                scupper(m,x,-.012,.313,.461,.153,8)
    m.box((0,.218,1.112),(10.115,.072,.064),iron,.016)
    m.box((0,.218,.751),(10.115,.054,.045),iron,.011)
    for j in range(4):
        x=(j-1.5)*2.5
        n=9 if m.lod else 18
        m.cylinder((x,.218,.699),.137,.075,dark,n)
        m.lathe((x,.218,0.),Z,[(.712,.111),(.783,.092),(.824,.067),
             (1.088,.065),(1.114,.093),(1.186,.078),(1.204,.028)],iron,n,True)
        m.cylinder((x,.218,1.05),.079,.057,orange if j==2 else white,n)
        if m.lod:
            for k in (-1,1):
                m.box((x+.612*k,.218,.931),(.039,.057,.342),iron)
        if m.lod: continue
        for z,r in ((.733,.118),(.822,.085),(1.132,.103)):
            m.cylinder((x,.218,z),r,.026,silver,n)
        for k in (-1,1):
            for side in (-1,1):
                bolt(m,(x+.093*k,.218+.093*side,.736),Z,.012,nut=True)
        # Small cast rosettes and vertical pickets. Keep gaps open so
        # the establishments behind this balustrade remain visible.
        for k in (-4,-3,-2,-1,1,2,3):
            with m.local((x+.3125*k,.218,.931)):
                m.box((0,0,0),(.026,.036,.363),iron,.004)
                for side in (-1,1):
                    m.box((0,0,side*.138),(.044,.046,.034),shade(zinc,.75),.006)
                if abs(k)==2:
                    # Cast acanthus scrolls and a central iron rosette.
                    for sign in (-1,1):
                        turn=[(.009*sign,0,-.141),(.099*sign,0,-.071)]
                        for j in range(13):
                            r=.074-j*.00381
                            a=-.831+j*.416
                            turn.append(((.054+r*cos(a))*sign,0,.027+r*sin(a)))
                        m.tube(turn,.012,steel,n=7)
                    m.torus((0,-.019,.013),Y,.052,.0085,shade(steel,1.31),16,6)
                    bolt(m,(0,-.023,.013),-Y,.024,button=True)

def block(m,r,x,y,z,w,d,h,tone):
    # Quarry-scored surfaces: irregular cap corners, two tiers of edge
    # damage and shallow pits. Share vertices over each broken bevel.
    e=min(d*.216,h*.192)
    corners=[]
    for u,v in ((1,-1),(1,1),(-1,1),(-1,-1)):
        corners.append((u*w*.5,v*d*.5))
    loop=[]
    for i,p in enumerate(corners):
        a,b=corners[i-1],corners[(i+1)%4]
        for q in (a,b):
            length=abs(q[0]-p[0])+abs(q[1]-p[1])
            k=e*r.uniform(.42,1.279)/length
            loop.append((p[0]+(q[0]-p[0])*k,p[1]+(q[1]-p[1])*k))
    middle=[]
    for i,p in enumerate(loop):
        q=loop[(i+1)%len(loop)]
        middle.append(p)
        if i%2==1:
            for j in (1,2,3):
                t=j*.25+r.uniform(-.063,.063)
                middle.append((p[0]+(q[0]-p[0])*t,p[1]+(q[1]-p[1])*t))
    rows=[]
    for k,part in enumerate((-.5,-.37,-.091,.173,.384,.5)):
        layer=[]
        for u,v in middle:
            inset=e*r.uniform(.51,1.223) if k==0 or k==5 else 0.
            away=r.uniform(-.012,.009)
            layer.append((u*(1.+2*(away-inset)/w),v*(1.+2*(away-inset)/d),
                          part*h+r.uniform(-.014,.014)))
        rows.append(layer)
    with m.local((x,y,z),yaw=r.uniform(-.016,.016),pitch=r.uniform(-.037,.037),
                 roll=r.uniform(-.061,.049)):
        m.sheet(rows,lambda j,i:shade(tone,(.845,.957,.998,1.033,1.072)[j]*
                r.uniform(.961,1.033)),smooth=False,ring=True,cap=True)

def dry(m,name):
    pale=name=='Lime'
    base=0x998973 if pale else 0x706e6b
    stone=coat(base,.844,slot='Crag',tile=1.57 if pale else 1.171)
    if m.lod==2:
        beam(m,[(-.229,-.226),(-.213,.828),(.422,.869),(.497,-.233)],stone,10.114)
        m.box((0,.134,.905),(10.13,.735,.162),shade(stone,1.213))
        return
    rand=Random(base)
    m.box((0,.181,.218),(10.115,.589,1.326),shade(brick,.703))
    levels=([.028,.31,.534,.76,.976] if pale else [.027,.174,.331,.479,.606,.752,.971])
    # The coping runs through to the rear, the lower courses are backed
    # with smaller rubble. Course heights differ between slate and lime.
    for j,(lo,hi) in enumerate(zip(levels,levels[1:])):
        top=hi==levels[-1]
        length=-5.058
        while length<5.057:
            w=rand.uniform(.374,.882) if not top else rand.uniform(.543,1.122)
            w=min(5.058-length,w)
            if 5.058-length-w<.317: w=5.058-length
            rgb=shade(stone,rand.uniform(.784,1.196)*(1.142 if top else 1))
            x=length+w*.5
            z=(hi+lo)*.5+rand.uniform(-.01,.013)
            near=rand.uniform(-.012,.018)
            if not m.lod:
                block(m,rand,x,(.142 if top else -.1)+near,z,w-.005,
                      .758 if top else .237,hi-lo+.009,rgb)
                if rand.random()>.63 and not top:
                    m.ellipse((x,-.201,lo),(.123,.033,.05),shade(rgb,.846),7,4)
            else:
                m.box((x,.143+near,z),(w-.006,.76 if top else .718,hi-lo-.003),rgb)
            length+=w
    if not m.lod:
        for j in range(18):
            x=rand.uniform(-4.924,4.917)
            z=levels[rand.randrange(1,len(levels)-1)]
            m.ellipse((x,-.205,z),(.103,.037,.029),shade(stone,rand.uniform(.55,.84)),7,3)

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
    **ENTRANCES,
    'WBeam':(lambda m:guard(m,False),3),'BoreRail':(lambda m:guard(m,True),3),
    'RailPost':(upright_guard,3),'RailTie':(lambda m:upright_guard(m,True),3),
    'RailCap':(cap,3),'Median':(median,3),'MedianCap':(median_cap,3),
    'Parapet':(parapet,3),'BridgeFill':(lambda m:parapet(m,True),3),
    'SeaWall':(coast,3),'CoastFill':(lambda m:coast(m,True),3),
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
