"""Coachbuilding sections in millimetres, from the tail to the nose."""
from collections import namedtuple
from bisect import bisect_right
from math import copysign

# Stations at -L, -L+240 mm, rear axle, -a/2, centre, .55*a, front
# axle, L-360 mm and L. 'a' denotes half the wheelbase.
# spine: centreline altitude. shoulder: altitude of upper outer crown.
# inset: plan-view setback per side from chassis half-width.
# flank: setback at 0, 20, 45, 70, 86 and 100% of sill-to-shoulder
# height, measured through the uncut panel. The last value must be 0.
# turn: shoulder radius (mm). start/end: fractions of half width that
# delimit the transition between the centre panel and wing.
# aft: rear corner sweep (mm). roof: drop in mm at back/front headers,
# transverse crown drop, additional lateral fullness of the roof (mm).
Section=namedtuple('Section','spine shoulder inset flank turn start end aft roof')

# Setback of the front and rear assemblies in mm after allowing for lips,
# exhaust tips, registration plate and fixed aero panels. A single mapping
# per car keeps the visible meshes, sockets and collision samples in phase.
SETBACK={
    'Challenger':(58,47), 'M4':(71,35), 'GT3':(34,45), 'RS5':(72,32),
    'Stingray':(43,62), 'Huayra':(55,100), 'F8':(28,62), 'M750':(36,80),
    'Chiron':(71,37), 'Revuelto':(71,88), 'Charger':(57,40), 'M5':(62,35),
    'Panamera':(51,34), 'RS6':(73,37), 'ZR1':(49,30), 'Utopia':(43,70),
    'F812':(74,17), 'Senna':(43,71), 'Divo':(59,58), 'STO':(76,101)}


def fit_ends(c):
    """Keep wheel openings fixed; translate the tips rigidly past the bumper."""
    from coach import smooth
    m=c.m
    front,rear=SETBACK[c.name]
    axis=c.a+c.arch
    span=c.L-axis
    def adjust(x):
        shift=(front if x>0 else rear)*.001*smooth((abs(x)-axis)/span)
        return x-copysign(shift,x)
    for p in m.vertices:
        # Lift the 750S venturi exit aft of the rear wheel. The lower
        # strakes rise with the floor and resolve into the cutaway bumper.
        if c.name=='M750' and p.x < -axis and p.z < .445:
            run=smooth((-p.x-axis)/span)
            p.z+=.155*run*smooth((.445-p.z)/.345)
        if abs(p.x)>axis:
            p.x=adjust(p.x)
    for name,p in m.sockets.items():
        if name.startswith(('Head','Tail','Plate','Exhaust')):
            p[0]=round(100*adjust(.01*p[0]),4)


class Spline:
    """Natural cubic spline with a shared second derivative at each station."""
    def __init__(self,x,y):
        self.x=x
        h=[b-a for a,b in zip(x,x[1:])]
        assert len(x)==len(y) and min(h)>0
        slopes=[(b-a)/width for a,b,width in zip(y,y[1:],h)]
        # Solve the tridiagonal system for the internal knots.
        upper=[0.]
        rhs=[0.]
        for i in range(1,len(h)):
            pivot=2*(h[i-1]+h[i])-h[i-1]*upper[-1]
            upper.append(h[i]/pivot)
            rhs.append((6*(slopes[i]-slopes[i-1])-h[i-1]*rhs[-1])/pivot)
        second=[0.]*len(x)
        for i in range(len(h)-1,0,-1):
            second[i]=rhs[i]-upper[i]*second[i+1]
        self.poly=[(y[i],slopes[i]-d*(2*second[i]+second[i+1])/6,
                    second[i]/2,(second[i+1]-second[i])/(6*d)) for i,d in enumerate(h)]

    def __call__(self,x):
        i=max(0,min(len(self.poly)-1,bisect_right(self.x,x)-1))
        q=x-self.x[i]
        a,b,c,d=self.poly[i]
        return (a+q*(b+q*(c+q*d)))*.001


