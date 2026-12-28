"""Operator interiors, separate UV-tinted glazing and controls.
Local +X is forward. Positions and dimensions in metres.
"""
from kit import X,Y,Z,V,pi,TAU,sin,cos,coat,shade

cloth=coat(0x3a4245,.847)
cushion=coat(0x586269,.786)
ebony=coat(0x1c252a,.772)
wheel=coat(0x202129,.806)
alloy=coat(0xb1aeb2,.314,.65)
trim=coat(0x777377,.641,.41)
ochre=coat(0xda811e,.714)
ice=coat(0xa2cea9,.511,.027,.938)
orange=coat(0xfb791a,.411,.063,.993)
front=coat(0x355a6c,.42,0.,0.,.591,'Glazing')
smoke=front._replace(ao=.839)

def seat(m,x,y,z,driver=True,operator=False):
    with m.local((x,y,z)):
        m.box((0,0,.182),(.374,.448,.384),ebony,.039)
        m.box((.038,0,.41),(.489,.531,.133),cushion,.057,pitch=.079)
        m.box((-.189,0,.724),(.143,.513,.654),cloth,.057,pitch=-.141)
        m.box((-.248,0,1.168),(.172,.316,.229),cloth,.063)
        for s in (-1,1):
            m.cylinder((-.238,s*.074,1.064),.012,.19,alloy,6)
            m.box((-.151,s*.237,.707),(.158,.104,.615),cloth,.044,pitch=-.127)
            m.box((.04,s*.255,.446),(.459,.085,.109),cloth,.028)
            if not m.lod:
                m.tube([(-.141,s*.222,.526),(-.161,s*.213,.964),(-.18,s*.212,1.003)],.012,ochre,6)
            if operator:
                m.box((.042,s*.335,.656),(.663,.147,.238),ebony,.031)
                m.cylinder((.242,s*.345,.827),.057,.147,wheel,10)
                m.cylinder((.209,s*.345,.961),.028,.183,trim,8,pitch_axis)
                m.ellipse((.169,s*.345,1.051),(.056,.047,.091),ebony,9,6)
                m.cylinder((.133,s*.345,1.068),.017,.033,orange,8,X)
                if not m.lod:
                    for j in range(4):
                        m.box((.025+.042*j,s*.339,.785),(.027,.059,.024),ochre if j==1 else trim)
        if driver and not operator:
            normal=V((.81,0,-.586))
            centre=V((.397,0,.893))
            m.cylinder((.552,0,.786),.041,.429,ebony,9,normal)
            m.torus(centre,normal,.207,.021,wheel,24,7)
            m.cylinder(centre,.078,.107,ebony,13,normal)
            for u in (-Y,Y,-V((.586,0,.81))):
                m.beam(centre,centre+u*.196,.051,.036,trim,.006)
        if not m.lod:
            for j in range(5):
                m.box((-.111-.014*j,0,.597+j*.094),(.045,.349,.067),cushion,.016,pitch=-.137)
            m.beam((-.268,.274,1.082),(.124,.264,.382),.059,.026,wheel)
            m.box((.132,.264,.452),(.067,.057,.041),orange,.008)

pitch_axis=V((-.32,0,.947))

def instruments(m,x,y,z,operator=False):
    with m.local((x,y,z),pitch=.273):
        m.box((0,0,0),(.117,.473,.273),ebony,.036)
        if operator:
            m.box((-.063,0,0),(.017,.423,.212),cloth)
            m.box((-.079,-.051,-.089),(.016,.264,.016),ice)
            m.beam((-.08,-.131,-.071),(-.08,.022,.075),.018,.018,orange)
            m.box((-.092,.023,.023),(.012,.012,.102),ice)
            for j in range(4):
                m.box((-.079,.148,.061-.039*j),(.014,.079,.017),ice if j!=3 else orange)
            return
        for s in (-1,1):
            m.cylinder((-.058,s*.131,0),.088,.048,trim,14,X)
            m.cylinder((-.083,s*.131,0),.081,.022,wheel,14,X)
            m.beam((-.099,s*.131,0),(-.099,s*.131+.045*s,.044),.012,.011,orange)
            if not m.lod:
                for k in range(11):
                    a=pi*(k*.137-.184)
                    m.box((-.102,s*.131+.069*cos(a),.069*sin(a)),(.006,.017,.006),ice,roll=a)
        m.box((-.072,0,.036),(.027,.062,.041),ice)

def cabin(m,length,width,h,pod):
    x=length*.5
    half=width*.5
    m.box((-.009,0,.229),(length-.14,width-.13,.171),wheel,.043)
    m.box((-x+.071,0,(h+.222)/2),(.117,width-.122,h-.271),ebony,.037)
    if m.lod==2:return
    if pod:
        seat(m,-.226,0,.294,operator=True)
        m.cylinder((x-.263,-.391,.713),.027,.939,trim,8)
        instruments(m,x-.255,-.394,1.236,True)
        m.box((x-.208,.325,.497),(.26,.418,.332),cloth,.034)
        for j in (-1,1):
            m.box((x-.321,j*.128,.355),(.182,.132,.056),trim,pitch=.461)
    else:
        for j in (-1,1):
            seat(m,-.224,half*j*.452,.298,j<0)
            m.box((-.098,j*(half-.071),.601),(.699,.124,.169),ebony,.041)
            m.box((x-.288,half*.489*j,h-.218),(.32,half*.674,.049),trim,.021,pitch=.203)
        m.box((x-.208,0,.778),(.375,width-.164,.326),cloth,.06,pitch=.073)
        m.box((x-.202,0,.944),(.383,width-.271,.083),ebony,.027)
        instruments(m,x-.423,-half*.452,1.026)
        instruments(m,x-.388,0,.817,True)
        m.box((-.056,0,.457),(.794,.445,.291),ebony,.04)
        m.beam((.22,-.164,.534),(.073,-.164,.931),.033,.033,wheel)
        m.ellipse((.074,-.164,.93),(.046,.042,.052),cloth,9,6)
        if not m.lod:
            for j in range(7):
                m.box((x-.409,.329+j*.071,.87),(.043,.042,.077),ochre if j==0 else trim)
            for i in range(4):
                m.box((x-.384,.861+.082*i,.872),(.027,.036,.136),ebony)
            m.box((x-.363,0,h-.148),(.08,.342,.124),ebony,.019)
            m.box((x-.408,0,h-.146),(.019,.294,.096),trim)
            # Hi-vis vest hanging on the co-driver's seat.
            for y in (.447,.753):
                m.box((-.111,y,1.109),(.069,.106,.404),ochre,.027,pitch=-.126)
                m.box((-.082,y,1.036),(.021,.108,.062),alloy,pitch=-.126)
