"""Panel work, window apertures and trim shared by the RivWay fleet."""
from coach import (MID_ENGINE,GLASS_ROOF,TRACK,X,Y,Z,V,TAU,pi,cos,sin,unit,seq,mix,curve,clamp,smooth,
                   bezier,perimeter,loop,circle,finish,shade,rubber,trim,piano,carbon,steel,
                   cut,metal,chrome,glass,mirror,indicator,scarlet,pearl,smoke,paint)

def civil_skin(c):
    m=c.m
    first=len(m.faces)
    style=c.style
    gx=c.ring
    # One continuous shoulder running through the front and rear wheel
    # crowns. Leave a real opening for the interior and engine bay.
    ts=([0.,.139,.283,.39,.468,.506,.552,.593,.632,.677,.711,.734,c.belt,
         .848,.881,.915,.951,.975,.988,1.] if c.near else
        [0.,.296,.496,.64,.728,c.belt,.848,.911,.966,1.] if c.middle else
        [0.,.476,.633,c.belt,.871,.952,1.] if c.lod==2 else [0.,.551,c.belt,.911,1.])
    # The 968M window line sits outboard of two standard shoulder rows.
    ts.sort()
    ts=[-i for i in ts[:0:-1]]+ts
    start=c.back if c.open else style.tail
    def skin(i,j):
        x=(gx[i]+gx[i+1])*.5
        u=abs((ts[j]+ts[j+1])*.5)
        if c.name=='Maverick' and -2.382<x<-1.202 and u<c.belt:
            return None
        return None if start<x<style.screen and u<c.belt else c.paint
    m.sheet([[c.top(x,t) for t in ts] for x in gx],skin,Z)
    # The shallow bow of the bumper returns into the sides.
    # The bumper, top and side rows must agree at their common corners,
    # otherwise an imported normal breaks at every panel boundary.
    progress=seq(c.steps(16,8,5,3))
    if c.middle:
        progress[-1:-1]=[.969,.993] if c.near else [.978]
    for k in (-1,1):
        face=[]
        for t in ts:
            cap=c.top(k*c.L,t)
            face.append([c.face(k,cap.y,mix(c.ground,cap.z,t)) for t in progress])
        m.sheet(face,c.paint,k*X)
        m.sheet([[c.side(x,h,k) for h in progress] for x in gx],c.paint,Y*k)
        if c.middle:
            m.sheet([[c.face(k,c.width(k*c.L)*t,c.ground),
                      c.face(k,c.width(k*c.L)*t,c.ground)-X*(k*.208)] for t in ts],cut,-Z)
    lookup={}
    for i in range(first,len(m.faces)):
        if m.data[i][0].slot=='Paint':
            m.faces[i]=tuple(lookup.setdefault(tuple(round(v,6) for v in m.vertices[j]),j)
                             for j in m.faces[i])

