"""Profiled tyres, wheel designs, brake packs and emergency fittings."""
from coach import (CIVIL,X,Y,Z,V,TAU,pi,sin,cos,mix,unit,smooth,FRAMES,circle,loop,seq,clamp,tyre_half,
                   coat,finish,shade,trim,cut,piano,metal,chrome,carbon,pearl,
                   steel,rubber,scarlet,indicator,glass,lens,ice,bronze,smoke)

rim=coat(0x8e949d,.212,.749,slot='Rim')
rubberwall=finish(0x222329,.661,.038,0,.872,.139)
groove=finish(0x121315,.824,.081,0,.736,.183)
tread=finish(0x252629,.744,.037,0,.853,.17)
cast=finish(0x676970,.357,.694,0,.954,.539)
# groups / spread angle / spoke tilt / diameter in inches / centre lock
WHEELS={
    'Challenger':(5,.167,-.013,20,False), 'M4':(5,.184,.047,20,False),
    'GT3':(10,.085,.013,21,True), 'RS5':(5,.204,.093,20,False),
    'Stingray':(5,.145,.093,20,False), 'Huayra':(7,.138,-.032,21,True),
    'F8':(5,.104,.064,20,False), 'M750':(10,0,.174,20,False),
    'Chiron':(8,.084,.071,21,False), 'Revuelto':(5,.241,.107,21,True),
    'Charger':(5,.216,.011,20,False), 'M5':(5,.154,-.023,20,False),
    'Panamera':(10,.088,.047,21,False), 'RS6':(5,.206,.161,22,False),
    'ZR1':(5,.143,.118,20,False), 'Utopia':(9,.088,.172,21,True),
    'F812':(5,.174,-.042,20,False), 'Senna':(9,0,.172,20,True),
    'Divo':(10,.084,.145,21,False), 'STO':(6,.11,-.151,20,True),
    'Corolla':(8,0.082,0.029,16,False),
    'Clio':(5,0.167,-0.091,17,False),
    'Octavia':(5,0.189,0.137,18,False),
    'Maverick':(5,0.132,-0.087,17,False),
    'E450':(10,0.057,0.078,19,False),
    'CRV':(5,0.198,-0.095,19,False),
    'Leaf':(5,0.191,0.139,17,False),
    'Golf':(10,0.,-.019,16,False),
    'Soul':(5,0.203,0.141,18,False),
    'ZAZ':(10,0,0,13,False),
}

def radial(a,length,y=0):
    return V((cos(a)*length,y,-sin(a)*length))

def mark(m,text,y,r,start=0.,size=.021):
    for i,glyph in enumerate(text):
        if not glyph.strip():
            continue
        # Keep the text on the tyre itself, independent of raster resolution.
        angle=(i-(len(text)-1)*.5)*size*.963/r
        with m.local(pitch=start+angle):
            m.sign((0,y,r),glyph,size,shade(rubberwall,1.94),size*.917,yaw=pi,bold=True)

