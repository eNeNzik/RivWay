"""Generate the original RivWay fleet. Run under Blender in background mode.
All dimensions are cm. +X is forward. Only Saved/Fleet is written.
"""
from math import sin, cos, pi, sqrt, exp
from pathlib import Path
import csv
import bpy
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT/'Saved/Fleet'
OUT.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.context.scene.unit_settings.scale_length = .01
MATS = {}
for name, colour in dict(Paint='ea450e', Glass='172333', Trim='15171c', Metal='9cabbc',
                         Ice='c9edff', Lamp='ff151e', Rim='535965', Tyre='111318').items():
    m = bpy.data.materials.new(name)
    m.diffuse_color = (*[(int(colour[i:i+2],16)/255)**2.2 for i in (0,2,4)],1)
    m.metallic = .68 if name in ('Metal','Rim','Paint') else .12
    m.roughness = .22 if name not in ('Tyre','Trim') else .6
    MATS[name] = m

# length, width, x positions of glasshouse, roof, windscreen, nose height,
# deck height, waist, shoulder, wheel-arch flare and front taper.
FORMS = {
    'Cayman':    (438,180, -172,-71,  22,107,53, 80,85, 7,19),
    'GTS':       (459,180, -174,-97,  23, 96,71, 96,92, 3,10),
    'SLS':       (464,194, -181,-99, -18, 53,65, 84,89, 5,13),
    'R8':        (444,193, -175,-66,  25,126,55, 78,82, 7,13),
    'Spider':    (453,194, -143,-56,  32,135,46, 85,84,10,23),
    'GTO':       (471,196, -178,-95, -15, 74,59, 87,90, 7,18),
    'Aventador': (478,203, -175,-56,  20,146,42, 78,80, 7,20),
    'Hybrid':    (464,194, -151,-62,  23,130,51, 82,82,10,21),
    'P1':        (459,195, -160,-57,  30,128,45, 82,80,14,19),
    'Veneno':    (502,207, -174,-67,  18,153,45, 77,79,13,14),
    'Saloon':    (476,182, -182,-94,  55,131,72, 96,94, 2, 8),
    'Hatch':     (413,178, -196,-163, 40,121,66, 94,91, 3,12),
    'Wagon':     (473,191, -227,-189, 55,127,84,104,99, 3, 8),
}
# Share chassis geometry with the handling and visual-component code.
specs = {}
for line in (ROOT/'Source/RivWay/Garage.h').read_text().splitlines():
    if line.lstrip().startswith('{"'):
        row = next(csv.reader([line.strip().strip(',{}')]))
        if len(row)==16:
            specs[row[2]] = tuple(float(x)*100 for x in row[10:14])
specs.update(Saloon=(276,154,33.5,145), Hatch=(256,152,32,148), Wagon=(282,161,35,166))
assert set(specs)==set(FORMS)
V=Vector
X,Y,Z=V((1,0,0)),V((0,1,0)),V((0,0,1))

def smooth(x):
    a=min(1,max(0,x))
    return a*a*(3-2*a)

def samples(n):
    return [i/n for i in range(n+1)]


