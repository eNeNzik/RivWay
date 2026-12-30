"""Cut four open wheel housings in each aligned CC0 mesh for the RivWay rig.

blender -b --factory-startup --python-exit-code 1 -P Tools/cut_fleet.py -- GT3
With no keys the script exports all 30 static bodies to Saved/Scenery/Donors.
The donor UV atlas stays on channel 0. Liner is a separate dark material.
Use -- --check to reimport the saved FBXs and test the tyre clearances.
Run measure_donors.py after a new export to refresh the socket metadata.
"""
from pathlib import Path
import sys,json,tempfile
import bpy
import numpy as np

sys.path.insert(0,str(Path(__file__).resolve().parent))
from fit_donors import source,read,align,HUBS,Coach,FRAMES
from kit import Kit,init,OUT,coat,V
from coach import tyre_half
import donor_glass

DEST=OUT/'Donors'
BODY=coat(0xffffff,.35,.22,slot='Donor')
LINER=coat(0x17191d,.85,.025,slot='Liner')

# Residual centre correction and horizontal/vertical radii, in mm, from
# side projections of the original tyre sidewalls after chassis alignment.
# The front and rear wheels often differ even within a single source.
SIDEWALLS={
    'GT3':((-42,449,390),(11,381,365)),
    'Challenger':((0,430,405),(4,420,402)),
    'M4':((-9,423,350),(0,425,350)),
    'RS5':((-6,391,337),(0,400,340)),
    'Stingray':((-14,427,384),(3,398,377)),
    'Huayra':((-17,424,357),(-21,383,348)),
    'F8':((-20,445,355),(-15,381,358)),
    'M750':((-7,419,362),(0,383,362)),
    'Chiron':((-12,400,355),(-10,385,344)),
    'Revuelto':((-10,407,370),(-7,371,356)),
    'Charger':((7,410,353),(-22,408,350)),
    'M5':((-4,393,345),(7,423,351)),
    'Panamera':((-5,391,368),(22,422,372)),
    'RS6':((3,398,354),(12,428,364)),
    'ZR1':((-17,413,355),(-9,364,347)),
    'Utopia':((-12,416,389),(-16,349,356)),
    'F812':((-41,418,385),(-9,396,375)),
    'Senna':((-23,398,368),(-14,356,372)),
    'Divo':((-9,475,379),(12,448,378)),
    'STO':((-8,410,366),(-21,377,357)),
    'Corolla':((5,352,333),(0,369,343)),
    'Clio':((-16,362,323),(-33,331,327)),
    'Octavia':((-14,357,362),(38,399,360)),
    'Maverick':((10,484,461),(48,532,464)),
    'E450':((7,395,340),(6,401,332)),
    'CRV':((6,428,394),(-12,397,387)),
    'Leaf':((-76,455,337),(10,393,342)),
    'Golf':((-18,387,326),(12,362,328)),
    'Soul':((-10,439,369),(-6,427,365)),
    'ZAZ':((0,286,311),(17,342,321)),
}


def align_contacts(x,y,z,c):
    # Infer both contact centres from narrow strips above the road.
    # Undo the three-piece X scale before estimating the hub fractions.
    raw=np.interp(x,[-c.L,-c.a,c.a,c.L],[0,*HUBS[c.name],1])
    axis=[]
    for sign in (-1,1):
        keep=(abs(x-sign*c.a)<c.r*1.42)&(abs(y)>.55*c.W)
        floor=z[keep].min()
        centres=[]
        for height in (.021,.036,.055,.070):
            v=raw[keep&(z<floor+height)]
            a,b=np.quantile(v,[.03,.97])
            if (b-a)*2*c.L<c.r*1.36:
                centres.append((a+b)*.5)
        assert centres,(c.name,sign,'unresolved tyre contact')
        axis.append(np.median(centres))
    return np.interp(raw,[0,*axis,1],[-c.L,-c.a,c.a,c.L])


