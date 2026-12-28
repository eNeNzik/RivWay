"""Projections, cut stone and roof lines for the town and farm kits.
The street faces -Y. Keep entries, driveways and stairs clear down to grade.
"""
from math import atan2,ceil,sin,cos,pi
from random import Random
from kit import X,Y,Z,V,TAU,coat,civil,shade
import frontage as wall
import village
from architecture import (timber,graphite,iron,alloy,white,concrete,seam,rubber,night,
                          orange,amber,green,blue,led,red,tin,brick,windows,trim,sconce)

chalk=coat(0xefe6cd,.727)
stone=wall.finish(wall.PRECAST,coat(0xb4a394,.853))
elm=civil(2,0x584335,.82)
copper=civil(0,0x799584,.68,.624)
sash=coat(0xe9d9b9,.581)
paper=coat(0xffdc95,.54,.067,.52)
bell=coat(0xc57137,.45,.45)
olive=coat(0x65773b,.82)
petrol=coat(0x137277,.62)
wine=coat(0x9c3925,.84)

def fanlight(m,width,spring,depth,edge,trim_colour,backing):
    # A recessed semi-circular panel surrounded by individual voussoirs.
    r=width*.5
    n=19 if not m.lod else 9
    hub=V((0,0,spring))
    for k in range(n):
        a=pi*k/n
        b=pi*(k+1)/n
        spoke=lambda t: V((cos(t),0,sin(t)))
        v,w=spoke(a),spoke(b)
        m.poly([hub,hub+r*v,hub+r*w],backing,-Y)
        key=k==n//2
        radius=r+edge*(1.45 if key else 1.)
        face=depth*(1.347 if key else 1.)
        v,w=spoke(a+.004),spoke(b-.004)
        m.sheet([[hub+q+Y*d for q in (v*r,v*radius,w*radius,w*r)] for d in (.147,-face)],
                shade(trim_colour,1.+.049*sin(7*k)),smooth=False,ring=True,cap=True)
    if m.lod<2:
        for k in range(1,6):
            m.beam(hub-Y*.028,hub+spoke(k*pi/6)*r-Y*.028,.047,.049,trim_colour)
        m.box((0,-depth*.39,spring),(width+.05,depth*.911,.084),trim_colour)

def dormer(m,w,y,z,rise,tint,roof):
    # The cheeks taper back to the pitch, below the ridge line.
    length=1.974*w/(2.*rise)
    g=wall.finish(wall.SLATE,roof)
    with m.local((0,y,z)):
        m.box((0,.039,.45),(1.85,.139,1.495),tint)
        m.poly([(-.925,-.031,1.19),(.925,-.031,1.19),(0,-.031,1.795)],tint,-Y)
        for side in (-1,1):
            with m.local(scale=(side,1,1)):
                m.poly([(.923,0,-.221),(.923,length*.816,1.211),(.923,0,1.211)],tint,X)
                m.box((.531,length*.455,1.497),(1.301,length+.423,.133),g,pitch=.568)
                m.beam((0,-.223,1.856),(1.087,-.223,1.157),.148,.093,sash)
                if not m.lod:
                    for j in range(5):
                        x=.269*j
                        m.beam((x,-.237,1.91-x*.648),(x,length,1.91-x*.648),.032,.032,tin)
                    m.box((.914,.021,.703),(.115,.162,1.189),sash)
        windows(m,0,-.042,.787,1.288,.876,2,sash)
        m.box((0,-.216,.288),(1.929,.469,.093),tin)

