"""Panel work, window apertures and trim shared by the RivWay fleet."""
from coach import (MID_ENGINE,GLASS_ROOF,TRACK,X,Y,Z,V,TAU,pi,cos,sin,unit,seq,mix,curve,clamp,smooth,
                   bezier,perimeter,loop,circle,finish,shade,rubber,trim,piano,carbon,steel,
                   cut,metal,chrome,glass,mirror,indicator,scarlet,pearl,smoke,paint)

def hull(c):
    m=c.m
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
    for k in (-1,1):
        face=[]
        for t in ts:
            cap=c.top(k*c.L,t)
            progress=seq(c.steps(16,8,5,3))
            if c.middle:
                progress[-1:-1]=[.969,.993] if c.near else [.978]
            face.append([c.face(k,cap.y,mix(c.ground,cap.z,t)) for t in progress])
        m.sheet(face,c.paint,k*X)
        if c.middle:
            m.sheet([[c.face(k,c.width(k*c.L)*t,c.ground),
                      c.face(k,c.width(k*c.L)*t,c.ground)-X*(k*.208)] for t in ts],cut,-Z)
    side_steps=([0,.013,.051,.115,.184,.273,.355,.485,.58,.688,.737,.765,.792,.833,.915,.97,.993,1.]
                if c.near else [0,.042,.147,.242,.348,.61,.737,.785,.884,1.] if c.middle else
                [0,.174,.324,.73,.824,1.] if c.lod==2 else [0,.31,.794,1.])
    for side in (-1,1):
        m.sheet([[c.side(x,h,side) for h in side_steps] for x in gx],c.paint,Y*side)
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
        if c.sharp:
            h+=.077*rear
            flare+=.044*rear
        verts.append([p+V((0,k*dy,dz)) for dy,dz in
                      ((-.089,.072),(-.006,h),(.009,.024),(flare,.004),(flare,-.021),(-.131,-.014))])
    def coating(i,j):
        return c.paint if j<2 and c.name not in ('ZR1','STO','M750','Senna','Revuelto') else carbon
    m.sheet(verts,coating,Y*k,smooth=False,cap=True)
    if c.name=='STO' and c.middle:
        m.tube([p[3]+Y*k*.004 for p in verts],.011,finish(0xf47817,.28,.18),6)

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
    if c.civil:
        partition=c.post
        rear=max(c.door_end,-c.a+c.arch+.063)
        if c.name=='ZAZ':
            front=.767
    if c.middle:
        crease=[(front,1),(front-.036,.776),(front-.067,.372),(front-.082,.166),
                (front-.123,.125),(front-.266,.109),(rear+.108,.118),(rear+.04,.171),
                (rear-.021,.468),(rear,.836),(rear,1)]
        if c.civil:
            # The cut walks up the wheel arch, then meets the quarter
            # window. Use positions outside the opening for every sample.
            crease[-3:]=[(rear,.309),(mix(rear,c.door_end,.12),.512),
                         (mix(rear,c.door_end,.63),.718),(c.door_end,.857),(c.door_end,1)]
        path=[]
        for a,b in zip(crease,crease[1:]):
            for t in seq(6 if c.near else 3)[:-1]:
                x,u=mix(a[0],b[0],t),mix(a[1],b[1],t)
                if c.civil and c.arcs(x)>c.ground:
                    # Convert a continuous sill-based height into the
                    # arch's local parameter, even at its vertical return.
                    top,floor=c.height(x,1),c.arcs(x)
                    u=clamp((mix(c.ground,top,u)-floor)/(top-floor),.092,1.)
                path.append(c.side(x,u,side,.0019))
        end=c.door_end if c.civil else rear
        path.append(c.side(end,1,side,.0019))
        m.tube(path,.0039,cut,5)
        for x in (front,end):
            m.tube([c.top(x,side*t,.0021) for t in seq(7,c.belt,1)],.0037,cut,5)
        # Shoulder pressing and a lower rising door crease.
        if c.near:
            xx=seq(51,rear,front)
            m.sheet([[c.side(x,.776+j,side,.0017) for j in (-.005,.006)] for x in xx],c.paint,side*Y)
            if not c.long:
                path=[c.side(x,.197+.079*smooth(-x-.041),side,.0029) for x in xx]
                m.tube(path,.0041,carbon if c.sharp else c.paint,5)
        if c.four:
            m.tube([c.side(partition-.044*(1.-t),t,side,.002) for t in seq(12,.128,1)],.004,cut,5)
            m.tube([c.top(partition,side*t,.0021) for t in seq(7,c.belt,1)],.0037,cut,5)
    handles=[rear+.167,partition+.13] if c.four else [rear+.15]
    if c.civil:
        handles=[partition+.142]
        if c.four and c.name!='Clio':
            handles.append(c.door_end+(.163 if c.name=='Maverick' else .217))
    for x in handles:
        if c.name=='ZAZ':
            p=c.side(x,.855,side,.008)
            m.box(p,(.181,.013,.047),trim,.006)
            m.box(p+Y*side*.009,(.167,.031,.031),chrome,.009)
            m.cylinder(p+V((-.061,side*.027,0)),.011,.012,piano,13,Y)
            continue
        if c.civil:
            high=c.height(x,1)
            p=c.side(x,clamp(1.-.123/max(.129,high-c.arcs(x)),.15,.96),side,.008)
        else:
            p=c.side(x,.769,side,.007)
        n=.013 if c.sharp else .022
        m.ellipse(p,(.088,.011,n*1.054),cut,12,5)
        m.ellipse(p+Y*side*.012,(.079,.018,n*.791),metal if c.civil else c.paint,12,6)
        if c.near:
            m.box(p+V((-.05,.031*side,0)),(.012,.002,.009),chrome,.001)

