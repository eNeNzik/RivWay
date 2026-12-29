"""A road-mobile incident command unit, on a separate police plot.

The body, glazing and all the real axles use the same vehicle datum.
Forward is local +X. Truck length 10.97 m, width 2.55 m excl. mirrors.
"""
from math import cos, sin, pi
from kit import V,X,Y,Z,TAU,coat,civil,shade
import architecture as form
import frontage as wall
import cabins
import workgear as rig

LOCATION=(-.463,7.528,.015)
ANGLE=-2.69
FORE,AFT=3.828,-2.484
steel=civil(0,0xabb0ac,.4,.66)
zinc=civil(0,0xd1d5d5,.34,.632)
deep=civil(0,0x536069,.373,.614)
silver=coat(0xe9edf1,.31,.491)
pearl=coat(0xe1e2de,.438,.421)
enamel=coat(0xeeeeda,.532)
trim=coat(0x33363b,.424,.448)
blue=coat(0x1347ab,.391,.165,.061)
ink=coat(0x162238,.541)
lime=coat(0xdfef28,.403,.162,.288)
white=coat(0xeef4fa,.443,.087,.198)
reflect=coat(0x549fff,.23,.264,2.22)
red=coat(0xff3b22,.383,.18,1.213)
amber=coat(0xffad2e,.358,.146,1.141)
orange=coat(0xff541b,.469,.122)
led=coat(0xfff3db,.261,.024,1.71)
graphite=coat(0x272a2d,.685,.22)
glass=coat(0x253443,.438)
tire=coat(0x323333,.834,glow=.014,ao=.863)
black=coat(0x0d1419,.638,ao=.57)

def running_gear(m):
    m.box((0,0,.924),(10.623,1.464,.48),trim,.087)
    for s in (-1,1):
        m.box((-.138,s*.611,.688),(10.022,.232,.248),deep,.032)
    for x in (FORE,AFT):
        m.cylinder((x,0,.524),.107,2.143,trim,12,Y)
        m.ellipse((x,0,.493),(.218,.353,.267),graphite,10,7)
        for s in (-1,1):
            with m.local((x,0,0),scale=(1,s,1)):
                if x==AFT:
                    m.cylinder((0,.711,.528),.522,.296,tire,22,Y,.037)
                if m.lod:
                    rig.wheel(m,(0,1.066,.527),.527,.336,1,True)
                else:
                    with m.local((0,1.066,.527)):
                        sidewall=[(-.174,.3),(-.172,.414),(-.134,.498),(-.097,.527)]
                        for q in (-.091,-.031,.031,.091):
                            sidewall.extend(((q-.004,.527),(q-.004,.517),(q+.004,.517),(q+.004,.527)))
                        sidewall.extend(((.108,.526),(.147,.486),(.165,.448),(.169,.414),(.164,.366),(.158,.322)))
                        # Preserve the through-bore. A capped tyre masks the
                        # recessed steel wheel and the ventilation holes.
                        sidewall.extend(((.137,.306),(-.174,.30)))
                        m.lathe((0,0,0),Y,sidewall,tire,56)
                        for j in range(13):
                            with m.local(pitch=TAU*j/13):
                                m.box((0,.169,.381),(.131,.003,.022),graphite)
                                for k in range(6):
                                    m.box((.082+.007*k,.171,.381),(.004,.003,.027),trim,pitch=.253)
                        for r in (.351,.421,.459):
                            m.torus((0,.166,0),Y,r,.004,graphite,36,5)
                        m.lathe((0,0,0),Y,[(.12,.328),(.157,.329),(.176,.314),(.166,.294),
                                (.128,.287),(.094,.261),(.091,.155),(.127,.123)],zinc,56,True)
                        m.torus((0,.181,0),Y,.302,.009,silver,48,8)
                        m.torus((0,.106,0),Y,.272,.009,steel,48,8)
                        m.torus((0,.136,0),Y,.146,.012,steel,48,8)
                        m.cylinder((0,.149,0),.122,.099,steel,32,Y,.01)
                        m.cylinder((0,.212,0),.089,.034,zinc,24,Y,.009)
                        m.torus((0,.185,0),Y,.113,.009,deep,24,6)
                        for j in range(10):
                            a=j*TAU/10
                            m.cylinder((.223*cos(a),.095,.223*sin(a)),.032,.009,black,16,Y)
                            m.torus((.223*cos(a),.099,.223*sin(a)),Y,.032,.003,deep,14,5)
                            m.cylinder((.152*cos(a+.291),.12,.152*sin(a+.291)),.018,.063,trim,6,Y)
                            m.cylinder((.152*cos(a+.291),.158,.152*sin(a+.291)),.014,.022,zinc,6,Y)
                        for j in range(36):
                            with m.local(pitch=j*TAU/36):
                                for i in (-1,1):
                                    m.box((0,i*.119,.516),(.021,.051,.011),graphite,yaw=-i*.27)
                # Inner wheelhouse, arch return lip and a suspended mudflap.
                n=(29,16,7)[m.lod]
                def opening(radius):
                    return [(radius*cos(j*pi/n),.53+radius*sin(j*pi/n)) for j in range(n+1)]
                ring=opening(.619)
                m.sheet([[(u,b,z) for u,z in ring] for b in (.715,1.274)],
                        trim,lambda i,j:V((-ring[j][0],0,.53-ring[j][1])))
                m.sheet([[(u,1.249,z) for u,z in ring],[(u,1.249,1.197) for u,_ in ring]],
                        pearl if x==FORE else steel,Y)
                m.sheet([[(u,b,z) for u,z in opening(r)] for b,r in
                         ((1.251,.617),(1.277,.629),(1.284,.644),(1.253,.664))],deep,Y)
                m.box((-.636,1.049,.428),(.058,.431,.522),tire)
                if m.lod<2:
                    m.box((-.671,1.058,.239),(.024,.379,.042),steel)
                    m.box((0,.767,.806),(1.362,.091,.781),black)
                    m.tube([(u,1.277,z) for u,z in opening(.633)],.013,zinc,7)
                    for z in (.36,.459):
                        m.cylinder((-.674,1.111,z),.017,.018,zinc,7,X)
                if x==AFT:
                    for x0 in (-.04,.14):
                        m.cylinder((x0,.478,.611),.097,.513,black,10)
                    m.box((-.711,.483,.471),(2.,.145,.067),trim)
                    m.box((.787,.611,.381),(.278,.079,.087),steel)

