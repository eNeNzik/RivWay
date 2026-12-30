"""Rebuild editable body sections from the CC0 static GLBs, in Blender.

Place the original <key>.glb in Saved/Tests/donors. Each fitted section
records its source and SHA-256. See Art/Vehicles/Sections/README.md.
Normal FBX exports only read the fitted sections.
"""
from pathlib import Path
import sys,json,hashlib
import numpy as np
from mathutils.bvhtree import BVHTree
sys.path.insert(0,str(Path(__file__).resolve().parent))
from fleet import FRAMES,Coach,hull,canopy
from kit import Kit,V,ROOT,init
from resurface import SPINE,ANGLE,STEPS,RAYS,SECTIONS

# Rear and front hub centres as fractions of the source length, tail to nose.
HUBS={
    'GT3':(.184,.774),'F8':(.173,.775),'Huayra':(.174,.771),
    'Chiron':(.188,.777),'Divo':(.20,.798),'Utopia':(.167,.789),
    'M750':(.174,.768),'F812':(.179,.775),'Revuelto':(.198,.755),
    'Senna':(.183,.783),'Stingray':(.187,.786),'STO':(.191,.785),'ZR1':(.176,.769),
    'Challenger':(.212,.791),'Charger':(.216,.81),'M4':(.18,.791),'M5':(.215,.809),
    'Panamera':(.215,.820),'RS5':(.217,.810),'RS6':(.208,.806),
    'Corolla':(.224,.810),'Clio':(.172,.786),'Octavia':(.209,.802),
    'Maverick':(.204,.823),'E450':(.210,.805),'CRV':(.191,.803),
    'Leaf':(.163,.801),'Golf':(.161,.79),'Soul':(.162,.79),'ZAZ':(.187,.818),
}


def source(name):
    base=ROOT/'Saved/Tests/donors'
    path=base/(name+'.glb')
    section=SECTIONS/(name+'.json')
    src=json.loads(section.read_text(encoding='utf-8')) if section.is_file() else None
    if src is not None and not src.get('sha256'):
        raise ValueError(f'{section} has no SHA-256 for its source')
    if src is None or not path.is_file():
        # Existing grouped downloads and first-time sources use manifests.
        # A local manifest cannot override an already recorded source.
        for folder in (base,base/'mint',base/'muscle',base/'mintcivil'):
            manifest=folder/'license.json'
            if not manifest.is_file():
                continue
            rows=json.loads(manifest.read_text(encoding='utf-8-sig'))
            row=next((r for r in rows if r['key']==name),None)
            if row is not None and (folder/row['file']).is_file():
                path=folder/row['file']
                if src is None:
                    src=row
                break
    if src is None:
        raise FileNotFoundError(f'{name}: add the original GLB and its entry in {base}/license.json')
    if not path.is_file():
        raise FileNotFoundError(f'{name}: place {src["download"]} at {path}')
    if not all(src.get(k) for k in ('title','url','license','author','download')) or not src['license'].startswith('CC0'):
        raise ValueError(f'{name}: incomplete CC0 source metadata')
    return src,path


def read(path,expected=None):
    # The uncompressed GLB must be a single indexed triangle mesh. Ignore
    # embedded images. Never open external URIs or import donor scenes.
    raw=path.read_bytes()
    sha=hashlib.sha256(raw).hexdigest()
    if expected is not None and sha!=expected:
        raise ValueError(f'{path}: SHA-256 mismatch, expected {expected}, got {sha}')
    assert raw[:8]==b'glTF\x02\0\0\0' and int.from_bytes(raw[8:12],'little')==len(raw)
    end=20+int.from_bytes(raw[12:16],'little')
    doc=json.loads(raw[20:end])
    assert raw[end+4:end+8]==b'BIN\0' and len(doc['meshes'])==1
    assert doc['nodes']==[{'mesh':0,'name':'Mesh'}]
    prim,=doc['meshes'][0]['primitives']
    assert prim.get('mode',4)==4
    def array(i,n):
        a=doc['accessors'][i]
        v=doc['bufferViews'][a['bufferView']]
        assert 'byteStride' not in v and not v['buffer']
        dtype={5126:'<f4',5123:'<u2',5125:'<u4'}[a['componentType']]
        offset=end+8+v.get('byteOffset',0)+a.get('byteOffset',0)
        return np.frombuffer(raw,dtype,count=n*a['count'],offset=offset).reshape(-1,n)
    pos=array(prim['attributes']['POSITION'],3)[:,[2,0,1]].astype(float)
    faces=array(prim['indices'],1).reshape(-1,3)
    assert np.isfinite(pos).all() and faces.max()<len(pos)
    return pos,faces,sha


