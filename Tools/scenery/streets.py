"""Road furniture kit. Signs are cut geometry, including their lettering
and pictograms. No screenshot or low-resolution icon is used as a decal.
Local X follows the intended approach. The kerb lies to the left (-Y).
"""
from pathlib import Path
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import X,Y,Z,pi,sin,cos,TAU,export_variants,coat

def sign(rgb,glow=.035):
    return coat(rgb,.43,.21,glow,slot='EnamelSign',tile=.741)

iron=coat(0x313d45,.47,.41)
flange=coat(0x62737c,.43,.59)
wire=coat(0x191b22,.51,.33)
strap=coat(0x323841,.34,.67)
zinc=coat(0x97a0a1,.38,.53)
alloy=coat(0xc7c5b9,.32,.72)
tin=coat(0x646864,.39,.63)
aged=coat(0x634835,.79)
grain=coat(0x483629,.89)
copper=coat(0xb5511b,.39,.58)
rubber=coat(0x181b1f,.86)
concrete=coat(0x87847b,.81)
panel=coat(0x345066,.21,.43)
cream=coat(0xffefd4,.21,.14,1.34)
amber=coat(0xff8120,.26,.37,.84)
lamp=coat(0xe7faff,.16,.31,1.45)
lcd=coat(0x6fe8f3,.17,.37,.87)
white=sign(0xf5f3e8,.18)
dark=sign(0x14191d,.014)
yellow=sign(0xf9bd28,.178)
orange=sign(0xef5423,.19)
blue=sign(0x135797,.132)
green=sign(0x17684d,.11)
brown=sign(0x755137,.081)
red=sign(0xc32720,.152)
reflector=sign(0xffd057,.531)
glass=sign(0xf0f6f5,.373)

def tray(m,p,size,mat,radius):
    # Rolled rectangular sign face. The radius belongs to the silhouette,
    # independent of the thickness of the folded sheet.
    x,y,z=p
    d,w,h=size
    segments=2 if m.lod else 5
    with m.local((x,y,z)):
        def ring(u,inset):
            r=radius-inset
            return [(u,sy*(.5*w-radius)+r*cos(a),sz*(.5*h-radius)+r*sin(a))
                    for k,(sy,sz) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1)))
                    for a in [pi*.5*(k+j/segments) for j in range(segments+1)]]
        cut=min(.007,.241*d)
        rows=[ring(-.5*d,cut),ring(-.5*d+cut,0.),ring(.5*d,0.)]
        m.sheet(rows,mat,ring=True,cap=True,smooth=False)
        if not m.lod and mat==white:
            rim=ring(.5*d,cut)
            m.tube(rim+rim[:1],.0065,alloy,6)

def post(m,h,d=.059,x=.097,y=0.,foot=0.):
    n=6 if m.lod else 10
    m.cylinder((x,y,(h-.573+foot)*.5),d,h+.573-foot,zinc,n)
    m.cylinder((x,y,foot+.049),d*1.85,.295,iron,n)
    if m.lod!=0: return
    m.cylinder((x,y,h+.018),d+.007,.044,iron,n)
    # Clamp bands, installation plate and the guide collar just above
    # the ground anchor. A cap closes the bore of each galvanised pole.
    if h>1.8:
        m.box((x-d-.005,y,foot+.779),(.036,d*1.434,.158),flange,.007)
        m.box((x-d-.027,y,foot+.769),(.009,d*1.126,.078),white)
        for t in (-1,1):
            m.cylinder((x,y,foot+.778+t*.083),d+.004,.014,strap,n)
            m.box((x+d,y,foot+.778+t*.083),(.023,.037,.03),tin)
    m.lathe((x,y,h+.035),Z,[(0,d+.009),(.031,d*.873),(.056,.008)],zinc,10,True)
    m.cylinder((x,y,foot-.057),d+.109,.219,concrete,8)
    for k in range(4):
        with m.local((x,y,foot),yaw=k*pi/2):
            m.cylinder((d*1.489,0,.179),.018,.047,alloy,6)
            m.cylinder((d*1.489,0,.19),.024,.009,tin,8)
    m.cylinder((x,y,foot+.158),d*1.918,.022,flange,12)
    for z in (.19,.28):
        m.cylinder((x,y,foot+z),d+.009,.025,alloy,n)

def fixing(m,h,x=.097,y=0.,w=.643):
    if m.lod: return
    m.box((.054,y,h),(.054,w,.052),flange)
    m.cylinder((x,y,h),.075,.067,zinc,8)
    for s in (-1,1):
        m.cylinder((.082,y+s*w*.39,h),.024,.037,alloy,6,X)
        m.cylinder((.109,y+s*w*.39,h),.017,.029,iron,6,X)
        m.box((.047,y,h+s*.033),(.048,w,.014),tin)
        m.box((.166,y+s*.074,h),(.039,.047,.093),iron,.008)
        m.cylinder((.173,y+s*.074,h),.019,.068,zinc,6,X)
    m.tube([(.082,y-.077,h),(.165,y-.071,h),(.184,y-.036,h),
            (.185,y+.039,h),(.167,y+.071,h),(.077,y+.077,h)],.011,alloy,7)

def octagon(n,r,phase=0.):
    return [(r*cos(phase+i*TAU/n),r*sin(phase+i*TAU/n)) for i in range(n)]

