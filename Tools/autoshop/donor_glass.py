"""Section the original triangles at the glass and gasket boundaries.

Stations are measured on the source side projections. The two screen
panes taper towards the roof. The B pillar separates the side lights on
four-door bodies. All calculations and gasket widths are in metres.
"""
import numpy as np
from mathutils.bvhtree import BVHTree
from kit import Kit,V
from coach import Coach,glass,piano
from cabin import interior

from donor_stations import STATIONS


def layout(c,hubs):
    a,b,d,e,belt,post=STATIONS[c.name]
    def station(px):
        return float(np.interp(1-(px-14)/312,(0,*hubs,1),(-c.L,-c.a,c.a,c.L)))
    return station(a),station(b),station(d),station(e),belt*c.frame.roof,station(post) if post else None


# Glasshouse half-width at 80% of the measured height. The mid-engine
# cars have much narrower canopies than the shoulder of their rear wings.
WIDTH=dict(zip(STATIONS,(74,78,63,80,73,70,75,72,74,71,70,79,77,79,74,
                         65,74,57,64,55,79,75,77,76,83,78,78,81,79,80),strict=True))


def refine(c,pts,tris,atlas,hubs):
    # Refine only the belt and glazing. Share each midpoint with its
    # neighbour and interpolate UVs independently on both sides of seams.
    dist=windows(c,pts,hubs)
    corners=dist[tris]
    selected=(corners.max(1)>-.09)&(corners.min(1)<.08)
    coarse=tris[selected]
    extra={}
    for v,w in zip(coarse.ravel(),np.roll(coarse,1,axis=1).ravel()):
        if np.linalg.norm(pts[v]-pts[w])>.041:
            extra.setdefault((min(v,w),max(v,w)),len(pts)+len(extra))
    points=np.vstack((pts,pts[list(extra)].mean(1)))
    out,uvs=[],[]
    for face,uv in zip(tris,atlas):
        mid=[extra.get((min(v,w),max(v,w))) for v,w in zip(face,face[[1,2,0]])]
        if not any(mid):
            out.append(face)
            uvs.append(uv)
            continue
        # Rotate a two-split triangle so its unsplit edge closes the polygon.
        i=next(i for i in range(3) if mid[i] and (not mid[i-1] or all(mid)))
        j,k=(i+1)%3,(i+2)%3
        indices=[*face,*mid]
        coords=[*uv,*((uv+uv[[1,2,0]])*.5)]
        parts=[(i,i+3,k),(i+3,j,k)]
        if mid[j]:
            parts=[(i+3,j,j+3),(i,i+3,k),(i+3,j+3,k)]
        if mid[k]:
            parts=[(i,i+3,k+3),(i+3,j,j+3),(k+3,j+3,k),(i+3,j+3,k+3)]
        for part in parts:
            out.append([indices[t] for t in part])
            uvs.append([coords[t] for t in part])
    return points,np.array(out),np.array(uvs)


def windows(c,pts,hubs):
    a,b,d,e,base,post=layout(c,hubs)
    roof=c.frame.roof
    x,y,z=pts.T
    y=np.abs(y)/c.W
    # Raise the sill gently towards the boot. Leave room for the rails.
    gap=roof-base
    belt=base+np.clip((b-x)/(b-e),0,1)*gap*(.053 if post else .18)
    t=np.clip((z-belt)/(roof-belt),0,1)
    edge=WIDTH[c.name]*.01+.029-.168*t
    side=np.minimum.reduce([z-belt,roof-.086-z,
        a-.123-(a-b-.065)*t-x,x-e-.155+(e-d+.048)*t,
        (y-edge)*c.W,(.935-y)*c.W])
    if post is not None:
        side=np.minimum(side,np.abs(x-post+.046*t)-.049)
    def screen(front):
        run=x if front else -x
        upper=b if front else -d
        foot=a if front else -e
        # Compound curvature at the bottom corners and the roof rail.
        w=y/(edge-.064)
        if not front:
            if c.name=='Maverick':
                return np.minimum.reduce([run-upper-.18,.62*c.W-y*c.W,
                                          z-.737*roof,.941*roof-z,foot+.55-run])
            foot+=.225
            upper+=.11
        return np.minimum.reduce([run-upper-.023+.024*w*w,
            foot-run-.014-.114*w*w, (edge-.064-y)*c.W,
            z-base+.041])
    return np.maximum.reduce([side,screen(True),screen(False)])


def boundary(mesh,indices,atlas,dist,opaque):
    # Shared vertices with per-loop donor UVs. Both halves of a crossing
    # edge use the very same index, including edges across a UV seam.
    cache={}
    def split(poly,level):
        a=poly[-1]
        inside,outside=[],[]
        for b in poly:
            if (a[2]>level)!=(b[2]>level):
                f=(level-a[2])/(b[2]-a[2])
                key=(min(a[0],b[0]),max(a[0],b[0]),level)
                if key not in cache:
                    cache[key]=len(mesh.vertices)
                    mesh.vertices.append(mesh.vertices[a[0]].lerp(mesh.vertices[b[0]],float(f)))
                hit=(cache[key],a[1]+f*(b[1]-a[1]),level)
                inside.append(hit)
                outside.append(hit)
            (inside if b[2]>level else outside).append(b)
            a=b
        return inside,outside

    def insert(poly,mat):
        for j in range(1,len(poly)-1):
            tri=(poly[0],poly[j],poly[j+1])
            mesh.face(tuple(row[0] for row in tri),mat,smooth=True,
                      uv=[row[1] for row in tri] if mat==opaque else None)

    # Keep the Donor slot first for reliable reimport and attachment rays.
    simple=dist[indices].max(axis=1)<-.019
    for face,tex in zip(indices[simple],atlas[simple]):
        mesh.face(tuple(map(int,face)),opaque,smooth=True,uv=tex)
    for face,tex in zip(indices[~simple],atlas[~simple]):
        poly=[(int(k),uv,dist[k]) for k,uv in zip(face,tex)]
        inside,outer=split(poly,-.019)
        insert(outer,opaque)
        if inside:
            pane,seal=split(inside,.003)
            insert(seal,piano)
            insert(pane,glass)


def cabin(m,c,points,triangles):
    # Secondary body seen only from outside. The player's full, animated
    # instruments stay in the separate near cockpit with the same column.
    trim=Kit(1)
    interior(Coach(trim,c.name))
    hull=BVHTree.FromPolygons(points.tolist(),triangles.tolist(),all_triangles=True)
    start=V((0,0,.46*c.frame.roof))
    offset=len(m.vertices)
    for point in trim.vertices:
        ray=point-start
        hit,_,_,span=hull.ray_cast(start,ray.normalized(),ray.length+.036)
        if hit is not None:
            point=start+ray.normalized()*max(.01,span-.036)
        # Interior door cards have to return inside the moving wheel.
        if abs(abs(point.x)-c.a)<c.arch+.015 and point.z<c.r+c.arch+.022:
            point.y=max(-c.inboard,min(c.inboard,point.y))
        m.vertices.append(point)
    for ids,(mat,smooth,uv,weights) in zip(trim.faces,trim.data):
        assert mat.slot=='Coach',mat
        m.face(tuple(i+offset for i in ids),mat,smooth=smooth,uv=uv,weights=weights)