def anchor(m,x,y,z,handle=True):
    m.box((x,y,z),(.196,.026,.117),deep,.022)
    if m.lod: return
    m.box((x,y+.013,z),(.169,.019,.091),trim,.013)
    m.box((x,y+.028,z+.016),(.142,.022,.026),steel,.011)
    if handle:
        m.box((x,y+.031,z),(.133,.036,.049),zinc,.007)
    m.cylinder((x,y+.036,z-.021),.013,.016,zinc,9,Y)

def shutters(m):
    # Separated lower stowage and battery lockers on either side of the
    # rear axle. Hinges and recessed latches stay inside the body width.
    for a,b in ((-5.379,-4.181),(-4.181,AFT-.633),(AFT+.633,-.653),(-.653,.511),
                (.511,1.693),(1.693,2.681)):
        mid=(a+b)*.5
        w=b-a-.023
        m.box((mid,.947,.773),(w,.605,.801),steel,.016)
        m.box((mid,1.249,.757),(w-.032,.028,.702),pearl,.011)
        if m.lod==2: continue
        m.box((mid,1.267,.493),(w-.063,.009,.029),zinc)
        anchor(m,mid,1.267,.934)
        for s in (-1,1):
            m.cylinder((mid+s*w*.356,1.269,.421),.017,.143,deep,7,X)
            if not m.lod:
                m.box((mid+s*w*.356,1.268,.449),(.102,.013,.065),zinc)
        if a<-5. or a>1.6:
            m.box((mid,1.266,.651),(.159,.021,.064),amber,.008)
    m.box((2.947,1.055,.779),(.535,.377,.873),graphite,.049)
    if m.lod<2:
        for z in (.439,.734,.989):
            m.box((2.969,1.151,z),(.444,.216,.049),zinc,.015)
            if not m.lod:
                for j in range(7):
                    m.box((2.788+j*.061,1.187,z+.025),(.032,.088,.008),deep)
    m.box((2.266,1.254,.341),(.186,.036,.274),tire,.016)
    m.box((2.266,1.275,.344),(.126,.026,.14),orange,.007)

