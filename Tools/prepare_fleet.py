"""Export four RivWay LODs per body. Use Blender with --disable-autoexec.
The --cached option reuses the reduced artist exteriors for detail iterations.
"""
from pathlib import Path
import sys
import math

import bpy
import bmesh
import numpy as np
from mathutils.bvhtree import BVHTree

sys.path.insert(0,str(Path(__file__).resolve().parent))
import fleet
from kit import Kit, V, X, Y, Z, init, fracture_frames
from coach import Coach, FRAMES, finish, rubber, lamp, ice, carbon, steel, metal, cut, trim, tyre_half, seq, piano, mirror, ruby
import cabin_upgrade
from source_mesh import prepare, geometry, RECIPES, FINISHES


class BodyKit(Kit):
    def build(self,name):
        ob=super().build(name)
        if getattr(self,'explicit_basis',False):
            me=ob.data
            bm=bmesh.new()
            bm.from_mesh(me)
            bmesh.ops.triangulate(bm,faces=[f for f in bm.faces if len(f.verts)>3])
            bm.to_mesh(me)
            bm.free()
            me.update()
            self.tangent_angle=math.radians(49)
            fracture_frames(me,self.tangent_angle)
        elif getattr(self,'source_shell',False):
            me=ob.data
            smooth=np.empty(len(me.polygons),bool)
            me.polygons.foreach_get('use_smooth',smooth)
            me.set_sharp_from_angle(angle=math.radians(49))
            me.polygons.foreach_set('use_smooth',smooth)
            me.update()
        return ob


# Rear number plate heights, centre/outer exhausts, and lamp fallback
# coordinates measured in the fitted body frame. Metres, +X forward.
PINS={
    'Leaf':(.46,.503,.241,.653,.759,.694,.955),
    'Octavia':(.648,.632,.243,.625,.713,.706,.834),
    'GT3':(.502,.12,.241,.701,.68,.644,.752),
    'Challenger':(.458,.601,.262,.637,.744,.546,.851),
    'M4':(.572,.499,.264,.703,.68,.682,.892),
    'RS5':(.668,.639,.29,.674,.711,.693,.887),
    'Stingray':(.52,.699,.23,.744,.59,.729,.775),
    'Huayra':(.418,.092,.726,.762,.603,.703,.749),
    'M750':(.414,.305,.751,.706,.57,.727,.702),
    'Chiron':(.436,.146,.29,.71,.605,.661,.661),
    'M5':(.813,.559,.281,.665,.711,.631,.892),
    'RS6':(.821,.707,.322,.668,.731,.679,.902),
    'ZR1':(.554,.117,.242,.716,.623,.635,.739),
    'F812':(.545,.636,.258,.715,.738,.607,.806),
    'Charger':(.54,.695,.277,.732,.69,.635,.918),
    'Senna':(.354,.084,.707,.73,.554,.683,.632),
}

def wing(c,tree):
    m=c.m
    gt=c.name=='GT3'
    x,h,span,chord=(-1.927,1.192,.899,.249) if gt else (-1.96,1.125,.927,.318)
    rows=[]
    for t in seq(c.steps(24,14,8,4),-1,1):
        center=V((x-.062*t*t,span*t,h+.031*t*t))
        section=[]
        for u in seq(c.steps(22,12,8,6),0,2*math.pi)[:-1]:
            section.append(center+V((.5*chord*math.cos(u),0,.017*math.sin(u)-.027*math.cos(u)+.013*math.cos(u)**2)))
        rows.append(section)
    m.sheet(rows,carbon,ring=True,cap=True)
    for side in (-1,1):
        m.box((x-.069,span*side,h+.033),(chord+.044,.014,.125),carbon,.005,pitch=.13)
        y=side*(.398 if gt else .495)
        mount=x+.151
        base=tree.ray_cast((mount,y,1.55),(0,0,-1))[0]
        if base is None: base=V((mount,y,c.style.deck))
        if gt:
            hook=V((x+.168,y,h+.073))
            m.beam(base-Z*.021,hook,.035,.068,carbon,.006)
            m.beam(hook,(x+.018,y,h+.05),.034,.045,carbon,.005)
            m.beam((x+.018,y,h+.05),(x+.014,y,h),.041,.037,steel,.005)
        else:
            m.beam(base-Z*.024,(x,y,h),.037,.087,carbon,.006)
        if c.middle:
            m.box(base,(.147,.064,.04),rubber,.009)
            for offset in [-.049,.049]:
                m.cylinder(base+V((offset,0,.021)),.006,.004,metal,8)