def plate(m,h,outline,color,side=1,thickness=.044):
    # Perimeter and face use the same polygon. Local negative X is front.
    m.sheet([[(side*x,u,h+v) for u,v in outline] for x in (-thickness*.5,thickness*.5)],zinc,
            ring=True,smooth=False)
    m.poly([(side*thickness*.5,u,h+v) for u,v in outline],tin,X*side)
    m.poly([(-side*thickness*.5,u,h+v) for u,v in outline],color,-X*side)
    if not m.lod:
        # Folded edge returns, chrome clamp rivets and mounting washers.
        m.sheet([[(side*x,u*.961,h+v*.961) for u,v in outline] for x in (.016,.043)],
                flange,ring=True,smooth=False)
        rim=[(side*thickness*.5,u*.991,h+v*.991) for u,v in outline]
        m.tube(rim+rim[:1],.011,zinc,7)
        for s in (-1.,1.):
            t=.29 if len(outline)==3 else .462
            m.cylinder((-side*.029,0,h+t*s),.016,.023,flange,6,X)
            m.cylinder((-side*.043,0,h+t*s),.009,.012,alloy,6,X)

def graphic(m,z,shape,paint,layer=0):
    # A bend symbol can start at a reflex corner. Use the polygon area to
    # orient the entire silhouette before triangulation, not one corner.
    if sum(a*d-b*c for (a,b),(c,d) in zip(shape,shape[1:]+shape[:1]))>0:
        shape=shape[::-1]
    m.poly([(-.0245-layer*.0031,u,z+v) for u,v in shape],paint)

def stroke(m,z,path,width,material,layer=2):
    for y,v in path[1:-1]:
        graphic(m,z,[(y+u,v+w) for u,w in octagon(10,width*.5)],material,layer)
    for (a,b),(c,d) in zip(path,path[1:]):
        length=((a-c)**2+(b-d)**2)**.5
        x=(b-d)*width/(length*2.)
        y=(c-a)*width/(length*2.)
        graphic(m,z,[(a+x,b+y),(c+x,d+y),(c-x,d-y),(a-x,b-y)],material,layer)

def letter(m,h,text,size,material,width,y=0.,depth=-.042):
    m.sign((depth,y,h),text,size,material,width,-pi/2,True)

def chevron(m):
    # Retroreflective panel with a different face for each direction of travel.
    h=1.863
    post(m,h+.47,.064,0.)
    for a in (0.,pi):
        with m.local(yaw=a):
            tray(m,(-.103,0,h),(.046,1.022,1.216),white,.073)
            tray(m,(-.134,0,h),(.027,.976,1.17),dark,.064)
            tray(m,(-.154,0,h),(.019,.901,1.094),yellow,.056)
            with m.local((-.145,0,0),scale=(1,1 if a==0 else -1,1)):
                graphic(m,h,[(.062,.51),(.385,.51),(-.034,0),(.385,-.51),(.062,-.51),(-.387,0)],dark)
            if m.lod==0:
                for ii in (-1,1):
                    m.cylinder((-.165,.381*ii,h),.017,.034,zinc,6,X)

def stop(m):
    h=2.176
    post(m,h+.499)
    for z in (h-.298,h+.298): fixing(m,z)
    outline=octagon(8,.636,pi/8)
    plate(m,h,outline,white)
    graphic(m,h,octagon(8,.598,pi/8),red)
    letter(m,h,'STOP',.289,white,.978)

def yield_mark(m):
    h=2.28
    post(m,h+.233)
    for z in (h-.293,h+.207): fixing(m,z,w=.333)
    plate(m,h,[(.791,.468),(0,-.861),(-.791,.468)],red)
    graphic(m,h,[(.511,.303),(0,-.563),(-.511,.303)],white)
    if not m.lod:
        letter(m,h+.073,'YIELD',.126,red,.599)

def limit(m,speed):
    h=2.378
    post(m,h+.49)
    for z in [h-.26,h+.267]: fixing(m,z)
    tray(m,(0,0,h),(.046,1.081,1.534),white,.113)
    tray(m,(-.026,0,h),(.019,1.023,1.472),dark,.091)
    tray(m,(-.043,0,h),(.019,.952,1.399),white,.061)
    letter(m,h+.544,'MAXIMUM',.14,dark,.83,depth=-.061)
    letter(m,h+.021,str(speed),.53,dark,.876,depth=-.063)
    letter(m,h-.483,'km/h',.165,dark,.628,depth=-.061)

