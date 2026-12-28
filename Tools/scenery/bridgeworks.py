"""Fabrication and concrete modules for the coastal highway.

The road axis points along X, the right shoulder lies along Y. All heights
are offsets from pavement except for plumb piers and hardware sockets.
"""
from math import atan2,hypot,sqrt
from kit import X,Y,Z,V,pi,sin,cos,TAU,civil,shade
from steelwork import bolt,flange,i_section,cross_section,zinc,silver,seam

grout=civil(1,0x414645,.918,ao=.862)
core=civil(1,0x97968f,.82,tile=3.108)
chalk=civil(1,0xc1bfb3,.79,tile=2.868)
lip=civil(1,0xd6d4c1,.668,.026,tile=2.141)
algae=civil(1,0x525951,.826,tile=2.891)
oxide=civil(3,0x8c4735,.499,.489)
iron=civil(3,0x353f48,.451,.518)
truss=civil(3,0x286074,.467,.471,tile=2.767)
edge=civil(3,0x517788,.408,.428,tile=2.418)
mast=civil(3,0x596e79,.413,.511,tile=2.061)
alloy=civil(0,0xb7c5c9,.306,.688)
wire=civil(0,0xd6d9cc,.422,.429,.058)
black=civil(0,0x171c1e,.689,.21)
lamp=civil(0,0xffedcc,.22,.17,3.4)
copper=civil(3,0xdf842d,.42,.26,.061)
ruby=civil(0,0xff2812,.17,.24,2.8)
safe=civil(0,0x61ffb3,.21,.19,1.44)
sand=civil(3,0xeab941,.465,.22)
hazard=civil(3,0xfa7418,.43,.13,.11)
white=civil(0,0xf1efdc,.41,.14,.21)
green=civil(3,0x0d594a,.41,.24)

def mould(m,x,y,z,w,d,h,r,tone,steps=3):
    # Rounded formwork corners on vertical concrete castings.
    ring=[]
    for k,(a,b) in enumerate(((1,1),(-1,1),(-1,-1),(1,-1))):
        for j in range(steps+1):
            angle=(k+j/steps)*pi/2
            ring.append((x+a*(w*.5-r)+r*cos(angle),y+b*(d*.5-r)+r*sin(angle)))
    m.sheet([[(a,b,t) for a,b in ring] for t in (z-h*.5,z+h*.5)],
            tone,smooth=False,ring=True,cap=True)

def web(m,y):
    # Plate girder with doubler plates at the field splice. The flange
    # underside (-3.205 m) and the bearing seats share a datum.
    m.box((0,y,-2.351),(12.122,.104,1.599),truss)
    m.box((0,y,-3.1365),(12.101,.691,.137),edge)
    if m.lod>=2: return
    m.box((0,y,-1.702),(12.157,.688,.126),mast)
    for x in (-5.82,-3.84,-1.92,0.,1.92,3.84,5.82):
        m.box((x,y,-2.391),(.041,.555,1.373),edge)
        m.box((x,y,-2.425),(.106,.179,1.319),mast)
    # Individual splice covers keep bolt sizes independent of the web.
    for x in (-3.,3.):
        m.box((x,y,-2.42),(.644,.171,1.329),mast)
        m.box((x,y,-3.19),(.622,.732,.117),truss)
        if m.lod: continue
        for side in (-1,1):
            m.box((x,y+.087*side,-2.416),(.043,.015,1.302),iron)
            for i in (-1,1):
                for j in range(6):
                    # Hex heads, one row per side. The concealed threads
                    # remain simple to keep a span light at driving speed.
                    m.cylinder((x+i*.206,y+.105*side,-2.947+j*.207),.034,.052,alloy,6,Y)
            for k in (-.207,0,.207):
                m.cylinder((x+k,y+.246*side,-3.269),.037,.049,zinc,6)
        for a in (-.216,.216):
            m.box((x+a,y,-3.259),(.028,.623,.035),edge)
    if not m.lod:
        for d in (-.091,.091):
            m.box((0,y+d,-3.037),(12.089,.032,.041),shade(truss,.727))
        for x in (-5.82,0.,5.82):
            for side in (-1,1):
                m.box((x,y+side*.258,-2.41),(.147,.046,1.333),mast)