def register(pos,c):
    # Align each measured contact patch, then normalise elliptical tyres
    # locally. Fade out before the roof, bumpers and the opposite wheel.
    x,y,z=pos.T
    x=align_contacts(x,y,z,c)
    xyz=pos.copy()
    xyz[:,0]=x
    for sign,dims in zip((-1,1),SIDEWALLS[c.name]):
        shift,rx,rz=np.asarray(dims)*.001
        u=(x-sign*c.a-shift)/rx
        v=(z-rz)/rz
        t=np.clip((np.hypot(u,v)-1.04)/1.14,0,1)
        weight=1-t*t*(3-2*t)
        xyz[:,0]+=(sign*c.a+u*c.r-x)*weight
        xyz[:,2]+=(c.r+v*c.r-z)*weight
    # On these high-floor donors the height change at each contact patch
    # would bend the sill and running board upwards under the door. Lower
    # the centre span to the measured sill ends, leaving the belt untouched.
    if c.name in ('Maverick','Soul'):
        s=np.abs(xyz[:,0])/(c.a-c.arch)
        t=np.clip((s-.37)/.69,0,1)
        u=np.clip((xyz[:,2]-.48)/.42,0,1)
        drop=.082 if c.name=='Maverick' else .032
        xyz[:,2]-=drop*(1-t*t*(3-2*t))*(1-u*u*(3-2*u))
    return xyz


def remove_caps(points,faces,c):
    # A welded sidewall can leave an isolated patch inside the arch crown.
    # Propagate component IDs over the welded mesh, leaving e.g. antennae
    # and mirrors outside the wheel housings untouched.
    group=np.arange(len(points))
    while True:
        before=group.copy()
        low=group[faces].min(axis=1)
        for col in faces.T:
            np.minimum.at(group,col,low)
        group=group[group]
        if np.array_equal(group,before):
            break
    labels=group[faces[:,0]]
    keep=np.ones(len(faces),dtype=bool)
    for label in np.unique(labels):
        selection=labels==label
        x,y,z=points[faces[selection]].reshape(-1,3).T
        distance=np.hypot(abs(x)-c.a,z-c.r)
        if distance.max()<c.arch+.055 and abs(y).min()>.4*c.W:
            keep[selection]=False
    return keep


def flare(points,c):
    # Set the crown over the outer sidewall where the source has a
    # narrower track. Taper continuously towards the door and header.
    if c.name not in ('STO','Stingray','Charger','Divo','Clio','Maverick','Soul'):
        return
    def ease(t):
        u=np.clip(t,0,1)
        return u*u*(3-2*u)
    x,y,z=points.T
    goal=c.frame.track+tyre_half(c.frame)+.006
    for axle in (-c.a,c.a):
        delta=np.hypot(x-axle,np.maximum(z-c.r,0))-c.arch
        near=(abs(delta)<.055)&(z>.7*c.r)
        crown=1-ease((abs(x-axle)/c.arch-.92)/1.35)
        crown*=1-ease((z-c.r-c.arch-.045)/.35)
        for k in (-1,1):
            reach=k*y
            samples=reach[near&(reach>.5*c.W)]
            change=np.clip(goal-np.quantile(samples,.965),0,.18)
            y+=k*change*crown*ease((reach/c.W-.28)/.49)


