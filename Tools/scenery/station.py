"""Paired drive-through charging and repair station from the supplied
day/night service area references. The road and all six contact surfaces
use the same dimensions as the driver and the clearance audit, in metres.
"""
from math import pi,sin,cos,sqrt
from kit import X,Y,Z,V,TAU,coat,civil,shade
import architecture as arc
import frontage as wall
import shop_details as fit

pistachio=coat(0x9ccf26,.548,.042,.103)
jade=coat(0x008843,.419,.064,.136)
green=coat(0x12b83e,.384,.075,.342)
deep=coat(0x057439,.42,.06,.087)
glow=coat(0x4aff84,.271,.034,2.268)
backlit=coat(0xf3ffef,.217,.057,2.151)
curb=coat(0x87898b,.747,.017)
ceramic=coat(0xeee9dc,.421,.138)
white=coat(0xf9f9ed,.383,.191)
seal=coat(0x252c2b,.557,.198)
asphalt=coat(0x1d2328,.791)
silver=civil(0,0xc4cbc9,.348,.581)
rail=civil(0,0x717975,.432,.563)
graphite=coat(0x374047,.465,.541)
iron=civil(3,0x343f44,.518,.446)
gold=coat(0xfdaa1d,.386,.03,.176)
orange=coat(0xea592d,.417,.08,.204)
red=coat(0xc82b28,.483,.06,.131)
dark=coat(0x133529,.421,.08)
black=coat(0x131f21,.594,ao=.714)

def bevel_path(w,h,r,steps):
    points=[]
    for i,(a,b) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
        for j in range(steps+1):
            t=pi*.5*(i+j/steps)
            points.append((a*(w*.5-r)+r*cos(t),b*(h*.5-r)+r*sin(t)))
    return points

def plate(m,x,y,z,w,h,t,r,mat):
    # Convex custom profiles avoid tiny flat bevels on long signs.
    edge=bevel_path(w,h,r,(8,4,2)[m.lod])
    m.sheet([[(x+u,y+offset,z+v) for u,v in edge] for offset in (t*.5,-t*.5)],
            mat,ring=True,smooth=False,cap=True)

def mesh_panel(m,w,h,y,cell=.092):
    if m.lod: return
    zstep=cell*sqrt(3.)
    for i in range(-int(w/(3*cell))+1,int(w/(3*cell))):
        x=i*1.5*cell
        for j in range(-int(h/zstep),int(h/zstep)+1):
            z=zstep*(j+.5*(i%2))
            if abs(z)+.868*cell>=h*.5-.014: continue
            # Honeycomb grid with relief: three cast edges per cell.
            # Every inner edge has a single owner.
            a=V((x+cell,y,z))
            for k in (1,2,3):
                t=k*pi/3
                b=V((x+cell*cos(t),y,z+cell*sin(t)))
                c=V((x,y+.004,z))
                m.poly([a,b,b.lerp(c,.148),a.lerp(c,.148)],green,-Y)
                m.poly([a.lerp(c,.148),b.lerp(c,.148),b.lerp(c,.164)+Y*.012,
                        a.lerp(c,.164)+Y*.012],deep,-Y)
                a=b

def wordmark(m,z=0.,height=.473,y=-.121):
    # Slight italic rake and rounded extrusion. Local positive X is the
    # left edge of a sign as viewed from the traffic lane in the game.
    scale=height/.47
    with m.local((0,y,z),scale=(scale,scale,scale)):
        for v,d,mat in ((.025,.075,deep),(-.027,.072,white),(-.066,.022,backlit)):
            for side in (-1,1):
                m.lathe((side*.924,v,0),Y,[(-d*.5,.25),(d*.5,.25),(d*.5,.127),(-d*.5,.127),
                        (-d*.5,.25)],mat,36 if not m.lod else 16,oval=.926,radial=X)
            for x in (-.342,.239):
                m.box((x+.178,v,0),(.131,d,.459),mat,.005,pitch=-.123)
                m.beam((x+.156,v,-.021),(x-.16,v,.205),d,.118,mat,.004)
                m.beam((x+.072,v,.043),(x-.203,v,-.197),d,.116,mat,.004)