def projecting_window(m,span,height,trim_colour,wall_tint,room):
    # Faceted corners give a real view into each side pane when passing by.
    ext=min(.923,.326*span)
    cut=.182*span
    path=[V((x,y,0)) for x,y in [(-span/2,.03),(-span/2+cut,-ext),(span/2-cut,-ext),(span/2,.03)]]
    for z0,z1,paint,growth in ((-.153,.08,trim_colour,1.057),(.062,.497,wall_tint,1.),
                               (.461,.545,trim_colour,1.077),(height-.156,height+.016,trim_colour,1.073),
                               (height+.016,height+.188,copper,1.112)):
        m.sheet([[v*growth+Z*z for v in path] for z in (z0,z1)],paint,smooth=False,ring=True,cap=True)
    for i,(a,b) in enumerate(zip(path,path[1:])):
        with m.local((a+b)*.5,yaw=atan2((b-a).y,(b-a).x)):
            width=(b-a).length
            windows(m,0,0,height*.5+.19,width-.051,height-.677,3 if i==1 else 1,
                    trim_colour,True,.12,room)
            if not m.lod:
                m.box((0,-.012,.274),(width-.139,.111,.256),shade(wall_tint,.772))
                m.box((0,-.073,.279),(width-.252,.047,.162),shade(wall_tint,1.173))
    for v in path:
        m.box(v+Z*height*.5,(.147,.163,height),trim_colour,.018)
    for s in (-1,1):
        m.beam((s*span*.284,.04,-.614),(s*span*.284,-ext*.851,-.069),.139,.172,trim_colour)

def canopy_posts(m,span,depth,height,tint,shade_colour,shade_roof=True):
    for sign in (-1,1):
        x=sign*(span*.5-.18)
        m.box((x,-depth,-1.75),(.312,.306,3.823),stone)
        m.box((x,-depth,height*.5),(.165,.168,height),tint,.021)
        for dx,dy in ((0,.523),(-sign*.565,0)):
            m.beam((x,-depth,height-.712),(x+dx,-depth+dy,height-.064),.113,.119,tint)
        m.box((x,-depth/2,height-.081),(.155,depth+.27,.143),tint)
        if not m.lod:
            for z in (.076,height-.225):
                m.box((x,-depth,z),(.233,.242,.136),shade_colour,.014)
    m.box((0,-depth,height-.063),(span,.204,.218),tint)
    if shade_roof:
        m.box((0,-depth*.578,height+.19),(span+.27,depth+.436,.14),shade_colour,roll=.128)
    if m.lod==2:return
    n=ceil(span/.448)
    for i in range(n):
        x=span*((i+.5)/n-.5)
        m.box((x,-depth*.562,height+.094),(.084,depth+.52,.129),tint,roll=.128)

