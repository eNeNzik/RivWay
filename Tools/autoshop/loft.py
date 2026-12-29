"""Coachbuilding sections in millimetres, from the tail to the nose."""
from collections import namedtuple
from bisect import bisect_right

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
    from kit import X,Y,Z
    from coach import mix,cut
    m=c.m
    index={}
    vertices=[]
    faces=[]
    def vertex(p):
        key=tuple(round(a,6) for a in p)
        if key not in index:
            index[key]=len(vertices)
            vertices.append(p)
        return index[key]

    def grid(rows,up,opening=None):
        ids=[[vertex(v) for v in row] for row in rows]
        for i,(left,right) in enumerate(zip(ids,ids[1:])):
            for j,(a,b) in enumerate(zip(left,left[1:])):
                if opening and opening(i,j):
                    continue
                f=(a,b,right[j+1],right[j])
                normal=(vertices[b]-vertices[a]).cross(vertices[f[3]]-vertices[a])
                faces.append(f if normal.dot(up)>0 else f[::-1])
    gx=c.ring
    p=c.section
    # Arc-length biased controls at the shoulder roll and near the sill.
    top=[0.,.19,.355,.471,.584,.68,.74,p.end,c.belt,.892,.947,.98,.995,1.]
    side=[0.,.041,.126,.225,.37,.53,.69,.812,.9,.962,1.]
    if not c.middle:
        top=[0.,.36,.61,c.belt,.933,.983,1.] if c.lod==2 else [0.,.48,c.belt,.952,1.]
        side=[0.,.21,.485,.754,.916,1.] if c.lod==2 else [0.,.342,.764,1.]
    us=sorted({*top,*(-v for v in top)})
    start=c.back if c.open else c.style.tail
    grid([[c.top(x,u) for u in us] for x in gx],Z,
         lambda i,j: start<(gx[i]+gx[i+1])*.5<c.style.screen and abs(us[j]+us[j+1])<2*c.belt)
    for k in (-1,1):
        grid([[c.side(x,t,k) for t in side] for x in gx],k*Y)
        caps=[c.top(k*c.L,u) for u in us]
        grid([[c.face(k,cap.y,mix(c.ground,cap.z,t)) for t in side] for cap in caps],k*X)
        if c.middle:
            lip=[c.face(k,cap.y,c.ground) for cap in caps]
            m.sheet([[v,v-X*(k*.208)] for v in lip],cut,-Z)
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
