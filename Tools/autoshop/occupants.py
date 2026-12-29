"""Seated adult driver rigs for the open road.
The seat and steering column constrain the pose in FleetView.cpp. The
shoulder, elbow and wrist pivots are separate from the vehicle bodywork.
"""
from coach import (X,Y,Z,V,TAU,pi,sin,cos,unit,seq,mix,smooth,clamp,loop,circle,
                   coat,finish,cut,piano,carbon,trim,steel,chrome,metal,rubber,
                   scarlet,smoke,pearl,bronze,bottle)
from math import sqrt

suede=finish(0x33353b,.724,.039,tile=.146)
textile=finish(0x1c2130,.783,.001,tile=.184)
piping=finish(0xc0c0b8,.536,.07)
safety=finish(0xa1191e,.615,.001,tile=.096)
strap=finish(0x161a1f,.602,.092,tile=.129)
suit=coat(0x2b425f,.714,.027,slot='Team')
flesh=finish(0xb77a57,.668,.027)
lip=finish(0x804d3a,.626)
visor=finish(0x28455e,.067,.882)
helmet=coat(0xd4dfed,.177,.516,slot='Helmet')
band=finish(0x605c53,.714,.013)
denim=finish(0x292e39,.721,.019,tile=.24)

def torso(m,race=True):
    n=32 if not m.lod else 14
    # Hip, waist and ribcage lean back against the inclined bucket.
    rings=[(.14,.049,.087,.149),(.158,.079,.108,.186),(.144,.132,.101,.176),
           (.116,.203,.115,.156),(.112,.274,.111,.152),(.103,.381,.119,.174),
           (.086,.455,.102,.193),(.063,.508,.104,.181),(.058,.554,.084,.071)]
    if m.lod:
        rings=rings[::2]
    rows=[[(x+depth*cos(a),width*sin(a),z) for a in circle(n)] for x,z,depth,width in rings]
    m.sheet(rows,lambda i,j: denim if i<1 else suit,ring=True,cap=True)
    m.socket('Neck',(.069,0,.538))
    m.cylinder((.058,0,.544),.079,.082,textile,n,bevel=.013)
    for k in (-1,1):
        m.socket('ShoulderR' if k>0 else 'ShoulderL',(.074,.184*k,.464))
        with m.local(scale=(1,k,1)):
            m.ellipse((.073,.177,.466),(.083,.079,.078),suit,n,9 if not m.lod else 5)
            # Bent legs, knees set apart under the steering column.
            path=[(.131,.091,.119),(.25,.096,.121),(.392,.106,.152),
                  (.491,.111,.179),(.527,.116,.162),(.615,.122,.096),
                  (.731,.113,-.044),(.749,.109,-.097)]
            m.tube(path,[.082,.087,.076,.069,.059,.053,.043,.038],
                   denim if not race else textile,14 if not m.lod else 8)
            m.ellipse((.781,.118,-.073),(.115,.053,.051),rubber,12,6)
            m.box((.776,.119,-.1),(.231,.096,.025),cut,.011,pitch=-.073)
            if m.lod:
                continue
            seam=[(.047,.222,.463),(.059,.199,.513),(.066,.096,.543),(.02,.053,.549)]
            m.tube(seam,.0039,piping,6)
            if race:
                # Five-point harness, shoulder pads and quick-release buckle.
                path=[(.004,.098,.536),(.069,.111,.541),(.146,.096,.502),
                      (.193,.092,.422),(.215,.068,.323),(.231,.047,.214),(.252,.022,.181)]
                m.sheet([[(x,y+q,z) for q in (-.028,.028)] for x,y,z in path],safety,X+Z*.32)
                m.tube([(x+.002,y+.024,z) for x,y,z in path],.0027,safety,5)
                m.tube([(x+.002,y-.024,z) for x,y,z in path],.0027,safety,5)
                m.box((.217,.074,.35),(.017,.071,.032),metal,.003,pitch=-.16)
                m.box((.216,.084,.402),(.014,.055,.064),textile,.004,pitch=-.16)
                m.box((.228,.084,.416),(.004,.042,.018),piping)
                m.tube([(.053,.204,.128),(.194,.167,.151),(.249,.043,.176)],.017,strap,6)
            else:
                m.tube([(.142,.073,.508),(.163,.051,.473),(.19,.096,.419)],.011,denim,6)
                m.box((.214,.088,.337),(.023,.082,.091),suede,.013)
    if not m.lod:
        if race:
            m.cylinder((.256,0,.177),.042,.024,metal,18,X,.004)
            m.cylinder((.273,0,.177),.032,.017,scarlet,16,X,.004)
        else:
            # Diagonal inertia reel belt on a civilian driver.
            m.tube([(-.018,-.253,.527),(.124,-.17,.515),(.213,-.043,.398),
                    (.218,.114,.217),(.164,.186,.107)],.019,strap,9)
        m.tube([(.187,0,.481),(.224,0,.376),(.228,0,.245)],.0044,steel,5)