def command_side(m):
    shutters(m)
    m.box((-1.339,1.228,1.169),(8.104,.055,.079),deep,.013)
    m.box((-1.352,1.253,3.719),(8.145,.061,.106),zinc,.015)
    # Full-size access door with a small insulated window.
    m.box((-.292,1.238,2.35),(1.001,.042,2.376),trim,.021)
    m.box((-.292,1.259,2.347),(.968,.036,2.337),silver,.018)
    if not m.lod:
        for x in (-4.917,-3.34,-1.634,.539,2.377):
            for j in range(14):
                m.cylinder((x,1.239,1.285+j*.178),.006,.013,steel,7,Y)
        for x in (-5.312,-1.438,2.552):
            m.box((x,1.257,3.518),(.251,.117,.081),deep,.015)
            m.box((x,1.274,3.472),(.228,.096,.021),enamel)
        m.box((-.295,1.285,1.339),(.842,.031,.089),steel,.01)
        for j in range(8):
            m.box((-.584+j*.084,1.306,1.339),(.042,.014,.052),graphite)
    for i,x in enumerate((-4.173,-2.469,-.292,1.741)):
        w=.609 if i==2 else 1.094
        yy=1.269 if i!=2 else 1.304
        m.box((x,yy-.038,2.957),(w+.068,.094,.628),graphite,.046)
        m.box((x,yy+.013,2.957),(w,.018,.556),glass,.021)
        with m.local((x,yy+.025,2.957),pi):
            wall.panes(m,0,0,0,w-.045,.502,1,wall.DISPATCH if i!=2 else wall.LOBBY,
                       sill=1.106,dim=.642)
            if m.lod<2:
                m.box((0,.0,-.301),(w+.136,.129,.044),steel,.011)
                m.box((0,.001,.334),(w+.143,.094,.045),pearl)
                if i!=2: m.box((-.194,-.011,0),(.032,.025,.582),trim)
    if m.lod<2:
        for x in (-5.363,2.642):
            m.box((x,1.256,2.457),(.058,.062,2.489),steel)
            m.box((x,1.303,3.592),(.117,.019,.042),amber,.007)
        for z in (1.492,2.354,3.251):
            m.cylinder((-.777,1.29,z),.024,.141,steel,9)
        anchor(m,.062,1.286,1.971)
        m.box((-1.02,1.256,1.993),(.13,.036,.101),deep,.012)
    # Matching fluorescent and blue livery, split at the hinges. Side
    # lettering is always authored afresh on the other side of the van.
    for a,b,y in ((-5.328,-.803,1.26),(-.755,.163,1.288),(.219,2.636,1.26)):
        m.box(((a+b)*.5,y,2.236),(b-a,.011,.268),blue)
    for j in range(6):
        u=-4.826+j*.493
        for a,b,z,c in ((u,u+.482,2.102,blue if j%2 else lime),
                        (u+.144,u+.626,2.37,lime if j%2 else blue)):
            v=.154 if z>2.21 else -.45
            low=2.102 if z>2.21 else 1.261
            m.poly([(a,1.269,z),(b,1.269,z),(b-.146 if v>0 else b+v,1.269,low),
                    (a-.146 if v>0 else a+v,1.269,low)],c,Y)
    if not m.lod:
        for j in range(7):
            u=-5.219+j*1.252
            if -.901<u<.315: continue
            for z in (1.263,3.642):
                m.cylinder((u,1.254,z),.012,.028,deep,7,Y)