def atlas(path,key):
    """Read only the verified embedded buffers, retaining glTF's corner UVs."""
    raw=path.read_bytes()
    end=20+int.from_bytes(raw[12:16],'little')
    doc=json.loads(raw[20:end])
    def buffer(i):
        view=doc['bufferViews'][i]
        start=end+8+view.get('byteOffset',0)
        assert not view['buffer'] and 'byteStride' not in view
        return raw[start:start+view['byteLength']]
    prim=doc['meshes'][0]['primitives'][0]
    attr=doc['accessors'][prim['attributes']['TEXCOORD_0']]
    assert attr['type']=='VEC2' and attr['componentType']==5126
    uv=np.frombuffer(buffer(attr['bufferView']),'<f4',count=attr['count']*2,
                     offset=attr.get('byteOffset',0)).reshape(-1,2)
    material=doc['materials'][prim.get('material',0)]
    mat=material['pbrMetallicRoughness']
    # These are linear data, not photographs. Preserve the compressed
    # source bytes and let the texture importer handle the colour space.
    for name,slot in [('ORM',mat['metallicRoughnessTexture']),('Normal',material['normalTexture'])]:
        image=doc['images'][doc['textures'][slot['index']]['source']]
        suffix={'image/jpeg':'.jpg','image/png':'.png'}[image['mimeType']]
        (DEST/f'T_{name}{key}{suffix}').write_bytes(buffer(image['bufferView']))
    tex=doc['textures'][mat['baseColorTexture']['index']]
    img=doc['images'][tex['source']]
    suffix={'image/jpeg':'.jpg','image/png':'.png'}[img['mimeType']]
    with tempfile.TemporaryDirectory(dir=DEST) as tmp:
        p=Path(tmp)/('base'+suffix)
        p.write_bytes(buffer(img['bufferView']))
        bitmap=bpy.data.images.load(str(p),check_existing=False)
        try:
            assert bitmap.size[0]>0 and bitmap.size[1]>0
            bitmap.filepath_raw=str(DEST/f'T_Donor{key}.png')
            bitmap.file_format='PNG'
            bitmap.save()
        finally:
            bpy.data.images.remove(bitmap)
    return uv


def split(poly,plane):
    """Split a convex polygon. Interpolate the UV of each new corner."""
    inside,outside=[],[]
    a=poly[-1]
    da=plane[:3]@a[:3]+plane[3]
    for b in poly:
        db=plane[:3]@b[:3]+plane[3]
        if (da>0)!=(db>0):
            v=a+(b-a)*(da/(da-db))
            inside.append(v)
            outside.append(v)
        (outside if db>0 else inside).append(b)
        da,a=db,b
    return inside,outside


def planes(axle,k,r,radius,depth):
    # Circumscribe the tyre with a half cylinder and continue vertically
    # to the road. A round cutter alone leaves the tyre's contact patch.
    angle=np.linspace(0,np.pi,41)
    x,z=np.cos(angle),np.sin(angle)
    front=np.stack((x,x*0,z,-x*axle-z*r-radius),axis=1)
    return np.vstack(([0.,-k,0.,depth],front))


def well_depth(c):
    return min(c.W*.45,c.frame.track-tyre_half(c.frame)-.18)


def cut(polys,axle,k,c,depth):
    planeset=planes(axle,k,c.r,c.arch,depth)
    # Reject untouched triangles as a batch, including those completely
    # beyond a tangent even though their bounding boxes touch the arch.
    xyz=polys[:,:,:3]
    check=((xyz[:,:,0].min(1)<axle+c.arch)&(xyz[:,:,0].max(1)>axle-c.arch)&
           ((k*xyz[:,:,1]).max(1)>depth)&(xyz[:,:,2].min(1)<c.r+c.arch))
    near=polys[check]
    dist=near[:,:,:3]@planeset[:,:3].T+planeset[:,3]
    keep=(dist.min(axis=1)>=0).any(axis=1)
    cross=~keep & (dist.max(axis=(1,2))>0)
    fragments=[]
    for tri,d in zip(near[cross],dist[cross]):
        poly=list(tri)
        # Start at the nearest wall to avoid slicing the retained side
        # into thin strips with unrelated tangents from across the arch.
        limits=d.max(axis=0)
        for i in np.argsort(-limits):
            if limits[i]<=0 or len(poly)<3:
                break
            poly,outer=split(poly,planeset[i])
            for j in range(1,len(outer)-1):
                fragments.append((outer[0],outer[j],outer[j+1]))
    return np.concatenate((polys[~check],near[keep],np.asarray(fragments).reshape(-1,3,5)))