def hull(c):
    m,gx=c.m,c.ring
    if c.section:
        from loft import coachwork
        coachwork(c)
    else:
        civil_skin(c)
    for side in (-1,1):
        m.sheet([[c.side(x,0,side),c.side(x,0,side)-Y*side*.343] for x in gx],
                rubber,-Z)
        # Close the wheel housings on the inboard side and form rolled edges
        # over the arch. Rolling wheels & upright calipers are separate meshes.
        for axis in (-1,1):
            cx=axis*c.a
            coord=[x for x in gx if abs(x-cx)<c.arch+.012]
            bottom=c.ground+.01
            inside=c.frame.track-.172
            m.sheet([[(x,side*inside,c.arcs(x)+.013),(x,side*inside,bottom)] for x in coord],
                    cut,Y*side)
            if c.name=='ZAZ' and axis==-1:
                # The rear quarter overlaps the top of the narrow tyre.
                # Keep the rolled return outside the tyre even at LOD 0.
                rows=[]
                for x in coord:
                    p=c.side(x,0,side)
                    if p.z<c.r-.001:
                        continue
                    u=abs((x-cx)/c.arch)
                    z=min(p.z-.008,.471-.184*u**6)
                    edge=V((x,p.y-.004*side,z))
                    rows.append([p,edge+Z*.005,edge+Y*(side*.004),edge-Y*(side*.018)-Z*.003])
                m.sheet([row[:2] for row in rows],c.paint,side*Y)
                m.sheet([row[1:] for row in rows],c.paint,side*Y,smooth=False)
                if c.middle:
                    m.tube([row[2] for row in rows],.005,c.paint,7)
                    m.tube([row[3] for row in rows],.004,cut,6)
                continue
            if c.section:
                # Constant-width flange, measured radially from the hub.
                # Keep the two vertical legs tangent to the circular edge.
                lip=[]
                radius=.09 if c.name=='Challenger' else .075 if c.name=='Charger' else .018 if c.long else .012
                depth=.035 if radius>.03 else .006
                path=[(-1.,z,0.) for z in (c.ground,c.r-.065)]
                path.extend((cos(a),c.r,sin(a)) for a in seq(c.steps(45,27,16,10),pi,0))
                path.extend((1.,z,0.) for z in (c.r-.065,c.ground))
                for dx,base,dz in path:
                    row=[]
                    profile=[(-.004,-.029),(-.003,depth*.5),(.001,depth),(.6*radius,depth),
                             (radius,.001),(radius+.004,-.004)] if c.middle else [(0,-.024),(0,.003),(radius,0)]
                    for d,off in profile:
                        x=cx+dx*(c.arch+d)
                        z=base+dz*(c.arch+d)
                        q=clamp((z-c.ground)/(c.height(x,1)-c.ground))
                        y=c.width(x)-c.flank(q)+off
                        row.append((x,side*y,z))
                    lip.append(row)
                m.sheet(lip,carbon if c.name=='STO' else c.paint,side*Y)
                continue
            if not c.middle:
                continue
            lip=[]
            for x in coord:
                p=c.side(x,0,side)
                v=p-V((cx,p.y,c.r))
                v=unit(v)
                # Roll pressed flanges back into the arch. The flare follows
                # the available shoulder above both the wide rear tyre and
                # the lower, more tapered crown of the front wing.
                muscle=c.name in ('Challenger','Charger')
                room=max(.016,c.height(x,1.)-p.z-.009)
                ring=min(room,.072 if muscle else .036 if c.name in ('GT3','RS6','STO') else
                         .026 if c.civil or c.name in ('M4','M5','RS5') else .017)
                swell=.007 if c.name=='ZAZ' else .032 if muscle else .013 if c.long else .0095
                lip.append([p+v*d+Y*(side*offset) for d,offset in
                            ((-.005,-.041),(-.003,.002),(.003,swell*.84),
                             (ring*.48,swell),(ring*.86,swell*.78),(ring,.003),(ring+.004,-.006))])
            m.sheet(lip,trim if c.name in ('CRV','Maverick','Soul') else carbon if c.name in ('STO','RS6') else c.paint,Y*side)
            if c.near:
                line=[verts[-2] for verts in lip]
                m.tube(line,.0019,trim,4)
        sill(c,side)
        if c.lod<3:
            doors(c,side)
            mirrors(c,side)
    m.box((0,0,c.ground+.031),(2*c.L-.804,c.frame.track*2-.322,.113),rubber)
    if c.middle:
        for s in (-1,1):
            m.box((0,s*(c.frame.track-.219),c.ground+.006),(c.a*2-.146,.077,.092),carbon,.019)
        for x in (-.508,.014,.581):
            m.box((x,0,c.ground-.019),(.46,1.078,.037),trim,.015)

def sill(c,k):
    m=c.m
    span=c.a-c.arch-.003
    if c.section:
        from fascia import LOWER
        projection,ramp=LOWER[c.name][-2:]
        rows=[]
        for u in seq(c.steps(30,18,10,7),-1,1):
            x=span*u
            foot=c.side(x,0,k)
            rear=smooth((-u-.29)/.71)
            front=smooth((u-.63)/.37)
            turn=smooth((abs(u)-.79)/.21)
            height=.048+.001*ramp*rear+.021*front
            # Roll the rocker into the actual lower door section and
            # withdraw both tips towards the arches.
            outward=Y*k
            flare=c.width(x)+.001*projection-abs(foot.y)
            edge=foot+outward*mix(flare,.009,turn)+Z*(.007*rear+.006*front)
            top=c.side(x,height/(c.height(x,1)-foot.z),k)
            row=[top-outward*.017+Z*.017,top+outward*.005,
                 edge-outward*.008+Z*(height*.43),edge-outward*.002+Z*.010,
                 edge-Z*.001,edge-outward*.004-Z*.011,
                 edge-outward*.015-Z*.015,foot-outward*.065-Z*.014]
            if not c.middle:
                row=[row[j] for j in (0,1,2,4,6,7)]
            rows.append(row)
        def material(i,j):
            if c.name=='STO' and c.middle and j==3:
                return finish(0xf47817,.28,.18)
            if c.name in ('ZR1','STO','M750','Senna','Revuelto'):
                return carbon
            return c.paint if j<(3 if c.middle else 2) else carbon
        m.sheet(rows[::-1] if k>0 else rows,material,cap=True)
        return
    if c.name=='ZAZ':
        rail=[c.side(x,0,k) for x in seq(c.steps(22,11,5,4),-span,span)]
        m.tube([p+Z*.017 for p in rail],.017,c.paint,c.steps(9,6,4))
        if c.middle:
            m.tube([p+Z*.025+Y*(k*.016) for p in rail],.005,chrome,6)
        return
    verts=[]
    for x in seq(c.steps(29,13,7,4),-span,span):
        rear=smooth((-x/span-.49)/.51)
        front=smooth((x/span-.66)/.34)
        p=c.side(x,.0,k)
        p.y=k*(c.width(x)-.009)
        h=.061+.027*rear+.014*front
        flare=.021 if c.long else .037
        if c.pressed:
            h=.061+.058*rear+.023*front
            flare=.009
        if c.sharp:
            h+=.077*rear
            flare+=.007*rear
        verts.append([p+V((0,k*dy,dz)) for dy,dz in
                      ((-.089,.072),(-.006,h),(.009,.024),(flare,.004),(flare,-.021),(-.131,-.014))])
    def coating(i,j):
        if c.pressed:
            if j==2 and c.name in ('Clio','Leaf','CRV','Octavia','E450'):
                return metal
            if c.name in ('Soul','CRV'):
                return trim
            if j==3 and c.name in ('Clio','Golf'): return piano
            return c.paint if j<4 else trim
        return c.paint if j<2 and c.name not in ('ZR1','STO','M750','Senna','Revuelto') else carbon
    m.sheet(verts,coating,Y*k,smooth=False,cap=True)