def strip(m,w,h,mark=False):
    radius=min(.176,h*.243)
    plate(m,0,-.016,0,w,h,.074,radius,white)
    plate(m,0,-.051,0,w-.071,h-.072,.052,radius-.026,jade)
    plate(m,0,-.074,0,w-.117,h-.104,.032,radius-.041,deep if mark else green)
    mesh_panel(m,w-.134,h-.086,-.112,.091)
    if mark and m.lod<2:
        wordmark(m,height=h*.563,y=-.145)
    for side in (-1,1):
        m.box((0,-.101,side*(h*.5-.063)),(w-.463,.032,.029),glow)

def fascia(m,run,long=False):
    width=6.19 if long else 5.81
    strip(m,width,.827,True)
    for s in (-1,1):
        span=(run-width)*.5-.466
        v=s*(span+width+.236)*.5
        plate(m,v,-.043,.113,span,.171,.064,.071,deep)
        plate(m,v,-.088,.105,span-.106,.061,.041,.026,glow)
        if m.lod: continue
        for j in range(2):
            m.box((s*(width*.5+.356)+s*j*(span-.498),-.046,-.142),(.014,.024,.281),curb)
        for k in range(int(span*1.496)):
            m.cylinder((s*(width*.5+.31+k*.642),-.057,-.289),.019,.027,silver,8,Y)

def roof(m):
    # Continuous radiused aluminium cassette with a darker inset at the
    # soffit. Both long faces and both approaches are legible from the car.
    def edge(w,d,z,r):
        return [(x,y,z) for x,y in bevel_path(w,d,r,(8,4,2)[m.lod])]
    m.sheet([edge(19.267,11.529,5.114,.28),edge(19.564,11.868,5.249,.41),
             edge(19.584,11.888,5.929,.421),edge(19.396,11.763,6.021,.391)],
            white,ring=True,cap=True,smooth=False)
    m.sheet([edge(19.589,11.891,5.906,.417),edge(19.589,11.891,5.947,.417)],
            silver,ring=True,smooth=False)
    m.box((0,0,5.113),(19.012,11.368,.137),ceramic,.068)
    for s in (-1,1):
        with m.local((9.791*s,0,5.584),s*pi*.5):
            fascia(m,11.739)
        with m.local((0,5.946*s,5.584),pi if s>0 else 0.):
            fascia(m,19.41,True)
    if m.lod<2:
        for i in range(7):
            x=-8.369+i*2.789
            m.box((x,0,5.021),(.164,11.472,.097),white)
            for side in (-1,1):
                y=1.477*side
                m.cylinder((x,y,4.968),.224,.114,silver,24)
                m.cylinder((x,y,4.923),.181,.061,backlit,24)
                m.box((x+.01,side*3.484,5.011),(.658,.352,.093),graphite,.021)
                m.box((x+.01,side*3.484,4.959),(.541,.257,.064),backlit,.011)
                if not m.lod:
                    for k in (-1,1):
                        m.box((x+k*.126,side*3.484,4.918),(.018,.271,.017),ceramic)
        if not m.lod:
            for j in range(88):
                y=-5.509+j*.126
                m.box((0,y,5.048),(18.942,.009,.014),shade(ceramic,.7))
            fit.solar(m)
    # Diagonal cap-to-column returns and the rainwater channels.
    for s in (-1,1):
        m.box((s*9.331,0,5.032),(.254,10.811,.138),silver)
        m.box((0,s*5.421,5.01),(18.83,.362,.199),ceramic)
        m.box((0,s*5.626,5.042),(18.912,.055,.072),glow)
        for j in (-1,1):
            m.beam((6.771*s,4.52*j,4.454),(8.327*s,4.52*j,5.193),.244,.218,ceramic,.029)
            m.beam((6.771*s,4.52*j,4.384),(6.771*s,3.08*j,5.192),.219,.243,ceramic,.042)
            m.box((6.771*s,4.52*j,4.819),(1.293,.857,.394),white,.119)