def tyre(m,h,r,name,inches):
    n=(112,48,24,14)[m.lod]
    wall=[(-h*.78,r-.016),(-h*.97,r+.002),(-h,r+.017),(-h-.002,.292),
          (-h*.938,.317),(-h*.804,.334),(-h*.652,.34),(h*.652,.34),(h*.814,.335),
          (h*.946,.318),(h,.299),(h+.003,.287),(h+.002,r+.016),(h,r+.006),
          (h*.897,r-.008),(h*.861,r-.017)]
    if m.lod>=2: wall=[wall[i] for i in (0,2,4,6,7,9,11,14)]
    if m.lod==0:
        road=[(-h*.606,.34)]
        for k in (-.54,-.2,.219,.543):
            road.extend([(h*k+d,base) for d,base in [(-.0061,.34),(-.0046,.337),(-.0034,.331),
                         (.0034,.331),(.0046,.337),(.0061,.34)]])
        wall=wall[:7]+road+wall[7:]
    rings=[[radial(a,rr,y) for a in circle(n)] for y,rr in wall]
    m.sheet(rings,lambda i,j:groove if max(wall[i][1],wall[i+1][1])<.339 and
            max(abs(wall[i][0]),abs(wall[i+1][0]))<.64*h else rubberwall,ring=True)
    if m.lod>1:
        return
    m.torus((0,h+.0022,0),Y,r+.016,.0027,trim,n,5)
    if not m.lod:
        for sr in (r+.026,.298,.306):
            m.torus((0,h+.002,0),Y,sr,.0019,groove,n,5)
        for j,angle in enumerate(circle(59)):
            for k in (-1,1):
                a=angle+k*.021
                with m.local(pitch=a):
                    # Angled sipes across the shoulder, beyond the gutters.
                    row=[(.341,h*.554*k,0),(.341,h*.658*k,.006*k),(.337,h*.821*k,.021*k),
                         (.321,h*.947*k,.034*k)]
                    m.sheet([[V(p)+Z*u for u in (-.0028,.0028)] for p in row],groove,X)
                    m.sheet([[radial(k*.027*y,.3407,y*h*k)+Z*t for t in (-.002,.002)]
                             for y in (.246,.519)],groove,X)
            if j%3==1:
                with m.local(pitch=angle):
                    m.box((.309,h-.001,0),(.007,.0028,.0043),trim)
        mark(m,'R I V W A Y',h+.0045,.282,0,.018)
        mark(m,'TOURING' if name in CIVIL else 'SPORT  R  -  4S',h+.0045,.282,pi,.0134)
        mark(m,'R'+str(inches) if name in CIVIL else 'ZR',h+.0045,.282,pi*.5,.014)

def friction_track(m,r,y):
    # Drilled faces have an actual lip and bore into the ventilation gap.
    # Share cell boundaries in polar coordinates even as the rows sweep.
    n=24
    cell=TAU/n
    outer=.988
    inner=.611
    step=(outer-inner)/3
    edge=[(-1.,-1.),(-.5,-1.),(0.,-1.),(.5,-1.),(1.,-1.),(1.,0.),
          (1.,1.),(.5,1.),(0.,1.),(-.5,1.),(-1.,1.),(-1.,0.)]
    def at(index,rho,height):
        return radial(cell*index+.38*(rho-inner),rho*r,y+height)
    for a in range(n):
        for j in range(3):
            s=inner+(j+.5)*step
            lead=a+.5
            centre=at(lead,s,0.)
            normal=unit(centre-Y*y)
            across=Y.cross(normal)
            bound=[at(lead+u*.5,s+v*.5*step,.0135) for u,v in edge]
            dirs=[unit(normal*v+across*u) for u,v in edge]
            def ring(rr,z):
                return [centre+unit_v*rr+Y*z for unit_v in dirs]
            m.sheet([bound,ring(.00445,.0135)],cast,Y,ring=True,smooth=False)
            m.sheet([ring(.00445,.0135),ring(.00345,.0124),ring(.00345,.0058)],
                    lambda i,k:metal if not i else groove,
                    lambda i,k:-dirs[k],ring=True,smooth=False)
        # Curved cooling vanes between the two friction faces.
        path=[at(a,rad,0) for rad in (.602,.693,.836,.986)]
        m.sheet([[p-Y*.006,p+Y*.006] for p in path],steel,smooth=False)
        m.box((path[-2]+path[-1])*.5,((path[-1]-path[-2]).length,.012,.004),steel,pitch=cell*a+.54*(outer-inner))
    profile=[(.0058,inner),(.0058,outer),(.008,1.),(.0118,1.),(.0135,outer)]
    m.lathe((0,y,0),Y,[(z,r*t) for z,t in profile],cast,4*n,phase=.38*(outer-inner))
    m.lathe((0,y,0),Y,[(-z,r*t) for z,t in profile[::-1]]+[(-.0058,r*.578),(-.0135,r*.578),
                      (-.0135,r*outer)],shade(cast,.857),4*n)
    m.lathe((0,y,0),Y,[(.0135,r*inner),(.0135,r*.578),(.0058,r*.578),(.0058,r*inner)],
            steel,4*n)