def hazard(m,kind):
    h=2.146
    post(m,h+.619)
    for z in [h-.326,h+.326]: fixing(m,z)
    for i,r in enumerate((.926,.861,.793)):
        plate_outline=[(0,r),(-r,0),(0,-r),(r,0)]
        if i==0: plate(m,h,plate_outline,yellow)
        else: graphic(m,h,plate_outline,dark if i==1 else yellow,i-1)
    def draw(shape,col=dark,layer=3): graphic(m,h,shape,col,layer)
    def wheel(x,z,r=.066,col=dark):
        draw([(x+a,z+b) for a,b in octagon(10,r)],col,5)
    if kind in ('Left','Right'):
        s=-1 if kind=='Left' else 1
        p=[(-.141,-.493),(-.141,.059),(.044,.243),(.211,.243),
           (.211,.379),(.478,.161),(.211,-.062),(.211,.099),(.072,.099),
           (.005,.031),(.005,-.493)]
        draw([(x*s,y) for x,y in p])
    elif kind=='Curves':
        stroke(m,h,[(-.117,-.431),(-.117,-.283),(.137,-.096),(.137,-.025),
                    (-.113,.144),(-.113,.307)],.139,dark,4)
        draw([(-.111,.519),(-.301,.227),(.084,.227)])
    elif kind=='Merge':
        draw([(-.289,.207),(-.079,.546),(.127,.207),(-.014,.207),(-.014,-.407),
              (-.155,-.407),(-.155,.207)])
        stroke(m,h,[(.244,-.33),(.244,-.167),(-.059,.13)],.119,dark,4)
    elif kind=='Crossing':
        for w,l in ((.081,.5),(.492,.078)):
            draw([(-w,-l),(w,-l),(w,l),(-w,l)])
    elif kind=='Drop':
        draw([(-.484,.177),(.388,-.281),(.267,-.281),(-.243,-.281)])
        draw([(-.316,.245),(-.218,.394),(.087,.231),(.007,.089)])
        draw([(.023,.078),(.1,.204),(.187,.154),(.226,.037),(.189,-.01)])
        for x,z in [(-.231,.154),(.111,-.017)]: wheel(x,z,.048)
    elif kind=='Slippery':
        draw([(-.268,.041),(-.229,.208),(-.157,.227),(-.104,.345),(.132,.345),
              (.202,.222),(.257,.184),(.244,.041)])
        draw([(-.09,.218),(-.044,.296),(.078,.296),(.131,.218)],yellow,4)
        for s in (-1,1):
            wheel(.174*s,.039)
            stroke(m,h,[(.166*s+.054*sin(i*.494),-.033-.024*i) for i in range(15)],.043,dark,5)
    elif kind=='Rockfall':
        draw([(-.44,.056),(-.136,.401),(-.14,.17),(-.236,-.054),
              (-.159,-.183),(.271,-.277),(-.253,-.277)])
        for x,z,r in [(0,.265,.079),(.087,.072,.097),(.256,-.146,.084),(.062,-.137,.04)]:
            draw([(x+a,z+b) for a,b in octagon(5,r,.36+x)])
    elif kind=='Narrow':
        for sign in (-1,1):
            stroke(m,h,[(.318*sign,-.245),(.194*sign,-.066),
                         (.194*sign,.094),(.318*sign,.263)],.088,dark,3)
        stroke(m,h,[(0,-.447),(0,.412)],.031,dark,5)
    elif kind=='Animals':
        draw([(-.322,.182),(-.247,.264),(-.194,.214),(-.221,.181),(-.168,.107),(-.116,.075),
              (-.015,.061),(.181,.108),(.268,.094),(.343,.15),(.365,.105),(.309,.039),
              (.285,-.013),(.273,-.062),(.364,-.143),(.396,-.188),(.371,-.208),(.293,-.154),
              (.166,-.093),(.204,-.172),(.311,-.267),(.266,-.284),(.131,-.204),(.08,-.095),
              (-.052,-.086),(-.11,-.099),(-.172,-.159),(-.23,-.277),(-.282,-.24),
              (-.214,-.107),(-.145,-.039),(-.268,-.068),(-.343,-.119),(-.389,-.085),
              (-.252,.006),(-.204,.012)])
        draw([(-.297,.124),(-.477,.166),(-.41,.24),(-.262,.233)])
        for dx in (0.,.082):
            stroke(m,h,[(-.31+dx,.173),(-.243+dx,.314),(-.302+dx,.406)],.031,dark,4)
    elif kind=='Tunnel':
        draw([(-.361,-.217),(-.361,.014),(-.217,.224),(0,.317),
              (.217,.224),(.361,.014),(.361,-.217)])
        draw([(-.221,-.24),(-.221,0),(-.122,.129),(0,.176),
              (.122,.129),(.221,0),(.221,-.24)],yellow,4)
        stroke(m,h,[(0,-.044),(0,-.318)],.038,dark,6)

def service(m,kind):
    h=2.451
    post(m,3.12)
    for z in (2.13,2.818): fixing(m,z,w=1.081)
    tray(m,(0,0,h),(.062,1.572,2.167),white,.133)
    tray(m,(-.045,0,h),(.048,1.486,2.076),blue,.099)
    tray(m,(-.081,0,h+.212),(.028,1.271,1.407),white,.047)
    if kind=='Fuel':
        m.box((-.13,-.124,h+.191),(.067,.587,.953),dark,.05)
        m.box((-.166,-.124,h+.393),(.023,.417,.341),white)
        m.box((-.141,-.124,h-.295),(.07,.729,.087),dark)
        m.tube([(-.127,.089,h+.051),(-.127,.282,h+.051),(-.127,.282,h-.057),
             (-.127,.381,h-.135),(-.127,.457,h-.057),(-.127,.457,h+.437),
             (-.127,.328,h+.593)],.036,dark)
        m.box((-.16,.397,h+.387),(.062,.143,.161),dark)
        title='SERVICE'
    elif kind=='Depot':
        with m.local((-.095,0,0)):
            graphic(m,h,[(-.525,.512),(0,.792),(.525,.512),(.525,-.276),
                         (.357,-.276),(.357,.347),(-.357,.347),(-.357,-.276),(-.525,-.276)],dark)
        m.box((-.138,0,h-.029),(.051,.618,.183),dark,.028)
        m.box((-.151,0,h+.093),(.047,.393,.212),dark,.037)
        for s in (-1,1):
            m.cylinder((-.176,s*.204,h-.111),.089,.075,dark,12,X)
            m.cylinder((-.183,s*.204,h-.005),.056,.023,white,12,X)
        title='GARAGE'
    else:
        with m.local((-.095,0,0)):
            graphic(m,h,[(-.469,.588),(0,.779),(.469,.588),(.464,.163),
                         (.314,-.061),(0,-.284),(-.314,-.061),(-.464,.163)],blue)
            graphic(m,h+.267,[((.342 if i%2==0 else .139)*sin(i*pi/5),
                                (.342 if i%2==0 else .139)*cos(i*pi/5)) for i in range(10)],white,1)
        title='POLICE'
    if not m.lod:
        for s in (-1,1):
            for t in (-1,1):
                m.cylinder((-.086,s*.665,h+.929*t),.022,.054,alloy,8,X)
                m.cylinder((-.117,s*.665,h+.929*t),.014,.015,flange,6,X)
            m.box((.057,s*.668,h),(.068,.051,1.954),zinc)
            m.tube([(.047,.553*s,h+1.015),(.041,.553*s,h+1.17),(-.323,.553*s,h+1.143)],.018,iron)
        m.box((-.318,0,h+1.143),(.144,1.284,.078),iron,.021)
        m.box((-.301,0,h+1.099),(.092,1.19,.023),cream)
    letter(m,h-.721,title,.207,white,1.334,depth=-.089)