class Surface:
    def __init__(self):
        self.verts=[]
        self.faces=[]
        self.paint=[]
        self.soft=[]

    def face(self, ids, mat, outward=None, smooth=True):
        a,b,c=[self.verts[i] for i in ids[:3]]
        normal=(b-a).cross(c-a)
        if normal.length<.000001:
            return
        if outward is not None and normal.dot(V(outward))<0:
            ids=ids[::-1]
        self.faces.append(ids)
        self.paint.append(mat)
        self.soft.append(smooth)

    def sheet(self,rows,mat,outward=None,smooth=True,loop=False):
        previous=None
        for i,row in enumerate(rows):
            ids=list(range(len(self.verts),len(self.verts)+len(row)))
            self.verts.extend(V(v) for v in row)
            if loop: ids.append(ids[0])
            if previous:
                for j in range(len(ids)-1):
                    f=(previous[j],ids[j],ids[j+1],previous[j+1])
                    self.face(f,mat(i-1,j) if callable(mat) else mat,
                              outward(i-1,j) if callable(outward) else outward,smooth)
            previous=ids

    def band(self,points,r,mat,segments=6):
        pts=list(map(V,points))
        rows=[]
        for i,p in enumerate(pts):
            d=(pts[min(i+1,len(pts)-1)]-pts[max(0,i-1)]).normalized()
            u=d.cross(Z if abs(d.z)<.91 else Y).normalized()
            if i and prev.dot(u)<0: u=-u
            prev=u
            v=u.cross(d)
            rows.append([p+r*(u*cos(2*pi*j/segments)+v*sin(2*pi*j/segments)) for j in range(segments)])
        self.sheet(rows,mat,loop=True)

    def block(self,centre,dim,mat,angle=0,bevel=.14):
        # Small chamfers catch light even on the sills and grille blades.
        h,w,z=(n*.5 for n in dim)
        r=min(h*.5,w*.5,z*.5,bevel)
        u=V((cos(angle),sin(angle),0))
        v=V((-sin(angle),cos(angle),0))
        rows=[]
        for j,d in enumerate([-z,-z+r,z-r,z]):
            e=r*.72 if j in (0,3) else 0
            a,b=h-e,w-e
            k=r-e
            xy=[(a,b-k),(a-k,b),(-a+k,b),(-a,b-k),(-a,-b+k),(-a+k,-b),(a-k,-b),(a,-b+k)]
            rows.append([V(centre)+u*x+v*y+Z*d for x,y in xy])
        start=len(self.verts)
        self.sheet([list(reversed(row)) for row in rows],mat,smooth=False,loop=True)
        self.face(tuple(range(start,start+8)),mat,-Z,False)
        self.face(tuple(range(start+24,start+32)),mat,Z,False)

    def disc(self,centre,axis,sections,mat,n=24,squash=1):
        # Revolve a profile. Pairs are distance along axis and radius.
        axis=V(axis).normalized()
        u=axis.cross(Z if abs(axis.z)<.99 else X).normalized()
        v=u.cross(axis)
        rows=[[V(centre)+axis*d+r*(cos(j*2*pi/n)*u+sin(j*2*pi/n)*v*squash)
               for j in range(n)] for d,r in sections]
        self.sheet(rows,mat,loop=True)

    def save(self,name):
        mesh=bpy.data.meshes.new(name)
        mesh.from_pydata(self.verts,[],self.faces)
        mesh.update()
        assert not mesh.validate(verbose=True), name
        slots=list(dict.fromkeys(self.paint))
        for slot in slots: mesh.materials.append(MATS[slot])
        mesh.uv_layers.new(name='UVMap')
        mesh.uv_layers.new(name='Livery')
        uv,livery=mesh.uv_layers
        for i,p in enumerate(mesh.polygons):
            p.material_index=slots.index(self.paint[i])
            p.use_smooth=self.soft[i]
            a=max(range(3),key=lambda axis:abs(p.normal[axis]))
            for j in p.loop_indices:
                pt=self.verts[mesh.loops[j].vertex_index]
                uv.data[j].uv=(.5+pt[(a+1)%3]/600,.5+pt[(a+2)%3]/600)
                livery.data[j].uv=(.5+pt.x/600,.5-pt.y/600)
        obj=bpy.data.objects.new(name,mesh)
        bpy.context.collection.objects.link(obj)
        bpy.context.view_layer.objects.active=obj
        bpy.ops.object.select_all(action='DESELECT')
        obj.select_set(True)
        tris=sum(len(p.vertices)-2 for p in mesh.polygons)
        print('FLEET',name,tris,'tris',slots)
        assert tris<50000
        bpy.ops.export_scene.fbx(filepath=str(OUT/(name+'.fbx')),use_selection=True,
            axis_forward='-Y',axis_up='Z',add_leaf_bones=False,bake_anim=False,
            mesh_smooth_type='FACE',use_custom_props=False,use_triangles=True)
        return obj