def dwelling(m,name,w,d,height,rise,paint,roof,detail,rail):
    if name in ('LakeCottage','TimberHouse','AlpineInn','Farmhouse'):
        for s in (-1,1):
            with m.local(yaw=s*pi/2):
                # Zero or more chimneys on the east pitch. Keep them clear.
                along=[-d*.234,0,d*.234] if name=='AlpineInn' else [-d*.188,d*.164] if name=='Farmhouse' else [-d*.12]
                for offset in along:
                    if s==1 and offset>0: continue
                    with m.local((offset,0,0)):
                        dormer(m,w,-w*.377,height+.121+.246*rise,rise,paint,roof)
    if name=='DuneHouse':
        for s in (-1,1):
            with m.local((s*w*.296,-d*.5,.25)):
                canopy_posts(m,3.91,1.877,2.581,elm,sash,False)
                m.box((0,-1.012,-.159),(4.15,2.09,.292),stone)
                for k in range(6):
                    m.cylinder(((k-2.5)*.621,-.06,2.945),.102,.415,elm,9,Y)
                if m.lod<2:
                    m.box((s*1.121,-1.312,.141),(1.115,.631,.278),shade(brick,1.264))
                    if not m.lod:
                        for k in range(5):
                            village.bunch(m,s*(.725+k*.209),-1.287,.276,Random(581+k),1.749,1)
        with m.local((0,-d*.5-.194,height)):
            m.box((0,0,.325),(4.913,.422,.872),paint)
            m.box((0,0,.819),(5.073,.536,.172),sash)
            m.box((0,0,1.039),(2.681,.355,.742),paint)
            m.box((0,0,1.384),(2.978,.492,.143),sash)
            m.box((0,-.262,.566),(1.456,.185,.911),detail,.049)
            if m.lod<2:
                for k in range(5):
                    m.box((0,-.372,.233+.166*k),(1.29,.144,.092),shade(detail,.65),roll=-.344)
    if name=='Farmhouse':
        for s in (-1,1):
            with m.local((s*w*.351,-d*.5,.213)):
                m.box((0,-.827,-1.977),(2.652,1.667,3.881),brick)
                m.box((0,-1.726,1.359),(.156,.173,2.774),sash,.021)
                if m.lod<2:
                    for t in (-1,1):
                        m.beam((0,-1.719,2.02),(t*.713,-1.719,2.658),.091,.111,sash)
    if name=='AlpineInn':
        with m.local((0,-d*.5-.128,height+.419)):
            for side in (-1,1):
                for k in range(3):
                    x=side*(1.425+k*1.184)
                    h=rise*(.767-abs(x)/w*1.84)
                    m.box((x,0,h/2),(.173,.211,h),detail)
                    m.beam((x,0,h),(x-side*.943,0,-.178),.139,.139,detail)
        for s in (-1,1):
            with m.local((s*w/2,0,0),yaw=s*pi/2):
                for z in (3.488,6.714):
                    m.box((0,-.641,z),(d-.512,1.33,.188),elm)
                    rail(m,0,-1.219,z+.076,d-.711,sash,.978)
                    for t in (-1,1):
                        rail(m,t*(d-.718)/2,-.6,z+.076,1.213,sash,.978,pi/2)
                    for j in range(8):
                        x=(d-.913)*(j/7-.5)
                        m.beam((x,-.085,z-.892),(x,-1.178,z-.061),.138,.177,elm)
    # Stone skirting, including full returns at the corners.
    for k in range(4):
        with m.local(yaw=pi*.5*k):
            a,b=(w,d) if not k%2 else (d,w)
            m.box((0,-b/2-.215,-1.577),(a+.492,.104,3.327),
                  shade(brick,.773) if name=='Farmhouse' else stone)
            if m.lod<2:
                for j in range(ceil(a/3.)):
                    x=a*((j+.5)/ceil(a/3.)-.5)
                    if k==0 and abs(x)<1.2:continue
                    m.box((x,-b/2-.276,-.291),(.522,.023,.264),night)
                    for r in range(3):
                        m.box((x,-b/2-.301,-.359+r*.079),(.49,.067,.027),iron,roll=.329)