def disc(m,y,r,performance):
    if m.lod or not performance:
        m.cylinder((0,y,0),r,.027,cast,32 if m.lod else 72,Y,bevel=.0014 if not m.lod else 0)
    else:
        friction_track(m,r,y)
    if m.lod:
        m.cylinder((0,y+.014,0),r*.591,.039,steel,24,Y)
        return
    # A machined hat with a stepped centre and floating bobbin fasteners.
    m.lathe((0,y,0),Y,[(-.014,r*.55),(-.011,r*.595),(.014,r*.595),
            (.017,r*.571),(.017,r*.482),(.024,r*.462),(.038,r*.448),(.04,r*.394)],
            steel,64,cap=True)
    m.torus((0,y+.018,0),Y,r*.57,.0012,metal,64,5)
    for angle in circle(12):
        p=radial(angle,r*.527,y+.017)
        m.lathe(p,Y,[(0,.0063),(.0024,.0063),(.0035,.0056),(.0035,.0035),(.001,.0035)],metal,12)
        m.cylinder(p+Y*.002,.0038,.002,cut,6,Y)

# Centreline offset and half-width at four radii on the machined face.
# The front halves of the castings are cut after the darker powder coat.
# Each pair is expressed in radians so the spoke follows the rolling rim.
CITY_CASTINGS={
    'Clio':[
        ((-.155,-.292,-.354,-.295),(.212,.122,.101,.158),'hook'),
        ((.113,.087,.241,.192),(.153,.118,.092,.077),'silver')],
    'Leaf':[
        ((-.091,-.017,-.114,-.164),(.258,.208,.156,.108),'hook'),
        ((.152,.264,.348,.396),(.172,.141,.093,.122),'inset')],
    'Soul':[
        ((-.15,-.184,-.193,-.363),(.222,.167,.098,.112),'silver'),
        ((.127,.16,.191,.36),(.222,.167,.098,.112),'silver')],
    'CRV':[
        ((-.187,-.221,-.235,-.349),(.127,.101,.114,.158),'hook'),
        ((.135,.196,.218,.192),(.201,.151,.089,.124),'inset')],
    'Octavia':[
        ((-.149,-.204,-.226,-.191),(.16,.133,.061,.059),'silver'),
        ((.112,.239,.312,.358),(.191,.12,.169,.182),'inset')],
    'E450':[
        ((-.078,-.091,-.119,-.121),(.083,.061,.041,.049),'silver'),
        ((.042,.071,.105,.134),(.078,.064,.042,.051),'silver')],
    'Golf':[((0.,-.037,-.019,.0),(.141,.108,.063,.085),'silver')],
    'Corolla':[((-.006,.037,.094,.12),(.229,.17,.139,.181),'groove')],
}


def city_casting(m,name,centre,h,r):
    for angles,widths,pattern in CITY_CASTINGS[name]:
        profile=[(-1.,-.032),(-1.,-.009),(-.85,-.004),(-.748,-.001),
                 (-.139,.002),(.053,.002),(.68,.001),(.86,-.003),(1.,-.009),(1.,-.031)]
        if pattern=='groove':
            profile[4:6]=[(-.267,.001),(-.106,-.007),(.143,-.007),(.291,.001)]
        if m.lod:
            profile=[(-1.,-.027),(-1.,-.004),(-.511,.001),(.633,.001),(1.,-.004),(1.,-.027)]
        rows=[]
        for i,(ratio,depth) in enumerate(((.231,-.032),(.49,-.017),(.833,-.003),(.985,.0003))):
            path=[]
            a=centre+angles[i]
            for u,d in profile:
                radius=r*ratio
                # Flat capped sections keep the milled lip and deep return
                # on the same datum, while the webs diverge at the rim.
                p=radial(a,radius,h+depth+d)+radial(a+pi*.5,u*widths[i]*radius)
                path.append(p)
            rows.append(path[::-1])

        def material(i,j):
            # Map the reversed section to its unreversed milled face.
            band=len(profile)-2-j
            if m.lod:
                return rim if band==2 or (band in (1,3) and pattern=='silver') else piano
            if pattern=='hook' and (band in (2,3) or band==4 and i==2): return rim
            if pattern=='inset' and band in (4,5): return rim
            if pattern=='groove':
                if band in (2,3,7,8): return rim
                if band in (4,5,6): return steel
            if pattern=='silver':
                if band in (2,3,4,5,6): return rim
                if band in (1,7): return metal
            return piano if band>0 else cast
        m.sheet(rows,material,ring=True,cap=True,smooth=False)

    # Narrow black vane behind the polished forks. The disc remains
    # visible through the remaining openings and the wheel face stays proud.
    if name in ('Soul','CRV','Octavia','Leaf','Clio') and m.lod<2:
        section=[]
        turn=-.055 if name=='Clio' else .091 if name in ('Leaf','Octavia') else 0.
        for factor,arc in ((.31,.181),(.655,.071),(.816,.139),(.946,.261)):
            if name=='Soul': arc*=1.39
            section.append([radial(centre+turn+t*arc,r*factor,h-.037+factor*.017+d)
                            for t,d in ((1,-.011),(1,0.),(-1,0.),(-1,-.011))])
        m.sheet(section,piano,ring=True,cap=True,smooth=False)