def totem(m):
    # Roadside mast. Luminance and the channel shadow below the characters
    # keep the board readable when looking into the afternoon sun.
    m.box((0,0,.218),(1.27,2.992,.377),curb,.062)
    m.box((0,0,4.201),(.758,2.461,7.939),graphite,.087)
    m.box((0,0,7.543),(.797,2.74,2.833),silver,.08)
    for side in (-1,1):
        with m.local((side*.408,0,0),side*pi/2):
            m.box((0,-.017,3.189),(2.388,.17,5.846),ceramic,.064)
            m.box((0,-.108,4.308),(2.243,.047,3.756),black,.048)
            for k in (-1,1):
                m.box((k*1.119,-.142,4.313),(.029,.046,3.785),glow)
            with m.local((0,-.036,7.496)):
                plate(m,0,0,0,2.641,2.811,.164,.167,jade)
                plate(m,0,-.084,0,2.485,2.678,.029,.079,green)
                for k in (-1,1):
                    m.box((1.226*k,-.12,0),(.048,.058,2.641),glow)
                    m.box((0,-.12,k*1.318),(2.446,.058,.047),glow)
                if m.lod<2:
                    mesh_panel(m,2.372,2.578,-.129,.082)
                    wordmark(m,z=-.791,y=-.196,height=.391)
                    # Winged horse in relief on the green insert.
                    with m.local((0,-.189,.38)):
                        def badge(profile):
                            m.poly([(-x,0,z) for x,z in profile],backlit,-Y)
                        badge([(-.883,.178),(-.476,.39),(-.421,.568),(-.358,.416),
                               (-.162,.301),(.096,.136),(.441,.153),(.614,.039),
                               (.579,-.172),(.381,-.246),(-.155,-.174),(-.347,.029),
                               (-.419,.164),(-.782,.049)])
                        badge([(-.298,.212),(-.183,.454),(.617,.862),(.463,.516),
                               (.832,.679),(.773,.445),(.487,.26),(.739,.316),
                               (.616,.129),(.236,.018),(-.16,.089)])
                        for line in (((-.211,-.029),(-.528,.014),(-.79,-.186)),
                                     ((-.197,-.101),(-.51,-.18),(-.479,-.42)),
                                     ((.387,-.15),(.419,-.41),(.238,-.661)),
                                     ((.467,-.09),(.691,-.25),(.827,-.584))):
                            m.tube([(-x,-.009,z) for x,z in line],[.084,.06,.026],backlit,9)
                        m.tube([(-.492,0,.043),(-.667,0,.083),(-.852,0,.015),
                                (-.829,0,-.117),(-.95,0,-.162)],[.068,.077,.062,.05,.019],backlit,9)
            if m.lod==2: continue
            for i,(grade,price,col) in enumerate((('PULLS 98','61.99',gold),('95','59.99',green),
                                                  ('DIESEL','58.99',orange),('EV','24H',glow))):
                z=5.637-.876*i
                m.box((0,-.138,z-.367),(2.103,.016,.024),iron)
                m.box((.962,-.157,z),(.107,.027,.361),col)
                m.sign((.528,-.167,z),grade,.156,white,.61,bold=True)
                m.sign((-.439,-.174,z),price,.338,backlit,1.024,bold=True)
            m.box((0,-.126,1.378),(2.148,.061,1.707),deep,.024)
            # Repair cross plus a direction arrow at car-window height.
            for w,h in ((.288,.991),(.991,.288)):
                m.box((.372,-.181,1.426),(w,.059,h),backlit,.014)
            for sign in (-1,1):
                m.beam((-.408,-.188,1.426+sign*.446),(-.796,-.188,1.426),.074,.174,glow,.019)
            if not m.lod:
                for row in range(5):
                    m.box((0,-.091,.412+.061*row),(2.192,.054,.032),silver)
        m.box((0,side*1.239,4.388),(.782,.062,3.438),jade)
        for x in (-.354,.354):
            m.box((x,side*1.274,4.402),(.033,.033,3.435),glow)