def pull(c,x,k):
    # Arch-height changes quickly beneath the rear grip. Seat both feet
    # in the panel at the same absolute height, not at the same fraction
    # of the distance from the wheel opening to the shoulder.
    m=c.m
    z=c.height(x,1)-.123
    def skin(dx,dz=0.):
        a=x+dx
        floor=c.arcs(a)
        u=clamp((z+dz-floor)/(c.height(a,1)-floor),.013,.985)
        return c.side(a,u,k)
    handle=metal if c.name in ('E450','Leaf','CRV','Octavia') else c.paint
    if not c.middle:
        m.ellipse(skin(0)+Y*(k*.007),(.075,.014,.015),handle,8,4)
        return
    if c.near:
        # A shallow finger recess, shaped to follow the door stamping.
        rows=[]
        for u in seq(14,-1,1):
            h=.024*max(.17,1-u*u)**.5
            rows.append([skin(.071*u,h*t-.004)+Y*(k*.0021) for t in (-1,0,1)])
        m.sheet(rows,cut,Y*k)
    path=[(-.084,-.006,.006),(-.078,.007,.014),(-.063,.014,.016),
          (-.049,.016,.014),(-.031,.018,.012),(.021,.018,.012),
          (.057,.011,.014),(.073,.004,.012),(.078,-.006,.006)]
    if not c.near:
        path=path[::2]
    rows=[]
    for dx,gap,r in path:
        centre=skin(dx)+Y*(gap*k)
        rows.append([centre+Y*(.73*r*cos(a))+Z*(r*sin(a))
                     for a in seq(10 if c.near else 6,0,TAU)[:-1]])
    m.sheet(rows,handle,ring=True,cap=True)
    if c.near:
        m.box(skin(-.059)+Y*(.026*k),(.012,.002,.006),trim,.001)

def doors(c,side):
    m,s=c.m,c.style
    front=min(c.a-c.arch-.071,s.screen-.141)
    rear=max(-c.a+c.arch+.073,front-(1.015 if c.civil else 1.191))
    if not c.four and not c.civil:
        rear=max(-c.a+c.arch+.073,s.rear+(s.brow-s.rear)*.193)
        if c.name in MID_ENGINE or c.open:
            rear=max(rear,-c.a+c.arch+.398)
        if c.name in ('Chiron','Divo'):
            rear=max(rear,-c.a+c.arch+.454)
    if c.four:
        rear=-c.a+c.arch+.021
    partition=s.rear+(s.brow-s.rear)*.537
    if c.fitted_side:
        partition=c.post
        rear=max(c.door_end,-c.a+c.arch+.063)
        if c.name=='ZAZ':
            front=.767
    if c.middle:
        crease=[(front,1),(front-.036,.776),(front-.067,.372),(front-.082,.166),
                (front-.123,.125),(front-.266,.109),(rear+.108,.118),(rear+.04,.171),
                (rear-.021,.468),(rear,.836),(rear,1)]
        if c.fitted_side:
            # The cut walks up the wheel arch, then meets the quarter
            # window. Use positions outside the opening for every sample.
            crease[-3:]=[(rear,.309),(mix(rear,c.door_end,.12),.512),
                         (mix(rear,c.door_end,.63),.718),(c.door_end,.857),(c.door_end,1)]
        if c.name=='GT3':
            crease=[(front,1),(front-.063,.66),(front-.088,.223),(front-.132,.165),
                    (front-.224,.151),(-.113,.145),(-.26,.172),(-.364,.233),
                    (-.469,.407),(-.526,.628),(-.536,.821),(c.door_end,1)]
        path=[]
        for a,b in zip(crease,crease[1:]):
            for t in seq(6 if c.near else 3)[:-1]:
                x,u=mix(a[0],b[0],t),mix(a[1],b[1],t)
                if c.fitted_side and c.arcs(x)>c.ground:
                    # Convert a continuous sill-based height into the
                    # arch's local parameter, even at its vertical return.
                    top,floor=c.height(x,1),c.arcs(x)
                    u=clamp((mix(c.ground,top,u)-floor)/(top-floor),.092,1.)
                path.append(c.side(x,u,side,.0019))
        end=c.door_end if c.fitted_side else rear
        path.append(c.side(end,1,side,.0019))
        m.tube(path,.0039,cut,5)
        for x in (front,end):
            m.tube([c.top(x,side*t,.0021) for t in seq(7,c.belt,1)],.0037,cut,5)
        # Shoulder pressing and a lower rising door crease.
        if c.near and not c.section:
            xx=seq(51,rear,front)
            m.sheet([[c.side(x,.776+j,side,.0017) for j in (-.005,.006)] for x in xx],c.paint,side*Y)
            if not c.long:
                path=[c.side(x,.197+.079*smooth(-x-.041),side,.0029) for x in xx]
                m.tube(path,.0041,carbon if c.sharp else c.paint,5)
        if c.four:
            m.tube([c.side(partition-.044*(1.-t),t,side,.002) for t in seq(12,.128,1)],.004,cut,5)
            m.tube([c.top(partition,side*t,.0021) for t in seq(7,c.belt,1)],.0037,cut,5)
    if c.name=='Utopia':
        return  # The recessed release is fitted with the side extractor.
    handles=[rear+.167,partition+.13] if c.four else [rear+.15]
    if c.fitted_side:
        handles=[partition+.142]
        if c.four and c.name!='Clio':
            handles.append(c.door_end+(.163 if c.name=='Maverick' else .217))
    for x in handles:
        if c.pressed or (c.section and c.long):
            pull(c,x,side)
            continue
        if c.name=='ZAZ':
            p=c.side(x,.855,side,.008)
            m.box(p,(.181,.013,.047),trim,.006)
            m.box(p+Y*side*.009,(.167,.031,.031),chrome,.009)
            m.cylinder(p+V((-.061,side*.027,0)),.011,.012,piano,13,Y)
            continue
        if c.fitted_side:
            high=c.height(x,1)
            p=c.side(x,clamp(1.-.123/max(.129,high-c.arcs(x)),.15,.96),side,.008)
        else:
            p=c.side(x,.769,side,.007)
        n=.013 if c.sharp else .022
        m.ellipse(p,(.088,.011,n*1.054),cut,12,5)
        handle=metal if c.name=='Maverick' else c.paint
        m.ellipse(p+Y*side*.012,(.079,.018,n*.791),handle,12,6)
        if c.near:
            m.box(p+V((-.05,.031*side,0)),(.012,.002,.009),chrome,.001)