def align(pos,c):
    # Undo photographic yaw in the donor scan without introducing shear.
    x,y,z=pos.T
    _,axes=np.linalg.eigh(np.cov(pos[:,:2].T))
    forward=axes[:,-1]
    if forward[0]<0: forward=-forward
    x,y=forward@pos[:,:2].T,forward[0]*y-forward[1]*x
    z=(z-np.quantile(z,.001))/np.ptp(np.quantile(z,[.001,.998]))
    # Discard the two mirrors when finding the maximum width.
    lo,hi=np.quantile(y[(z>.18)&(z<.59)],[.004,.996])
    y=(2*y-lo-hi)/(hi-lo)
    u=(x-x.min())/np.ptp(x)
    rear,front=HUBS[c.name]
    x=np.interp(u,[0,rear,front,1],[-c.L,-c.a,c.a,c.L])
    return np.stack((x,y*c.W,z*c.frame.roof),axis=1)


def scan(c,tree,from_inside):
    # Raycast both sides of every transverse section. Casting outward from
    # inside the solid source stops at the deck, not at a floating wing.
    centre=SPINE*c.frame.roof
    out=np.full((STEPS+1,RAYS+1),np.nan)
    for i,x in enumerate(np.linspace(-c.L,c.L,STEPS+1)):
        mid=V((x,0,centre))
        for j,a in enumerate(np.radians(np.linspace(0,ANGLE,RAYS+1))):
            samples=[]
            for sign in (-1,1):
                d=V((0,sign*np.sin(a),np.cos(a)))
                hit=tree.ray_cast(mid,d,2.) if from_inside else tree.ray_cast(mid+d*2,-d,1.95)
                if hit[0] is not None:
                    r=(hit[0]-mid).dot(d)
                    if r>.055:
                        samples.append(r)
            if samples:
                out[i,j]=sum(samples)/len(samples)
    return out


def fair(delta,mask):
    # Robust smoothing removes facets, UV seams, mirrors and thin
    # accessories. Missing rays have zero weight. Fair along both axes.
    q=np.where(mask,delta,0.)
    w=mask.astype(float)
    for axis in (0,1,0,1,0,1,0,1,0,0):
        def blur(a):
            b=np.pad(a,1,mode='reflect')
            c=np.moveaxis(b,axis,0)
            return np.moveaxis((c[:-2,1:-1]+2*c[1:-1,1:-1]+c[2:,1:-1])*.25,0,axis)
        q,w=blur(q),blur(w)
    return q/np.maximum(.38,w)


def fit(name,src,positions,tri,sha):
    m=Kit()
    c=Coach(m,name)
    hull(c)
    canopy(c)
    faces=[f for f,(mat,*_) in zip(m.faces,m.data) if mat.slot in ('Paint','Glazing')]
    reference=scan(c,BVHTree.FromPolygons(m.vertices,faces),False)
    donor=align(positions,c)
    radii=scan(c,BVHTree.FromPolygons(donor.tolist(),tri.tolist(),all_triangles=True),True)
    valid=np.isfinite(reference+radii)
    # Use the chassis clearance at the tyres rather than copying a static
    # sidewall. Upper door glass and wing crowns still come from the scan.
    angle=np.linspace(0,ANGLE,RAYS+1)[None,:]
    xs=np.linspace(-c.L,c.L,STEPS+1)[:,None]
    wheels=(np.abs(np.abs(xs)-c.a)<c.arch)&(angle>69)
    valid&=~wheels
    assert valid.mean()>.52,(name,valid.mean())
    delta=radii-reference
    limit=np.interp(angle,[0,35,50,65,90,120],[.098,.110,.095,.073,.043,.034])
    # Taper large differences between classes where the donor would cross
    # a suspension hard point or the roof of the passenger compartment.
    disp=limit*np.tanh(delta/limit)
    out=fair(disp,valid)
    out*=.87
    data={k:src[k] for k in ('title','url','license','author','download')}
    assert data['license'].startswith('CC0')
    data.update(sha256=sha,triangles=len(tri),sample_count=int(valid.sum()),
                offset_mm=np.round(out*1000,1).tolist())
    assert np.max(abs(out))>.009 and np.isfinite(out).all()
    print(name,data['title'],valid.mean(),out.min(),out.max(),flush=True)
    text=json.dumps(data,ensure_ascii=False,indent=2)
    # One row per longitudinal station, one column per 5° from 0° to 120°.
    prefix=text.split('"offset_mm":')[0]
    rows=',\n'.join('    '+json.dumps(row) for row in data['offset_mm'])
    (SECTIONS/(name+'.json')).write_text(prefix+'"offset_mm": [\n'+rows+'\n  ]\n}\n',encoding='utf-8')


if __name__=='__main__':
    args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    targets=[name for name in args if name!='--check'] or list(FRAMES)
    # Validate the entire requested set before rewriting any sections.
    inputs=[]
    for key in targets:
        if key not in FRAMES or key not in HUBS:
            raise ValueError(f'Unknown vehicle or missing hub calibration: {key}')
        src,path=source(key)
        positions,tri,sha=read(path,src.get('sha256'))
        if 'triangles' in src and len(tri)!=src['triangles']:
            raise ValueError(f'{key}: expected {src["triangles"]} triangles, got {len(tri)}')
        inputs.append((key,src,positions,tri,sha))
    print(f'Validated {len(inputs)} donor GLBs',flush=True)
    if '--check' not in args:
        init()
        SECTIONS.mkdir(parents=True,exist_ok=True)
        for item in inputs:
            fit(*item)