def farm(m,w,d,h,barn):
    if barn:
        # Weather vane, ridge lift, cast-iron sheave, hook and rolled ropes.
        peak=h+5.433
        m.cylinder((0,0,peak+2.454),.045,1.307,iron,12)
        m.ellipse((0,0,peak+2.688),(.181,.181,.174),bell,12,7)
        m.box((0,0,peak+3.008),(1.48,.076,.073),copper)
        for side in (-1,1):
            m.poly([(.924,side*.038,peak+3.008),(.46,side*.038,peak+2.802),
                    (.46,side*.038,peak+3.214)],bell,Y*side)
            m.poly([(-.811,side*.038,peak+2.776),(-.489,side*.038,peak+3.008),
                    (-.811,side*.038,peak+3.24),(-.998,side*.038,peak+3.24),
                    (-.998,side*.038,peak+2.776)],copper,Y*side)
        for side in (-1,1):
            with m.local((0,d*.5*side,0),yaw=pi if side==1 else 0):
                m.box((0,-.74,peak-.583),(.233,1.94,.273),elm)
                m.box((0,-.673,h+.073),(3.481,1.331,.137),timber)
                for t in (-1,1):
                    m.beam((0,-1.36,peak-.693),(t*.692,-.076,peak-1.519),.147,.124,timber)
                    m.beam((t*1.419,-.195,h-.648),(t*1.419,-1.241,h-.047),.12,.141,elm)
                m.cylinder((0,-1.449,peak-.932),.299,.143,tin,18,X)
                m.torus((0,-1.449,peak-.932),X,.238,.045,iron,16,7)
                if m.lod<2:
                    for t in (-1,1):
                        m.box((t*.118,-1.449,peak-.738),(.051,.155,.479),iron)
                        m.cylinder((0,-1.337+.262*t,peak-1.54),.024,1.326,elm,6)
                    m.torus((0,-1.079,peak-2.326),X,.119,.037,iron,12,6)
                    for j in range(5):
                        m.box((0,-.811+1.102*j/5,h+.172),(3.5,.178,.096),shade(timber,.893+.112*j/4))
                    for t in (-1,1):
                        for k in range(3):
                            x=3.179*t
                            m.box((x,-.434,.493+k*2.034),(.568,.061,.111),iron)
                            m.cylinder((x,-.471,.493+k*2.034),.031,.036,alloy,7,Y)
                        m.box((.243*t,-.477,1.38),(.062,.069,.464),alloy)
                m.box((0,-.45,5.364),(9.673,.446,.091),tin,roll=.215)
        for s in (-1,1):
            with m.local((w*.5*s,0,0),yaw=s*pi/2):
                for k in range(6):
                    x=d*((k-2.5)*.189)
                    m.box((x,-.158,h*.5),(.196,.258,h),shade(timber,.895))
                    if m.lod<2:
                        for t in (-1,1):
                            m.beam((x,-.151,h-1.1),(x+t*.628,-.151,h-.305),.121,.144,elm)
                m.box((0,-.223,h*.341),(d,.324,.155),elm)
        return
    # Raised ridge monitors and belt-driven extractor bonnet.
    for sign in (-1,1):
        with m.local((0,sign*3.127,h+1.718)):
            m.box((0,0,.311),(3.314,4.133,1.417),graphite)
            m.box((0,0,1.061),(3.878,4.488,.238),tin,.047)
            m.box((0,0,1.183),(3.933,4.546,.057),alloy)
            for t in (-1,1):
                m.box((t*1.646,0,.459),(.071,3.934,.681),night)
                if m.lod<2:
                    for r in range(5):
                        m.box((t*1.726,0,.18+.149*r),(.213,3.923,.051),alloy,pitch=t*.39)
    for sign in (-1,1):
        x=sign*4.352
        with m.local((x,-d*.5,4.137)):
            m.box((0,-.785,0),(6.734,1.674,.157),tin,roll=.11)
            m.box((0,-1.618,-.091),(6.77,.118,.25),graphite)
            for k in (-1,1):
                m.beam((k*2.477,-1.571,.024),(k*2.477,-.08,.713),.063,.063,graphite)
            if m.lod<2:
                for k in range(17):
                    m.box(((k-8)*.39,-1.686,-.095),(.189,.036,.226),amber,pitch=.411)
                m.box((0,-.607,-.143),(2.563,.176,.107),led)
            for t in (-1,1):
                m.box((t*2.573,-.318,-3.465),(.237,.251,1.246),rubber,.025)
                for j in range(4):
                    m.box((t*2.573,-.463,-3.911+.27*j),(.214,.057,.142),amber)
    with m.local((w*.5,d*.231,0),yaw=pi/2):
        m.box((0,-.203,2.168),(1.02,.551,4.338),tin)
        m.cylinder((0,-.203,4.69),.367,1.237,iron,16)
        m.lathe((0,-.203,5.253),Z,[(0,.597),(.149,.622),(.317,.251),(.352,.15)],alloy,18,True)
        if not m.lod:
            for k in range(7):
                m.box((0,-.204,.24+.627*k),(1.101,.616,.074),alloy)

def parasol(m,x,y,colour):
    with m.local((x,y,.749)):
        m.cylinder((0,0,1.041),.025,2.084,alloy,9)
        m.ellipse((0,0,2.107),(.063,.063,.083),tin,9,5)
        for i in range(10):
            mat=colour if i%2 else sash
            rows=[]
            for k in range(5):
                a=TAU*(i+.25*k)/10
                v=V((cos(a),sin(a),0))
                dip=.071*sin(k*pi/4)
                rows.append([v*.034+Z*2.084,v*.716+Z*(1.943-dip*.71),v*1.216+Z*(1.693-dip),
                             v*1.218+Z*(1.575-dip*1.21)])
            m.sheet(rows,mat,smooth=True,out=Z)
            if not m.lod:
                m.sheet(rows,shade(mat,.76),smooth=True,wrap=False,out=-Z)
                m.tube([Z*2.014,rows[0][1]-Z*.022,rows[0][2]],.014,alloy,6)