def body(name):
    b=Surface()
    length,width,tail,crown,brow,screen,nose,deck,hip,flare,taper=FORMS[name]
    base,track,r,roof=specs[name]
    L=length/2
    W=width/2
    axle=base/2
    civil=name in ('Hatch','Saloon','Wagon')
    angular=name in ('Aventador','Veneno')
    front_engine=name in ('GTS','SLS','GTO') or civil
    track_car=name in ('GTS','SLS','Veneno','P1')
    arch=r+4.1

    def half(x):
        q=x/L
        return W-3*(1-abs(q))**2-taper*max(0,q)**9-10*max(0,-q)**12

    def hood(x,t):
        # Raised crests over the wheel wells with a falling belt between.
        q=x/L
        f=exp(-((abs(x)-axle)/58)**2)
        rear=smooth((-q-.47)/.53)
        cap=hip-(hip-nose)*max(0,q)**3.2+(deck-hip)*rear
        shoulder=exp(-((abs(t)-.79)/.235)**2)
        return cap+f*shoulder*(flare+3)+f*2-7*abs(t)**8-1.9*t*t

    def top(x,t,z=0):
        return V((x,half(x)*t,hood(x,t)+z))

    def bottom(x):
        k=abs(abs(x)-axle)
        if k>arch: return 15 if not civil else 21
        return r+sqrt(max(0,arch**2-k**2))

    def sidepoint(x,side,t):
        # Sill inset, door character line, top lip and wheel cut-outs.
        high=max(hood(x,1),bottom(x)+1.8)
        y=half(x)+1.1*sin(pi*t)-4*(1-t)**4-1.5*exp(-((t-.34)/.17)**2)
        return V((x,y*side,bottom(x)+(high-bottom(x))*t))

    xs=[L*(2*t-1) for t in samples(36 if civil else 66)]
    for s in (-1,1):
        xs.extend([s*axle+(arch+.11)*k for k in (-1,1)])
        xs.extend(s*axle+arch*cos(pi*j/24) for j in range(25))
    xs=sorted(set(round(x,4) for x in xs if abs(x)<=L))
    ts=[-1,-.985,-.94,-.88,-.81,-.73,-.63,-.54,-.36,-.15,0,.15,.36,.54,.63,.73,.81,.88,.94,.985,1]
    def skin(x,t):
        p=top(x,t)
        p.z+=max(0,bottom(x)+1.8-hood(x,1))*smooth((abs(t)-.72)/.28)
        return p
    b.sheet([[skin(x,t) for t in ts] for x in xs],'Paint',Z)
    for side in [-1,1]:
        b.sheet([[sidepoint(x,side,t) for t in (0,.08,.23,.4,.65,.8,.91,1)]
                 for x in xs],'Paint',Y*side)
        b.sheet([[sidepoint(x,side,0),sidepoint(x,side,0)-Y*side*30] for x in xs],
                 'Trim',-Z)
        for s in [-1,1]:
            lip=[sidepoint(x,side,.025)+Y*side*.4 for x in xs if abs(x-s*axle)<arch+.2]
            b.band(lip,.92,'Paint' if not civil else 'Trim')
        b.block((0,side*(W-4),16.5 if not civil else 21),(base-arch*2,8,7),'Trim',0,1)
        b.block((0,side*(W-3),21 if not civil else 26),(base-arch*2-2,7,3),'Paint')
    b.block((0,0,19),(length-22,width-70,7),'Trim',0,1)
    for s in [-1,1]:
        b.sheet([[top(s*L,t),V((s*L,half(s*L)*t,bottom(s*L)))] for t in ts],'Paint',X*s)
        b.block((s*(L-6),0,16 if not civil else 22),(18,2*half(s*L)+3,5),'Trim',0,1.5)

    # A curved glasshouse with separate roof skin, pillars and weather seals.
    def canopy(x,t):
        q=abs(t)
        rear=smooth((x-tail)/(crown-tail))
        front=smooth((screen-x)/(screen-brow))
        k=rear*front
        a=(min(1,max(0,(x-tail)/(crown-tail))))
        c=(min(1,max(0,(screen-x)/(screen-brow))))
        lift=(.52*k+.48*sin(pi*a/2)*sin(pi*c/2))
        z0=hood(x,0)-2
        z1=roof-(1.5 if angular else 3)*((x-(crown+brow)*.5)/90)**2
        top_z=z0+(z1-z0)*lift
        w=half(x)*(.846-(.23 if name in ('P1','Hybrid','Veneno') else .174)*lift)
        return V((x,t*w,top_z-3*q*q-1.9*q**6))
    def shoulder(x,s):
        return top(x,s*.886,-1.0)

    gx=sorted(set(tail+(screen-tail)*t for t in samples(38)) | {brow,crown})
    gy=[2*t-1 for t in samples(14)]
    b.sheet([[canopy(x,t) for t in gy] for x in gx],
            lambda i,j:'Paint' if crown<=gx[i]<brow else 'Glass',Z)
    for end in (crown,brow):
        b.band([canopy(end,t)+Z*.22 for t in gy],.85,'Trim')
    for side in [-1,1]:
        def window(x,f):
            return shoulder(x,side).lerp(canopy(x,side),f)
        b.sheet([[window(x,t) for t in (0,.27,.64,1)] for x in gx],
            lambda i,j:'Paint' if gx[i]<crown-18 or gx[i]>screen-16 else 'Glass',Y*side)
        b.band([canopy(x,side) for x in gx],2.6 if not civil else 3.3,'Paint')
        b.band([shoulder(x,side)+Z*1.4 for x in gx],1.3,'Trim')
        pillar=crown+(brow-crown)*(.59 if civil else .23)
        b.band([window(pillar-8*t,t) for t in samples(6)],2.4,'Trim')
        if name=='R8':
            b.sheet([[window(x,t)+Y*side*.7 for t in (0,1)] for x in (crown-12,crown+13)],'Metal',Y*side)
        # Door reveals, latch, mirrors, air intakes.
        door=min(axle-arch-4,screen-21)
        back=max(-axle+arch+6,door-(110 if not civil else 91))
        seam=[sidepoint(door,side,t)+Y*side*.32 for t in (1,.8,.55,.22,.13)]
        seam.extend([sidepoint(x,side,.135)+Y*side*.32 for x in (door-6,back+12,back+5)])
        seam.extend([sidepoint(back,side,t)+Y*side*.32 for t in (.19,.4,.7,.9,1)])
        b.band(seam,.48,'Trim')
        b.block((back+18,side*(half(back+18)+.68),hip-18),(13,2,2.7),'Metal',0,.8)
        stem=shoulder(door-1,side)
        tip=V((door-13,side*(W+8),hip+7))
        b.band([stem,tip],2.3,'Trim')
        b.block(tip,(14,19,6.7),'Paint',-side*.18,2.5)
        b.block(tip-X*6.2,(1.9,16,4.7),'Metal',-side*.18)
        if name in ('Veneno','Aventador','P1','R8','Hybrid','Spider'):
            # Recessed blades behind the door flow into the rear fender.
            x0=-axle+arch+4
            aperture=[(x0,.86),(x0+12,.87),(x0+(67 if angular else 46),.19),(x0+6,.23)]
            if name=='R8': aperture=[(x0,.93),(x0+30,.85),(x0+36,.15),(x0+5,.15)]
            if name=='P1': aperture=[(x0,.93),(x0+56,.72),(x0+37,.42),(x0,.19)]
            outline=[sidepoint(x,side,t)+Y*side*1.2 for x,t in aperture]
            b.sheet([[outline[0],outline[1]],[outline[3],outline[2]]],'Trim',Y*side)
            b.band(outline+[outline[0]],1.1,'Paint' if name!='R8' else 'Metal')
            if angular:
                b.band([outline[0]+Y*side,outline[2]+Y*side,(door,side*W,18)],1.3,'Trim')
                if name=='Veneno':
                    b.band([(-axle+arch,side*(W+3),16),(axle-arch,side*(W+3),16)],1.05,'Lamp')
                    for j in range(4):
                        b.band([top(axle-25+j*6,side*t,1.1) for t in (.69,.75,.83,.9)],1.4,'Trim')
        elif not front_engine:
            air=sidepoint(-axle+arch+19,side,.53)
            b.block(air,(35,3.5,26 if angular else 21),'Trim',side*.085,1)
            for k in range(3):
                b.block(air+V((0,1.8*side,5*k-5)),(30,1.8,1.1),'Metal',side*.085)
        if name in ('GTO','SLS','GTS'):
            air=sidepoint(axle-arch-17,side,.64)
            b.block(air,(28,3.1,16),'Trim',0,1)
            for j in (-1,1): b.block(air+V((0,1.7*side,3*j)),(27,1.2,1.3),'Metal')
        if not civil:
            for k in (.47,.495):
                b.band([top(screen+(L-screen)*t*.94,side*k,.22) for t in samples(14)],
                       .46,'Trim' if k==.47 else 'Paint')

    # Front fascia. Lamps hug the fender rather than floating in a flat grille.
    a=half(L)
    if name=='GTS':
        for s in (-1,1):
            b.block((L+1,s*13,54),(5,24,19),'Metal',0,2)
            b.block((L+2,s*13,54),(5,21,16),'Trim',0,2)
            for i in range(6): b.block((L+5,s*(4.5+3.3*i),54),(1,1,14),'Metal')
        b.block((L+1,0,30),(3,70,17),'Trim')
    else:
        h=40 if name in ('R8','SLS') else (24 if front_engine else 13)
        b.block((L,0,24+h/2),(5,1.16*a,h),'Trim',0,2)
        for i in range(int(h//6)):
            b.block((L+2.5,0,27+i*6),(2,1.08*a,.95),'Metal')
        if name=='SLS':
            b.block((L+4,0,43),(2,1.13*a,3),'Metal')
            b.disc((L+5,0,43),X,[(0,11),(1,11),(2,9.4),(0,9.4)],'Metal')
    for side in (-1,1):
        b.block((L-.1,side*.79*a,31),(5,a*.32,18),'Trim',side*.08,1)
        for z in (26,31,36): b.block((L+2,side*.79*a,z),(1.5,a*.29,1),'Metal')
        if name=='P1':
            rows=[]
            for t in samples(14):
                centre=.81-.34*(1-t)**2
                width=.04+.16*sin(pi*t)
                x=L-9-51*t
                rows.append([top(x,side*(centre+width*k),2.1) for k in (-1,-.5,0,.5,1)])
            b.sheet(rows,'Glass',Z)
            b.band([row[0]+Z for row in rows],1.47,'Ice')
            b.band([row[-1] for row in rows[6:]],1,'Ice')
            b.disc(rows[8][2],(.65,side*.12,.82),[(-3,7),(4,6),(5,.2)],'Metal',20)
        elif name in ('Cayman','Hybrid'):
            x=L-27
            y=.74
            axis=V((.65,side*.12,.82)).normalized()
            lamp=top(x,side*y,1)
            b.disc(lamp,axis,[(-9,12),(0,14.5),(3,12),(3.3,.01)],'Glass',28,1.28)
            b.disc(lamp,axis,[(2,12),(3.8,12.6),(4,11.4),(3,11.2)],'Ice',28,1.25)
            count=4 if name=='Hybrid' else 2
            for i in range(count):
                off=V(((-1 if i%2 else 1)*4,side*(i//2*9-4),0))
                b.disc(lamp+off,axis,[(2,3.2),(5,3.3),(5.2,.2)],'Ice',12)
        elif angular or name in ('Spider','GTO'):
            end=72 if name!='Aventador' else 47
            b.sheet([[top(L-6-end*t,side*(.69+.15*t+k*(1-.7*t)),1.6)
                      for k in (-.13,0,.13)] for t in samples(12)],'Glass',Z)
            for j in (-1,1):
                b.band([top(L-7-end*t,side*(.69+.15*t+j*.095*max(0,t-.32)),2.8)
                        for t in samples(13)],1.28,'Ice')
            b.band([top(L-7,side*.69,3),(L+1,side*a*.68,nose-3),(L+3,side*a*.7,29)],1.28,'Ice')
        elif name=='R8':
            b.block((L,side*.727*a,51),(7,40,12),'Glass',0,1.5)
            b.band([(L+4,side*.52*a,55),(L+4,side*.61*a,47),(L+4,side*.93*a,47)],1.4,'Ice')
            b.band([(L+4,side*.58*a,53),(L+4,side*.89*a,53)],1.3,'Ice')
        else:
            k=side*a*.719
            h=nose-11
            b.block((L,k,h),(6,a*.46,13),'Glass',0,2)
            b.block((L+3.1,k,h-4),(1.8,a*.43,1.5),'Ice')
            for y in (-7,7):
                b.disc((L+2,k+y,h+1),X,[(0,4.7),(2,4.5),(2.3,3),(1,3)],'Ice',16)
        if name=='Veneno':
            b.band([(L+3,side*12,18),(L+3,side*.62*a,32),(L,side*.91*a,48)],3,'Trim',5)
            b.band([(L+7,side*6,16),(L+6,side*.88*a,16),(L-35,side*W,17)],1.15,'Lamp')
    # Rear panel, fins, light signatures and exhausts.
    rear=half(-L)
    z=deck-15
    b.block((-L-1,0,z),(4,1.89*rear,22),'Trim',0,1.85)
    b.block((-L-1.2,0,25),(7,1.72*rear,16),'Trim',0,2)
    b.block((-L-2,0,46),(3,46,15),'Trim',0,1)
    b.block((-L-3.4,0,46),(2,42,11.5),'Metal',0,.6)
    for side in (-1,1):
        light=side*rear*.7
        if name in ('Spider','GTO'):
            b.disc((-L,light,z),-X,[(0,13),(5,13),(7,11),(7,.2)],'Glass',24)
            b.disc((-L,light,z),-X,[(5,11),(8,10.5),(8,6.2),(6,6.2)],'Lamp',28)
            b.disc((-L,light,z),-X,[(6,4),(7.5,4),(7.5,.2)],'Ice',18)
        elif name=='P1':
            b.band([(-L-3.5,side*13,z+7),(-L-4,side*(rear-21),z+9),
                    (-L-4,side*(rear-6),z+1),(-L-4,side*(rear-12),z-9),
                    (-L-4,side*(rear-28),z-6)],1.9,'Lamp')
        elif angular:
            for j in range(1 if name=='Veneno' else 3):
                y=side*(22+j*18)
                q=52 if name=='Veneno' else 17
                for k in (-1,1):
                    b.band([(-L-4,y,z),(-L-4,y+q*side*.57,z),(-L-4,y+side*q,z+6*k)],1.7,'Lamp')
            if name=='Veneno': b.block((-L-3,0,z+1),(3,56,2),'Lamp')
        elif name=='GTS' or civil:
            b.block((-L-3,light,z),(6,rear*.58,16),'Lamp',0,2)
            b.block((-L-6,light,z-3),(1.4,rear*.49,2),'Ice')
            b.block((-L-6,light,z+3),(1.4,rear*.5,2),'Trim')
        else:
            for k in [0,4] if name in ('Cayman','R8') else [1]:
                b.band([(-L-4,side*(rear*.38),z+k-2),(-L-4,light,z+k-1),
                        (-L-4,side*(rear*.93),z+k+3)],1.46 if k!=1 else 2.6,'Lamp')
        if not civil:
            count=2 if name in ('Veneno','GTS','GTO') else 1
            for k in range(count):
                y=12 if name in ('Cayman','Veneno','P1') else 48
                tip=(-L-3,side*(y+k*11),29 if name!='P1' else z-8)
                b.disc(tip,-X,[(-2,5),(5,5.6),(5,4.5),(1,4.5)],'Metal',16)
                b.disc(tip,-X,[(2,4.5),(2,.05)],'Trim',16)
            for k in range(3): b.block((-L+6,side*(23+11*k),17),(34,2,16),'Trim')
        else: b.block((-L-3.5,light,30),(2,19,3),'Lamp')
    if not front_engine:
        for i in range(6):
            x=-L+20+i*8
            b.block((x,0,hood(x,0)+1.6),(5.6,W*.92,2.2),'Trim',0,.5)
    if track_car:
        high=deck+(32 if name=='Veneno' else 22)
        for side in [-1,1]:
            b.band([(-L+34,side*44,deck),(-L+17,side*44,high)],2.6,'Trim',5)
            b.block((-L+15,side*(W-4),high),(35,1.6,11),'Trim',0,.6)
        b.block((-L+16,0,high),(27,width-7,4),'Trim',0,1.6)
        b.block((-L+3,0,high+2),(3,width-9,2.5),'Paint',0,.8)
        if name=='Veneno':
            b.sheet([[(-L+12,0,high),(-L+12,0,deck)],[(-82,0,roof-4),(-82,0,hip)]],'Trim',Y)
            b.band([(-L+12,0,high),(-82,0,roof-4)],1.9,'Paint')
    # Round the planform of the bumpers, keeping the wheel centres fixed.
    corners=24 if name in ('Cayman','P1','Hybrid','Spider') else 14 if not civil else 9
    for p in b.verts:
        q=min(1,abs(p.y)/W)
        if p.x>axle+arch:
            curve=smooth((p.x-axle-arch)/(L-axle-arch))
            p.x-=corners*q*q*curve
            if angular:
                p.x+=curve*(13*(1-q)-8*exp(-((q-.51)/.2)**2))
                p.z+=7*q*q*curve
            if name in ('Cayman','Hybrid','P1','GTO','Spider'):
                p.z-=curve*(1-q)*5
        if p.x<-axle-arch:
            p.x+=10*q*q*smooth((-p.x-axle-arch)/(L-axle-arch))
        if angular and p.z<30: p.y*=1+.037*(1-p.z/30)
    return b.save('SM_'+name)

def wheel(name,spokes):
    b=Surface()
    tyre=[(-13,24),(-13,31),(-12,33),(-10,34),(-6,34),(-5.5,33.3),(-5,34),
          (-.5,34),(0,33.3),(.5,34),(5,34),(5.5,33.3),(6,34),(10,34),(12,33),(13,31),(13,24)]
    b.disc((0,0,0),Y,tyre,'Tyre',40)
    b.disc((0,0,0),Y,[(-13,25),(-10,24),(10,24),(13,25),(13,23),(9,22),(-12,22)],'Rim',40)
    b.disc((0,0,0),Y,[(6,.1),(6,19),(7,19),(7,.1)],'Metal',32)
    b.disc((0,0,0),Y,[(6,6),(14,6),(14,.1)],'Rim',24)
    b.disc((0,0,0),Y,[(13,3.5),(14.2,3.5),(14.3,.1)],'Metal',18)
    b.block((-15,8,2),(7,3,16),'Lamp',0,1.3)
    for j in range(spokes):
        a=2*pi*j/spokes
        for side in [-1,1]:
            for turn in ([-.11,.11] if spokes<8 else [.08]):
                angle=a+turn
                def radial(q,r,y): return V((r*sin(q),y*side,r*cos(q)))
                b.band([radial(a,4,11),radial(angle,16,12),radial(angle,24,12)],1.85,'Rim',5)
        if j<5:
            b.disc((4.6*sin(2*pi*j/5),13.8,4.6*cos(2*pi*j/5)),Y,[(0,.78),(1,.74),(1,.01)],'Metal',6)
    return b.save(name)

models={name:body(name) for name in FORMS}
models['Wheel']=wheel('SM_Wheel',6)
models['WheelGT']=wheel('SM_WheelGT',10)
sizes={obj.name:tuple(obj.dimensions) for obj in models.values()}
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Fleet.blend'),compress=True)
# Import independently and compare all three extents, smoothing and slot data.
bpy.ops.wm.read_factory_settings(use_empty=True)
for name,expected in sizes.items():
    bpy.ops.import_scene.fbx(filepath=str(OUT/(name+'.fbx')))
    obj=next(o for o in bpy.context.selected_objects if o.type=='MESH')
    print('ROUNDTRIP',name,tuple(round(x,3) for x in obj.dimensions))
    assert all(abs(a*.01-b)<.002 for a,b in zip(expected,obj.dimensions))
    assert len(obj.data.uv_layers)==2 and len(obj.material_slots)>=4
    assert any(p.use_smooth for p in obj.data.polygons)
print('RIVWAY_FLEET_PASS')