def face(m,side):
    # Curved corners of the cab; the base is inset around the steer axle.
    with m.local(scale=(1,side,1)):
        m.box((4.87,1.031,.817),(.812,.419,.763),steel,.089)
        m.box((4.868,1.202,.618),(.783,.122,.49),deep,.039)
        m.box((4.872,1.251,.963),(.757,.017,.248),blue)
        m.box((4.726,1.267,.961),(.202,.021,.246),lime)
        m.box((4.859,1.243,1.116),(.767,.052,.049),zinc)
        m.box((3.816,1.191,1.587),(1.908,.122,.802),silver,.039)
        # Raked service stripe and a yellow 'L' on each front corner.
        def band(x1,z1,x2,z2,d,c,y):
            m.poly([(x1,y,z1),(x2,y,z2),(x2,y,z2-d),(x1,y,z1-d)],c,Y)
        band(2.791,2.181,3.258,2.129,.23,blue,1.259)
        band(3.277,2.119,4.937,1.584,.229,blue,1.257)
        band(4.954,1.581,5.207,1.482,.229,blue,1.24)
        band(4.291,1.789,4.604,1.689,.229,lime,1.261)
        band(4.606,1.458,4.937,1.351,.158,lime,1.259)
        m.box((4.966,1.233,1.098),(.499,.036,.159),pearl,.012)
        m.box((4.971,1.269,1.094),(.332,.018,.094),black,.014)
        m.box((4.976,1.281,1.093),(.302,.014,.043),amber,.013)
        m.box((3.038,1.192,2.364),(.517,.127,1.481),pearl,.061)
        m.box((3.042,1.267,2.524),(.314,.034,.087),trim)
        m.box((3.041,1.288,2.519),(.229,.022,.063),deep)
        m.box((3.268,1.254,2.189),(.023,.017,1.639),graphite)
        anchor(m,3.512,1.268,1.668)
        m.box((4.091,1.167,3.178),(1.971,.142,.188),steel,.049)
        m.box((4.113,1.214,3.134),(2.033,.092,.062),black,.015)
        # Side glass follows the descending belt line at the front.
        for x,z,u,v,r in ((3.295,2.243,3.295,3.186,.109),(3.293,2.226,4.963,1.711,.089),
                          (4.933,1.724,4.912,3.174,.078),(4.574,1.864,4.566,3.173,.04)):
            m.beam((x,1.213,z),(u,1.213,v),.089,r,graphite,.022)
        m.box((3.148,1.257,1.598),(.171,.031,.402),trim,.031)
        m.box((3.152,1.284,1.542),(.142,.027,.254),deep,.013)
        if m.lod==2: return
        for s in (-1,1):
            m.box((3.146+s*.161,1.263,1.531),(.016,.017,.526),steel)
        m.tube([(4.976,1.174,2.958),(5.009,1.473,3.036),(4.951,1.573,3.014),
                (4.893,1.634,2.932),(4.839,1.634,2.159),(4.843,1.594,2.086),
                (4.953,1.246,1.967)],.029,black,9)
        for z,h in ((2.684,.469),(2.287,.263)):
            m.box((4.903,1.556,z),(.215,.294,h),graphite,.071)
            m.box((4.795,1.565,z),(.044,.26,h-.053),trim,.024)
            m.box((4.769,1.567,z),(.013,.227,h-.08),glass,.006)
            if not m.lod:
                for t in range(4):
                    m.box((5.013,1.554,z+h*((t+.5)/4-.5)),(.026,.241,.019),steel)
        m.box((4.963,1.217,2.962),(.211,.106,.103),trim,.028)
        m.tube([(3.133,1.296,1.36),(3.064,1.358,1.394),(3.064,1.358,2.006),
                (3.094,1.272,2.064)],.019,zinc,8)
        for z in (1.37,1.875):
            m.box((4.952,1.233,z),(.061,.074,.111),zinc,.009)

def cabglass(m):
    with m.local(LOCATION,ANGLE):
        # Curved laminated windscreen with a slight rake and a side
        # quarterlight. There is no depth-writing panel behind the glass.
        def p(k,z):
            y=k/6
            return (5.378-.247*(z-1.914)-.082*y*y,1.167*y,z)
        m.sheet([[p(k,z) for k in range(-6,7)] for z in (1.881,2.266,2.995,3.158)],
                cabins.front,X)
        for side in (-1,1):
            with m.local(scale=(1,side,1)):
                m.poly([(3.263,1.207,2.194),(4.577,1.207,1.83),
                        (4.584,1.207,3.19),(3.263,1.207,3.19)],cabins.smoke,Y)
                m.poly([(4.572,1.21,1.825),(4.916,1.21,1.677),
                        (4.933,1.21,3.19),(4.572,1.21,3.19)],cabins.front,Y)
                m.poly([(4.91,1.209,1.687),(5.303,1.166,1.881),
                        (4.998,1.166,3.153),(4.91,1.209,3.19)],cabins.smoke,Y)