def blade(m,height,words,tint,stroke,wide=1.278):
    # Two faces on a forged mounting frame, readable from both directions.
    m.box((0,0,height+.383),(.173,.216,1.634),iron)
    m.box((0,-wide*.562,height+.642),(.101,wide*1.296,.131),iron)
    m.beam((0,-wide*1.062,height+.649),(0,-.012,height+1.184),.069,.068,iron)
    for k in (-1,1):
        m.box((0,-wide*(.63+.298*k),height+.524),(.067,.066,.233),tin)
    m.box((0,-wide*.636,height),(.186,wide,.927),tint,.061)
    for side in (-1,1):
        with m.local((side*.101,-wide*.636,height),yaw=side*pi/2):
            trim(m,0,0,0,wide-.091,.84,stroke,.026,.03)
            if m.lod<2: m.sign((0,-.027,0),words,.379,stroke,wide-.17,bold=True)

def commercial(m,w,d,h,cafe,colour):
    y=-d*.5
    with m.local((0,0,h)):
        # Recess the mechanical yard behind two stepped parapets.
        for side in (-1,1):
            u=side*(w*.5-.386)
            m.box((u,0,.351),(.295,d+.033,.808),shade(chalk,.793))
            m.box((u,0,.771),(.434,d+.212,.097),tin)
            m.box((0,side*(d*.5-.393),.356),(w-.46,.259,.776),chalk)
            m.box((0,side*(d*.5-.393),.762),(w-.17,.346,.123),tin)
            if m.lod<2:
                for k in range(6):
                    m.box((u,side*d*(k+.5)/12.,.703),(.474,.083,.187),iron)
        if cafe:
            m.box((0,y-.031,.631),(6.113,.674,1.432),colour,.067)
            m.box((0,y-.126,1.286),(6.41,.844,.166),sash)
            m.box((0,y-.172,1.432),(6.432,.925,.114),copper)
            with m.local((0,y-.407,.664)):
                m.torus((0,0,0),Y,.451,.035,chalk,27,6)
                for s in (-1,1):
                    for k in range(3):
                        m.box((s*(1.55-.111*k),0,.172-k*.164),(1.562-.277*k,.081,.063),chalk)
                m.cylinder((0,0,0),.21,.037,paper,22,Y)
                m.box((0,-.047,-.091),(.716,.074,.139),colour)
                for k in range(2):
                    m.box((0,-.102,-.105-.088*k),(.721-.144*k,.051,.033),chalk)
        else:
            # North-light strip over the aisle.
            m.box((-w*.23,.6,.726),(7.393,5.732,1.033),iron)
            for s in (-1,1):
                with m.local((-w*.23,.6+2.874*s,.787),yaw=pi if s>0 else 0):
                    windows(m,0,-.011,.091,6.917,.682,9,tin,False)
            m.box((-w*.23,.6,1.36),(7.873,6.095,.247),alloy)
            if not m.lod:
                for k in range(13):
                    m.box((-w*.23+(k-6)*.622,.6,1.516),(.052,6.031,.097),tin)
    with m.local((-w*.5+.527,y-.207,0)):
        blade(m,3.061 if cafe else 3.677,'CAFE' if cafe else 'OPEN',colour,paper)
    if cafe:
        for sign in (-1,1):
            if m.lod<2: parasol(m,sign*5.164,y-2.33,colour)
            u=sign*6.965
            m.box((u,y-2.052,.186),(.68,3.401,.374),timber,.027)
            m.box((u,y-2.052,.391),(.574,3.281,.031),elm)
            if not m.lod:
                for j in range(8):
                    village.bunch(m,u,y-3.41+.374*j,.374,Random(j*19),1.821,j)
        if m.lod<2:
            with m.local((1.254,y-3.37,0),yaw=-.427):
                for sign in (-1,1):
                    m.box((0,sign*.165,.643),(.734,.048,1.282),elm,roll=sign*.241)
                m.box((0,-.201,.714),(.623,.092,.947),night,roll=-.241)
                if not m.lod:
                    with m.local((0,-.249,.714),roll=-.241):
                        m.sign((0,-.012,.257),'TODAY',.106,chalk,.5)
                        for j in range(5):
                            m.box((0,-.015,.098-.079*j),(.419+.06*sin(3.*j),.019,.009),chalk)
    else:
        with m.local((-7.567,y-1.48,0),yaw=.185):
            # Public ice chest and paper boxes on the edge of the arcade.
            m.box((0,0,.941),(1.91,.945,1.862),white,.063)
            m.box((0,-.492,1.501),(1.812,.076,.537),blue)
            if m.lod<2: m.sign((0,-.543,1.497),'ICE',.391,led,1.588,bold=True)
            for s in (-1,1):
                m.box((s*.465,-.505,.687),(.861,.087,.964),tin,.063)
                m.box((s*.465,-.562,.692),(.749,.044,.852),alloy)
                m.box((s*.173,-.615,.811),(.079,.106,.353),iron)
        with m.local((-4.783,y-1.437,0)):
            for k,tint in enumerate([wine,amber,blue]):
                x=.593*k
                m.box((x,0,.37),(.37,.269,.737),iron)
                m.box((x,0,.976),(.566,.409,.78),tint,.026)
                m.box((x,-.211,.928),(.445,.022,.418),stone)
                if not m.lod:
                    trim(m,x,-.231,.932,.456,.445,alloy,.018,.037)
                    m.box((x,-.237,.922),(.374,.019,.395),sash)
                    m.box((x,-.242,1.052),(.318,.019,.052),graphite)
                    for j in range(6):
                        m.box((x,-.243,.791+.037*j),(.289,.019,.017),tin)
    for side in (-1,1):
        with m.local((side*w*.5,-side*d*.184,0),yaw=side*pi/2):
            for k in range(3):
                x=d*(k-1)*.163
                m.box((x,-.133,.323),(.212,.315,.654),concrete)
                m.box((x,-.146,2.026),(.15,.235,2.927),graphite)
                if m.lod<2: m.beam((x,-.198,3.584),(x,-1.027,2.929),.067,.089,iron)

