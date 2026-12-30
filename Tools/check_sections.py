"""Inspect the production body panels, separate from trim and glazing.

Run with background Blender. With no keys after -- all playable cars are
checked. The cabin, wheel housings and underside have intentional openings.
"""
from pathlib import Path
import sys
import bmesh

sys.path.insert(0,str(Path(__file__).resolve().parent))
from fleet import Coach,FRAMES,DESIGNS
from coach import seq,mix
from kit import Kit,init
from loft import coachwork
from resurface import wrap


def check(name,level):
    m=Kit(level)
    c=Coach(m,name)
    p=c.section
    assert p and p.flank[-1]==0 and 0<p.start<p.end<1
    # Sample the underlying skin independently from the control polygon.
    samples=seq(330,-c.L,c.L)
    room=min(c.height(x,1)-c.arcs(x) for x in samples)
    assert room>.003,(name,'wing pinches arch',room)
    for k in (-1,1):
        # Measure the plan tangent across the join at three heights, on
        # the continuous skin rather than the coarse LOD chords.
        for q in (.22,.55,.87):
            x=k*c.L
            u=.9998
            before=c.side(x-k*.0002,q)
            edge=c.side(x,q)
            after=c.face(k,u*c.width(x),mix(c.ground,c.height(x,u),q))
            angle=(edge-before).xy.angle((after-edge).xy)
            assert angle<.009,(name,k,q,'bumper tangent',angle)
        for u in seq(16):
            a=c.side(c.L*k,u)
            assert (a-c.face(k,c.width(k*c.L),a.z)).length<.0002,(name,'corner gap',u)
            xs=[k*c.side(k*x,u).x for x in seq(51,c.a+c.arch+.001,c.L)]
            assert all(a<b for a,b in zip(xs,xs[1:])),(name,'folded side return',k,u)
    # Equal world heights on the two sides of an arch leg must have
    # matching tangents, even though their vertical parameters differ.
    for wheel in (-c.a,c.a):
        for x in (wheel-c.arch,wheel+c.arch):
            for t in (.15,.36,.55,.86):
                z=c.r+.01+t*(c.height(x,1)-c.r-.01)
                def at(v):
                    h=c.arcs(v)
                    return c.side(v,(z-h)/(c.height(v,1)-h))
                a,b,d=map(at,(x-.0008,x,x+.0008))
                assert (a+d-2*b).length<.0001,(name,level,'arch tangent',x,z)
    coachwork(c)
    wrap(c)
    mesh=bmesh.new()
    vs=[mesh.verts.new(v) for v in m.vertices]
    for f,(mat,*_) in zip(m.faces,m.data):
        if mat.slot=='Paint':
            assert len(f)==4
            mesh.faces.new([vs[i] for i in f])
    mesh.normal_update()
    assert mesh.faces
    for edge in mesh.edges:
        assert edge.is_boundary or edge.is_contiguous,(name,level,'winding',edge.verts[0].co)
    # One perimeter below the rocker panels plus one cabin opening. Each
    # rim vertex must have exactly two open edges. No cracks across joins.
    border={v for e in mesh.edges if e.is_boundary for v in e.verts}
    loops=0
    while border:
        loops+=1
        todo=[border.pop()]
        while todo:
            v=todo.pop()
            other=[e.other_vert(v) for e in v.link_edges if e.is_boundary]
            assert len(other)==2,(name,'boundary branch',v.co)
            for w in other:
                if w in border:
                    border.remove(w)
                    todo.append(w)
    assert loops==2,(name,'open contours',loops)
    # Folded quadrilaterals can look smooth until the FBX is triangulated.
    for f in mesh.faces:
        a,b,d,e=[v.co for v in f.verts]
        n1=(b-a).cross(d-a)
        n2=(d-a).cross(e-a)
        assert n1.dot(n2)>0,(name,level,'twisted quad',a,b,d,e)
    print('SECTION',name,level,len(mesh.faces),'quads',round(room*1000,1),'mm above arch',flush=True)
    mesh.free()


if __name__=='__main__':
    init()
    args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    roster=list(FRAMES)[:20]
    assert set(DESIGNS)==set(roster)
    assert len(set(DESIGNS[n].PROFILES[n] for n in roster))==20
    errors=[]
    for name in args or roster:
        for level in range(4):
            try:
                check(name,level)
            except AssertionError as e:
                errors.append((name,level,str(e)))
                print('FAIL',errors[-1],flush=True)
                break
    assert not errors,len(errors)
    print('RIVWAY SECTION PASS')