def cab(m):
    with m.local((4.009,0,1.089)):
        cabins.cabin(m,2.438,2.463,2.161,False)
    m.box((3.985,0,1.436),(2.338,2.437,.551),silver,.104)
    m.box((5.091,0,1.553),(.503,2.359,.676),steel,.118)
    m.box((2.799,0,2.381),(.134,2.291,2.021),pearl,.05)
    m.box((3.932,0,3.284),(2.429,2.484,.299),silver,.138)
    m.box((3.427,0,3.481),(1.311,2.276,.179),pearl,.079)
    # Visor, roof fairing, radio whip and the blue light bar.
    m.box((5.092,0,3.254),(.397,2.419,.226),silver,.089,pitch=.156)
    m.box((5.148,0,3.138),(.307,2.366,.063),graphite,.025,pitch=.076)
    m.box((4.823,0,3.504),(.328,2.143,.113),trim,.05)
    m.box((4.816,0,3.597),(.281,2.063,.11),blue,.046)
    for s in (-1,1):
        face(m,s)
        m.beam((5.274,s*1.146,1.842),(4.978,s*1.137,3.279),.122,.113,trim,.029)
        m.cylinder((3.639,s*1.088,3.557),.034,.26,trim,9)
        m.beam((3.639,s*1.088,3.629),(3.339,s*1.115,4.347),.013,.013,trim)
        m.box((4.956,s*.731,3.608),(.029,.505,.083),reflect,.024)
        m.box((4.941,s*.444,3.616),(.041,.052,.079),zinc,.012)
        if not m.lod:
            for i in range(6):
                m.box((4.979,s*(.532+i*.085),3.601),(.022,.054,.053),led,.01)
        m.box((5.18,s*1.071,1.783),(.171,.268,.244),trim,.04)
        m.box((5.032,s*1.068,3.376),(.228,.142,.102),deep,.017)
        m.box((5.149,s*1.068,3.384),(.028,.097,.043),amber,.01)
        if m.lod==2: continue
        # Twin pantograph wipers.
        y=s*.561
        m.cylinder((5.378,y,1.899),.031,.117,deep,10,X)
        for k in (-1,1):
            m.beam((5.44,y+k*.018,1.918),(5.395,y+.271+k*.018,2.041),
                   .02,.024,graphite)
        m.beam((5.437,y-.298,1.989),(5.381,y+.49,2.072),.034,.032,black)
    m.box((5.327,0,1.864),(.19,2.171,.108),black,.04)
    if m.lod<2:
        m.sign((5.298,0,3.249),'POLICE',.159,ink,1.277,pi*.5,True)
    # Stepped grille and air openings wrap round the recessed lights.
    m.box((5.266,0,1.316),(.287,2.125,.943),graphite,.132)
    m.box((5.371,0,1.342),(.131,1.629,.829),black,.039)
    m.box((5.306,0,.672),(.293,2.338,.542),steel,.079)
    m.box((5.416,0,.614),(.148,1.564,.333),trim,.043)
    m.box((5.474,0,.604),(.052,1.511,.246),black,.021)
    for i in range(5):
        w=1.725-i*.065
        z=1.712-i*.167
        m.box((5.466,0,z),(.106,w,.074),deep,.022,pitch=-.094)
        m.box((5.512,0,z+.019),(.019,w-.011,.029),steel,.009)
    m.box((5.333,0,.366),(.284,2.296,.127),silver,.048)
    m.box((5.461,0,.869),(.092,1.672,.104),steel,.031)
    for s in (-1,1):
        y=s*.953
        m.box((5.347,y,1.19),(.216,.494,.486),black,.078)
        m.box((5.426,y,1.267),(.121,.399,.132),steel,.039)
        m.box((5.449,y,1.071),(.107,.424,.147),deep,.039)
        m.box((5.502,y,1.208),(.022,.369,.024),led,.007)
        m.box((5.473,y+s*.198,1.127),(.036,.053,.149),amber,.008)
        m.box((5.432,y,.591),(.08,.337,.156),trim,.024)
        m.box((5.474,y,.612),(.034,.27,.067),white,.019)
        if m.lod==2: continue
        for j in (-1,1):
            m.cylinder((5.501,y+j*.073,1.077),.062,.039,zinc,14,X)
            m.cylinder((5.529,y+j*.073,1.077),.042,.021,led if j==s else glass,14,X)
        if not m.lod:
            for j in range(4):
                m.box((5.498,y+.079*(j-1.5),1.269),(.027,.059,.067),enamel,.017)
            for j in range(3):
                m.box((5.496,s*.532,.529+j*.086),(.023,.353,.024),deep,.004)
    m.box((5.502,0,.649),(.026,.582,.181),white,.009)
    if m.lod<2:
        m.box((5.521,0,1.564),(.047,.918,.182),trim,.018)
        m.box((5.547,0,1.564),(.015,.872,.159),graphite,.006)
        m.sign((5.562,0,1.564),'RIVWAY',.108,white,.78,pi*.5,True)
        m.sign((5.523,0,.651),'RW 415',.096,ink,.454,pi*.5,True)
    if not m.lod:
        for j in range(11):
            m.box((5.444,(j-5)*.114,1.353),(.019,.027,.742),trim)