def motel(m,w,d,colour):
    y=-d/2-2.16
    for sign in (-1,1):
        u=sign*(w*.5-.311)
        m.box((u,y,3.442),(.284,.357,6.994),colour,.045)
        m.box((u,y,6.942),(.346,.513,.211),alloy)
        for r in range(2):
            x=u-sign*1.382
            m.box((x,y+.673,1.414+r*3.237),(.163,1.634,2.834),shade(colour,.691))
            if m.lod<2:
                for k in range(8):
                    m.box((x+.142*sign,y+.69,.36+r*3.237+.313*k),(.313,1.782,.109),sash,pitch=sign*.181)
    with m.local((-w*.5+.883,y-.221,0)):
        m.box((0,0,4.276),(.347,.381,8.586),iron)
        m.box((0,0,6.97),(1.357,.62,5.446),petrol,.111)
        trim(m,0,-.348,6.97,1.278,5.319,paper,.051,.082)
        if m.lod<2:
            for i,c in enumerate('MOTEL'):
                m.sign((0,-.41,8.941-i*.981),c,.79,led,.952,bold=True)
        m.box((.697,0,3.924),(2.818,.594,.757),wine,.099)
        if not m.lod: m.sign((.652,-.342,3.924),'VACANCY',.373,paper,2.497,bold=True)
    for s in (-1,1):
        with m.local((s*w*.5,3.746,0),yaw=s*pi/2):
            m.box((0,-.113,3.357),(1.721,.241,6.71),petrol)
            m.box((0,-.161,6.814),(1.853,.315,.31),sash)
            if m.lod<2:
                for k in range(8):
                    m.box(((k-3.5)*.192,-.352,3.421),(.085,.274,6.616),chalk)