def sculpt_mirror(c,k,base):
    # Horizontal offset beyond the nominal body, height above the glass
    # foot, fore-aft position, half width, half height, sweep, squareness.
    sizes={
        'GT3':(-6,58,-91,114,52,17,.92), 'Panamera':(18,68,-68,117,55,21,.83),
        'M4':(28,61,-63,112,54,31,.76), 'M5':(32,74,-54,116,55,27,.78),
        'RS5':(23,67,-41,113,55,18,.72), 'RS6':(29,86,-51,119,59,23,.71),
        'Challenger':(39,69,-138,128,61,12,.64), 'Charger':(38,71,-127,123,58,19,.71),
        'Stingray':(28,105,17,115,48,34,.71), 'ZR1':(16,64,-118,112,47,32,.79),
        'F8':(20,96,22,113,48,27,.89), 'F812':(19,70,-104,113,52,23,.88),
        'M750':(38,132,88,107,47,28,.84), 'Senna':(43,142,121,103,46,36,.85),
        'Revuelto':(31,107,45,113,48,39,.66), 'STO':(35,116,84,114,47,37,.7),
        'Chiron':(18,106,-18,114,51,18,.86), 'Divo':(22,121,32,113,47,31,.77)}
    extension,height,dx,w,h,sweep,shape=sizes[c.name]
    m=c.m
    sport=c.name in ('Senna','M750','Divo','STO','Revuelto')
    bm=c.name in ('M4','M5')
    w,h,sweep=w*.001,h*.001,sweep*.001
    mid=V((base.x+dx*.001,k*(c.W+extension*.001),base.z+height*.001))
    leg=bezier(base-Z*.024,base+V((.012,k*.096,.004)),
               mid+V((.011,-k*.109,-.081)),mid+V((.005,-k*.046,-.027)),c.steps(10,6,3))
    m.tube(leg,[.024+.021*(1-t)**3 for t in seq(len(leg)-1)],piano,c.steps(12,7,5))
    if c.middle and (bm or c.name in ('GT3','Panamera')):
        wing=bezier(base+Z*.012,base+V((-.014,k*.073,.053)),
                    mid+V((.01,-k*.112,.047)),mid+V((0,-k*.068,.021)),c.steps(9,6,4))
        if bm:
            wing=wing[3:]
        m.tube(wing,.012 if bm else .009,piano,8)
    housing=len(m.vertices)
    with m.local(mid,yaw=-k*.196):
        def point(t,x,r):
            def squircle(u):
                return (1 if u>=0 else -1)*abs(u)**shape
            y,z=squircle(cos(t)),squircle(sin(t))
            return V((x-sweep*y*y*r*r,w*r*y,h*r*(z+.083*k*y)))
        n=c.steps(32,16,10)
        angles=circle(n)
        bands=[(-.051,.794),(-.055,.911),(-.049,.979),(-.024,1.),(.013,.959),
               (.042,.821),(.06,.593),(.073,.318),(.077,.066)]
        if not c.middle:
            bands=bands[::2]
        coat=carbon if sport or bm else metal if c.name in ('RS5','RS6') else c.paint
        def finish_at(i,j):
            return piano if i<2 or sin(angles[j])<-.42 else coat
        m.sheet([[point(t,x,r) for t in angles] for x,r in bands],finish_at,ring=True)
        m.poly([point(t,.077,.066) for t in angles],coat,X)
        m.sheet([[point(t,x,r) for t in angles] for x,r in
                 ((-.058,.06),(-.057,.54),(-.052,.82))],mirror,-X,ring=True)
        m.poly([point(t,-.058,.06) for t in angles],mirror,-X)
        if c.near:
            loop(m,[point(t,-.054,.837) for t in angles],.0034,trim)
            line=[point(-.191 if k>0 else pi+.191,x,r) for x,r in bands[2:-1]]
            m.tube(line,.006,trim,6)
            m.tube([v+Y*k*.004 for v in line],.0031,pearl,6)
    return housing