# Fork point, crown width, spoke taper and twist of the milled faces.
# All radial dimensions scale with the local rim. Keep the brake side of
# the casting on the same clearance envelope as its in-game counterpart.
FORGINGS={
    'Challenger':(.35,1.09,1.13,-.032), 'M4':(.45,.87,.84,.037),
    'GT3':(.24,.88,.73,.008), 'RS5':(.51,.97,1.2,-.021),
    'Stingray':(.28,1.06,.93,.069), 'Huayra':(.42,.88,.73,.034),
    'F8':(.55,.99,.87,.031), 'M750':(.3,.83,1.31,.09),
    'Chiron':(.4,.95,.89,.026), 'Revuelto':(.53,.87,1.23,.058),
    'Charger':(.29,1.11,.93,.023), 'M5':(.36,.89,1.21,.051),
    'Panamera':(.43,1.09,.81,.014), 'RS6':(.48,1.13,1.34,.071),
    'ZR1':(.27,1.03,1.17,.055), 'Utopia':(.51,.91,1.26,.082),
    'F812':(.47,.95,1.06,.027), 'Senna':(.31,.83,1.09,.077),
    'Divo':(.44,.84,1.18,.049), 'STO':(.37,.76,.82,-.029)}


def forged(m,name,centre,splay,slope,h,r,count):
    split,width,taper,sweep=FORGINGS[name]
    thin=.018 if count>=7 else .026
    if not splay:
        thin*=1.3
    machined=name in ('M4','M5','RS5','RS6','Revuelto','Panamera','F8','Divo','Stingray')
    for sign in ((-1,1) if splay else (1,)):
        rows=[]
        samples=(.205,.304,.399,.51,.633,.756,.873,.947,.99) if not m.lod else (.205,.4,.61,.85,.99)
        for t in samples:
            fork=smooth((t-split+.13)/.48)
            a=centre+slope*(t-.29)+splay*sign*(.14+.86*fork)+sweep*sin((t-.22)*pi/.77)
            # Increasing dish towards the boss; the rolled rim picks up
            # the last few millimetres without a hard step in the face.
            depth=-.036+.04*smooth((t-.17)/.79)
            point=radial(a,r*t,h+depth)
            tangent=radial(a+pi/2,1)
            half=thin*width*(.81-.31*sin(t*pi)+.17*t**6)*mix(1,taper,t)
            if m.lod:
                section=[(-1,-.02),(-1,0),(1,0),(1,-.02)]
            else:
                section=[(-.83,-.026),(-1,-.008),(-.91,-.003),(-.61,.002),
                         (.47,.003),(.91,.001),(1,-.005),(.85,-.026)]
            rows.append([point+tangent*(u*half)+Y*max(-.051-depth,d+.019*u*sweep)
                         for u,d in section])
        def surface(i,j):
            if m.lod: return rim
            if j==3 and machined: return metal
            if j in (0,6): return piano if machined else steel
            return rim
        m.sheet([row[::-1] for row in rows],surface,ring=True,cap=True,smooth=False)
    if name in ('Utopia','Divo','STO','Revuelto'):
        # Scalloped blade inserts follow the barrel, with a rolled leading
        # lip. Keep the centre free so the rotor remains visible.
        rows=[]
        arc=TAU/count
        for u in seq(10 if not m.lod else 5):
            a=centre+slope*.65+arc*(.12+.76*u)
            root=r*(.798+.103*u-.061*sin(pi*u))
            outer=r-.009
            rows.append([radial(a,root,h-.012),radial(a,root+.007,h-.004),
                         radial(a,outer,h+.001),radial(a,outer,h-.008)])
        m.sheet(rows,carbon,Y)
        if not m.lod:
            m.tube([row[1] for row in rows],.0019,scarlet if name=='STO' else steel,5)


