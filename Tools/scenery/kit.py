"""Editable geometry for RivWay. Distances are metres, Z up, X forward,
Y to driver's right. Mesh pivots coincide with the placement sockets.
Run inside Blender. Only the FBX transfer file uses centimetres.
"""
from array import array
from collections import namedtuple
from contextlib import contextmanager
from functools import lru_cache
import json
from math import pi, sin, cos, atan2, isfinite
from pathlib import Path
import bpy
from mathutils import Matrix, Vector as V

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'Saved' / 'Scenery'
OUT.mkdir(parents=True, exist_ok=True)
X, Y, Z = V((1, 0, 0)), V((0, 1, 0)), V((0, 0, 1))
TAU = 2*pi
Finish = namedtuple('Finish', 'rgb rough metal glow ao slot tile treatment',
                    defaults=(.63, 0., 0., 1., 'Masonry', 1.5, 0))

def coat(rgb, rough=.63, metal=0., glow=0., ao=1., slot='Masonry', tile=1.5):
    return Finish(rgb, rough, metal, glow, ao, slot, tile)

def civil(kind,rgb,rough=.63,metal=0.,glow=0.,ao=1.,tile=2.):
    # Positive codes select pages on the same material. A negative code
    # reverses the grain of a trim piece that runs in the vertical plane.
    assert abs(kind) in (0,1,2,3)
    return Finish(rgb,rough,metal,glow,ao,'Civil',tile,kind)

@lru_cache(None)
def channel(rgb):
    return tuple(((rgb >> shift) & 255)/255 for shift in (16, 8, 0))

def shade(f, v):
    f = f if isinstance(f, Finish) else Finish(f)
    rgb = sum(round(min(1., c*v)*255) << k for c,k in zip(channel(f.rgb), (16,8,0)))
    return f._replace(rgb=rgb)

def unit(p):
    return V(p).normalized()

def init():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.scene.unit_settings.system = 'METRIC'
    bpy.context.scene.unit_settings.scale_length = .01
    bpy.context.scene.render.fps = 60
    typeface.cache_clear()
    letters.cache_clear()

@lru_cache(None)
def typeface():
    # Built into Blender, no dependency on a desktop font installation.
    return bpy.data.curves.new('Sign', 'FONT').font

@lru_cache(None)
def letters(text, bold):
    curve = bpy.data.curves.new('Typeset', 'FONT')
    curve.font = typeface()
    curve.body = text
    curve.resolution_u = 5
    curve.space_character = 1.08
    curve.offset = .012 if bold else 0
    curve.extrude = .010
    curve.align_x = 'CENTER'
    curve.align_y = 'CENTER'
    ob = bpy.data.objects.new('Type', curve)
    bpy.context.collection.objects.link(ob)
    ev = ob.evaluated_get(bpy.context.evaluated_depsgraph_get())
    m = ev.to_mesh()
    vs = [v.co.copy() for v in m.vertices]
    fs = [tuple(f.vertices) for f in m.polygons]
    ev.to_mesh_clear()
    bpy.data.objects.remove(ob, do_unlink=True)
    bpy.data.curves.remove(curve)
    p = V([(min(v[k] for v in vs)+max(v[k] for v in vs))*.5 for k in range(3)])
    return [v-p for v in vs], fs, max(v.x for v in vs)-min(v.x for v in vs), max(v.y for v in vs)-min(v.y for v in vs)

def to_mat(slot, tint):
    m = bpy.data.materials.get(slot)
    if m is None:
        m = bpy.data.materials.new(slot)
        m.diffuse_color = (*[c**2.2 for c in channel(tint.rgb)],1.)
        m.metallic = tint.metal
        m.roughness = tint.rough
    return m

def fracture_frames(mesh,angle):
    """Split the normals around folds where a tangent would collapse.

    An acute chip on the end of a long face can have its smooth normal
    parallel to that face. Mark its edges before computing the FBX basis.
    This avoids changing the actual vertices or splitting a closed shell.
    """
    import numpy as np
    assert len(mesh.loops)==3*len(mesh.polygons)
    smooth=np.zeros(len(mesh.polygons),dtype=np.bool_)
    mesh.polygons.foreach_get('use_smooth',smooth)
    mesh.set_sharp_from_angle(angle=angle)
    for _ in range(12):
        mesh.polygons.foreach_set('use_smooth',smooth)
        mesh.update()
        mesh.calc_tangents(uvmap='Surface')
        def values(points,field):
            data=np.empty(3*len(points),dtype=np.float32)
            points.foreach_get(field,data)
            return data.reshape((-1,3))
        n=values(mesh.loops,'normal')
        t=values(mesh.loops,'tangent')
        normal=values(mesh.polygons,'normal')
        d=np.einsum('ijk,ik->ij',n.reshape((-1,3,3)),normal)
        basis=np.einsum('ij,ij->i',t,t)
        bad=(np.min(d,axis=1)<.16)|(np.min(basis.reshape((-1,3)),axis=1)<.99)
        mesh.free_tangents()
        if not bad.any(): return
        if not smooth[bad].any(): break
        smooth[bad]=False
    raise ValueError('Unresolved folded joint on '+mesh.name)