def tower(m,x,y,number):
    m.box((x,y,2.744),(.71,.529,5.338),white,.073)
    m.box((x,y,1.16),(.739,.55,1.778),ceramic,.038)
    m.box((x,y,3.998),(.765,.59,1.548),white,.034)
    m.box((x,y,4.511),(.814,.629,.411),green,.059)
    m.box((x,y,.444),(.739,.55,.259),graphite,.041)
    for s in (-1,1):
        with m.local((x,y+s*.295,0),pi if s>0 else 0):
            plate(m,0,-.008,3.981,.682,1.48,.042,.071,jade)
            plate(m,0,-.032,3.964,.601,1.384,.044,.051,deep)
            if m.lod<2:
                m.sign((0,-.068,4.054),str(number),.528,backlit,.423,bold=True)
                m.box((0,-.061,3.694),(.398,.02,.038),glow)
                m.box((0,-.011,2.444),(.671,.041,.572),seal)
                for i,c in enumerate((green,pistachio,gold)):
                    z=2.609-i*.161
                    m.box((.23,-.045,z),(.084,.029,.108),c)
                    m.sign((-.046,-.055,z),('98','95','EV')[i],.096,backlit,.295)
            if not m.lod:
                for j in range(6):
                    m.box((0,.016,1.122+j*.071),(.556,.014,.021),silver)
                for t in (-1,1):
                    m.box((t*.342,.017,1.621),(.022,.017,2.196),silver)
            m.box((0,.017,.731),(.701,.016,.043),jade)
        with m.local((x+s*.357,y,3.259),s*pi/2):
            m.box((0,-.024,0),(.482,.036,1.597),deep,.019)
            m.box((0,-.053,.597),(.397,.027,.104),pistachio)
            if m.lod<2:
                for i,label in enumerate(('98','95','EV')):
                    m.sign((0,-.071,.265-i*.345),label,.163,backlit,.312)
            m.box((0,-.057,-.643),(.441,.024,.049),glow)

def dispenser_header(m):
    # A hanging grade marker with two short rails linking the top of
    # the dispenser to the canopy beam.
    for s in (-1,1):
        m.box((s*.799,.296,3.497),(.078,.083,2.694),silver,.021)
        m.box((s*.801,.276,2.878),(.095,.111,.648),seal,.013)
    m.box((0,.296,4.811),(1.754,.172,.112),rail,.017)
    for side in (-1,1):
        with m.local((0,.285+side*.067,3.328),pi if side>0 else 0.):
            plate(m,0,-.016,0,1.933,.674,.115,.069,jade)
            plate(m,0,-.079,0,1.841,.594,.071,.046,white)
            if m.lod<2:
                m.sign((-.269,-.128,.0),'PULLS',.188,seal,.841,bold=True)
                for j,tint in enumerate((green,gold,red)):
                    m.box((.708-j*.17,-.132,0),(.124,.023,.39),tint,pitch=-.259)
                m.box((0.,-.079,-.349),(1.762,.094,.046),backlit)

def island(m,s):
    y=s*4.52
    arc.pump_island(m,y+s*.0805)
    for i in (-1,1):
        number=(1 if s>0 else 3)+(i>0)
        tower(m,i*6.771,y,number)
        with m.local((i*3.432,y+s*.052,.132),0 if s>0 else pi):
            arc.pump(m,0,0,number,jade,glow)
            dispenser_header(m)
        for b in (-1,1):
            arc.bollard(m,i*3.432+b*1.51,y,jade,True)
    if m.lod==2: return
    # Keep loose items on the shop terrace. On a steep approach a tall
    # cabinet on the central kerb would lean out into the swept lane.
    with m.local((s*6.184,5.626,-.194)):
        m.box((0,0,.804),(1.346,.618,.994),silver,.048)
        m.box((0,-.322,.811),(1.261,.064,.936),ceramic,.031)
        m.box((0,-.348,1.228),(1.213,.044,.113),jade)
        m.box((0,.154,1.4),(1.182,.276,.241),graphite,.024)
        if not m.lod:
            for j in range(4):
                x=(j-1.5)*.258
                colour=(white,glow,orange,pistachio)[j]
                m.cylinder((x,.143,1.628),.092,.329,colour,14)
                m.cylinder((x,.143,1.812),.05,.073,deep,9)
                m.cylinder((x,.143,1.587),.094,.101,white,16)
                for k in range(7):
                    m.box((x,-.367,.461+k*.078),(.208,.015,.02),rail)
            m.tube([(-.571,-.248,1.302),(-.571,-.248,1.501),(.571,-.248,1.501),
                    (.571,-.248,1.302)],.024,rail,9)