def spoke(m,name,centre,splay,slope,h,r,count):
    if m.lod<2 and name in FORGINGS:
        return forged(m,name,centre,splay,slope,h,r,count)
    if m.lod<2 and name in CITY_CASTINGS:
        city_casting(m,name,centre,h,r)
        return
    blade=name in ('Revuelto','STO','Divo','M750','Senna','Utopia','RS6')
    spoke_width=.027 if count<7 else .018
    if not splay:
        spoke_width*=1.54
    elif count>7:
        spoke_width*=.791
    for sign in ((-1,1) if splay else (1,)):
        rows=[]
        for ratio,depth,gain in [(.18,-.039,.713),(.34,-.027,.712),(.44,-.023,.682),
                                  (.788,-.004,.576),(.944,.001,.728),(1.016,.001,.832)]:
            if m.lod>0 and ratio in (.34,.788): continue
            if m.lod>=2 and ratio==.944: continue
            a=centre+splay*sign*clamp((ratio-.21)/.41)+slope*(ratio-.34)
            mid=radial(a,r*ratio,h+depth)
            v=radial(a+pi*.5,1)
            w=gain*spoke_width
            if name=='STO':
                w*=.774+ratio*.628
            if m.lod==0:
                profile=[(-1,-.026),(-1,-.007),(-.783,-.002),(.477,.004),(.843,.003),(1,-.003),(1,-.027)]
            else:
                profile=[(-1,-.023),(-1,0),(1,0),(1,-.023)]
            # Relieve the inner spoke where it passes the carrier.
            rows.append([mid+v*(w*dt)+Y*max(-.052-depth,dy) for dt,dy in profile])
        def finish_at(i,j):
            if m.lod==0 and j==2 and blade: return shade(metal,.839)
            if m.lod==0 and j in (0,5) and name=='STO': return scarlet
            return rim
        # Cross section winds about the radial spoke direction.
        m.sheet([row[::-1] for row in rows],finish_at,ring=True,cap=True,smooth=False)
    if name in ('STO','Utopia','Divo') and m.lod<2:
        with m.local(pitch=centre):
            m.box((r*.812,h-.036,0),(.093,.018,.104),carbon,.006,pitch=.188)