def guide(m,name,route):
    for signum in (-1,1):
        post(m,3.377,.082,.142,signum*1.201)
    tray(m,(0,0,2.946),(.078,4.766,1.682),white,.164)
    tray(m,(-.057,0,2.946),(.053,4.656,1.558),green if route else brown,.121)
    if not m.lod:
        for i in range(5):
            m.box((.057,i*1.137-2.271,2.94),(.054,.064,1.513),flange,.006)
        for y in (-1.201,1.201):
            for z in (2.404,3.281):
                fixing(m,z,.142,y,1.183)
            m.box((.202,y,2.921),(.042,.196,1.294),tin,.008)
        for s in (-1.,1.):
            for t in (-1.,1.):
                m.cylinder((-.094,s*2.16,2.946+t*.692),.023,.031,zinc,7,X)
        for s in (-1,1):
            x=.142
            y=1.201*s
            m.box((x+.123,y,1.145),(.086,.141,.263),strap,.012)
            m.box((x+.172,y,1.174),(.019,.103,.064),reflector)
            for j in range(3):
                m.cylinder((x,y,1.015+j*.117),.094,.035,flange,14)
            for z in (2.343,2.734,3.146,3.535):
                m.cylinder((-.092,s*2.203,z),.015,.018,tin,7,X)
            for i in range(6):
                m.box((.113,s*(.154+i*.364),2.973),(.048,.041,1.361),tin)
        m.tube([(.104,-1.401,3.611),(.161,0,3.467),(.142,1.401,3.611)],.021,wire)
    for z in (2.408,3.54):
        m.box((.102,0,z),(.133,4.593,.126),zinc)
    letter(m,3.246,name,.448,white,4.194,depth=-.104)
    if route:
        route_shield(m,-.079,1.603,2.58,route,blue,.655)
    with m.local((-.067,0,0)):
        graphic(m,2.578,[(-.061,-.257),(.061,-.257),(.061,.007),(.227,.007),
                        (0,.276),(-.227,.007),(-.061,.007)],white)
    if not m.lod:
        for i in range(3):
            x=(i-1)*1.403
            m.beam((0,x,3.723),(-.48,x,3.947),.069,.079,flange)
            m.box((-.49,x,3.923),(.219,.841,.086),iron)
            m.box((-.491,x,3.874),(.168,.752,.034),cream)
            m.tube([(.125,x,3.517),(.139,x+.131,3.72),(-.327,x+.128,4.017),
                    (-.483,x+.104,3.941)],.018,wire)
            for j in range(9):
                m.box((-.496,x+.087*j-.353,3.981),(.184,.037,.033),flange)

def route_shield(m,x,y,z,route,face,width=1.):
    # Enamel escutcheon. Numbers stay as curves at every distance.
    with m.local((x,y,z),scale=(1.,width,width)):
        outline=[(-.679,.264),(-.478,.433),(-.276,.424),(0,.356),(.276,.424),(.478,.433),
                 (.679,.264),(.636,-.119),(.498,-.322),(.24,-.443),(0,-.51),
                 (-.24,-.443),(-.498,-.322),(-.636,-.119)]
        graphic(m,0,outline,white)
        graphic(m,0,[(u*.901,v*.862) for u,v in outline],face,1)
        letter(m,-.014,route,.394,white,.898,depth=-.051)

def gantry_detail(m):
    # Open bar grating with toe plates and a rear service ladder.
    for s in (-1,1):
        m.box((s*.642,-12.59,10.498),(.041,25.387,.224),zinc)
    if m.lod>=2:return
    for i in range(10):
        m.box(((i-4.5)*.126,-12.672,10.401),(.033,25.414,.059),flange)
    for i in range(6):
        y=-2.3-i*4.331
        m.box((.731,y,9.188),(.502,.533,.766),tin,.034)
        m.box((1.017,y,9.192),(.075,.495,.732),flange)
        m.tube([(.932,y,9.427),(.922,y-.618,9.566),(.923,y-1.677,9.483),
                (.917,y-2.483,9.534),(.917,y-3.477,9.479),(.917,y-4.352,9.419)],.034,wire)
        if not m.lod:
            m.box((1.069,y,9.314),(.043,.128,.066),alloy)
            for h in range(3):
                m.box((1.052,y,8.933+h*.069),(.042,.389,.023),strap)
    for i in range(6):
        z=4.336+i*1.167
        m.tube([(.728*cos(k*pi/14),.421+.68*sin(k*pi/14),z) for k in range(15)],.034,zinc,7)
    for k in range(1,6):
        m.box((.728*cos(k*pi/6),.421+.68*sin(k*pi/6),7.24),(.066,.053,5.85),flange)
    if m.lod:return
    for i in range(116):
        m.box((0,-.219*i,10.41),(1.263,.038,.053),tin)
    for i in range(26):
        for s in (-1,1):
            x=s*.713
            for z in (9.548,10.59):
                m.box((x,-i,z),(.316,.247,.336),flange,.028)
                for dy in (-.066,.066):
                    m.cylinder((x+s*.161,-i+dy,z),.039,.062,alloy,6,X)
    for x in (-.714,.714):
        m.cylinder((x,.063,1.442),.421,.108,flange,19)
        for i in range(8):
            m.cylinder((x+.359*cos(i*pi/4),.063+.359*sin(i*pi/4),1.533),.04,.168,tin,6)