def girder(m):
    # Keep the slab top below the running surface on changes in crossfall.
    m.box((0,0,-1.498),(12.102,14.891,.406),core)
    for s in (-1,1):
        with m.local(scale=(1,s,1)):
            for y in (2.367,6.227): web(m,y)
            if m.lod>=2: continue
            m.cylinder((0,7.072,-1.956),.157,12.079,algae,10,X)
            m.cylinder((0,6.741,-1.928),.084,12.114,oxide,8,X)
            for x in (-4.52,1.48):
                for flip in (-1,1):
                    m.beam((x+flip*.074,2.314,-2.401+flip*.641),
                           (x+flip*.074,6.189,-2.401-flip*.641),.121,.112,edge)
                m.box((x,4.244,-2.401),(.22,.467,.414),iron)
                for y in (2.426,6.174):
                    m.box((x,y,-2.397),(.084,.164,1.359),mast)
            for x in (-3.391,2.609):
                m.box((x,6.98,-1.997),(.115,.719,.483),iron)
                m.box((x,6.98,-2.212),(.155,.79,.072),zinc)
                m.box((x,6.98,-1.928),(.133,.68,.289),mast)
                if m.lod: continue
                for y,r in ((7.072,.159),(6.741,.086)):
                    for t in (-1,1):
                        m.cylinder((x+t*.119,y,-1.956),r*1.14,.094,edge,12,X)
                        m.cylinder((x+t*.158,y,-1.956),r*1.18,.026,alloy,12,X)
                for y in (6.673,7.29):
                    bolt(m,(x,y,-2.242),-Z,.031,nut=True)
            if m.lod: continue
            for x in (-5.492,-1.157,3.943):
                m.box((x,4.3,-1.723),(.034,3.756,.052),grout)
                m.beam((x,6.372,-2.744),(x,7.363,-1.628),.084,.102,edge)
                m.box((x,6.354,-2.733),(.286,.13,.239),mast)
                for k in (-1,1):
                    bolt(m,(x+k*.083,6.42,-2.721),Y,.022,button=True)
            for y in (1.454,3.434,4.268,5.211,6.619):
                m.box((0,y,-1.703),(12.034,.012,.009),shade(core,.67))
    if m.lod<2:
        for x in (-5.286,.714):
            m.box((x,0,-2.118),(.098,4.648,.673),truss)
            m.box((x,0,-2.468),(.274,4.692,.101),edge)
            for y in (-1.927,0,1.927):
                m.box((x,y,-2.086),(.249,.06,.673),mast)
            for s in (-1,1):
                m.beam((x,0,-2.428),(x,s*2.33,-3.088),.081,.081,mast)

def fascia(m):
    # A separate nosing follows each actual outside edge, including
    # highway flares, contact-edge cuts and angled ramp merges.
    profile=[(-.132,-1.604),(-.079,-.304),(.407,-.258),(.499,-.327),
             (.499,-.612),(.427,-.729),(.411,-1.362),(.311,-1.607)]
    cross_section(m,profile,chalk,10.096)
    m.box((0,.268,-1.538),(10.102,.447,.166),truss)
    if m.lod>=2: return
    m.box((0,.502,-.527),(10.083,.055,.093),edge)
    m.box((0,.416,-1.141),(10.069,.031,.042),grout)
    m.box((0,.436,-1.208),(10.093,.037,.023),lip)
    for x in (-4.364,-.037,4.287):
        m.box((x,.417,-1.019),(.031,.049,.681),grout)
        m.box((x,.497,-.474),(.033,.039,.318),grout)
        m.box((x,.311,-1.554),(.158,.438,.211),edge)
        if m.lod: continue
        m.box((x,.454,-.943),(.227,.053,.355),mast,.017)
        for a in (-1,1):
            for h in (-1.048,-.842):
                bolt(m,(x+.074*a,.483,h),Y,.019)
        m.cylinder((x,.357,-1.728),.059,.228,iron,12)
        m.cylinder((x,.357,-1.842),.076,.072,zinc,12)
        m.cylinder((x,.357,-1.883),.04,.011,seam,10)
    if m.lod: return
    for i in range(8):
        x=(i-3.5)*1.203
        for z,y in ((-.417,.503),(-.883,.427),(-1.292,.418)):
            m.cylinder((x,y,z),.027,.019,shade(core,.839),9,Y)
        m.box((x,.456,-1.519),(.055,.094,.099),alloy)
    m.box((-1.753,.504,-.406),(1.351,.023,.083),copper)
    for d in (-.479,.479):
        m.box((-1.753+d,.52,-.407),(.176,.014,.077),white)