def full_face(m):
    n=36 if not m.lod else 18
    def rim(z,x,w,d):
        return [(x+d*cos(a),w*sin(a),z) for a in circle(n)]
    profile=[(.008,.034,.085,.114),(.024,.041,.118,.142),
             (.071,.038,.134,.154),(.137,.026,.141,.158),
             (.191,.013,.136,.151),(.246,.008,.108,.117),
             (.283,.008,.068,.081),(.303,.008,.028,.034),(.306,.009,.007,.008)]
    m.sheet([rim(*p) for p in profile],helmet,ring=True,cap=True)
    rr=seq(28 if not m.lod else 12,-1.42,1.42)
    mask=[]
    for t in seq(6 if not m.lod else 3):
        row=[]
        for a in rr:
            z=mix(.088,.202,t)+.046*(1-cos(a))*(1-t)
            x=.026+.173*cos(a)-.022*t
            y=(.146-.008*t)*sin(a)
            row.append(V((x,y,z)))
        mask.append(row)
    m.sheet(mask,visor,X)
    for row in (mask[0],mask[-1]):
        m.tube(row,.0061,piano,6)
    m.tube([(p.x+.002,p.y,p.z-.013) for p in mask[-1]],.0093,suit,6)
    loop(m,rim(.02,.038,.123,.144),.0074,rubber,6)
    if m.lod:
        return
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            m.cylinder((.049,.142,.159),.028,.013,steel,15,Y)
            m.cylinder((.049,.153,.159),.019,.013,piano,14,Y)
            m.cylinder((.049,.162,.159),.011,.011,chrome,6,Y)
            m.box((.129,.109,.053),(.065,.012,.036),rubber,.007,yaw=-.52)
            for i in range(3):
                m.box((.103+.014*i,.129-.007*i,.052),(.008,.006,.022),cut,.002,pitch=.216)
            m.tube([(-.137,.017,.087),(-.111,.082,.099),(-.067,.122,.116),(.019,.143,.139)],
                   [.012,.016,.014,.008],suit,8)
            m.tube([(-.139,.018,.063),(-.113,.082,.074),(-.073,.12,.089),(.019,.142,.12)],
                   .0051,carbon,6)
            m.tube([(-.099,.061,.242),(-.028,.045,.291),(.057,.031,.292),(.127,.051,.243)],
                   [.009,.013,.013,.008],carbon,8)
    m.box((.188,0,.063),(.021,.092,.027),carbon,.006,pitch=.151)
    for y in (-.026,-.013,0,.013,.026):
        m.box((.198,y,.063),(.007,.006,.018),cut,.0013)
    m.tube([(-.124,y,.182-.034*abs(y)/.112) for y in seq(13,-.109,.109)],.0068,suit,6)