def board_detail(m,y,exit_lane,east):
    if exit_lane:
        tray(m,(-1.017,y+2.239,10.167),(.193,2.881,.938),white,.106)
        tray(m,(-1.124,y+2.239,10.167),(.076,2.739,.827),green,.077)
        letter(m,10.156,'EXIT   12' if east else 'EXIT   11',.36,white,2.458,y+2.239,-1.193)
        for s in (-1,1): m.box((-.828,y+2.24+s*.799,9.861),(.261,.122,1.741),iron)
    if m.lod>=2:return
    for z in (6.653,7.556,8.557,9.52):
        m.box((-.79,y,z),(.186,7.349,.091),flange)
        for s in (-1,1):
            m.cylinder((-1.181,y+s*3.479,z),.033,.034,alloy,7,X)
    for i in range(15):
        m.box((-.844,y+(i-7)*.486,8.069),(.092,.062,3.137),zinc)
    if m.lod:return
    for s in (-1,1):
        k=y+s*2.119
        m.tube([(-.702,k,9.736),(-.632,k-.16,8.661),(-.652,k-.168,6.551),
                (-.834,k-.136,6.426),(-2.17,k-.079,6.074),(-2.32,k,6.114)],.031,wire)
        for r in range(12):
            v=k+(r-5.5)*.137
            m.box((-2.302,v,6.091),(.257,.037,.091),tin)
            m.box((-2.301,v,6.438),(.227,.101,.044),lamp,.01)
        for z in (6.933,7.063,8.513,8.673,9.413,9.574):
            m.cylinder((-.588,k,z),.046,.089,alloy,7,X)

def gantry(m,east):
    gantry_detail(m)
    # Origin is on the right edge of the divided viaduct.
    m.box((0,0,.694),(.922,.871,1.648),concrete,.08)
    m.box((0,0,1.497),(.857,.812,.143),iron,.029)
    for a in (-.713,.713):
        m.cylinder((a,.062,5.703),.23,9.676,flange,12)
        m.box((a,.061,.687),(.71,.781,1.37),concrete,.083)
        for z in (1.466,6.95,9.447,10.346):
            m.cylinder((a,.062,z),.327,.154,alloy,10)
        for z in (9.58,10.59):
            m.cylinder((a,-12.53,z),.121,26.64,alloy,10,Y)
        if m.lod<2:
            for i in range(25):
                m.beam((a,-i,9.58+i%2),(a,-i-1,10.58-i%2),.127,.094,zinc)
    for y in range(-25,1):
        m.box((0,y,9.607),(1.491,.088,.147),iron)
        if m.lod==0:
            for dx in (-.562,.562):
                m.box((dx,y,10.872),(.131,.091,1.136),iron)
    for dx in (-.562,.562):
        m.cylinder((dx,-12.545,11.368),.049,25.263,flange,8,Y)
    destinations=(('EAST','COAST') if east else ('WEST','CANYON'))
    for i,(name,color,num) in enumerate((('BYPASS',green,'A2'),(destinations[0],blue,'M1'),(destinations[1],blue,'M1'))):
        y=-(i+.5)*8.561
        tray(m,(-.966,y,8.068),(.224,7.451,3.385),white,.233)
        tray(m,(-1.113,y,8.068),(.093,7.293,3.241),color,.161)
        board_detail(m,y,i==0,east)
        letter(m,8.803,name,.719,white,6.78,y,-1.217)
        route_shield(m,-1.166,y-2.251,7.399,num,blue if i==0 else sign(0x144577),1.358)
        with m.local((-1.172,y,7.383),roll=-.61 if i==0 else 0.):
            graphic(m,0,[(-.15,-.629),(.15,-.629),(.15,.019),(.534,.019),(0,.667),(-.534,.019),(-.15,.019)],white)
        for s in (-1,1):
            m.box((-.791,y+s*2.119,8.596),(.357,.22,4.276),iron)
            m.beam((-.849,y+s*2.119,6.562),(-2.31,y+s*2.119,6.161),.133,.163,zinc)
            m.box((-2.281,y+s*2.119,6.242),(.347,1.866,.241),iron)
            m.box((-2.298,y+s*2.119,6.393),(.292,1.724,.063),cream)
    for h in (3.32,6.698,8.651):
        m.box((0,0,h),(1.566,.228,.213),iron)
    if not m.lod:
        for s in (-1,1):
            m.beam((s*.698,.07,6.21),(s*.698,-3.56,9.57),.23,.213,flange)
            m.cylinder((s*.719,.409,5.8),.043,9.76,iron,8)
        for i in range(33):
            m.cylinder((0,.411,1.81+i*.262),.028,1.434,zinc,6,X)