def wheel(m,name):
    count,splay,slope,inches,lock=WHEELS[name]
    f=FRAMES[name]
    # Standard radius is 34 cm. In-game wheel hubs scale from the actual
    # model's tyre rolling radius. Keep the outer sidewall under the arch.
    h=tyre_half(f)*.34/f.tyre
    r=inches*.0127*.34/f.tyre
    r=clamp(r,.194,.254)
    performance=name not in CIVIL
    rotor=r*(.789 if performance else .718)
    bearing=h-.086
    m.socket('BrakeOuter',(rotor,bearing,0))
    n=(88,38,21,12)[m.lod]
    tyre(m,h,r,name,inches)
    rings=[(-h*.938,r-.009),(-h*.901,r+.002),(h*.93,r+.002),(h+.004,r+.004),
           (h+.01,r-.004),(h+.008,r-.013),(h-.019,r-.017),(-h*.938,r-.017),(-h*.938,r-.009)]
    if m.lod>1:
        rings=[rings[i] for i in (0,2,4,6,7)]
    m.lathe((0,0,0),Y,rings,rim,n)
    if m.lod<2:
        disc(m,bearing,rotor,performance)
        m.torus((0,h+.008,0),Y,r-.002,.0027,scarlet if name=='STO' else chrome,n,5)
        if performance and not m.lod:
            m.lathe((0,h,0),Y,[(.001,r-.017),(.006,r-.014),(.008,r-.011),
                               (.007,r-.007),(.009,r-.005)],rim,n)
            m.torus((0,h+.007,0),Y,r-.012,.0017,piano,n,4)
    else:
        m.cylinder((0,bearing,0),rotor,.026,steel,n,Y)
    if name=='ZAZ':
        # Pressed 13 inch steel rim and convex chrome cap with small vents.
        m.lathe((0,h,0),Y,[(-.052,r-.011),(-.011,r-.022),(-.013,r-.041),
                           (-.037,r-.074),(-.036,.054),(-.01,.033)],finish(0xe4dfd1,.386,.333),n,True)
        m.lathe((0,h,0),Y,[(-.038,.112),(-.013,.11),(.003,.094),(.013,.061),
                           (.017,.022)],chrome,n,True)
        if m.lod<3:
            m.torus((0,h-.012,0),Y,r-.018,.007,chrome,min(n,44),6)
            for a in circle(12):
                m.cylinder(radial(a,.144,h-.014),.014,.008,cut,12 if not m.lod else 7,Y)
            if not m.lod:
                m.torus((0,h+.006,0),Y,.072,.0034,rim,32,6)
        return
    for j,a in enumerate(circle(count if m.lod<3 else min(count,6))):
        spoke(m,name,a,splay if m.lod<3 else 0.,slope,h,r,count)
    m.cylinder((0,h-.041,0),min(.08,rotor*.553),.044,rim,n,Y,bevel=.006 if m.lod<2 else 0.)
    m.cylinder((0,h-.02,0),.038,.024,piano,16,Y)
    if not m.lod:
        m.torus((0,h-.007,0),Y,.035,.0031,chrome,22,6)
        if lock:
            m.cylinder((0,h-.011,0),.031,.053,scarlet if name!='Utopia' else bronze,6,Y)
            m.cylinder((0,h+.018,0),.021,.009,steel,10,Y)
        else:
            for a in circle(5):
                p=radial(a,.058,h-.017)
                m.cylinder(p,.014,.008,cut,12,Y)
                m.cylinder(p,.0098,.014,chrome,6,Y)
        cap=h+.024 if lock else h-.003
        m.cylinder((0,cap,0),.0157,.007,steel,24,Y,.0009)
        m.torus((0,cap+.003,0),Y,.0139,.00115,chrome,24,6)
        for k in (-1,1):
            # Inlaid twin chevrons, deliberately independent of livery.
            m.poly([(.009*s,cap+.0038,.003*k+d) for s,d in
                    ((-1,-.004),(0,.001),(1,-.004),(0,.005))],bronze if lock else chrome,Y)
        if lock:
            for a in circle(8):
                m.cylinder(radial(a,.0177,h+.0226),.0014,.0012,cut,7,Y)
        else:
            for a in circle(5):
                m.torus(radial(a,.058,h-.011),Y,.009,.0013,metal,12,5)
                m.cylinder(radial(a,.058,h-.0099),.0048,.001,trim,6,Y)
        # A short valve stem between spokes with a knurled cap.
        v=pi/count+slope*.6
        q=radial(v,r-.014,h-.006)
        d=unit(-radial(v,.014)+Y*.018)
        m.tube([q,q+d*.022],.0048,trim,10)
        m.cylinder(q+d*.021,.0052,.009,steel,12,d)
        for i in range(3):
            m.torus(q+d*(.018+i*.0026),d,.00535,.00055,metal,12,4)

