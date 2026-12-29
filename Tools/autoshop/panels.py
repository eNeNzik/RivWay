"""Inlaid seals, grilles and lenses that follow the coachwork.
End faces use normalized half-width and height above ground. Top surfaces
use distance from the bumper and normalized half-width. Side panels use
distance from the axle midpoint and height along the pressed side skin.
"""
from coach import (X,Y,Z,V,TAU,pi,sin,cos,mix,seq,circle,perimeter,loop,
                   finish,carbon,steel,piano,cut,trim,smoke,chrome,rubber,metal)
from math import ceil

# Negative emission is a material selector. It prevents tiny transmissive
# triangles in every opening of a real honeycomb and filters in the distance.
mesh=finish(0x39404a,.417,.463,-2.,.52,tile=.563)
vent=finish(0x151b21,.386,.381,-2.,.471,tile=.513)
wire=finish(0x555957,.391,.414,-2.,.626,tile=.427)
aluminium=finish(0xafb1bb,.273,.587)
shroud=finish(0x0f151d,.161,.351)
satin=finish(0x495262,.34,.736)

def oval(x,y,a,b,count,slant=0.):
    return [(x+a*cos(t),y+b*sin(t)+slant*cos(t)) for t in circle(count)]

class Panel:
    def __init__(self,c,mode):
        self.c,self.m=c,c.m
        self.mode=mode
        self.sign=1 if mode in ('nose','hood') else -1
        self.axis={'nose':X,'tail':-X,'hood':Z,'deck':Z,'side':Y}[mode]
        # Coarse body LODs have longer chords beneath the inlays.
        self.lift=(0.,.0026,.0064,.0098)[c.lod]
        self.w=c.width(self.sign*c.L)
        if mode=='side':
            self.scale=V((1.,.65))
        elif mode in ('hood','deck'):
            self.scale=V((1.,c.W))
        else:
            self.scale=V((self.w,1.))

    def __call__(self,u,v,h=0.):
        c=self.c
        h+=self.lift
        if self.mode in ('nose','tail'):
            return c.face(self.sign,self.w*u,v,h)
        if self.mode=='side':
            return c.side(u,v,1,h)
        return c.top(self.sign*(c.L-u),v,h)

    def path(self,pts,closed=False,rounded=0.,cuts=None):
        # Keep the contact seam tight even over the rapidly changing
        # radius of a corner or the concave portion of a side duct.
        n=self.c.steps(4,2,1,1)
        q=[V(p) for p in pts]
        if closed and rounded and self.c.middle:
            q=perimeter(pts,1,rounded)
        if closed:
            q.append(q[0])
        out=[]
        for a,b in zip(q,q[1:]):
            count=cuts or int(ceil((b-a).length*n*3.2))
            for j in range(count):
                out.append(a.lerp(b,j/count))
        if not closed:
            out.append(q[-1])
        return out

    def ring(self,pts,h=.005):
        return [self(p.x,p.y,h) for p in pts]

    def line(self,pts,r,mat,h=.009,closed=False,rounded=0.,cuts=None):
        q=self.path(pts,closed,rounded,cuts)
        if len(q)<2:
            return
        pts3=self.ring(q,h)
        if closed:
            loop(self.m,pts3,r,mat,self.c.steps(7,5,4,3))
        else:
            self.m.tube(pts3,r,mat,self.c.steps(7,5,4,3))

    def patch(self,pts,mat,h=.007,rounded=.0,dome=0.,bands=None,cuts=None,pivot=None,seam=None):
        q=self.path(pts,True,rounded,cuts)
        if not pivot:
            pivot=sum(q,V((0.,0.)))/len(q)
        else:
            pivot=V(pivot)
        if not bands:
            d=max((a-pivot).length for a in q)
            bands=max(1,int(ceil(d*self.c.steps(12,6,3,1))))
        rows=[]
        for t in seq(bands)[:-1]:
            z=h+dome*(t*(2-t))
            rows.append(self.ring([p.lerp(pivot,t) for p in q],z))
        indices=self.m.sheet(rows,mat,self.axis,ring=True)[-1]
        v=self.m.points([self(pivot.x,pivot.y,h+dome)])[0]
        for i,j in enumerate(indices):
            self.m.face((indices[i-1],j,v),mat,self.axis,True)
        if seam:
            loop(self.m,rows[0],*seam,self.c.steps(7,5,4,3))
        return q

    def well(self,pts,rounded=.085,lining=mesh,border=piano,rim=None,gap=.075,h=.009,depth=.016,pivot=None):
        c=self.c
        # A deep V-shaped intake may have its centroid outside the duct.
        q=self.patch(pts,lining,h,rounded,pivot=pivot)
        if not c.middle:
            return
        mid=V(pivot) if pivot else sum(q,V((0.,0.)))/len(q)
        def ring(t,z):
            return self.ring([p.lerp(mid,t) for p in q],z)
        lip=h+depth
        edges=[ring(-.021,.0004),ring(.0,lip-.003),ring(gap*.42,lip),ring(gap,h-.003)]
        self.m.sheet(edges,lambda i,j: border if i!=2 else cut,self.axis,ring=True,smooth=False)
        if c.near and rim:
            loop(self.m,edges[1],.0048,rim,6)

    def slats(self,poly,count,vertical=False,mat=trim,h=.016,r=.007,margin=.096):
        c=self.c
        if not c.middle:
            return
        u,v=(1,0) if vertical else (0,1)
        start,end=min(p[v] for p in poly),max(p[v] for p in poly)
        for t in seq(count+1,start,end)[1:-1]:
            xs=[]
            for a,b in zip(poly,poly[1:]+poly[:1]):
                if min(a[v],b[v])<=t<max(a[v],b[v]):
                    xs.append(mix(a[u],b[u],(t-a[v])/(b[v]-a[v])))
            if len(xs)<2:
                continue
            a=mix(min(xs),max(xs),margin)
            b=mix(max(xs),min(xs),margin)
            if b-a<.019:
                continue
            if vertical:
                a,b=(t,a),(t,b)
            else:
                a,b=(a,t),(b,t)
            self.line([a,b],r,mat,h)
            if c.near and r>.008:
                self.line([a,b],r*.171,steel,h+r-.001)
