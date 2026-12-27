"""Profiled tyres, wheel designs, brake packs and emergency fittings."""
from coach import (X,Y,Z,V,TAU,pi,sin,cos,mix,unit,FRAMES,circle,loop,seq,clamp,
                   coat,finish,shade,trim,cut,piano,metal,chrome,carbon,pearl,
                   steel,rubber,scarlet,indicator,glass,lens,ice,bronze,smoke)

rim=coat(0x8e949d,.212,.749,slot='Rim')
rubberwall=finish(0x222329,.661,.038,0,.872,.139)
groove=finish(0x121315,.824,.081,0,.736,.183)
tread=finish(0x252629,.744,.037,0,.853,.17)
cast=finish(0x676970,.357,.694,0,.954,.539)
# groups / spread angle / spoke tilt / diameter in inches / centre lock
WHEELS={
    'Cayman':(5,.126,.081,19,False),'GTS':(8,.089,.019,19,False),
    'SLS':(10,0,.095,20,False),'R8':(5,.123,-.039,19,False),
    'Spider':(5,0,.068,20,False),'GTO':(5,.181,.042,20,False),
    'Aventador':(5,.142,-.081,20,False),'Hybrid':(10,.066,.161,20,True),
    'P1':(5,.164,.132,20,True),'Veneno':(5,.211,.086,20,True),
    'Saloon':(9,0,.083,17,False),'Hatch':(6,.101,-.041,16,False),
    'Wagon':(6,0,.068,18,False)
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
            m.sign((0,y,r),glyph,size,shade(rubberwall,1.53),size*.917,yaw=pi,bold=True)

def tyre(m,h,r):
    n=(72,42,24,14)[m.lod]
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
        mark(m,'SPORT  R  -  4S',h+.0045,.282,pi,.0134)
        mark(m,'ZR',h+.0045,.282,pi*.5,.014)

def disc(m,h,diameter,performance):
    r=diameter*(.789 if performance else .718)
    y=h-.062
    n=44 if not m.lod else 24
    m.cylinder((0,y,0),r,.027,cast,n,Y,bevel=.003 if m.lod==0 else 0)
    m.cylinder((0,y+.014,0),r*.572,.039,steel,n,Y)
    if m.lod:
        return
    for j in range(9):
        m.torus((0,y+.01357,0),Y,r*(.623+j*.042),.00093,shade(cast,.843+.171*(j%2)),42,4)
    for j,a in enumerate(circle(28)):
        m.box(radial(a,r*.964,y),(.016,.023,.005),rubber,pitch=a)
        for k in range(3 if performance else 1):
            p=radial(a+.054*k,r*(.681+.118*k),y+.0146)
            m.cylinder(p,.0048,.0027,cut,6,Y)
        if j%2==0:
            m.cylinder(radial(a,r*.532,y+.036),.0056,.004,metal,6,Y)
    for i in range(10):
        m.torus((0,y-.015,0),Y,r*.524+i*.004,.0013,steel,32,4)

def spoke(m,name,centre,splay,slope,h,r,count):
    blade=name in ('Aventador','Veneno','SLS','P1','Hybrid')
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
            if name=='Veneno':
                w*=.774+ratio*.628
            if m.lod==0:
                profile=[(-1,-.026),(-1,-.007),(-.783,-.002),(.477,.004),(.843,.003),(1,-.003),(1,-.027)]
            else:
                profile=[(-1,-.023),(-1,0),(1,0),(1,-.023)]
            rows.append([mid+v*(w*dt)+Y*dy for dt,dy in profile])
        def finish_at(i,j):
            if m.lod==0 and j==2 and blade: return shade(metal,.839)
            if m.lod==0 and j in (0,5) and name=='Veneno': return scarlet
            return rim
        # Cross section winds about the radial spoke direction.
        m.sheet([row[::-1] for row in rows],finish_at,ring=True,cap=True,smooth=False)
    if name in ('Veneno','Hybrid') and m.lod<2:
        with m.local(pitch=centre):
            m.box((r*.812,h-.036,0),(.093,.018,.104),carbon,.006,pitch=.188)

def wheel(m,name):
    count,splay,slope,inches,lock=WHEELS[name]
    f=FRAMES[name]
    # Standard radius is 34 cm. In-game wheel hubs scale from the actual
    # model's tyre rolling radius. Keep the outer sidewall under the arch.
    h=clamp((f.width-f.track-.008)*.34/f.tyre,.099,.153)
    r=inches*.0127*.34/f.tyre
    r=clamp(r,.194,.254)
    n=(56,34,21,12)[m.lod]
    tyre(m,h,r)
    rings=[(-h*.938,r-.009),(-h*.901,r+.002),(h*.93,r+.002),(h+.004,r+.004),
           (h+.01,r-.004),(h+.008,r-.013),(h-.019,r-.017),(-h*.938,r-.017),(-h*.938,r-.009)]
    if m.lod>1:
        rings=[rings[i] for i in (0,2,4,6,7)]
    m.lathe((0,0,0),Y,rings,rim,n)
    if m.lod<2:
        disc(m,h,r,name not in ('Wagon','Hatch','Saloon'))
        m.torus((0,h+.008,0),Y,r-.002,.0027,scarlet if name=='Veneno' else chrome,n,5)
    else:
        m.cylinder((0,h-.055,0),r*.855,.02,steel,n,Y)
    for j,a in enumerate(circle(count if m.lod<3 else min(count,6))):
        spoke(m,name,a,splay if m.lod<3 else 0.,slope,h,r,count)
    m.cylinder((0,h-.041,0),.08,.044,rim,n,Y,bevel=.006 if m.lod<2 else 0.)
    m.cylinder((0,h-.02,0),.038,.024,piano,16,Y)
    if not m.lod:
        m.torus((0,h-.007,0),Y,.035,.0031,chrome,22,6)
        if lock:
            m.cylinder((0,h-.011,0),.031,.053,scarlet if name!='Hybrid' else bronze,6,Y)
            m.cylinder((0,h+.018,0),.021,.009,steel,10,Y)
        else:
            for a in circle(5):
                p=radial(a,.058,h-.017)
                m.cylinder(p,.014,.008,cut,12,Y)
                m.cylinder(p,.0098,.014,chrome,6,Y)
        m.cylinder((0,h+.023 if lock else h-.004,0),.014,.007,bronze,12,Y)
        q=radial(.263,r-.017,h-.004)
        m.tube([q,q-radial(.263,.015)+Y*.014],.0048,trim,6)

def brake(m):
    # One floating caliper with its own hub transform. Steers but does not
    # spin with the disc. The body is coloured by the chosen model.
    coat_red=coat(0xe03822,.32,.382,slot='Caliper')
    n=8 if m.lod else 18
    rows=[]
    for step in seq(n,-.386,.386):
        coords=[(.134,-.022),(.133,.003),(.143,.013),(.188,.013),(.206,.004),
                (.211,-.039),(.198,-.05),(.164,-.047)]
        rows.append([radial(pi+step,t,y) for t,y in coords])
    m.sheet(rows,coat_red,ring=True,cap=True,smooth=False)
    if not m.lod:
        for k in (-1,1):
            p=radial(pi+k*.263,.169,.014)
            m.cylinder(p,.012,.005,steel,8,Y)
            m.cylinder(p+Y*.004,.008,.005,chrome,6,Y)
        for h in (.157,.176,.195):
            m.box((-h,.014,0),(.006,.005,.067),metal,.001)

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