def promenade(m,w,d,height,name,clad,rail):
    y=-d*.5
    city=name=='CityHall'
    hotel=name=='TideHotel'
    if city:
        # Limestone architrave, corbels, gable and wide rose window.
        with m.local((0,y-.427,height)):
            depth=1.373
            m.sheet([[(x,v,z) for x,z in [(-7.827,0),(7.827,0),(0,4.131)]] for v in (.921,-depth)],
                    shade(stone,1.149),smooth=False,ring=True,cap=True)
            for side in (-1,1):
                m.beam((side*8.244,-.263,.003),(0,-.263,4.383),2.66,.373,clad)
                m.beam((side*7.993,-1.628,.079),(0,-1.628,4.294),.221,.174,copper)
                if m.lod<2:
                    m.beam((side*6.785,-1.443,.211),(0,-1.443,3.797),.203,.141,chalk)
                    for i in range(8):
                        t=i*.793+.55
                        m.box((t*side,-1.442,3.48-.53*t),(.186,.183,.239),chalk,pitch=.482*side)
            m.box((0,-.069,.039),(17.113,3.261,.354),clad)
            m.box((0,-.151,.249),(17.381,3.366,.114),chalk)
            with m.local((0,-1.398,.529)):
                fanlight(m,3.571,.075,.184,.188,chalk,night)
                m.box((0,-.067,-.049),(4.644,.454,.286),clad)
        for s in (-1,1):
            x=4.794*s
            m.box((x,y-.61,2.046),(1.626,1.322,4.093),stone)
            m.box((x,y-.853,11.166),(1.211,1.162,13.923),clad)
            m.box((x,y-.91,4.427),(1.677,1.48,.478),sash)
            m.box((x,y-.91,18.185),(1.732,1.484,.474),clad)
            m.box((x,y-.91,19.391),(1.481,1.291,2.093),stone)
            for k in range(4):
                m.box((x+(k-1.5)*.268,y-1.457,11.12),(.139,.114,12.811),shade(stone,1.032))
            if m.lod<2:
                for i in range(4):
                    m.box((x,y-1.212,4.688+i*3.232),(1.367,.754,.26),sash)
                for t in (-1,1):
                    m.box((x+t*.606,y-1.428,11.23),(.126,.183,13.092),sash)
            if not m.lod:
                with m.local((s*7.685,y-.279,2.711)):
                    m.beam((0,0,0),(0,-1.91,2.947),.076,.081,bell)
                    m.ellipse((0,-1.91,2.947),(.094,.094,.109),bell,10,7)
                    m.sheet([[(.111*sin(t/3),-1.131-t*.068,1.712+t*.103-z)
                              for z in (0.,1.674)] for t in range(12)],petrol,X)
                    for z in (.281,.718):
                        m.tube([(s*.111*sin(t/3),-1.13-t*.068,1.711+t*.103-z)
                                for t in range(12)],.031,paper,6)
        with m.local((0,y-.964,4.667)):
            fanlight(m,5.143,.137,.213,.223,chalk,night)
            m.box((0,-.189,.007),(6.052,.566,.224),stone)
    elif hotel:
        # Tiled terrace under a pergola. An inset pool of warm light marks
        # the concierge, a vertical blade reads on the approach from the port.
        with m.local((-w*.5+.417,y-.721,0)):
            m.box((0,0,13.03),(.676,2.489,14.818),petrol,.143)
            for s in (-1,1):
                with m.local((s*.346,0,13.03),yaw=s*pi/2):
                    trim(m,0,-.044,0,2.257,14.313,bell,.116,.151)
                    if m.lod<2:
                        for i,c in enumerate('HOTEL'):
                            m.sign((0,-.148,5.312-2.694*i),c,1.669,led,1.874,bold=True)
                for level in (6.356,11.858,19.362):
                    m.box((s*.251,1.284,level),(.239,1.892,.169),iron)
        with m.local((0,y+2.917,height+.234)):
            m.box((0,0,.141),(13.47,4.178,.226),concrete)
            rail(m,0,-2.02,.214,13.36,clad)
            for t in (-1,1):
                for x in (-6.,-3.,0.,3.,6.):
                    m.box((x,t*1.71,1.496),(.165,.186,2.71),clad)
                m.box((0,t*1.709,2.797),(13.162,.177,.231),clad)
            for k in range(27):
                m.box(((k-13)*.491,0,2.994),(.146,4.373,.183),sash)
            if m.lod<2:
                m.box((0,-1.974,2.216),(6.714,.22,1.12),petrol)
                m.sign((0,-2.11,2.221),'THE TIDE',.763,paper,6.063,bold=True)
        for s in (-1,1):
            for t in (-1,1):
                x=w*.5*s
                m.box((x,d*.5*t,(height+4.3)*.5),(.711,.74,height-4.1),clad)
                m.box((x,d*.5*t,height+.411),(1.117,1.169,.735),chalk,.043)
            for level in (4.686,14.29,24.021):
                m.box((s*(w*.5-.18),0,level),(1.264,d+.861,.376),sash)
        for s in (-1,1):
            with m.local((s*7.441,y-.326,3.896)):
                m.box((0,-.736,-.157),(6.236,1.678,.188),petrol,roll=.154)
                m.box((0,-1.493,-.348),(6.436,.211,.287),copper)
                for t in (-1,1):
                    m.beam((t*2.513,-1.401,-.28),(t*2.513,0,.485),.068,.083,bell)
    else:
        # A raised cornice with a shop name cut into the brickwork.
        for side in (-1,1):
            x=side*(w/2-.364)
            m.box((x,y-.183,height+.81),(.828,.876,1.34),brick)
            m.box((x,y-.183,height+1.403),(1.12,1.112,.29),clad)
            for t in (-1,1):
                m.box((x,t*(d/2-.024),(height+4.2)*.5),(.71,.731,height-4.093),shade(brick,.83))
        m.box((0,y+.036,height+.665),(w,.543,.891),brick)
        m.box((0,y-.057,height+1.199),(w+.552,.97,.226),clad)
        m.box((0,y-.087,height+1.598),(7.341,.778,1.142),brick)
        m.box((0,y-.138,height+2.191),(7.763,1.14,.209),clad)
        m.box((0,y-.491,height+1.539),(5.921,.293,.971),stone)
        if m.lod<2:
            m.sign((0,y-.652,height+1.586),'PIER   08',.615,graphite,5.247,bold=True)
            for i in range(27):
                m.box(((i-13)*.657,y-.431,height-.335),(.374,.493,.586),clad)
                m.box(((i-13)*.657,y-.691,height-.345),(.278,.056,.212),copper)
        for s in (-1,1):
            with m.local((s*6.173,y-.142,0)):
                m.box((0,-.93,3.423),(4.912,1.984,.157),wine,roll=.245)
                m.box((0,-1.901,3.012),(4.866,.129,.342),wine)
                if m.lod<2:
                    for k in range(7):
                        m.box(((k-3)*.703,-.983,3.481),(.325,2.076,.054),chalk,roll=.245)
                    m.sign((0,-1.987,3.013),'BAKERY' if s<0 else 'BOOKS',.236,sash,3.666)
        # External escape stairs are open steel grids with exposed stringers.
        with m.local((w*.5,0,0),yaw=pi/2):
            for k in range(3):
                floor=4.546+3.254*k
                s=1 if k%2 else -1
                for i in range(17):
                    x=s*(i-8)*.198
                    m.box((x,-2.098,floor+3.254*(i+1)/18),(.208,1.034,.071),iron)
                for depth in (1.588,2.613):
                    for z in (-.104,.926):
                        m.beam((-s*1.782,-depth,floor+z),(s*1.782,-depth,floor+3.254+z),.074,.098,iron)
                    if not m.lod:
                        for j in range(6):
                            m.box(((j-2.5)*.543,-depth,floor+2.103+.496*(j-2.5)*s),(.046,.04,.994),iron)
            for k in range(4):
                floor=4.501+3.254*k
                for s in (-1,1):
                    m.box((s*2.087,-1.923,floor),(.761,1.742,.135),iron)
                    m.box((s*2.318,-2.799,floor+.454),(.079,.069,1.07),iron)
                    m.box((s*2.265,-1.975,floor+.956),(.073,1.701,.072),iron)