class Kit:
    def __init__(self, lod=0):
        self.lod = lod
        self.vertices, self.faces, self.data = [], [], []
        self.pose = Matrix.Identity(4)
        self.mirror = False
        self.sockets = {}
        self.tangent_angle = None

    def socket(self, name, p):
        assert name not in self.sockets
        self.sockets[name]=[round(v*100,4) for v in self.pose@V(p)]

    @contextmanager
    def local(self, loc=(0,0,0), yaw=0, pitch=0, roll=0, scale=(1,1,1)):
        old, sign = self.pose, self.mirror
        self.pose = (old @ Matrix.Translation(loc) @ Matrix.Rotation(yaw,4,'Z')
                     @ Matrix.Rotation(pitch,4,'Y') @ Matrix.Rotation(roll,4,'X')
                     @ Matrix.Diagonal((*scale,1)))
        self.mirror = self.pose.determinant()<0
        try:
            yield self
        finally:
            self.pose, self.mirror = old, sign

    def points(self, points):
        start = len(self.vertices)
        self.vertices.extend(self.pose @ V(p) for p in points)
        return tuple(range(start, len(self.vertices)))

    def face(self, indices, mat, out=None, smooth=False, uv=None, weights=None):
        if not isinstance(mat, Finish):
            mat = Finish(mat)
        ids = tuple(indices)
        a,b,c = [self.vertices[i] for i in ids[:3]]
        n = (b-a).cross(c-a)
        if n.length_squared < 1.e-18:
            return
        reverse = self.mirror
        if out is not None:
            reverse = n.dot(self.pose.to_3x3() @ V(out)) < 0.
        if reverse:
            ids = ids[::-1]
            if uv is not None:
                uv = uv[::-1]
            if weights is not None:
                weights = weights[::-1]
        self.faces.append(ids)
        self.data.append((mat, smooth, uv, weights))

    def poly(self, pts, mat, out=None, smooth=False, uv=None, weights=None):
        self.face(self.points(pts),mat,out,smooth,uv,weights)

    def sheet(self, rows, mat, out=None, smooth=True, ring=False, wrap=False, cap=False, uvs=None):
        grid = [self.points(row) for row in rows]
        h, w = len(grid),len(grid[0])
        for i in range(h if wrap else h-1):
            k = (i+1)%h
            for j in range(w if ring else w-1):
                q = (j+1)%w
                ids = grid[i][j],grid[i][q],grid[k][q],grid[k][j]
                paint = mat(i,j) if callable(mat) else mat
                if paint is None:
                    continue
                up = out(i,j) if callable(out) else out
                uv = None if uvs is None else (uvs[i][j],uvs[i][q],uvs[k][q],uvs[k][j])
                self.face(ids,paint,up,smooth,uv)
        if cap:
            self.face(grid[0][::-1],mat(0,0) if callable(mat) else mat)
            self.face(grid[-1],mat(h-2,0) if callable(mat) else mat)
        return grid

    def box(self, p, dim, mat, bevel=0., yaw=0., pitch=0., roll=0.):
        a,b,c = [n*.5 for n in dim]
        assert min(a,b,c)>0, (p,dim)
        with self.local(p,yaw,pitch,roll):
            r = min(a*.70, b*.70, c*.70, bevel)
            # Avoid needle-like cap triangles on long flashings. Extremely
            # thin corners otherwise collapse during tangent construction.
            if r<.0004 or max(a,b)>120*r or self.lod>=2:
                verts = [(-a,-b),(a,-b),(a,b),(-a,b)]
                self.sheet([[(x,y,z) for x,y in verts] for z in (-c,c)],mat,
                           smooth=False,ring=True,cap=True)
                return
            rings = []
            for z,t in ((-c,.80),(-c+r,0),(c-r,0),(c,.8)):
                u,v,k = a-r*t,b-r*t,r*(1-t)
                rings.append([(x,y,z) for x,y in ((u,v-k),(u-k,v),(-u+k,v),(-u,v-k),
                                                   (-u,-v+k),(-u+k,-v),(u-k,-v),(u,-v+k))])
            self.sheet(rings,mat,smooth=False,ring=True,cap=True)

    def beam(self, a,b, w,d,mat, bevel=0.):
        a,b = V(a),V(b)
        axis = b-a
        if axis.length<.0001:
            return
        self.box((a+b)*.5,(axis.length,w,d),mat,bevel,atan2(axis.y,axis.x),
                 -atan2(axis.z,(axis.x*axis.x+axis.y*axis.y)**.5))

    def lathe(self, p, axis, profile, mat, segments=16, cap=False, oval=1., smooth=True, radial=None, phase=0.):
        d = unit(axis)
        u = unit(radial) if radial is not None else (X if abs(d.z)>.9999 else unit(d.cross(Z)))
        v = d.cross(u)
        circle = [u*cos(phase+i*TAU/segments)+v*oval*sin(phase+i*TAU/segments) for i in range(segments)]
        rings = [[V(p)+d*t+vec*r for vec in circle] for t,r in profile]
        return self.sheet(rings,mat,smooth=smooth,ring=True,cap=cap)

    def cylinder(self, p, r, height, mat, segments=12, axis=Z, bevel=0.):
        d = height*.5
        b = min(r*.6,d*.7,bevel)
        profile = [(-d,r),(d,r)] if b<.0003 else [(-d,r-b),(-d+b,r),(d-b,r),(d,r-b)]
        self.lathe(p,axis,profile,mat,segments,cap=True)

    def tube(self, path, r, mat, n=8, cap=True):
        points = list(map(V,path))
        first = (points[1]-points[0]).normalized()
        u = first.cross(X if abs(first.x)<.85 else Z).normalized()
        rings = []
        for j,p in enumerate(points):
            d = unit(points[min(j+1,len(points)-1)]-points[max(0,j-1)])
            u = unit(u-d*u.dot(d))
            v = d.cross(u)
            radius = r[j] if isinstance(r,(list,tuple)) else r
            rings.append([p+radius*(u*cos(k*TAU/n)+v*sin(k*TAU/n)) for k in range(n)])
        self.sheet(rings,mat,smooth=True,ring=True,cap=cap)

    def ellipse(self, p, radii, mat, n=16, steps=9):
        x,y,z = radii
        self.lathe(p,Z,[(z*sin(t),x*max(.003,cos(t))) for t in
                        (pi*(i/steps-.5) for i in range(steps+1))],mat,n,True,y/x,radial=X)

    def torus(self, p, axis, r, width, mat, n=24, k=8, oval=1.):
        self.lathe(p,axis,[(width*sin(i*TAU/k),r+width*cos(i*TAU/k)) for i in range(k+1)],mat,n,oval=oval)

    def sign(self, p, text, height, mat, width=None, yaw=0., bold=False):
        # Viewed from negative Y, right in Unreal's camera is -X.
        pts, faces, w, h = letters(text,bold)
        z = height/h
        x = min(z,width/w) if width else z
        with self.local(p,yaw):
            indices = self.points([(-v.x*x,-v.z*z,v.y*z) for v in pts])
            for f in faces:
                self.face([indices[j] for j in reversed(f)],mat)

    def build(self, name):
        # Blender is right handed. Mirror here, then let the FBX importer
        # convert back to the project's left-handed centimetre convention.
        me = bpy.data.meshes.new(name)
        vs = [(p.x*100,-p.y*100,p.z*100) for p in self.vertices]
        me.from_pydata(vs,[],[q[::-1] for q in self.faces])
        me.update()
        assert not me.validate(verbose=True),name
        assert len(me.polygons)==len(self.data) and self.faces
        slots = {}
        for mat,*_ in self.data:
            if mat.slot not in slots:
                slots[mat.slot] = len(slots)
                me.materials.append(to_mat(mat.slot,mat))
        # UV0 repeats in local metres, or references the botanical atlas.
        # UV1 and UV2 preserve per-face finish data across a single draw call.
        # RGB is authored sRGB. Alpha carries the flex of a leaf or the
        # page number on the separate rigid construction material.
        col,uv0,uv1,uv2 = (array('f') for _ in range(4))
        for f,(mat,smooth,uv,weights) in zip(me.polygons,self.data):
            f.material_index = slots[mat.slot]
            f.use_smooth = smooth
            rgb = channel(mat.rgb)
            major = max(range(3),key=lambda i:abs(f.normal[i]))
            axes = ((1,2),(0,2),(0,1))[major]
            for k,i in enumerate(f.vertices):
                j = len(f.vertices)-1-k
                pt = self.vertices[i]
                a,b = (pt[axes[0]]/mat.tile,pt[axes[1]]/mat.tile) if uv is None else uv[j]
                if mat.slot=='Civil' and mat.treatment<0 and major!=2:
                    a,b=b,-a
                if mat.slot=='Cladding':
                    if mat.treatment<0 and major!=2: a,b=b,-a
                    elif major!=2: b=-b
                if mat.slot=='Sward':
                    # Retain a triangle's stem root, local offset and height
                    # through FBX. Project with some Z so vertical blades get
                    # a valid tangent frame too.
                    u,v=mat.rough,mat.metal
                    w,h=self.patch_size
                    a=pt.x-(u-.5)*w+.421*pt.z
                    b=pt.y-(v-.5)*h-.207*pt.z
                uv0.extend((a,1-b))
                if mat.slot=='Paint':
                    # Livery coordinates in metres are independent of seams.
                    uv1.extend((.5+pt.x/6.,.5-pt.y/6.))
                else:
                    uv1.extend((mat.rough,1-mat.metal))
                uv2.extend((pt.z if mat.slot=='Sward' else mat.glow,1-mat.ao))
                if mat.slot=='Civil': alpha=abs(mat.treatment)/3
                elif mat.slot=='Cladding': alpha=abs(mat.treatment)/7
                else: alpha=weights[j] if weights is not None else 0.
                col.extend((*rgb,alpha))
        me.color_attributes.new(name='Tint', type='FLOAT_COLOR', domain='CORNER')
        me.color_attributes['Tint'].data.foreach_set('color',col)
        for layer,values in (('Surface',uv0),('Finish',uv1),('EmissionAO',uv2)):
            me.uv_layers.new(name=layer,do_init=False).data.foreach_set('uv',values)
        if self.tangent_angle is not None:
            fracture_frames(me,self.tangent_angle)
        obj = bpy.data.objects.new(name,me)
        bpy.context.collection.objects.link(obj)
        return obj

    def export(self, folder, name):
        root = OUT / folder
        root.mkdir(exist_ok=True,parents=True)
        key = 'SM_'+name+('_LOD%d'%self.lod if self.lod else '')
        obj = self.build(key)
        bpy.ops.object.select_all(action='DESELECT')
        bpy.context.view_layer.objects.active = obj
        obj.select_set(True)
        tris = sum(len(f)-2 for f in self.faces)
        lo = [min(self.vertices[j][i] for ids in self.faces for j in ids) for i in range(3)]
        hi = [max(self.vertices[j][i] for ids in self.faces for j in ids) for i in range(3)]
        assert all(isfinite(k) for k in lo+hi)
        # The high-resolution source is streamed by Nanite and is stored
        # separately from the conventional LODs on the same static mesh.
        budget={'Canopy':2200000,'Sward':1050000,'Thicket':610000}.get(folder,325000)
        assert 5<tris<budget and len(obj.material_slots)<=16,(key,tris)
        info = dict(name=key, slots=[s.name for s in obj.material_slots], tris=tris, low=lo, high=hi)
        if self.tangent_angle is not None:
            info['include_tangents']=True
        if self.sockets:
            info['sockets']=self.sockets
        print('KIT',key,tris,'tris',info['slots'])
        (root/(key+'.json')).write_text(json.dumps(info,indent=2))
        status = bpy.ops.export_scene.fbx(filepath=str(root/(key+'.fbx')),use_selection=True,
            axis_forward='-Y',axis_up='Z',add_leaf_bones=False,bake_anim=False,
            mesh_smooth_type='FACE',colors_type='LINEAR',use_custom_props=False,use_triangles=True,
            use_tspace=self.tangent_angle is not None)
        assert status=={'FINISHED'}
        return obj

def export_variants(folder,recipes, only=()):
    init()
    for name,(generator,levels) in recipes.items():
        if only and name not in only:
            continue
        for lod in range(levels):
            mesh = Kit(lod)
            generator(mesh)
            ob = mesh.export(folder,name)
            data = ob.data
            bpy.data.objects.remove(ob,do_unlink=True)
            bpy.data.meshes.remove(data)
    print('RIVWAY',folder,'EXPORT PASS')