def mast(m,height,reach,finish):
    n=(12,8,5)[m.lod]
    m.cylinder((0,0,-.163),.342,.616,concrete,n)
    m.cylinder((0,0,.159),.292,.084,iron,n)
    if m.lod==0:
        for i in range(6):
            a=i*pi/3
            m.cylinder((cos(a)*.237,sin(a)*.237,.221),.025,.123,alloy,6)
            m.cylinder((cos(a)*.237,sin(a)*.237,.237),.047,.061,tin,6)
    m.lathe((0,0,0),Z,[(.18,.201),(.23,.172),(1.787,.159),(1.834,.111),
        (height-1.311,.093)],finish,n,True)
    if m.lod<2:
        for z in (.247,1.538,1.767):
            m.cylinder((0,0,z),.177,.047,zinc,n)
        m.box((.152,0,.868),(.044,.193,.674),iron,.033)
        for h in (.821,.947,1.073):
            m.box((.178,0,h),(.036,.142,.028),alloy)
    if m.lod==0:
        m.cylinder((.174,0,.37),.061,.033,zinc,8,X)
        m.box((-.159,0,1.193),(.028,.193,.141),white)
        letter(m,1.19,'RW',.063,dark,.137,depth=-.177)
    # Bend a continuous bracket at the end of the tapered column.
    m.tube([(0.,0.,height-1.367),(0.,0.,height-.971),
            (0.,-.051*reach,height-.686),(0.,-.166*reach,height-.417),
            (0.,-.332*reach,height-.222),(0.,-.74*reach,height-.009),
            (0.,-reach,height)],.091,finish,n)
    if reach>3.15:
        m.beam((0.,0.,height-1.77),(0.,-reach*.787,height-.043),.068,.057,zinc)
    with m.local((0,-reach,height)):
        m.box((0,-.39,0),(.755,1.434,.234),iron,.107)
        m.box((0,-.555,-.125),(.684,1.023,.072),zinc,.034)
        m.box((0,-.555,-.162),(.579,.961,.063),lamp,.029)
        if m.lod<2:
            for i in (-1,1):
                m.box((i*.357,-.395,-.017),(.048,1.156,.045),alloy)
            for i in range(6):
                m.box((0.,.116-.144*i,.128),(.551,.06,.051),flange)
        if not m.lod:
            for i in range(2):
                m.box(((i-.5)*.189,-.577,-.189),(.017,.919,.016),flange)
            for i in range(4):
                m.box((0.,-.302-i*.172,-.189),(.532,.018,.016),flange)
            m.cylinder((0.,-.919,.132),.11,.076,strap,8)
            m.cylinder((0.,-.919,.173),.092,.052,panel,8)

def promenade(m):
    n=6 if m.lod else 12
    m.cylinder((0,0,-.239),.241,.614,concrete,n)
    m.lathe((0,0,0),Z,[(.031,.242),(.176,.222),(.204,.127),(.884,.119),
       (1.025,.081),(4.021,.079),(4.118,.172),(4.19,.241)],iron,n,True)
    m.lathe((0,0,0),Z,[(4.19,.214),(4.673,.316)],cream,n,True)
    m.lathe((0,0,0),Z,[(4.645,.387),(4.731,.383),(4.914,.068),(5.008,.062)],iron,n,True)
    for i in range(6):
        with m.local(yaw=TAU*i/6):
            m.beam((.216,0,4.148),(.345,0,4.681),.031,.033,iron)
    if not m.lod:
        for z,r in [(.22,.141),(.281,.135),(.979,.113),(3.732,.104),(4.084,.164)]:
            m.cylinder((0,0,z),r,.063,copper,n)
        m.ellipse((0,0,5.032),(.095,.095,.107),zinc,n,6)
        m.torus((0,0,4.374),Z,.268,.017,iron,12,5)

def utility(m):
    n=(12,7,5)[m.lod]
    m.lathe((0,0,0),Z,[(-1.131,.21),(.716,.193),(9.718,.143),(10.563,.139)],aged,n,True)
    m.cylinder((0,0,10.571),.15,.127,iron,n)
    for y in (-1.68,0.,1.68):
        m.cylinder((0,y,10.185),.046,.511,iron,6)
        m.cylinder((0,y,10.226),.116,.268,panel,n)
        if m.lod<2:
            for j in range(3):
                m.cylinder((0,y,10.129+j*.083),.145,.041,blue,n)
            m.cylinder((0,y,10.392),.073,.078,iron,6,X)
    m.box((0.,0.,9.934),(.26,3.954,.208),aged,.023)
    for side in (-1,1):
        m.beam((0,0,8.641),(0,1.436*side,9.926),.076,.076,zinc)
        m.box((0,side*1.14,9.941),(.29,.087,.224),iron)
        if m.lod<2:
            for x in (-.136,.136):
                m.cylinder((x,side*1.141,9.933),.053,.061,alloy,6,X)
    if m.lod==2: return
    for h in (.69,.856,8.62,9.761):
        m.cylinder((0,0,h),.202 if h<1 else .166,.081,strap,n)
    m.cylinder((0,.501,8.313),.306,1.007,flange,n)
    m.cylinder((0,.501,8.847),.362,.111,zinc,n)
    for h in [7.886,8.004,8.693,8.785]:
        m.cylinder((0,.501,h),.333,.063,iron,n)
    m.tube([(-.18,.091,.367),(-.149,.089,7.36),(-.149,.366,7.573),
            (-.116,.534,7.815)],.039,strap,6)
    m.box((-.164,0,1.81),(.087,.29,.413),yellow)
    if m.lod==0:
        for s in (-1,1):
            m.cylinder((s*.16,.504,8.987),.063,.227,iron,8)
            m.tube([(s*.16,.504,9.016),(.251*s,.68,9.397),
                    (.424*s,1.193,9.97),(.323*s,1.68,10.39)],.023,wire,6)
        for j in range(11):
            m.cylinder((0,.224*(1-2*(j%2)),2.924+j*.46),.026,.268,iron,6,Y)
        for j in range(9):
            h=3.197+j*.487
            m.box((.18-j*.005,0,h),(.022,.061,.599),grain,.007)
        with m.local((-.197,0,0)):
            graphic(m,1.803,[(-.072,.151),(.042,.151),(-.019,.044),(.063,.044),
                             (-.057,-.149),(-.014,-.028),(-.088,-.028)],dark)
        m.cylinder((0,.504,8.341),.317,.129,alloy,n)
        m.cylinder((0,0,1.297),.195,.032,copper,n)