def bearing(m,y):
    # Elastomeric stack with end plates, laminated shims, keeper angles
    # and anchor studs. Socket heights agree with both girder flanges.
    m.box((0,y,-3.247),(1.896,.948,.131),edge,.021)
    m.box((0,y,-3.411),(1.742,.809,.244),black,.01)
    m.box((0,y,-3.548),(2.386,1.121,.128),iron,.021)
    if m.lod: return
    for j in range(4):
        m.box((0,y,-3.337-j*.046),(1.747,.819,.012),shade(alloy,.81))
    for s in (-1,1):
        m.box((s*.924,y,-3.421),(.072,.982,.179),mast,.012)
        m.box((s*1.032,y,-3.466),(.207,.968,.058),mast,.009)
        for side in (-1,1):
            bolt(m,(s*1.061,y+side*.34,-3.438),Z,.043,nut=True)
            m.box((s*.472,y+side*.503,-3.427),(.314,.074,.191),mast,.011)
            for a in (-1,1):
                bolt(m,(s*.472+a*.099,y+side*.544,-3.408),Y*side,.022)

def crown(m):
    # Approx. 15 m hammerhead with secondary pier seats. Tilts with
    # the deck, unlike the two independently placed vertical legs.
    mould(m,0,0,-4.286,3.439,14.934,1.372,.193,chalk,1 if m.lod else 4)
    m.box((0,0,-3.617),(3.612,15.09,.133),core,.047)
    m.box((0,0,-5.026),(3.167,12.485,.356),core,.111)
    for s in (-1,1):
        with m.local(scale=(1,s,1)):
            m.beam((0,4.205,-6.712),(0,6.873,-4.592),2.789,.973,core,.104)
            m.box((0,7.421,-4.308),(2.892,.174,.513),truss,.047)
            for y in (2.367,6.227): bearing(m,y)
            if m.lod==2: continue
            m.box((0,7.517,-4.291),(1.873,.04,.089),copper)
            m.box((0,7.515,-4.413),(2.543,.04,.074),chalk)
            for i in (-1,1):
                m.box((1.732*i,6.104,-4.331),(.116,1.711,.36),oxide)
                m.box((1.808*i,6.104,-4.331),(.067,1.249,.223),sand)
                for k in range(9):
                    y=.747+k*.736
                    m.box((1.72*i,y,-4.311),(.021,.019,1.249),shade(core,.751))
                if m.lod: continue
                for y in (1.122,2.591,4.061,5.533,6.997):
                    for z in (-3.97,-4.637):
                        m.cylinder((1.731*i,y,z),.045,.026,grout,14,X)
                        m.cylinder((1.742*i,y,z),.036,.019,core,14,X)
                m.box((i*1.724,3.652,-4.795),(.037,7.192,.024),shade(chalk,.794))
                for a in (-1,1):
                    bolt(m,(i*1.783,6.104+.732*a,-4.328),X*i,.038,nut=True)
                for x in (.668,1.273):
                    bolt(m,(i*x,7.518,-4.258),Y,.028,nut=True)
    if m.lod: return
    for j in (-1,1):
        m.cylinder((1.763*j,0,-4.847),.093,13.723,iron,12,Y)
        for k in range(-4,5):
            m.box((1.792*j,k*1.488,-4.847),(.19,.067,.291),mast,.016)

def column(m):
    # Standard 4.20 m lift with a continuous shoulder at both ends.
    # The joints are kept at their real spacing even for a 60 m pier.
    mould(m,0,0,-2.1,2.749,2.316,4.248,.407,core,(6,3,1)[m.lod])
    if m.lod==2: return
    mould(m,0,0,-4.131,2.772,2.349,.071,.422,shade(grout,1.327),3)
    for k in (-1,1):
        m.box((k*1.367,0,-2.088),(.056,1.347,4.126),shade(grout,1.285))
        m.box((k*1.389,0,-2.088),(.027,1.179,4.139),shade(core,.89))
        m.box((0,k*1.164,-2.077),(1.491,.028,4.094),shade(core,1.084))
        if m.lod: continue
        for j in (-1,1):
            m.box((k*1.393,.553*j,-2.106),(.041,.017,4.081),grout)
            m.box((j*.667,k*1.177,-2.091),(.024,.013,4.064),shade(grout,1.327))
            for z in (-.517,-2.243,-3.629):
                m.cylinder((k*1.399,j*.45,z),.043,.031,shade(core,.746),12,X)
                m.cylinder((k*1.418,j*.45,z),.033,.009,chalk,12,X)
                m.cylinder((j*.533,k*1.184,z),.042,.016,shade(core,.788),12,Y)
        for z in (-1.453,-2.822):
            m.box((k*1.408,0,z),(.013,1.352,.011),shade(grout,1.373))