def brake(m):
    # The centre of the rotor is the origin. The knuckle scales this
    # carrier in X/Z using the actual rim socket, never around the spin axis.
    red=coat(0xe03822,.32,.382,slot='Caliper')
    detailed=not m.lod
    for s in (-1,1):
        rows=[]
        for a in seq(23 if detailed else 8,-.436,.436):
            end=smooth((abs(a)-.292)/.164)
            x=.128+.018*end
            z=.200-.006*end
            face=.024-.003*end
            section=[(x,.0164),(x+.004,face-.001),(x+.015,face),
                     (z-.009,face),(z,face-.003),(z,.0164)]
            if not detailed:
                section=section[::2]+[section[-1]]
            rows.append([radial(pi+a,t,s*y) for t,y in (section if s>0 else section[::-1])])
        m.sheet(rows,red,ring=True,cap=True,smooth=False)
        if not detailed:
            continue
        # Pads, anti-rattle plates, twin piston arcs and retaining pins.
        for a in (-.209,.185):
            with m.local(pitch=a):
                m.box((-.164,.015*s,0),(.061,.0021,.059),groove,.0019)
                m.lathe((-.168,.023*s,0),s*Y,[(0,.027),(.0024,.026),(.004,.023),
                        (.004,.018),(.002,.014)],red,22,cap=True)
                m.torus((-.168,.0253*s,0),Y,.017,.0013,shade(steel,.77),22,5)
                m.cylinder((-.168,.0253*s,0),.010,.0031,red,14,Y)
                m.box((-.138,.022*s,0),(.011,.008,.048),red,.002)
        for a in (-.347,.347):
            p=radial(pi+a,.17,.022*s)
            m.cylinder(p,.008,.007,steel,12,Y)
            m.cylinder(p+s*Y*.004,.0056,.005,chrome,6,Y)
            m.cylinder(p+s*Y*.0068,.003,.001,cut,6,Y)
        for radius in (.187,.193):
            m.tube([radial(pi+a,radius,.024*s) for a in seq(9,-.241,.241)],.00175,red,6)
    for angle in (-.279,0,.279):
        with m.local(pitch=angle):
            # Bridges run outside the iron ring, leaving a continuous air gap.
            m.box((-.207,0,0),(.009,.045,.027),red,.003)
            for s in (-1,1):
                m.box((-.200,.019*s,0),(.013,.006,.029),red,.0012)
            if detailed:
                m.cylinder((-.207,0,0),.003,.053,steel,8,Y)
                for side in (-1,1):
                    m.cylinder((-.207,.026*side,0),.0046,.003,metal,6,Y)
    if detailed:
        m.tube([radial(pi+a,.139,-.026) for a in seq(10,-.31,.31)],.0022,bronze,7)
        for a in (-.31,.31):
            m.cylinder(radial(pi+a,.139,-.025),.004,.011,metal,6,Y)

def police_light(m):
    # LED arrays sit behind a continuous polycarbonate cover.
    flash=[coat(0x125dff,.142,.131,.711,slot='SirenBlue'),coat(0xf51d1c,.142,.119,.743,slot='SirenRed')]
    for s in (-1,1):
        m.box((0,.376*s,-.008),(.183,.089,.077),rubber,.012)
        m.box((0,.376*s,.024),(.207,.118,.022),metal,.006)
    m.box((0,0,.043),(.214,1.036,.038),piano,.018)
    m.box((0,0,.111),(.182,1.011,.024),trim,.011)
    m.box((0,0,.081),(.193,.151,.052),pearl,.012)
    for i,k in enumerate((-1,1)):
        mat=flash[i]
        m.box((0,k*.287,.08),(.146,.425,.047),mat,.011)
        if m.lod:
            continue
        m.box((0,k*.291,.08),(.205,.434,.061),lens,.019)
        for j in range(4):
            y=k*(.132+.105*j)
            for s in (-1,1):
                m.box((s*.075,y,.081),(.018,.087,.039),steel,.004)
                for dx in (-.026,0,.026):
                    m.cylinder((.089*s,y+dx,.081),.0131,.015,mat,9,X)
            m.box((0,y+.05*k,.082),(.201,.005,.061),trim)
    for k in (-1,1):
        m.box((0,.512*k,.081),(.17,.016,.068),trim,.012)

def police_guard(m):
    for k in (-1,1):
        y=.412*k
        m.tube([(0,y,.051),(.122,y,.051),(.182,y,.145),(.19,y,.39),
                (.154,y,.449),(.027,y,.458)],.032,trim,10)
        m.box((.16,y,.233),(.098,.053,.379),rubber,.016,pitch=.043)
        if not m.lod:
            for z in (.114,.374):
                m.cylinder((.216,y,z),.012,.015,steel,8,X)
    for z in (.106,.354):
        m.cylinder((.149,0,z),.025,1.08,piano,10,Y)
    m.box((.151,0,.224),(.062,.644,.157),trim,.023)
    if not m.lod:
        for j in range(15):
            m.box((.183,(j-7)*.039,.224),(.016,.012,.128),rubber)