def conductor(m):
    segments=(17,9,6)[m.lod]
    r=(.027,.037,.044)[m.lod]
    # End points coincide with the two pole sockets even for sloping spans.
    m.tube([(-30.+60*i/segments,0.,-4.8*i*(segments-i)/segments**2)
            for i in range(segments+1)],r,wire,(6,4,3)[m.lod],False)

def delineator(m):
    m.box((0.,0.,.345),(.135,.188,1.518),white,.032)
    m.box((0.,0.,.867),(.148,.201,.315),dark)
    for x in (-1,1):
        m.box((x*.084,0,.869),(.024,.14,.098),glass if x<0 else orange,.007)
    if not m.lod:
        m.cylinder((0,0,.043),.157,.129,iron,8)
        for x in (-1,1):
            m.cylinder((x*.089,0,.561),.021,.06,zinc,6,X)

def catseye(m):
    m.box((0,0,.022),(.187,.151,.066),alloy,.025)
    m.box((0,0,.012),(.206,.162,.033),rubber,.012)
    for s in (-1,1):
        m.box((.088*s,0,.034),(.031,.126,.042),reflector if s<0 else red,.011,pitch=s*.216)

def crash(m):
    for x in (-.554,0.,.554):
        with m.local((x,0.,0.),scale=(.78,.744,1.05)):
            n=8 if m.lod else 16
            m.cylinder((0,0,-.048),.323,.239,rubber,n)
            m.cylinder((0,0,.48),.321,.963,yellow,n)
            m.cylinder((0,0,.584),.325,.344,dark,n)
            for z in (.132,.324,.829):
                m.cylinder((0,0,z),.351,.058,orange,n)
            m.cylinder((0,0,.966),.337,.082,iron,n)
            if not m.lod:
                for z in (.444,.694):
                    m.cylinder((0,0,z),.333,.038,glass,n)
                m.torus((0,0,1.005),Z,.286,.028,rubber,16,6)
                m.cylinder((.092,.134,1.012),.064,.023,alloy,10)
                m.cylinder((.092,.134,1.039),.048,.042,rubber,8)

def traffic_cones(m):
    # Temporary works platform outside the running lane.
    m.box((0.,0.,-.113),(4.584,1.368,.477),concrete,.041)
    for i in range(-1,2):
        with m.local((i*1.617,-.209*i,.129),yaw=i*.22):
            n=7 if m.lod else 12
            m.box((0,0,.053),(.465,.465,.108),rubber,.052)
            m.lathe((0,0,0),Z,[(.093,.19),(.781,.044)],orange,n,True)
            for h,r in ((.278,.157),(.487,.112)):
                m.lathe((0,0,0),Z,[(h,r),(h+.109,r-.0226)],glass,n)
            m.cylinder((0,0,.781),.034,.008,iron,n)
            if not m.lod:
                m.cylinder((0,0,.135),.197,.064,amber,12)
                m.torus((0,0,.761),Z,.048,.018,red,12,7)

    for x in (-1.214,1.214):
        m.box((x,.434,.745),(.135,.144,1.465),zinc,.013)
        m.box((x,.432,.194),(.473,.432,.289),iron,.038)
        m.cylinder((x,.437,1.585),.122,.241,amber,10)
        m.cylinder((x,.437,1.469),.135,.076,iron,10)
    m.box((0.,.381,1.132),(3.735,.096,.512),white,.046)
    m.box((0.,.319,1.132),(3.608,.043,.411),orange)
    for i in range(-4,5):
        m.poly([(i*.39+a,.294,1.132+b) for a,b in
            ((-.161,-.204),(.005,-.204),(.161,.204),(-.005,.204))],glass,-Y)

def shelter(m):
    # Small pull-off shelter, shaded bench, lit timetable and a map case.
    m.box((0,.25,-.239),(6.112,3.526,.567),concrete,.064)
    m.box((0,0,3.215),(5.74,2.624,.231),flange,.073)
    m.box((0,-1.262,3.228),(5.708,.111,.259),blue,.042)
    m.box((0,-1.027,3.075),(4.578,.161,.073),lamp)
    for x in (-2.516,0,2.516):
        m.box((x,.973,1.603),(.133,.173,3.224),iron,.032)
        m.box((x,.971,.119),(.303,.34,.164),zinc,.022)
    for x in (-1.256,1.256):
        m.box((x,1.068,1.675),(2.396,.072,2.555),panel)
        m.box((x,1.011,1.541),(2.396,.05,.087),blue)
    for x in (-1.214,.195):
        m.box((x,.137,.317),(.126,.571,.573),iron)
        m.box((x,.447,.758),(.126,.107,.754),iron)
    for i in range(4):
        m.box((-.471,-.112+i*.16,.618),(2.738,.136,.082),aged,.015)
        m.box((-.471,.435,.782+i*.138),(2.738,.081,.114),aged,.015)
    m.box((1.713,.921,1.821),(1.056,.216,1.544),alloy,.036)
    m.box((1.713,.792,1.821),(.943,.063,1.439),white)
    m.box((1.713,.733,2.366),(.913,.081,.296),blue)
    m.sign((1.713,.667,2.383),'A2',.195,white,.785,bold=True)
    m.box((-2.553,-.669,1.452),(.182,.139,2.914),flange)
    m.box((-2.568,-.673,2.61),(.104,1.007,1.023),white,.06)
    m.box((-2.641,-.673,2.61),(.061,.935,.94),blue,.043)
    letter(m,2.606,'BUS',.269,white,.819,-.673,-2.685)
    if m.lod: return
    for j in range(11):
        m.box((1.71,.741,2.146-j*.081),(.796,.067,.026),flange if j%4 else blue)
    m.sign((0,-1.339,3.226),'RIVWAY TRANSIT',.165,white,4.834,bold=True)
    for i in range(26):
        m.box((-2.511+i*.201,0.,3.34),(.068,2.289,.064),zinc)
    for x in (-2.51,2.51):
        m.beam((x,.982,2.273),(x,-.304,3.098),.091,.082,flange)