def mirrors(c,k):
    m=c.m
    first=len(m.vertices)
    style=c.style
    base=c.glass_foot(min(style.screen-.184,c.a-c.arch-.157),k)+Z*.012
    if c.section:
        if c.name in ('Huayra','Utopia'):
            from italy_design import petal
            housing=petal(c,k,base)
        else:
            housing=sculpt_mirror(c,k,base)
        if hasattr(m,'mirror_ranges'):
            m.mirror_ranges[k]=(first,housing,len(m.vertices))
        return
    if c.name=='ZAZ':
        out=V((base.x-.069,k*(c.W+.061),base.z+.103))
        m.tube([base-Z*.021,base+Y*k*.077,out-Y*k*.052-Z*.041,out-Z*.048],
               [.028,.013,.011,.016],chrome,c.steps(10,7,5))
        housing=len(m.vertices)
        with m.local(out,yaw=-k*.223):
            m.box((0,0,0),(.041,.178,.123),chrome,.019)
            m.box((-.022,0,0),(.012,.164,.107),rubber,.005)
            m.box((-.029,0,0),(.006,.153,.098),mirror,.002)
        if hasattr(m,'mirror_ranges'):
            m.mirror_ranges[k]=(first,housing,len(m.vertices))
        return
    offset=.042
    out=V((base.x-.117,k*(c.W+offset),base.z+.064))
    m.tube([base-Z*.022,base+Y*k*.055,out-Y*.101*k-Z*.038,out-Y*.041*k],
           [.048,.029,.024,.026],piano,c.steps(12,7,4))
    housing=len(m.vertices)
    with m.local(out,yaw=-k*.179):
        n=c.steps(24,12,8)
        profile=[(-.063,.085),(-.048,.103),(-.018,.114),(.043,.091),(.079,.057),(.094,.009)]
        for a,b in zip(profile,profile[1:]):
            m.lathe((0,0,0),X,[a,b],piano if a[0]<-.047 else c.paint,n,oval=.468,radial=Y)
        m.cylinder((.091,0,0),.008,.011,c.paint,7,X)
        m.lathe((0,0,0),X,[(-.069,.005),(-.065,.078)],mirror,n,True,oval=.463,radial=Y)
        if c.near:
            line=[(.053-.024*abs(t),k*t*.089,-.003+.004*t) for t in seq(9,-.1,1)]
            m.tube(line,.0051,trim,6)
            m.tube([V(v)+X*.003 for v in line],.0029,pearl,6)
    if hasattr(m,'mirror_ranges'):
        m.mirror_ranges[k]=(first,housing,len(m.vertices))

# Side-view measurements in metres, relative to the axle midpoint.
# The glass opening ends separately from the roof and rear screen.
# Last light, length of its curved corner, lower taper, upper taper,
# depth of the waist sweep and height of the metal below the glass.
QUARTERS={
    'Challenger':(-1.144,.396,.053,.661,.051,.059),
    'Charger': (-1.383,.421,.137,.511,.126,.059),
    'M4':      (-1.216,.398,.083,.577,.107,.065),
    'M5':      (-1.427,.381,.047,.615,.067,.071),
    'GT3':     (-1.116,.387,.162,.494,.113,.091),
    'Panamera':(-1.612,.597,.189,.484,.11,.064),
    'RS5':     (-1.397,.433,.119,.537,.123,.063),
    'RS6':     (-1.872,.387,.053,.718,.039,.062),
    'Clio':    (-1.248,.317,.268,.425,.106,.069),
    'Leaf':    (-1.217,.248,.175,.183,.089,.058),
    'Golf':    (-1.361,.296,.016,.694,.018,.057),
    'Soul':    (-1.735,.297,.324,.128,.151,.076),
    'Corolla': (-1.391,.455,.194,.49,.114,.081),
    'E450':    (-1.627,.573,.052,.696,.061,.074),
    'CRV':     (-1.647,.329,.365,.389,.081,.063),
    'Octavia': (-1.771,.437,.062,.733,.046,.063),
}