def liner(m,c,axle,k,depth):
    # The tread faces a dark tunnel. Extend the vertical legs only as far
    # as the rocker, keeping the bottom of the opening free.
    radius=c.arch+.003
    # On high sills, keep the liner legs behind the painted panel.
    lift={'M4':.059,'RS5':.057,'RS6':.055,'Maverick':.065,'Soul':.108,'STO':.036}.get(c.name,0.)
    bottom=c.ground+lift-c.r
    # The rear bumpers on the SUV and pickup kick up sooner than the sills.
    end=bottom
    if axle<0 and c.name in ('Soul','Maverick'):
        end=(.376 if c.name=='Soul' else .355)-c.r
    if axle>0 and c.name=='Soul':
        bottom=.323-c.r
    arc=[(radius,bottom)]
    angle=np.pi-np.arcsin(max(0,end)/radius)
    arc.extend((radius*np.cos(a),radius*np.sin(a)) for a in np.linspace(0,angle,49))
    if end<0:
        arc.append((-radius,end))
    rows=[]
    for x,z in arc:
        rows.append([(axle+x,k*y,c.r+z) for y in (depth-.002,c.W*.91)])
    m.sheet(rows,LINER,lambda i,j:V((-arc[i][0],0,-max(arc[i][1],0))))
    m.poly([row[0] for row in rows],LINER,V((0,k,0)))


class DonorKit(Kit):
    def build(self,name):
        obj=super().build(name)
        # The CR-V has a tiny folded return at the scuttle. An averaged
        # corner normal there lies in the plane of its triangle. Keep a
        # separate face normal only on that return so MikkTSpace can form
        # a complete frame without changing any UVs or adjoining panels.
        if name=='SM_DonorCRV':
            mesh=obj.data
            folds=[f for f in mesh.polygons if f.material_index==0 and f.use_smooth and
                   any(abs(mesh.loops[i].normal.dot(f.normal))<.001 for i in f.loop_indices)]
            for f in folds:
                f.use_smooth=False
            mesh.update()
            print('Split folded scuttle normals',len(folds))
        return obj


def body(key):
    src,path=source(key)
    pos,faces,_=read(path,src['sha256'])
    uv=atlas(path,key)
    c=Coach(Kit(),key)
    xyz=register(align(pos,c),c)
    assert len(xyz)==len(uv) and np.isfinite(uv).all()
    depth=well_depth(c)
    polys=np.column_stack((xyz,uv))[faces]
    for axle in (-c.a,c.a):
        for k in (-1,1):
            polys=cut(polys,axle,k,c,depth)
    # Weld by position only. UV-boundary duplicates are represented by
    # different loop UVs on the two incident faces, just as on the GLB.
    points,ids=np.unique(np.round(polys[:,:,:3].reshape(-1,3),6),axis=0,return_inverse=True)
    ids=ids.reshape(-1,3)
    keep=remove_caps(points,ids,c)
    used,ids=np.unique(ids[keep],return_inverse=True)
    points=points[used]
    flare(points,c)
    m=DonorKit()
    points,tris,coords=donor_glass.refine(c,points,ids.reshape(-1,3),polys[keep,:,3:],HUBS[key])
    m.vertices=[V(pt) for pt in points]
    distance=donor_glass.windows(c,points,HUBS[key])
    donor_glass.boundary(m,tris,coords,distance,BODY)
    donor_glass.cabin(m,c,points,tris)
    for axle in (-c.a,c.a):
        for k in (-1,1):
            liner(m,c,axle,k,depth)
    return m


