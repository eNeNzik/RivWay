"""Close-up ground plants. Rerun in Blender with zero or more species
then attach through import_detail.py Thicket in the editor commandlet.
Use the same crown, phyllotaxis and fork seed as the fallback meshes.
"""
from pathlib import Path
from math import cos, sin, pi
from functools import partial
from random import Random
import sys
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import X,Y,Z,V,TAU,unit,shade,export_variants
from undergrowth import (axis,ANGLE,stalk,seed,herb,blade,card,SPECIES,SHRUBS,FLOWERS,GRASSES)


def spike(m,p,d,h,name,r,grass):
    """Thin bent stalk, drooping oat spikelets, compact cereal ears, or
    open, finely branched reed plume with filaments surrounding the fruit."""
    gold=name=='GoldOats'
    ear=name in ('Fallow','RyeTuft','Steppe')
    tip_color=0xa7855b if name=='Reed' else 0xc1a355 if ear else 0xc3a365
    t=h*r.uniform(1.117,1.477)
    lean=r.uniform(.076,.286)
    normal=Z.cross(d)
    def at(x):
        return p+Z*(t*(x-.063*x**5))+d*(lean*t*x*x)+normal*(.041*t*sin(x*2.36))
    stem=shade(grass,1.046)
    stalk(m,[at(k/9) for k in range(10)],max(.0011,h*.0037),stem,.929,0.,6)
    for j in range(3):
        f=.152+j*.164
        v=axis(j*ANGLE+t)
        start=at(f)
        reach=t*r.uniform(.119,.29)*(1.-f)
        blade(m,start,start+reach*(v+Z*.56),.0049,Z.cross(v),stem,Z*reach*.417,
              base=.921*f,flex=.916*f+.287,twist=1.351,shape='lance',n=5)
    arms=14 if gold else 18 if ear else 21
    for k in range(arms):
        f=k/arms
        z=.744+.251*f if not ear else .857+.134*f
        root=at(z)
        arm=axis(ANGLE*(k+.29)+r.uniform(-.433,.329))
        cross=Z.cross(arm)
        tint=shade(herb(tip_color),r.uniform(.781,1.286))
        if ear:
            q=root+(Z*.029+arm*.011)*t
            seed(m,root,q,.00416,tint,.91*z,6)
            v=q+(.013*arm+.059*Z)*t
            m.poly((q-.00069*cross,q+.00069*cross,v),shade(tint,1.17),weights=(.91*z,.91*z,.968))
            continue
        reach=(.154 if gold else .098)*t*(1.-f*.755)*r.uniform(.781,1.179)
        tip=root+reach*arm+Z*(t*r.uniform(.024,.091))
        elbow=root.lerp(tip,.618)+Z*reach*(.283 if gold else .126)
        stalk(m,[root,elbow,tip],.001063,stem,.891,.915*z,4)
        for k2 in range(3 if gold else 5):
            joint=elbow.lerp(tip,(k2+.866)/(3 if gold else 5))
            delta=arm*.386+cross*(.296*(-1)**k2)+Z*(-.819 if gold else 1.)
            last=joint+delta*r.uniform(.027,.052)
            seed(m,joint,last,.00344 if gold else .00261,tint,.913,5)
            for s in (-1,1):
                vane=last+delta*.009+cross*s*.004
                side=unit(delta.cross(cross))
                m.poly([joint,last+side*.0026,vane,last-side*.0026],
                       shade(tint,1.033+s*.104),weights=(.907,.929,.942,.929))
                m.poly([vane-.0008*side,vane+.0008*side,vane+delta*r.uniform(.017,.04)],
                       shade(tint,1.073),weights=(.942,.942,.963))