def quarter_glass(c,side,xs,window,upper,material):
    """Meet the door pressing at the lower glass gasket. Build the painted
    swage and roof strip on the same grid, including the fixed quarter-light.
    The floating roof on Leaf and Soul has a black, angled return panel.
    """
    name=c.name
    from canopy_profiles import LIGHTS
    edge,depth,bottom,top,run,belt=LIGHTS[name] if name in LIGHTS else QUARTERS[name]
    dark_sail=name in ('Utopia','Divo','Senna','M750')
    post=c.post if c.fitted_side else c.style.rear+(c.style.brow-c.style.rear)*.193
    m,s=c.m,c.style
    mirror=side*Y
    float_roof=name in ('Leaf','Soul')
    def cutout(x):
        q=clamp(1.-(x-edge)/depth)
        fade=smooth((s.screen-x)/.47)
        flank=smooth((post+.27-x)/(post+.27-edge))
        # The lower cut on the Clio rises into an almost pointed tip.
        # On the Golf the cut stays flat while the roof dives towards it.
        qlow=q**(1.12 if name in ('Clio','Soul','GT3','Panamera') else 1.95)
        qhigh=q**(1.15 if name in ('Golf','Octavia','RS6','Challenger','GT3') else 1.72)
        if name in LIGHTS:
            # A forward-slanted rear edge on both Lamborghinis. The
            # McLaren and Pagani instead have a rounded trailing corner.
            qlow=q**(1.03 if c.sharp else 2.46)
            qhigh=q**(1.12 if c.sharp else 2.14)
        low=belt+run*flank+bottom*qlow
        if name in ('M4','M5'):
            # Reverse the angle just above the waist where the glass
            # turns back into the base of the rear pillar.
            low+=(.066 if name=='M4' else .094)*smooth((q-.614)/.386)
        upper_cut=.938-top*qhigh
        if x<edge:
            rear=clamp((edge-x)/(edge-s.tail))
            low=mix(low,.087 if float_roof else .39,smooth(rear))
            upper_cut=mix(upper_cut,.91,smooth(rear))
        return clamp(low*fade,.028,.791),clamp(upper_cut,.15,.966)

    def point(x,v,d=.0):
        low,high=cutout(x)
        return window(x,mix(low,high,v))+mirror*d

    # Keep every primitive at the edge of the glass non-degenerate in all
    # four LODs, even where two sampling grids nearly coincide.
    xs=sorted(x for x in xs if abs(x-edge)>.015 and x<s.screen-.009 and x>s.tail+.009)
    xs.extend((s.tail+.009,s.screen-.009,edge))
    for x in seq(c.steps(12,8,5,3),edge,edge+depth):
        if all(abs(x-u)>.012 for u in xs): xs.append(x)
    xs=sorted(set(xs))
    count=c.steps(8,5,3,2)
    rows=[]
    for x in xs:
        low,high=cutout(x)
        assert high>low+.012,(name,low,high)
        vs=seq(count,low,high)
        rows.append([window(x,0.),*(window(x,t) for t in vs),window(x,1.)])

    def panel(i,j):
        back=xs[i+1]<=edge
        if dark_sail and (back or j==count+1): return carbon
        if j==0: return c.paint
        if j==count+1: return piano if back and float_roof else c.paint
        if back: return piano if float_roof else c.paint
        return material

    m.sheet(rows,panel,mirror)
    lit=[x for x in xs if x>=edge]
    lower=[point(x,0.,.004) for x in lit]
    higher=[point(x,1.,.004) for x in lit]
    # Do not bend a 20 mm tube through a narrower corner. The gasket
    # narrows and runs through a single rounded join at a pointed tip.
    thickness=(higher[0]-lower[0]).length
    divisions=max(1,min(8,int(thickness/.019)))
    gasket=lower[::-1]+[point(edge,u,.004) for u in seq(divisions)[1:-1]]+higher
    r=.012 if float_roof else .0101
    radii=[min(r,thickness*.36+.42*min((p-lower[0]).length,(p-higher[0]).length))
           for p in gasket]
    m.tube(gasket,radii,piano,c.steps(7,5,4,3))
    surround=piano if dark_sail or name in ('M4','RS6','Challenger') else c.paint
    m.tube([upper(x) for x in xs if x<=s.brow+.0001],.022,surround,c.steps(9,6,4))
    if not c.middle: return
    if name=='Utopia':
        from utopia import quarter_panel
        quarter_panel(c,side,window,gasket)
    if name in LIGHTS:
        if name in ('F812','ZR1'):
            m.tube([point(post+.079*t,t,.006) for t in seq(9)],.014,piano,6)
        return
    if name in ('E450','Clio','Octavia','CRV'):
        m.tube([p+mirror*.0086 for p in gasket],[v*.64 for v in radii],chrome,6)
    elif name in ('Corolla','M5','Panamera','Challenger'):
        m.tube([p+mirror*.008 for p in lower],.0056,chrome,5)
    # The pillar has an actual front and rear lip, and follows the window
    # curve. The rear divider has its own rake for each model.
    for pos,drift,width in ((c.post,.074,.047),(c.door_end,.079,.018)):
        if width<.03 and (not c.four or name=='Clio' or pos<edge+.047):
            continue
        if name in ('Leaf','Charger','RS5') and pos==c.door_end:
            continue
        if pos==c.door_end and name in ('Golf','E450','M5','Panamera'): drift=.012
        if not c.four:
            width=.028
            drift=.104 if name=='Challenger' else .051
        band=[]
        for t in seq(10):
            x=pos+drift*t
            band.append([point(x+d,t,.009+.005*(j==1)) for j,d in enumerate((-width,0.,width))])
        m.sheet(band,piano,mirror)
        for i in (0,2):
            m.tube([r[i] for r in band],.0046,trim,5)
    if name=='Clio':
        # Hidden rear release in the dark fin at the aft tip.
        x=edge+.216
        outboard=[point(x+.0392*t,t,.007) for t in seq(10)]
        m.sheet([[point(edge,t,.007),p] for p,t in zip(outboard,seq(10))],piano,mirror)
        m.tube(outboard,.011,rubber,6)
        pull=[point(x-.063+.034*t,t,.011+.024*sin(pi*(t-.23)/.59)) for t in seq(8,.23,.82)]
        m.tube(pull,.017,trim,8)
    if float_roof:
        sweep=[point(x,.0,.017) for x in xs if x<=edge+.09]
        m.tube(sweep,.012,trim,7)
        if name=='Soul':
            m.tube([point(x,.97,.021) for x in xs if x<=edge+.03],.018,trim,7)
        else:
            m.tube([p-Z*.012 for p in sweep[1:]],.005,chrome,5)