def ladder(m):
    # The mounting face is Y=0, the hoops project away from the pier.
    for sign in (-1,1):
        m.cylinder((sign*.324,.227,-2.099),.033,4.237,iron,9)
    if m.lod==2: return
    for j in range(14):
        m.cylinder((0,.217,-.15-.30*j),.018,.657,zinc,8,X)
    for z in (-.323,-1.524,-2.724,-3.92):
        for j in (-1,1):
            x=j*.322
            m.box((x,.102,z),(.048,.287,.076),iron)
            m.box((x,.005,z),(.163,.068,.212),mast,.013)
            if m.lod: continue
            for h in (-.068,.068):
                bolt(m,(x,.041,z+h),Y,.017,nut=True)
        if m.lod: continue
        hoop=[(.328,.21,z),(.428,.45,z)]
        hoop+=[(.434*cos(i*pi/14),.497+.422*sin(i*pi/14),z) for i in range(15)]
        hoop+=[(-.428,.45,z),(-.328,.21,z)]
        m.tube(hoop,.017,edge,6)
    if not m.lod:
        for i in range(5):
            a=i*pi/4
            m.box((.434*cos(a),.495+.422*sin(a),-2.103),(.032,.028,4.199),mast,yaw=a)

def foundation(m):
    mould(m,0,0,-.333,3.492,3.316,1.901,.527,algae,(5,2,1)[m.lod])
    m.box((0,0,-1.592),(4.928,4.238,1.749),grout,.291)
    m.box((0,0,-.699),(4.298,3.662,.308),shade(core,.817),.137)
    if m.lod: return
    for s in (-1,1):
        for j in (-1,1):
            m.cylinder((s*1.571,j*1.239,-.331),.137,.464,iron,12)
            m.cylinder((s*1.571,j*1.239,-.109),.187,.098,mast,12)

def capital(m):
    # Embed the plumb leg into the sloping hammerhead by 0.73 m.
    mould(m,0,0,-.589,2.996,2.725,2.556,.373,chalk,2 if m.lod else 5)
    mould(m,0,0,-1.782,3.071,2.791,.221,.412,truss,2 if m.lod else 5)
    if m.lod==2: return
    mould(m,0,0,-1.526,3.012,2.769,.061,.386,edge,3)
    if not m.lod:
        for s in (-1,1):
            for k in range(7):
                bolt(m,(s*1.539,(k-3)*.243,-1.774),X*s,.026)
                bolt(m,((k-3)*.308,s*1.397,-1.774),Y*s,.026)
            m.box((0,s*1.367,-1.13),(1.218,.047,.173),grout,.02)

def wet_band(m):
    # Tidal staining at the local waterline, independent of pier height.
    for i,(z,h,r,tone) in enumerate(((.118,1.561,0.,algae),(.949,.254,.02,shade(chalk,.78)),
                                    (1.142,.181,.041,sand),(1.306,.178,.034,iron))):
        mould(m,0,0,z,2.933+r,2.466+r,h,.38,tone,1 if m.lod>=2 else 5)
    if m.lod: return
    for s in (-1,1):
        m.box((0,s*1.241,.531),(1.703,.043,.412),iron,.028)
        for k in range(6):
            m.box(((k-2.5)*.268,s*1.271,.528),(.123,.023,.351),sand,pitch=.422)
        for x in (-.967,-.568,.568,.967):
            bolt(m,(x,s*1.254,1.277),Y*s,.024,nut=True)