def mirrors(c,k):
    m=c.m
    first=len(m.vertices)
    style=c.style
    base=c.glass_foot(min(style.screen-.184,c.a-c.arch-.157),k)+Z*.012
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
    offset=.042 if c.civil or c.name in ('Challenger','Charger') else .026 if c.long else .017
    out=V((base.x-.117,k*(c.W+offset),base.z+.064))
    if c.name in ('M750','Senna','STO','Huayra','Utopia'):
        out+=V((.216,.018*k,.063))
    if c.open:
        out+=V((.041,.011*k,.036))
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

def canopy(c):
    m,s=c.m,c.style
    vs=seq(c.steps(29,17,11,8),-1.,1.)
    front_ts=seq(c.steps(18,10,6,4))
    rail=piano if c.name in GLASS_ROOF or c.sharp else c.paint
    canopy_mat=glass if c.middle else smoke
    panels=(True,) if c.open else (True,False)
    for windscreen in panels:
        def pt(t,h):
            return c.screen_at(t,h,windscreen)
        up=(X if windscreen else -X)+Z*.88
        m.sheet([[pt(t,u) for t in vs] for u in front_ts],canopy_mat,up)
        # Printed black frit follows all four curved edges.
        for lo,hi in [(0,.062 if windscreen else .051),(.958,1.)]:
            m.sheet([[pt(t,u)+up*.0018 for t in vs] for u in (lo,hi)],piano,up)
        for side in (-1,1):
            m.sheet([[pt(t*side,u)+up*.0018 for t in (.939,1.)] for u in front_ts],piano,up)
        if c.middle:
            for t in (0.,1.):
                m.tube([pt(u,t)+Z*.003 for u in vs],.009 if t==0 else .012,rubber,6)
        if c.open:
            m.tube([pt(u,1) for u in vs],.024,rail,9)
    if not c.open:
        xs=seq(c.steps(19,9,4,3),s.rear,s.brow)
        material=carbon if c.name in TRACK+GLASS_ROOF+('M4','M5','Challenger') else c.paint
        m.sheet([[c.crown(x,t) for t in vs] for x in xs],material,Z)
        if c.middle:
            m.sheet([[c.crown(x,t)-Z*.032 for t in vs] for x in xs],trim,-Z)
            for side in (-1,1):
                m.tube([c.crown(x,side*.927)+Z*.002 for x in xs],.0055,piano,6)
                if c.name=='RS6':
                    rail_path=[c.crown(x,side*.821)+Z*(.04+.045*sin(t*pi))
                               for t,x in zip(seq(len(xs)-1),xs)]
                    m.tube(rail_path,.027,metal,8)
    for side in (-1,1):
        col=rail if c.name not in ('Challenger','M4','M5') else c.paint
        pillar=[c.screen_at(side,t) for t in front_ts]
        m.tube(pillar,.034 if not c.sharp else .039,col,c.steps(14,8,5))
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
            if c.name in ('GT3','M4','F812','ZR1'):
                adjacent=min(s.rear-s.tail,s.brow-s.rear)*.38
                x+=.122*(t**2-.276)*smooth(1.-abs(x-edge)/adjacent)
            a=c.glass_foot(x,side)
            p=a.lerp(upper(x),t)
            p.y+=side*sin(pi*t)*.019*clamp((upper(x).z-a.z)*3.1)
            return p
        partition=c.post if c.civil else s.rear+(s.brow-s.rear)*(.537 if c.four else .193)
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
        def panel(i,j):
            if (xs[i]+xs[i+1])*.5<edge:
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
            if c.civil:
                m.tube([p+Y*side*.009 for p in sill],.0073,chrome,5)
                if c.four and c.door_end>edge+.086:
                    divider=[window(c.door_end+.117*t,t)+Y*side*.007 for t in seq(9)]
                    m.tube(divider,.021 if c.name!='Clio' else .046,piano,7)
                    if c.name=='Clio':
                        a,b=divider[4],divider[7]
                        m.tube([a,a+side*Y*.04,b+side*Y*.04,b],.018,trim,8)
                elif c.name=='ZAZ':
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
        if not c.open:
            for u in (seq(10,.063,.883) if c.long or c.name=='GT3' else []):
                m.tube([c.screen_at(t,u,False)+Z*.002 for t in seq(15,-.93,.93)],.00087,trim,3)