def coachwork(c):
    """Weld only the painted skin, before glass, shut lines or wheel wells.

    The same control cage defines both sides of the centre seam, the
    bumper corners and the tangent at the shoulder. Evaluate Catmull-Clark
    on the near model before Kit generates projection UVs and livery data.
    """
    import bpy
    from kit import X,Z
    from coach import mix,cut,smooth
    m=c.m
    index={}
    vertices=[]
    faces=[]
    def vertex(p):
        key=tuple(p)
        if key not in index:
            index[key]=len(vertices)
            vertices.append(p)
        return index[key]

    def grid(rows,reverse,opening=None):
        ids=[[vertex(v) for v in row] for row in rows]
        for i,(left,right) in enumerate(zip(ids,ids[1:])):
            for j,(a,b) in enumerate(zip(left,left[1:])):
                if opening and opening(i,j):
                    continue
                f=(a,b,right[j+1],right[j])
                faces.append(f[::-1] if reverse else f)
    gx=c.ring
    p=c.section
    # Arc-length biased controls at the shoulder roll and near the sill.
    top=[0.,.19,.355,.471,.584,.68,.74,p.end,c.belt,.892,.947,.98,.995,1.]
    side=[0.,.093,.226,.376,.55,.711,.845,.948,1.]
    skirt=[0.,.152,.498,.771]
    if c.name=='F8' and c.middle and hasattr(c,'controls'):
        gx,top,side,skirt=c.controls(gx,top,side,skirt)
    if c.name=='Utopia' and c.middle:
        # Close control loops around the recessed optics and the bumper ducts.
        gx=sorted(set(gx+[c.L-u for u in (.122,.153,.207,.236,.279,.315,.375,.422,.453,.476)
                          if min(abs(c.L-u-x) for x in gx)>.014]))
        top.extend((.27,.42,.526,.62,.78,.82,.85,.918))
        side.extend((.047,.157,.294,.454,.63,.784))
        side.sort()
        skirt=[0.,.09,.19,.3,.42,.54,.66,.79,.9]
    if not c.middle:
        top=[0.,.36,.61,c.belt,.933,.983,1.] if c.lod==2 else [0.,.48,c.belt,.952,1.]
        side=[0.,.30,.638,.902,1.] if c.lod==2 else [0.,.544,1.]
        skirt=[0.,.53] if c.lod==2 else [0.]
    us=sorted({*top,*(-v for v in top)})
    start=c.back if c.open else c.style.tail
    crowns=[[c.top(x,u) for u in us] for x in gx]
    grid(crowns,True,
         lambda i,j: start<(gx[i]+gx[i+1])*.5<c.style.screen and abs(us[j]+us[j+1])<2*c.belt)
    flanks={}
    # The spring line of the arch continues through both doors. Only
    # terminate the lower loops at the four vertical returns. Connecting
    # a sill sample to the arch by a diagonal twists the faces at LOD1+.
    belt=.347
    def column(x,k,cap):
        floor=c.arcs(x)
        high=c.height(x,1)
        z=mix(max(floor,c.r),mix(c.ground,high,belt),smooth(c.wrap(x)))
        t=(z-floor)/(high-floor)
        upper=[c.side(x,mix(t,1.,q),k) for q in side[:-1]]+[cap]
        lower=[c.side(x,t*q,k) for q in skirt] if floor<c.r else []
        return lower,upper
    for k in (-1,1):
        columns=[column(x,k,row[0 if k<0 else -1]) for x,row in zip(gx,crowns)]
        flanks[k]=[low+high for low,high in columns]
        grid([high for low,high in columns],k<0)
        for i,((a,b),(d,e)) in enumerate(zip(columns,columns[1:])):
            if not a and not d:
                continue
            def foot(j,points,top):
                if points:
                    return points+[top]
                x=gx[j]
                # Continue the same section below the start of the opening.
                return [(x,k*(c.width(x)-c.flank((c.r-c.ground)*q/(c.height(x,1)-c.ground))),
                         mix(c.ground,c.r,q)) for q in skirt]+[top]
            grid([foot(i,a,b[0]),foot(i+1,d,e[0])],k<0)
    progress=[q*belt for q in skirt]+[mix(belt,1,q) for q in side[:-1]]
    for k in (-1,1):
        end=0 if k<0 else -1
        caps=crowns[end]
        # Use identical corner vertices, independent of the precision
        # of the inverse projection on steep bumper radii.
        face=[flanks[-1][end]]
        for cap in caps[1:-1]:
            face.append([c.face(k,cap.y,mix(c.ground,cap.z,t)) for t in progress]+[cap])
        face.append(flanks[1][end])
        grid(face,k>0)
        if c.middle:
            lip=[row[0] for row in face]
            m.sheet([[v,v-X*(k*.208)] for v in lip],cut,-Z)
    # Remove the unused interior of the cabin cutout before subdivision.
    used=sorted({i for face in faces for i in face})
    remap={old:new for new,old in enumerate(used)}
    vertices=[vertices[i] for i in used]
    faces=[tuple(remap[i] for i in f) for f in faces]
    if c.near:
        mesh=bpy.data.meshes.new('Coach controls')
        mesh.from_pydata(vertices,[],faces)
        mesh.update()
        ob=bpy.data.objects.new('Coach controls',mesh)
        bpy.context.scene.collection.objects.link(ob)
        try:
            mod=ob.modifiers.new('Panel continuity','SUBSURF')
            mod.subdivision_type='CATMULL_CLARK'
            mod.levels=mod.render_levels=1
            mod.boundary_smooth='PRESERVE_CORNERS'
            model=ob.evaluated_get(bpy.context.evaluated_depsgraph_get()).data
            vertices=[v.co.copy() for v in model.vertices]
            faces=[tuple(face.vertices) for face in model.polygons]
        finally:
            bpy.data.objects.remove(ob,do_unlink=True)
            bpy.data.meshes.remove(mesh)
    pts=m.points(vertices)
    for f in faces:
        assert len(f)==4
        m.face([pts[i] for i in f],c.paint,smooth=True)