def abutment(m):
    # The bearing shelf is recessed below the continuous wearing course.
    # Local X points into the crossing. Wing walls return into the bank.
    m.box((-.253,0,-4.391),(2.953,15.279,6.952),core,.154)
    m.box((.054,0,-3.491),(3.733,15.541,.61),chalk,.154)
    m.box((-.307,0,-7.963),(4.735,16.379,.965),grout,.129)
    for s in (-1,1):
        with m.local(scale=(1,s,1)):
            m.beam((-5.772,9.748,-3.172),(.078,7.476,-3.172),.746,5.921,core,.122)
            m.beam((-5.821,9.757,-.46),(.122,7.44,-.46),.898,.279,lip,.081)
            if m.lod>=2: continue
            for y in (2.367,6.227):
                m.box((1.658,y,-3.382),(1.167,.936,.327),iron,.033)
            m.box((1.241,6.937,-2.713),(.165,.416,.477),edge,.037)
            if m.lod: continue
            # A returned wing wall with tie pockets, release joints, weep
            # outlets and a separate battered coping over the graded fill.
            with m.local((-2.847,8.612,-3.172),yaw=atan2(2.272,-5.85)):
                for j in range(3):
                    m.box((2.11*j-2.11,-.373,.12),(.022,.038,5.581),shade(grout,1.291))
                    m.box((2.11*j-2.11,-.409,2.684),(.027,.079,.278),mast)
                for z in (-2.66,-1.061,.61,2.28):
                    m.box((0,-.384,z),(6.253,.031,.018),shade(grout,1.275))
                m.box((0,-.387,2.386),(6.189,.088,.137),truss)
                for i in range(6):
                    x=.991*i-2.478
                    for h in (-1.817,-.609,.89,1.83):
                        m.cylinder((x,-.378,h),.054,.057,shade(grout,1.22),12,Y)
                        m.cylinder((x,-.413,h),.036,.017,shade(lip,.781),12,Y)
                    if i%2==0:
                        m.cylinder((x,-.434,-.168),.14,.174,iron,14,Y)
                        m.cylinder((x,-.528,-.168),.106,.032,grout,14,Y)
                        m.cylinder((x,-.548,-.168),.091,.026,seam,14,Y)
                m.box((-.77,-.444,2.077),(1.422,.067,.414),chalk,.009)
                m.box((-.77,-.488,2.077),(1.316,.027,.276),iron,.011)
                for i in range(8):
                    m.box((-.77+(i-3.5)*.159,-.505,2.077),(.072,.026,.238),sand,pitch=.393)
            for j in range(6):
                at=j*1.163+.676
                m.box((1.241,at,-4.402),(.05,.024,6.216),grout)
                for z in (-2.121,-4.081,-6.237):
                    m.cylinder((1.246,at+.557,z),.113,.061,grout,12,X)
                    m.cylinder((1.284,at+.557,z),.081,.038,seam,12,X)

def soil_wall(m):
    # Nominal 10 m x 5 m retaining panels. Stagger joints between lifts.
    m.box((0,-.278,-3.943),(10.095,.529,5.087),grout)
    if m.lod>=2: return
    for k in range(4):
        for j in range(5):
            x=j*2.-4.+.493*(k%2)
            z=-2.102-k*1.243
            w=1.976
            if k%2:
                if j==0: w+=.492; x-=.246
                if j==4: w-=.492; x-=.246
            m.box((x,-.04,z),(w,.297,1.216),shade(core,.977+.073*sin(k*6+j*2)),.05 if not m.lod else 0.)
            if m.lod: continue
            for t in (-.293,.293):
                m.cylinder((x+w*t,.115,z),.062,.043,shade(core,.626),9,Y)

def spine(m):
    # Central welded torsion box underneath the two shared carriageways.
    # Leave the lower face open to expose the diaphragms and cross-bracing.
    m.box((0,0,-1.538),(12.172,15.06,.366),core)
    for sign in (-1,1):
        with m.local(scale=(1,sign,1)):
            web(m,4.642)
            m.box((0,4.642,-3.767),(12.122,.143,1.276),truss)
            m.box((0,4.642,-4.312),(12.142,.701,.198),edge)
            if m.lod>=2: continue
            for x in (-5.984,0,5.984):
                m.box((x,4.634,-3.787),(.093,.526,1.319),mast)
                i_section(m,(x,.0,-1.721),(x,4.648,-4.224),.216,.286,.078,.032,edge)
                i_section(m,(x,0.,-4.224),(x,4.648,-1.721),.216,.286,.078,.032,mast)
            m.box((0,2.924,-1.746),(12.119,.221,.322),shade(core,.89))
            if m.lod: continue
            for x in (-3.816,0.,3.816):
                m.box((x,4.642,-4.425),(.488,.647,.084),iron)
                for a in (-1,1):
                    for b in (-1,1):
                        bolt(m,(x+.151*a,4.642+.226*b,-4.467),-Z,.034,nut=True)
    for x in (-5.967,0,5.967):
        m.box((x,0,-2.973),(.154,.147,2.594),iron)
        m.box((x,0,-4.253),(.414,9.455,.193),edge)
        if m.lod<2:
            # Tie the central cell directly into the two outer deck webs.
            for s in (-1,1):
                i_section(m,(x,s*4.652,-4.292),(x,s*9.772,-2.782),.232,.36,.077,.043,truss)
                m.box((x,s*9.671,-2.779),(.486,.419,.687),iron)
                if not m.lod:
                    for j in range(6):
                        m.box((x,s*(5.01+j*.774),-2.552),(.071,.069,1.799-j*.111),edge)

BEAMS={'MedianGirder':(spine,3),'Girder':(girder,3),'PierCap':(crown,3),'PierLegs':(column,3),
       'PierHead':(capital,3),'PierFoot':(foundation,2),'PierSteps':(ladder,3),
       'TideMark':(wet_band,2),'Abutment':(abutment,3),'DeckEdge':(fascia,3),'SoilWall':(soil_wall,3)}