def shop(m):
    m.room=wall.PARTS
    m.entry=wall.SHOP
    arc.slab(m,24.32,12.88,5.116,base=-.94,top=.112)
    with m.local((0,0,.106)):
        for k in range(7):
            m.box((0,5.381+k*.171,.012),(20.462,.007,.019),curb)
    m.box((0,11.644,2.31),(20.258,9.794,4.412),wall.finish(wall.RENDER,ceramic))
    arc.cornice(m,0,11.647,4.562,20.988,10.437,white,glow)
    m.box((0,6.641,3.793),(20.544,.337,.72),jade,.033)
    for s in (-1,1):
        arc.entrance(m,-.05+s*.788,6.664,pair=-.05)
        rooms=(wall.BAY,wall.PARTS) if s<0 else (wall.CAFE,wall.SHOP)
        arc.windows(m,s*5.894,6.64,1.961,7.484,2.779,6,graphite,False,.61,rooms)
        arc.downpipe(m,s*9.776,6.472,4.611)
        with m.local((s*10.137,11.674,0),s*pi/2):
            arc.windows(m,0,0,2.018,7.024,2.337,6,graphite,True,.29,(wall.STORAGE,wall.BAY))
            arc.cabinet(m,3.456,-.089)
            m.box((0,-.058,3.844),(9.738,.318,.612),jade,.021)
            m.box((0,-.245,3.631),(9.519,.065,.055),glow,.014)
            if m.lod<2:
                m.sign((0,-.236,3.901),'SERVICE',.273,backlit,3.1,bold=True)
        if m.lod<2:
            with m.local((s*6.026,6.455,3.801)):
                strip(m,7.831,.681,False)
                m.sign((0,-.146,.0),'CAFE' if s>0 else 'RIVWAY    /    PARTS',
                       .322,backlit,5.286,bold=True)
            m.box((9.968*s,6.476,1.786),(.269,.414,3.287),white,.03)
            m.box((9.938*s,6.239,1.79),(.053,.042,3.349),glow)
        if m.lod: continue
        m.box((1.763*s,6.528,1.773),(.162,.243,3.336),jade)
        m.box((1.771*s,6.41,1.77),(.08,.029,3.31),glow)
        # Retractable wiper cart on the shop side of the island.
        m.box((s*5.881,6.297,.381),(7.183,.655,.406),curb,.057)
        m.box((s*5.881,6.198,.483),(7.278,.675,.164),ceramic,.031)
        for j in range(5):
            x=s*(3.363+j*1.271)
            m.cylinder((x,6.11,.586),.038,.047,silver,9)
    arc.windows(m,0,6.675,3.061,3.117,.674,3,rail,False)
    arc.rooftop(m,-5.92,12.722,4.781)
    m.box((0,6.212,3.827),(4.472,.636,1.109),ceramic,.131)
    if m.lod<2:
        with m.local((0,5.876,3.846)):
            strip(m,4.306,.884,True)
        m.box((0,6.121,3.261),(4.146,.415,.102),silver,.021)
        m.box((0,6.095,3.194),(3.423,.188,.069),backlit,.01)
    if not m.lod:
        arc.wheel_stack(m,8.971,5.676,3)
        arc.cabinet(m,-9.424,6.588)
    fit.service(m)

def service(m):
    # The road, not the FBX, owns the travelling surface in the bay.
    # 8.181 m clear between the two kerbs and 4.9 m under the fittings.
    shop(m)
    roof(m)
    for s in (-1,1):
        island(m,s)
    with m.local((11.93,7.62,.098)):
        totem(m)