def leaf_trim(c,tree):
    m=c.m
    for side in (-1,1):
        def skin(x,z,depth=.002):
            hit=tree.ray_cast((x,side*1.4,z),(0,-side,0))[0]
            if hit is None or abs(hit.y)<.51:
                return None
            return hit+Y*(depth*side)
        base=skin(.665,.98)
        if base is not None:
            pod=V((.597,side*(c.W+.056),1.053))
            m.beam(base-Y*(side*.025),pod,.064,.036,piano,.009)
            m.ellipse(pod,(.094,.131,.058),c.paint,16,8)
            m.ellipse(pod-X*.039,(.082,.129,.048),piano,16,8)
            m.ellipse(pod-X*.111,(.015,.103,.039),mirror,16,8)
        if not c.middle: continue
        pillar=[]
        for u in seq(16):
            x=-.214-.085*u
            row=[skin(x+offset,.962+.49*u,.007) for offset in (-.06,.058)]
            if all(v is not None for v in row): pillar.append(row)
        if len(pillar)>1:
            m.sheet(pillar,piano,Y*side)
        for x1,x2,z1,z2 in [(.884,.887,.238,.947),(-.151,-.214,.238,.968),
                            (-1.02,-1.165,.613,1.017)]:
            seam=[skin(x1+(x2-x1)*u,z1+(z2-z1)*u) for u in seq(18)]
            m.tube([v for v in seam if v is not None],.0035,rubber,5)
        for x,z in ((-.013,.887),(-.961,.935)):
            p=skin(x,z)
            if p is not None:
                m.ellipse(p,(.118,.009,.032),rubber,16,6)
                m.ellipse(p+Y*(side*.01),(.107,.024,.019),metal,16,6)
        for lower,upper in ((.893,1.064),(.963,1.137)):
            edge=[skin(-1.704-.417*u,upper-u*(upper-lower),.003) for u in seq(17)]
            edge=[v for v in edge if v is not None]
            if len(edge)>2: m.tube(edge,.009,ruby,7)

def fittings(c,p,t,a):
    m=c.m
    key=c.name
    height,pipe,z,head,front,tail,rear=PINS[key]
    tree=BVHTree.FromPolygons(p.tolist(),t.tolist(),all_triangles=True)
    if key=='Leaf':
        leaf_trim(c,tree)
    def surface(sign,y,h):
        point=tree.ray_cast((sign*(c.L+.2),y,h),(-sign,0,0))[0]
        return point.x if point and abs(point.x)>c.a else sign*(c.L-.102)
    plate=min(surface(-1,y,height+dz) for y in (-.23,0,.23) for dz in (-.046,.046))-.009
    m.socket('Plate',(plate-.014,0,height))
    m.box((plate,0,height),(.022,.51,.115),finish(0xe8e9e6,.33),.004)
    m.box((plate+.037,0,height),(.066,.535,.132),rubber,.006)
    if c.near:
        for y in (-.222,.222):
            m.cylinder((plate-.012,y,height),.006,.005,steel,10,X)
    for side,tag in [(-1,'L'),(1,'R')]:
        m.socket('Exhaust'+tag,(-c.L+.049,side*pipe,z))
        for prefix,sign,y,h,mat,index in [('Head',1,head,front,ice,4),('Tail',-1,tail,rear,lamp,3)]:
            x=surface(sign,side*y,h)
            m.socket(prefix+tag,(x+sign*.013,side*y,h))
            if key=='Charger' and prefix=='Head':
                path=[]
                for u,v in [(-.164,.04),(-.139,-.026),(-.103,-.049),
                            (.106,-.049),(.151,-.028),(.169,.031)]:
                    pos=side*(y+u)
                    path.append((surface(sign,pos,h+v)+.009,pos,h+v))
                m.tube(path,.009,ice,8)
                continue
            if key=='Octavia' and prefix=='Tail':
                for offset in (-.061,.031):
                    path=[]
                    for u in seq(14,-.149,.089):
                        pos=side*(y+u)
                        level=h+offset+.03*u
                        path.append((surface(sign,pos,level)-.006,pos,level))
                    m.tube(path,.009,lamp,7)
            if index not in a:
                path=[]
                for u in seq(c.steps(16,9,5,3),-1,1):
                    lateral=side*(y+.115*u)
                    level=h+(.035 if sign>0 else .012)*u
                    path.append((surface(sign,lateral,level)+sign*.006,lateral,level))
                m.tube(path,.011,mat,c.steps(9,6,5,4))
    if key in ('GT3','ZR1'):
        wing(c,tree)
    # Close the wheel tubs on the inner side. Calipers and steering pivots
    # belong to the running gear and are kept out of this static mesh.
    for side in (-1,1):
        for axle in (-c.a,c.a):
            inset=c.frame.track-tyre_half(c.frame)-(.17 if axle>0 else .079)
            radius=c.r+.035
            m.cylinder((axle,side*inset,c.r+.035),radius,.02,cut,c.steps(42,24,14,9),Y)
            rows=[]
            for theta in seq(c.steps(36,22,11,7),-.15,math.pi+.15):
                rows.append([(axle+radius*math.cos(theta),side*d,c.r+radius*math.sin(theta))
                             for d in (inset,c.frame.track-.012)])
            m.sheet(rows,rubber,lambda i,j: V((axle,0,c.r))-V(rows[i][j]))
    m.box((0,0,c.ground+.028),(c.a*1.88,c.inboard*1.99,.043),cut,.012)