def tail(m):
    # Service doors, rear folding step, glazing and a high-level repeater.
    with m.local((-5.383,0,0),-pi/2):
        m.box((0,-.006,2.394),(2.493,.094,2.496),steel,.022)
        for side in (-1,1):
            u=.596*side
            m.box((u,-.061,2.369),(1.151,.063,2.334),silver,.026)
            m.box((u,-.094,2.24),(1.146,.009,.265),blue)
            m.box((u,-.106,2.936),(.718,.046,.623),trim,.012)
            m.box((u,-.141,2.936),(.623,.023,.529),glass)
            if m.lod==2: continue
            for j in range(4):
                x=side*(.113+j*.269)
                m.poly([(x,-.095,1.316),(x+side*.221,-.095,1.316),
                        (x+side*.117,-.095,1.786),(x-side*.098,-.095,1.786)],
                       lime if j%2 else blue,-Y)
            m.box((side*1.148,-.079,3.53),(.129,.076,.119),red,.023)
            m.box((side*.791,-.059,.782),(.552,.083,.203),trim,.028)
            for j,c in enumerate((red,red,white,amber)):
                m.box((side*(.598+j*.126),-.111,.784),(.115,.033,.131),c,.013)
            m.sign((u,-.108,2.237),'POLICE',.129,white,.752,bold=True)
            m.tube([(1.021*side,-.126,1.915),(1.021*side,-.19,1.925),
                    (1.021*side,-.19,2.371),(1.021*side,-.111,2.406)],.019,zinc,7)
            for z in (1.466,2.202,3.286):
                m.box((side*1.161,-.137,z),(.161,.059,.069),deep,.008)
                m.cylinder((side*1.138,-.181,z),.021,.121,zinc,9)
        m.box((0,-.096,3.507),(1.176,.114,.127),graphite,.024)
        m.box((0,-.157,3.522),(1.104,.044,.078),red,.014)
        m.box((0,-.117,.49),(2.521,.231,.162),trim,.03)
        m.box((0,-.124,.451),(2.406,.243,.027),steel)
        m.box((0,-.047,.842),(.521,.043,.156),white)
        if not m.lod: m.sign((0,-.084,.848),'RW 415',.082,ink,.422,bold=True)

def comms(m):
    # Retracted telescoping mast, low-profile ventilation and data link.
    for x in (-3.619,-1.42,.581):
        m.box((x,0,3.776),(1.486,1.132,.087),deep,.042)
        m.box((x,0,3.872),(1.339,1.044,.211),pearl,.094)
        if not m.lod:
            m.cylinder((x+.196,0,3.993),.352,.022,trim,22)
            for i in range(10):
                a=TAU*i/10
                m.beam((x+.196,.0,4.01),(x+.196+.319*cos(a),.319*sin(a),4.01),
                       .027,.014,zinc)
            m.cylinder((x+.196,.0,4.017),.036,.029,steel,12)
            for j in range(5):
                m.torus((x+.196,0,4.013),Z,.085+.066*j,.007,steel,16,5)
            for s in (-1,1):
                m.box((x,s*.512,3.859),(.926,.057,.065),trim)
                for k in range(18):
                    m.box((x+(k-8.5)*.048,s*.546,3.861),(.025,.032,.084),steel)
    m.cylinder((-4.798,0,3.862),.221,.241,trim,12)
    for j in range(4):
        z=3.942+j*.48
        m.cylinder((-4.798,0,z+.243),.089-j*.016,.511,zinc,12)
        m.cylinder((-4.798,0,z+.489),.093-j*.016,.044,deep,10)
    m.box((-4.801,0,5.886),(.415,1.105,.137),graphite,.044)
    for y in (-.457,.457):
        m.cylinder((-4.805,y,5.984),.112,.142,pearl,14)
        m.cylinder((-4.805,y,6.527),.019,1.02,deep,10)
        m.cylinder((-4.805,y,6.984),.026,.117,trim,8)
    m.cylinder((-4.81,0,6.073),.091,.275,steel,9)
    m.ellipse((-4.81,0,6.191),(.123,.123,.114),white)
    if m.lod: return
    coords=[(-4.791+.107*cos(i*TAU/17),.107*sin(i*TAU/17),3.914+.014*i) for i in range(124)]
    m.tube(coords,.011,tire,6)
    m.tube([coords[0],(-4.63,0,3.811),(-4.473,.753,3.8),(2.014,.753,3.8),
            (2.014,0,3.752)],.018,tire,7)
    m.ellipse((1.984,0,3.774),(.392,.392,.276),enamel)
    for y in (-1.026,1.026):
        for j in range(9):
            m.box((-4.912+j*.877,y,3.811),(.079,.082,.148),steel)
        m.tube([(-4.907,y,3.903),(2.217,y,3.903)],.029,zinc,9)
        m.tube([(-4.907,y,3.867),(2.217,y,3.867)],.027,trim,9)