def hotline(m):
    m.box((0,0,.061),(.811,.668,.292),concrete,.042)
    m.cylinder((0,0,1.721),.112,3.283,alloy,9)
    for angle in (0.,pi):
        with m.local(yaw=angle):
            m.box((-.153,0,2.819),(.101,1.007,1.201),white,.033)
            m.box((-.209,0,2.818),(.036,.947,1.131),blue,.015)
            letter(m,2.527,'SOS',.261,white,.844,depth=-.235)
            m.tube([(-.271,-.231,3.189),(-.271,-.148,3.012),
                    (-.271,0,2.906),(-.271,.218,2.841)],.065,white,7)
            for y,z in ((-.186,3.169),(.212,2.901)):
                m.box((-.278,y,z),(.111,.231,.12),white,.031)
    m.box((0,-.143,1.39),(.465,.386,.808),orange,.065)
    m.box((0,-.355,1.393),(.376,.062,.66),iron,.035)
    m.cylinder((0,-.394,1.322),.091,.051,red,12,Y)
    m.cylinder((0,-.394,1.519),.068,.051,lcd,10,Y)
    if not m.lod:
        m.sign((0,-.438,1.161),'HELP',.067,white,.319,bold=True)
        for i in range(5):
            m.box((0,-.391,1.577+i*.018),(.23,.024,.008),alloy)
        m.cylinder((0,0,3.444),.114,.143,amber,12)
        m.tube([(-.162,-.28,1.287),(-.232,-.237,.996),(-.092,-.075,.832),
                (-.036,-.073,.671)],.024,iron,6)

def hydrant(m):
    n=8 if m.lod else 14
    m.cylinder((0,0,-.045),.261,.327,concrete,n)
    m.lathe((0,0,0),Z,[(.053,.248),(.166,.238),(.178,.167),(.746,.156),(.788,.199),
       (.869,.176),(.931,.129),(.971,.065)],red,n,True)
    m.cylinder((0,0,.991),.062,.109,iron,6)
    for z in (.124,.21,.731):
        m.cylinder((0,0,z),.192,.042,alloy,n)
    for i in range(3):
        with m.local(yaw=pi*i*.5):
            m.cylinder((-.161,0,.553),.099,.196,red,n,X)
            m.cylinder((-.26,0,.553),.117,.049,iron,n,X)
            m.cylinder((-.298,0,.553),.057,.061,alloy,6,X)
            if m.lod==0:
                m.tube([(-.259,-.092,.553),(-.249,-.122,.335),
                       (-.181,-.117,.266),(-.115,-.127,.318)],.011,iron,5)
    if not m.lod:
        for i in range(6):
            m.cylinder((.194*sin(i*pi/3),.194*cos(i*pi/3),.166),.03,.064,iron,6)

def windsock(m):
    post(m,6.293,.074,x=0.)
    m.cylinder((0,0,6.382),.129,.192,amber,8)
    m.beam((0,0,5.441),(.594,0,5.219),.054,.047,iron)
    m.beam((0,0,5.441),(.594,0,6.061),.054,.047,iron)
    m.torus((.592,0,5.646),X,.479,.043,flange,18,6)
    for i in range(6):
        def ring(v):
            r=.482-(v-.586)*.063
            return [(v,r*cos(j*pi/7),5.646-.041*v*v+r*sin(j*pi/7)) for j in range(14)]
        steps=4 if not m.lod else 2
        fabric=coat(0xf15024 if i%2==0 else 0xeae8de,.68,slot='WindCloth')
        m.sheet([ring(.586+(i+j/steps)*.666) for j in range(steps+1)],fabric,ring=True)

ASSETS={
    'SignStop':(stop,2),'SignYield':(yield_mark,2),'BendPanel':(chevron,2),
    'GantryEast':(lambda m:gantry(m,True),3),'GantryWest':(lambda m:gantry(m,False),3),
    'StreetLamp':(lambda m:mast(m,8.79,2.66,flange),3),
    'HighLamp':(lambda m:mast(m,11.26,3.78,zinc),3),'FootLamp':(promenade,2),
    'LinePole':(utility,3),'WireRun':(conductor,3),
    'ReflectorPost':(delineator,2),'RoadStud':(catseye,1),'CrashDrum':(crash,2),
    'ConeCluster':(traffic_cones,2),'BusShelter':(shelter,2),
    'Hotline':(hotline,2),'Hydrant':(hydrant,2),'WindCone':(windsock,2),
}
for s in (50,80,110):
    ASSETS['Limit'+str(s)]=(lambda m,s=s:limit(m,s),2)
for k in ('Left','Right','Curves','Merge','Crossing','Drop','Slippery','Rockfall','Narrow','Animals','Tunnel'):
    ASSETS['Caution'+k]=(lambda m,k=k:hazard(m,k),2)
for k in ('Fuel','Depot','Police'):
    ASSETS['Board'+k]=(lambda m,k=k:service(m,k),2)
for key,name,num in (
        ('Lake','Lake Luna',''),('Cape','West Cape','A1'),('Pass','Snake Pass','R6'),
        ('Highway','North Highway','M1'),('Harbour','Harbour Dam','A4'),('Valley','Stone Valley','A7'),
        ('Forest','Old Forest',''),('Canyon','Red Canyon',''),('Town','Dry Valley','A2')):
    ASSETS['Guide'+key]=(lambda m,name=name,num=num:guide(m,name,num),2)
if __name__=='__main__':
    export_variants('Roadside',ASSETS,sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ())