def town_head(m):
    # A jacket and soft cap under the glass. Far LODs retain the silhouette.
    n=24 if not m.lod else 11
    m.cylinder((.02,0,.068),.058,.14,flesh,13,Z)
    shape=[(.044,.049,.074,.06),(.077,.044,.09,.082),(.114,.029,.104,.089),
           (.169,.024,.111,.091),(.21,.016,.105,.089),(.244,.011,.083,.072),
           (.267,.009,.042,.041)]
    m.sheet([[(x+d*cos(a),w*sin(a),z) for a in circle(n)] for z,x,d,w in shape],
            flesh,ring=True,cap=True)
    m.ellipse((-.026,0,.153),(.084,.099,.112),cut,n,7)
    m.ellipse((.014,0,.217),(.134,.107,.079),suit,n,9)
    m.ellipse((.126,0,.212),(.094,.103,.011),suit,n,5)
    m.ellipse((.131,0,.13),(.025,.017,.023),flesh,9,6)
    if m.lod:
        return
    m.tube([(.133,-.031,.093),(.134,0,.091),(.133,.031,.093)],.0038,lip,5)
    for k in (-1,1):
        with m.local(scale=(1,k,1)):
            m.ellipse((.013,.089,.129),(.017,.018,.033),flesh,10,7)
            m.ellipse((.129,.042,.161),(.023,.043,.026),piano,13,7)
            m.tube([(.132,.044,.173),(.113,.082,.174),(.03,.094,.174)],.0068,steel,6)
    m.tube([(.138,-.021,.168),(.139,.021,.168)],.0049,piano,6)

def arm(m,lower):
    # X spans precisely 30 cm before fitting to the articulated limb.
    n=17 if not m.lod else 9
    radii=[(-.036,.032),(-.011,.064),(.033,.069),(.085,.066),(.163,.062),(.211,.061),
           (.235,.064),(.26,.054),(.285,.058),(.314,.047),(.33,.023)]
    if lower:
        radii=[(-.02,.041),(.008,.059),(.057,.064),(.142,.06),(.186,.052),
               (.208,.053),(.227,.047),(.259,.044),(.27,.043),(.3,.041)]
    m.lathe((0,0,0),X,radii,suit,n,True)
    if lower:
        m.cylinder((.258,0,0),.049,.062,suede,n,X,.009)
        m.torus((.24,0,0),X,.047,.0043,piping,n,5)
    if not m.lod:
        line=[(x,0,h+.001) for x,h in radii[1:-2]]
        m.tube(line,.0041,band if lower else piping,6)
        if not lower:
            m.box((.133,.063,.004),(.071,.006,.049),trim,.004)
            m.box((.133,.066,.013),(.053,.004,.009),piping,.002)

def glove(m):
    n=12 if not m.lod else 8
    def pad(centre,radii,cloth,steps):
        # At hand scale a ring at the very tip collapses on FBX import.
        # Close the rounded palm on a single vertex at either end.
        a,b,h=radii
        profile=[(h*sin(t),a*cos(t)) for t in seq(steps,-pi*.5,pi*.5)[1:-1]]
        rings=m.lathe(centre,Z,profile,cloth,n,oval=b/a,radial=X)
        for sign,rim in ((-1,rings[0]),(1,rings[-1])):
            tip=m.points([V(centre)+Z*(sign*h)])[0]
            for j,v in enumerate(rim):
                m.face([rim[j-1],v,tip],cloth,sign*Z,smooth=True)
    pad((-.023,.021,0),(.048,.031,.059),suede,7)
    pad((-.056,.014,0),(.032,.037,.043),textile,7)
    if m.lod:
        pad((.017,.011,0),(.023,.033,.043),suede,6)
        return
    for i in range(4):
        z=-.037+i*.024
        m.tube([(-.017,.037,z),(.013,.029,z),(.026,.014,z),(.025,-.009,z),
                (.013,-.021,z)],[.012,.013,.0125,.012,.009],suede,8)
        m.tube([(-.033,.045,z),(-.002,.042,z),(.017,.029,z)],.0021,piping,5)
    m.tube([(-.059,.011,.022),(-.037,-.008,.049),(-.022,-.023,.025),(-.013,-.026,.019)],
           [.018,.019,.015,.011],suede,9)
    m.box((-.044,.046,.004),(.047,.01,.048),textile,.005)
    m.box((-.039,.052,.005),(.023,.003,.031),piping)