def mobile(m):
    with m.local(LOCATION,ANGLE):
        running_gear(m)
        m.box((-1.354,0,2.456),(8.089,2.472,2.588),silver,.098)
        m.box((-1.345,0,3.707),(8.116,2.503,.087),zinc,.023)
        m.box((-1.329,0,.938),(8.096,1.387,.561),trim,.058)
        for s in (-1,1):
            with m.local(scale=(1,s,1)):
                command_side(m)
            if m.lod<2:
                yaw=pi if s>0 else 0
                m.sign((1.427,s*1.278,1.736),'POLICE',.517,ink,2.169,yaw,True)
                m.sign((1.427,s*1.278,2.237),'MOBILE COMMAND',.127,white,1.875,yaw,True)
                m.sign((-5.076,s*1.282,2.234),'112',.128,white,.313,yaw,True)
        tail(m)
        cab(m)
        comms(m)

def sign(m):
    # Double-sided unit beacon at the corner nearest the turn-in.
    with m.local((13.584,2.197,0)):
        m.box((0,0,.127),(1.217,2.93,.281),deep,.03)
        m.box((0,0,1.567),(.634,2.803,2.893),steel,.061)
        m.box((0,0,3.926),(.836,2.834,2.742),blue,.101)
        for s in (-1,1):
            with m.local((s*.432,0,3.901),s*pi/2):
                m.box((0,-.014,.057),(2.594,.03,2.529),ink,.031)
                m.box((0,-.038,-1.084),(2.479,.038,.069),reflect)
                m.box((0,-.038,1.188),(2.479,.038,.064),reflect)
                if not m.lod:
                    for j in range(4):
                        m.box((0,.081,-2.407-j*.118),(2.37,.022,.016),deep)
                if m.lod==2: continue
                emblem=[(-.742,.798),(0,1.014),(.742,.798),(.717,.308),(.51,.069),
                        (0,-.184),(-.51,.069),(-.717,.308)]
                for zoom,y,mat in ((1.016,-.059,white),(.914,-.067,blue)):
                    m.poly([(x*zoom,y,.398+(z-.398)*zoom) for x,z in emblem],mat,-Y)
                # The first three points of a concave star have opposite
                # winding to the whole outline. Emit each sector facing the
                # road so neither face of the beacon loses its white star.
                star=[(sin(i*pi*.2)*r,-.094,.469+cos(i*pi*.2)*r)
                      for i,r in enumerate((.347,.139)*5)]
                for a,b in zip(star,star[1:]+star[:1]):
                    m.poly([(0,-.094,.469),a,b],white,-Y)
                m.sign((0,-.047,-.636),'POLICE',.419,white,2.171,bold=True)
                m.sign((0,.084,-1.962),'UNIT 04',.198,ink,1.921,bold=True)
                for i in range(10):
                    m.box(((i-4.5)*.256,.083,-2.773),(.252,.025,.332),lime if i%2 else blue)
    for x in (-13.4,12.469,14.741):
        form.bollard(m,x,.825,blue)