def canopy(c):
    from canopy_profiles import SHAPES,LIGHTS
    profile=SHAPES.get(c.name)
    m,s=c.m,c.style
    vs=seq(c.steps(29,17,11,8),-1.,1.)
    front_ts=seq(c.steps(18,10,6,4))
    rail=piano if c.name in GLASS_ROOF or c.sharp else c.paint
    canopy_mat=glass if c.middle else smoke
    panels=(True,) if c.open else (True,False)
    for windscreen in panels:
        if not windscreen and c.name in ('F812','Revuelto','STO'):
            from italy_design import shield
            shield(c,vs,front_ts)
            continue
        def pt(t,h):
            return c.screen_at(t,h,windscreen)
        up=(X if windscreen else -X)+Z*.88
        m.sheet([[pt(t,u) for t in vs] for u in front_ts],canopy_mat,up)
        # The painted sail panel folds onto the backlight. A curved
        # return closes the space between the roof rail and the glass.
        if not windscreen and profile:
            border={'GT3':.143,'RS6':.096,'Challenger':.174,'Charger':.159,
                    'M4':.145,'M5':.124,'Panamera':.152,'RS5':.126}.get(c.name,.11)
            wrap=carbon if c.name in ('M750','Senna','Divo','Utopia') else c.paint
            for side in (-1,1):
                def margin(q):
                    return 1.-border*(1.-.61*q+.34*(1.-q)**5+.15*q**6)
                rows=[[pt(side*mix(margin(q),1.,t),q)+up*.004 for t in seq(c.steps(4,3,2))]
                      for q in front_ts]
                m.sheet(rows,wrap,up)
                if c.middle:
                    m.tube([r[0] for r in rows],.008,piano,6)
        # Printed black frit follows all four curved edges.
        for lo,hi in [(0,.062 if windscreen else .051),(.958,1.)]:
            m.sheet([[pt(t,u)+up*.0018 for t in vs] for u in (lo,hi)],piano,up)
        for side in (-1,1):
            if profile and not windscreen: continue
            m.sheet([[pt(t*side,u)+up*.0018 for t in (.939,1.)] for u in front_ts],piano,up)
        if c.middle:
            for t in (0.,1.):
                m.tube([pt(u,t)+Z*.003 for u in vs],.009 if t==0 else .012,rubber,6)
        if c.open:
            m.tube([pt(u,1) for u in vs],.024,rail,9)
    if not c.open:
        xs=seq(c.steps(19,9,4,3),s.rear,s.brow)
        material=carbon if c.name in TRACK+GLASS_ROOF+('M4','M5','Challenger') else c.paint
        if c.name in ('F8','F812','STO'):
            material=c.paint
        if c.name=='GT3':
            material=c.paint
        m.sheet([[c.crown(x,t) for t in vs] for x in xs],material,Z)
        if c.middle:
            m.sheet([[c.crown(x,t)-Z*.032 for t in vs] for x in xs],trim,-Z)
            for side in (-1,1):
                m.tube([c.crown(x,side*.927)+Z*.002 for x in xs],.0055,piano,6)
    for side in (-1,1):
        col=rail if c.name not in ('Challenger','M4','M5') else c.paint
        pillar=[c.screen_at(side,t) for t in front_ts]
        radius=.034 if not c.sharp else .039
        if profile:
            radius=[.001*profile.post*(1.+.43*(1.-q)**5+.12*q**6) for q in front_ts]
        m.tube(pillar,radius,col,c.steps(14,8,5))
        if c.middle:
            m.tube([p-Y*side*.031-X*.019 for p in pillar],.022,rubber,8)
        if c.open:
            m.tube([c.glass_foot(x,side)+Z*.008 for x in seq(28,c.back,s.screen)],.018,rubber,7)
            m.poly([pillar[0],pillar[len(pillar)//4],c.glass_foot(s.screen-.422,side)],glass,Y*side)
            continue
        # The canopy rail is shared by the windscreen, side light and roof.
        def upper(x):
            if x<s.rear: return c.screen_at(side,(x-s.tail)/(s.rear-s.tail),False)
            if x>s.brow: return c.screen_at(side,(s.screen-x)/(s.screen-s.brow),True)
            return c.crown(x,side)
        def window(x,t):
            if c.name in ('F812','ZR1'):
                adjacent=min(s.rear-s.tail,s.brow-s.rear)*.38
                x+=.122*(t**2-.276)*smooth(1.-abs(x-edge)/adjacent)
            a=c.glass_foot(x,side)
            b=upper(x)
            p=a.lerp(b,t)
            bulge=.001*profile.bow if profile else .019
            p.y+=side*sin(pi*t)*bulge*clamp((b.z-a.z)*3.1)
            return p
        partition=c.post if c.fitted_side else s.rear+(s.brow-s.rear)*(.537 if c.four else .193)
        edge=s.rear-(s.rear-s.tail)*(.307 if c.name=='GT3' else .157)
        if c.name in MID_ENGINE:
            edge=s.rear+.017
        if c.four:
            edge=s.rear-min((s.rear-s.tail)*.61,.151 if c.wagon else .272)
        xs=sorted(set(seq(len(front_ts)-1,s.tail,s.rear)+seq(c.steps(19,9,4,3),s.rear,s.brow)
                      +seq(len(front_ts)-1,s.brow,s.screen)+[edge,partition]))
        # Avoid double slivers when an exact door pillar lands on a
        # sample of the rear screen. Always retain the authored station.
        xs=sorted({round(x,6) for x in xs
                   if x in (edge,partition) or min(abs(x-edge),abs(x-partition))>.002})
        xs[0]+=.003
        xs[-1]-=.003
        if c.name in QUARTERS or c.name in LIGHTS:
            quarter_glass(c,side,xs,window,upper,canopy_mat)
            continue
        def panel(i,j):
            if (xs[i]+xs[i+1])*.5<edge:
                if c.name in ('F8','Revuelto','STO'):
                    return c.paint
                return carbon if c.name in GLASS_ROOF or c.sharp else c.paint
            return canopy_mat
        m.sheet([[window(x,t) for t in seq(c.steps(7,4,2))] for x in xs],panel,Y*side)
        sill=[window(x,0)+Z*.008 for x in xs]
        m.tube(sill,.013 if c.long else .015,piano,c.steps(7,5,3))
        m.tube([upper(x) for x in xs if x<=s.brow+.001],.024,col,c.steps(9,6,4))
        if c.middle:
            m.tube([window(edge,t)+Y*side*.004 for t in seq(8)],.012,rubber,6)
            m.tube([window(x,.966)+Y*side*.007 for x in xs if x>=edge],.011,piano,6)
            if c.name not in MID_ENGINE:
                mid=[window(partition+.083*t,t)+Y*side*.006 for t in seq(8)]
                m.tube(mid,.043 if c.civil else .036 if c.four else .018,piano,7)
            if c.name in ('ZAZ','Maverick'):
                m.tube([p+Y*side*.009 for p in sill],.0073,chrome,5)
                if c.name=='ZAZ':
                    m.tube(mid,.033,c.paint,8)
    if c.near:
        for k in (-1,1):
            # Blades follow the glass curvature and tuck into the scuttle.
            start=-.809 if k<0 else .071
            stop=.009 if k<0 else .875
            blade=[c.screen_at(t,.108+.054*(t-start))+Z*.009 for t in seq(16,start,stop)]
            m.tube(blade,.0061,rubber,6)
            m.tube([p+Z*.006 for p in blade[2:-2]],.0057,steel,5)
            arm=[c.screen_at(start-.04,.038)+Z*.012,c.screen_at(start+.206,.081)+Z*.023,
                 blade[8]+Z*.016]
            m.tube(arm,[.009,.008,.007],trim,7)
            m.cylinder(arm[0],.018,.018,trim,9)
        if not c.open and c.name!='F812':
            for u in (seq(10,.063,.883) if c.long or c.name=='GT3' else []):
                m.tube([c.screen_at(t,u,False)+Z*.002 for t in seq(15,-.93,.93)],.00087,trim,3)