def assemble(m,key):
    if key not in RECIPES:
        fleet.body(m,key,enhanced=True)
        return
    m.source_shell=True
    c=Coach(m,key)
    p,t,a=geometry(key,m.lod)
    palette=[(mat,True,None,None) for mat in FINISHES]
    palette[0]=(c.paint,True,None,None)
    palette[1]=(FINISHES[1]._replace(ao=.928),True,None,None)
    m.vertices.extend(map(V,p.tolist()))
    m.faces.extend(map(tuple,t.tolist()))
    m.data.extend(map(palette.__getitem__,a.tolist()))
    # The interactive cockpit retains RivWay gauges, driver coordinates and
    # controller bindings. Keep trim below the imported window aperture.
    first=len(m.vertices)
    if c.middle:
        panes=BVHTree.FromPolygons(p.tolist(),t[a==1].tolist(),all_triangles=True)
        for depth in (.113,.143,.176,.211,.238):
            point=panes.ray_cast((0,0,c.frame.roof-depth),(1,0,0))[0]
            if point is not None and point.x>.03:
                c.mirror_mount=point-X*.02
                break
        if not hasattr(c,'mirror_mount'):
            c.mirror_mount=c.screen_at(0,.86)-X*.12-Z*.106
    fleet.interior(c)
    cabin_upgrade.enhance(c)
    for v in m.vertices[first:]:
        if abs(v.y)>.59:
            v.y=math.copysign(.59+(abs(v.y)-.59)*.59,v.y)
    fittings(c,p,t,a)
    assert {entry[0].slot for entry in m.data}=={'Paint','Coach','Glazing','Lamp','Ice'},key

def export(key,cached):
    if key in RECIPES and not cached:
        prepare(key)
    init()
    for lod in range(4):
        m=BodyKit(lod)
        m.explicit_basis=key in {'GT3','M5','RS6','ZR1','ZAZ','Leaf','Octavia',
                                  'RS5','Charger','Senna','M750','Huayra'}
        assemble(m,key)
        obj=m.export('Vehicles',key+'AM')
        data=obj.data
        bpy.data.objects.remove(obj,do_unlink=True)
        bpy.data.meshes.remove(data)
    print('VEHICLE EXPORT PASS',key,flush=True)

if __name__=='__main__':
    args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    picks=[a for a in args if a!='--cached'] or [k for k in FRAMES if k!='Revuelto']
    assert set(picks)<=set(FRAMES)-{'Revuelto'}
    for name in picks:
        export(name,'--cached' in args)