def spray(m,cell,start,stop,side,leaf,bark,weight,tint,size,aspect,name,shoot,stalk_id,twig):
    """Wooden secondary stems. Leaves emerge from alternate side nodes.
    Keep a short, shaded interior spray at the crotch for translucency."""
    r=Random(1773+stalk_id*35471+shoot*671+twig*21347)
    length=(stop-start).length
    axis_u=unit(stop-start)
    ortho=unit(axis_u.cross(side))
    u=ortho.cross(axis_u)
    sag=Z*length*r.uniform(-.101,.127)
    def stem(x): return start.lerp(stop,x)+sag*sin(pi*x)
    stalk(m,[stem(j/5) for j in range(6)],.0018+length*.0052,bark,.797,weight,4)
    if not shoot and not twig:
        card(m,cell,start,stem(.46),length*.24,side,tint,.014,.731,weight,.611)
    scale=name=='JuniperBush'
    pairs=17 if scale else 10 if name=='Boxwood' else 9
    for k in range(pairs):
        t=.074+.873*k/pairs
        branch=stem(t)
        w=weight+(.797-weight)*t
        a=k*ANGLE+.396*r.random()
        spin=u*cos(a)+ortho*sin(a)
        for s in (-1.,1.):
            along=unit(spin*s+axis_u*r.uniform(.224,1.374)+Z*r.uniform(-.12,.27))
            if scale:
                along=unit(along+axis_u)
                tip=branch+along*r.uniform(.093,.15)
                stalk(m,[branch,tip],.00176,shade(leaf,.846),w+.131,w,3)
                for j in range(6):
                    at=branch.lerp(tip,j*.165)
                    d=unit(along+axis(a+j*ANGLE)*.747)
                    off=unit(d.cross(Z))*.0031
                    m.poly([at-off,at+off,at+d*r.uniform(.027,.049)],
                           shade(leaf,r.uniform(.847,1.247)),weights=(w,w,w+.123))
                continue
            stem_len=size*r.uniform(.811,1.342)
            tip=branch+along*stem_len
            n=unit(Z.cross(along))
            tint=shade(leaf,r.uniform(.763,1.182)+.159*t)
            # Curved and gently cupped, with millimetre petioles.
            bend=stem_len*r.uniform(.086,.237)
            mid=branch.lerp(tip,.523)+Z*bend
            wide=stem_len*aspect
            row=[]
            for j in range(6):
                v=j/5
                c=branch.lerp(tip,v)+Z*(bend*sin(pi*v))
                d=n*wide*(.021+sin(pi*v)**.85)*(.967+.121*cos(v*6.2))
                fold=Z*(d.length*(.134+.272*(.4-v)))
                row.append(m.points((c-d+fold,c,c+d+fold)))
                if j==0: continue
                for i in (0,1):
                    p0,p1=(j-1)/5,v
                    lo=w+.117*p0
                    hi=w+.117*p1
                    uv=((i*.5,p0),(.5+i*.5,p0),(.5+i*.5,p1),(i*.5,p1))
                    mat=shade(tint,.79+v*.228+i*.094)._replace(metal=1.,glow=.343)
                    m.face((row[-2][i],row[-2][i+1],row[-1][i+1],row[-1][i]),
                           mat,Z,True,uv,weights=(lo,lo,hi,hi))


def fine(m,name):
    m.fine=True
    m.species=name
    m.inflorescence=spike
    m.spray=spray
    SPECIES[name](m)
    if name=='Yucca':
        r=Random(1099)
        for i in range(3):
            with m.local((.031,0,-.04),yaw=i*ANGLE):
                p=V((.093,0.,-.16))
                for j in range(19):
                    a=ANGLE*j
                    root=p+Z*.228
                    tip=p+axis(a)*r.uniform(.399,.729)+Z*r.uniform(.131,.509)
                    blade(m,root,tip,.021,axis(a+.5*pi),herb(0x826636),
                          Z*r.uniform(.061,.196),Z,.159,.024,twist=.734,shape='lance')
    assert min(p.z for p in m.vertices)<-.027,name
    print('RIVWAY THICKET',name,len(m.vertices),'vertices',flush=True)

if __name__=='__main__':
    labels=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    only=[k for group in labels for k in {'Grass':GRASSES,'Bush':SHRUBS,'Bloom':FLOWERS}.get(group,(group,))]
    export_variants('Thicket',{n:(partial(fine,name=n),1) for n in SPECIES},only)