def check(key):
    """Verify the actual FBX round trip, including the dark arch backplates."""
    c=Coach(Kit(),key)
    path=DEST/f'SM_Donor{key}.fbx'
    png=DEST/f'T_Donor{key}.png'
    with png.open('rb') as fp:
        assert fp.read(8)==b'\x89PNG\r\n\x1a\n',png
    bpy.ops.import_scene.fbx(filepath=str(path),use_anim=False,use_image_search=False)
    ob,=[q for q in bpy.context.selected_objects if q.type=='MESH']
    mesh=ob.data
    slots=[m.name for m in mesh.materials]
    assert slots[0]=='Donor' and set(slots)=={'Donor','Liner','Coach','Glazing'},(key,slots)
    assert np.allclose(np.asarray(ob.matrix_world),np.identity(4),atol=1e-5),key
    xyz=np.array([v.co[:] for v in mesh.vertices])*(.01,-.01,.01)
    tri=np.array([f.vertices[:] for f in mesh.polygons])
    materials=np.array([slots[f.material_index] for f in mesh.polygons])
    liner=materials=='Liner'
    panes=xyz[tri[materials=='Glazing']]
    a,b,d,e,_,_=donor_glass.layout(c,HUBS[key])
    mid=panes.mean(axis=1)
    assert len(panes)>80 and (materials=='Coach').sum()>350,key
    for sign in (-1,1):
        assert (mid[:,1]*sign>c.W*.64).sum()>12,(key,sign,'side')
    # The pickup has a vertical pane behind the rear doors, between
    # the roof and the bed. Check the actual glass, not the roof above.
    rear=(e-.55,d-.18) if key=='Maverick' else (e,d)
    for low,high in ((b,a),rear):
        assert ((mid[:,0]>low)&(mid[:,0]<high)&(abs(mid[:,1])<.4)).sum()>3,(key,low,high)
    assert tri.shape[1]==3 and np.isfinite(xyz).all() and np.any(~liner),key
    uv=np.empty(2*len(mesh.loops),np.float32)
    assert mesh.uv_layers[0].name=='Surface',key
    mesh.uv_layers[0].data.foreach_get('uv',uv)
    uv=uv.reshape(-1,3,2)[materials=='Donor']
    assert np.isfinite(uv).all() and uv.min()>=-.001 and uv.max()<=1.001,key
    assert np.ptp(uv.reshape(-1,2),axis=0).min()>.5,key
    # Check whole triangles. At least one separating plane must leave all
    # three vertices outside each wheel volume, including between UV seams.
    faces=xyz[tri]
    lining=xyz[np.unique(tri[liner])]
    errors=[]
    # The undertray is cut deeper to accommodate the tapered body flare.
    # Verify the actual wheel volume with 18 cm extra clearance inboard.
    inboard=c.frame.track-tyre_half(c.frame)-.18
    outer=faces[materials!='Coach']
    for axle in (-c.a,c.a):
        for k in (-1,1):
            walls=planes(axle,k,c.r,c.arch,inboard)
            separation=(outer@walls[:,:3].T+walls[:,3]).min(1).max(1)
            assert separation.min()>=-.00002,(key,axle,k,separation.min())
            # Door cards sit between the liner and the physical tyre.
            tyre=planes(axle,k,c.r,c.r,c.frame.track-tyre_half(c.frame))
            separation=(faces@tyre[:,:3].T+tyre[:,3]).min(1).max(1)
            assert separation.min()>=-.00002,(key,axle,k,'interior',separation.min())
            well=lining[(lining[:,0]*axle>0)&(lining[:,1]*k>0)]
            # Fit the centre of the exported semicircle to the axle
            # socket used by the moving wheel. Ignore straight legs.
            crown=well[well[:,2]>c.r+.005][:,[0,2]]
            assert len(crown)>32,(key,axle,k)
            system=np.column_stack((2*crown,np.ones(len(crown))))
            x,z,_=np.linalg.lstsq(system,(crown*crown).sum(1),rcond=None)[0]
            errors.append(np.hypot(x-axle,z-c.r))
            assert errors[-1]<.003,(key,axle,k,x,z)
    bpy.data.objects.remove(ob,do_unlink=True)
    bpy.data.meshes.remove(mesh)
    for mat in list(bpy.data.materials):
        if mat.users==0:
            bpy.data.materials.remove(mat)
    print('DONOR CHECK',key,len(tri),'tris, four housings clear, max offset %.4f mm'%(1000*max(errors)))


if __name__=='__main__':
    init()
    DEST.mkdir(parents=True,exist_ok=True)
    args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    checking='--check' in args
    for key in [k for k in args if k not in ('--check','--textures')] or list(FRAMES):
        if checking:
            check(key)
        elif '--textures' in args:
            src,path=source(key)
            read(path,src['sha256'])
            atlas(path,key)
        else:
            ob=body(key).export('Donors','Donor'+key)
            mesh=ob.data
            bpy.data.objects.remove(ob,do_unlink=True)
            bpy.data.meshes.remove(mesh)
    print('RIVWAY DONORS','CHECK' if checking else 'TEXTURES' if '--textures' in args else 'EXPORT','PASS')