def equipment(m):
    # Portable light trailer and control tent. The street side remains
    # unobstructed, including the operating width of the wheel stop.
    with m.local((-9.893,12.39,.009),.14):
        rig.trailer(m,True)
    with m.local((7.82,12.691,.01),-.234):
        for side in (-1,1):
            for x in (-3.415,3.415):
                m.box((x,side*2.465,.082),(.47,.465,.175),graphite,.03)
                m.cylinder((x,side*2.465,1.354),.046,2.732,steel,8)
                m.beam((x,side*2.465,1.879),(x*.762,side*2.465,2.617),.044,.047,zinc)
            m.beam((-3.448,side*2.469,2.611),(3.448,side*2.469,2.611),.056,.062,zinc)
            m.box((0,side*2.509,2.559),(7.086,.057,.229),blue)
            m.box((0,side*2.554,2.483),(7.081,.053,.023),lime)
            m.box((side*3.517,0,2.559),(.057,5.114,.229),blue)
            for face in (Z,-Z):
                m.poly([(-3.559,side*2.56,2.644),(3.559,side*2.56,2.644),
                       (1.394,0,3.439),(-1.394,0,3.439)],blue,face)
                m.poly([(3.559*side,-2.56,2.644),(3.559*side,2.56,2.644),
                        (1.394*side,0,3.439)],shade(blue,.817),face)
        m.box((0,2.471,1.358),(6.818,.033,2.389),shade(ink,1.591))
        if m.lod==2: return
        m.sign((0,2.431,1.735),'POLICE',.44,white,3.016,bold=True)
        m.sign((0,-2.569,2.571),'INCIDENT RESPONSE',.119,white,3.141,bold=True)
        m.box((0,-.677,.869),(3.912,.854,.073),steel,.021)
        for x in (-1.756,1.756):
            for s in (-1,1):
                m.beam((x,-.662+s*.342,.048),(x,-.661-s*.35,.85),.039,.044,deep)
            m.box((x,1.297,.49),(.638,.607,.982),graphite,.049)
            for j in range(4):
                m.box((x,.976,.211+j*.21),(.532,.064,.059),deep)
        for x in (-1.212,.018,.99):
            m.box((x,-.624,.942),(.449,.364,.063),graphite,.012)
            m.box((x,-.433,1.137),(.449,.031,.314),trim,.011,roll=-.26)
            m.box((x,-.456,1.146),(.407,.019,.267),glass,.009,roll=-.26)
            if not m.lod:
                for j in range(4):
                    m.box((x,-.684+j*.057,.976),(.361,.039,.016),deep)
                m.box((x,.141,.471),(.514,.469,.083),graphite,.016)
                m.box((x,.374,.719),(.514,.068,.423),ink,.031)
                for s in (-1,1):
                    for a in (-1,1):
                        m.beam((x+s*.251,.141+a*.275,0),(x+s*.183,.141+a*.157,.46),
                               .033,.033,zinc)
    if m.lod==2: return
    for x,y in ((-12.61,3.248),(-9.982,3.41),(-7.187,3.519),(8.13,3.753),(10.478,3.55)):
        m.box((x,y,.041),(.449,.426,.088),tire,.023,yaw=.304)
        for a,b in ((.064,.321),(.321,.458),(.458,.571),(.571,.642),(.642,.748)):
            m.lathe((x,y,0),Z,[(z,.184-z*.201) for z in (a,b)],
                    white if a in (.321,.571) else orange,14)

def precinct(m):
    form.slab(m,32.2,22.32,base=-.94)
    sign(m)
    mobile(m)
    equipment(m)
    # Herringbone edge markings and insulated cable ducts.
    for side in (-1,1):
        m.box((side*7.374,7.478,.022),(.112,7.171,.018),white)
        m.box((side*10.071,3.967,.023),(5.482,.119,.021),white)
        for j in range(11):
            m.box((side*(7.76+j*.429),3.144,.022),(.137,1.497,.016),amber,yaw=-.399*side)
        for j in range(2):
            m.box((side*(8.391+j*3.273),16.242,.026),(.099,8.712,.029),white)
    with m.local((-.46,7.528,.014),ANGLE):
        for s in (-1,1):
            m.box((0,s*1.827,.011),(11.93,.074,.016),white)
    if not m.lod:
        for s in (-1,1):
            m.box((s*11.934,19.668,.416),(3.22,.562,.832),form.concrete,.049)
            for j in range(11):
                m.box((s*11.934-.5+j*.112,19.378,.552),(.097,.042,.372),
                      blue if j%2 else lime,pitch=-.413)
