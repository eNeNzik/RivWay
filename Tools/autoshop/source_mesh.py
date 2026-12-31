"""Convert pinned artist models to re-usable metric exterior meshes for RivWay.
Run from Tools/prepare_fleet.py. Source files are local, never packaged as-is.
"""
import hashlib
import json
import subprocess
from pathlib import Path

import bpy
import numpy as np
import divo_shell

from kit import ROOT, V, init
from coach import FRAMES, tyre_half, paint, glass, lens, lamp, ice, chrome, metal, steel, carbon, trim, rubber, smoke, cut, piano, mirror, ruby, indicator

HERE = Path(__file__).resolve().parent
WORK = ROOT / "Saved/FleetAM"
SOURCES = json.loads((HERE/'sources.json').read_text(encoding='utf8'))
FINISH_NAMES = 'paint glass lens lamp ice chrome metal steel carbon trim rubber smoke cut piano mirror ruby indicator'.split()
FINISHES = [globals()[label] for label in FINISH_NAMES]

# Material indices refer to first face use in the pinned Blender library.
# Each tuple gives tyre, finish groups and the objects/materials to detach.
# The running gear, cabin controls and lamps must not be baked into the shell.
def recipe(tyre, body, windows, covers, red, white, *, omit=(), remove=(), **groups):
    groups.update(paint=body,glass=windows,lens=covers,lamp=red,ice=white)
    return tyre, groups, set(omit), set(remove)

RECIPES = {
    'STO': recipe(0,[5],[2],[],[],[1],remove=[0,6,7,9,10,11],carbon=[4],piano=[3],steel=[8,13],cut=[12]),
    'Panamera': recipe(4,[0],[1],[],[2],[],omit=[3,6,7],remove=[4],piano=[5]),
    'Divo': divo_shell.body,
    'Leaf': recipe(101,[248],[],[],[222],[244],remove=[101]),
    'Octavia': recipe(6,[8],[17],[15],[19],[14],remove=[0,3,6,9,10,12,18],
        indicator=[1],mirror=[2],rubber=[4],piano=[5,11],chrome=[7],metal=[13]),
    'GT3': recipe(None,[46,107],[1],[52,54],[111],[58,60,61],
        omit=set(range(174))-{1,114,115,119,120,167,168,170,172,173},
        mirror=[47],chrome=[53,56,57,59],piano=[2,5,109],rubber=[48,49],cut=[62,63],ruby=[108,24],steel=[55]),
    'Challenger': recipe(29,[15,30],[1],[16],[17,18],[21,23],omit=[2,3,15,18,19,20,21,22,23,27],
        remove=[2,4,6,10,11,20,26,27,28,29],carbon=[5],piano=[7],steel=[14,22],metal=[8,13]),
    'M4': recipe(22,[13],[10],[7],[8,2],[6],omit=range(72,79),remove=range(18,30),
        carbon=[12,14],piano=[1,3],steel=[4,15,30],cut=[9,17],mirror=[11]),
    'RS5': recipe(7,[1],[],[9],[],[],remove=range(2,9)),
    'Stingray': recipe(16,[9],[3,15],[14,17],[12],[8],omit=[93,101],remove=[10,11,16,18],
        rubber=[0,1,2],steel=[4,5],metal=[6],chrome=[7]),
    'Huayra': recipe(11,[4],[6],[],[15],[17],omit=[63],remove=[9,11,12,13,14],
        piano=[1],cut=[2],mirror=[3],carbon=[7],steel=[10],metal=[16],ruby=[18]),
    'Chiron': recipe(37,[26,32,33,1,20,46],[0],[17],[16],[14,15],omit=range(50,58),
        remove=[25,30,31,34,35,37,38,39,40,41,42,47,48],carbon=[7,24,8,9,10,11,18,19],
        mirror=[2],steel=[6,43],metal=[27],cut=[13]),
    'M750': recipe(4,[8],[9],[10],[13,14],[11],omit=[0,2,4],remove=[0,4,6,12],
        steel=[1],piano=[7],indicator=[5],mirror=[15]),
    'M5': recipe(1,[14],[0],[12,22],[23],[15,19],omit=[1,4,6,7,12,13,18,19],
        remove=[1,2,4,5,9],carbon=[7],chrome=[8,16],metal=[10],indicator=[13,17]),
    'RS6': recipe(7,[3],[0],[12,26],[27],[14,17],omit=[4,5,6,7,8,9,10,11,12,18,19,21,22],
        chrome=[1,13],metal=[18],piano=[5],rubber=[4],ruby=[28]),
    'ZR1': recipe(6,[5],[2,3],[15,16,19,31],[12,17],[28],omit=[*range(7,11),*range(12,16),*range(21,25)],
        remove=[6,8,11,23,24,25,26,27,34],chrome=[7],piano=[1],steel=[10,21,35],ruby=[13,14,20],indicator=[32,33]),
    'F812': recipe(12,[4,18],[3],[16],[22,31],[],omit=[*range(8,12),*range(18,22)],
        remove=[1,10,12,13,14,26,27,28,30],piano=[5,6,8,11,29],cut=[7],chrome=[15],metal=[21,24],carbon=[25]),
    'Charger': recipe(17,[1],[6,14],[10,11],[5],[8,20],remove=[0,16,17,18,19,21,22,23,24],
        piano=[4,15],steel=[7,9],metal=[12],ruby=[13]),
    'Senna': recipe(None,[5],[7],[0],[11],[8],remove=[13,14,15,16,17,18,19],
        rubber=[1],metal=[4],steel=[3],carbon=[20],indicator=[6]),
}

def load(key):
    init()
    row = SOURCES[key]
    path = WORK/'src'/(key+('.glb' if row['url'].endswith('.glb') else '.blend'))
    assert hashlib.file_digest(path.open('rb'),'sha256').hexdigest()==row['sha256'], path
    if path.suffix=='.glb':
        bpy.context.scene.unit_settings.scale_length=1
        bpy.ops.import_scene.gltf(filepath=str(path))
        objects=list(bpy.context.scene.objects)
    else:
        with bpy.data.libraries.load(str(path), link=False) as (source, dest):
            dest.objects=list(source.objects)
        objects=[o for o in dest.objects if o]
        for obj in objects:
            bpy.context.scene.collection.objects.link(obj)
    for obj in objects:
        for modifier in obj.modifiers:
            if modifier.type=='SUBSURF':
                modifier.levels=int(obj.type=='MESH' and len(obj.data.polygons)<30000)
    return objects

def rs5_panels(points, triangles, attrs):
    # The atlas combines seals, glass and interior trim. Flood whole surface
    # islands from the pinned source, so the sill follows the actual edges
    # even across the large triangles at the bottom of the windshield.
    if len(points)<12000:
        return
    labels=np.arange(len(points),dtype=np.int32)
    while True:
        before=labels.copy()
        edge_min=labels[triangles].min(axis=1)
        for i in range(3):
            np.minimum.at(labels,triangles[:,i],edge_min)
        labels=labels[labels]
        if np.array_equal(labels,before):
            break
    regions=labels[triangles[:,0]]
    glass_seeds=[11196,11392,11559,11742]
    if not np.array_equal(labels[glass_seeds],glass_seeds):
        return
    attrs[np.isin(regions,glass_seeds)]=1
    # The single atlas contains separate physical light guides, projector
    # discs and rear lenses. Use the artist's islands under the clear cover.
    attrs[np.isin(regions,[1518,2035])]=3
    attrs[np.isin(regions,[7836,10468,7964,10596,7989,10621])]=4
    attrs[np.isin(regions,[13344,13814,13514,13984,13222,13692])]=5
    attrs[np.isin(regions,[42156,42577,10767])]=13

def raw(key):
    if callable(RECIPES[key]):
        return RECIPES[key](WORK/'src', SOURCES, FINISH_NAMES)
    objects=load(key)
    graph=bpy.context.evaluated_depsgraph_get()
    tyre,groups,omit,remove=RECIPES[key]
    palette={i:FINISHES.index(globals()[label]) for label,ids in groups.items() for i in ids}
    transform=np.array([[0,-1,0],[-1,0,0],[0,0,1]],np.float32)
    if key=='Panamera':
        transform=np.array([[0,1,0],[1,0,0],[0,0,1]],np.float32)
    if key in ['M5','RS6','Charger']:
        transform=np.diag([-1,1,1]).astype(np.float32)
    if key=='Leaf':
        transform=np.diag([1,-1,1]).astype(np.float32)
    names={}
    running=[]
    offset=0
    xyz=[]; indices=[]; pigments=[]
    number=-1
    for obj in objects:
        if obj.type!='MESH': continue
        e=obj.evaluated_get(graph)
        mesh=e.data
        if not len(mesh.polygons): continue
        number+=1
        materials=[s.material.name if s.material else 'NONE' for s in obj.material_slots] or ['NONE']
        ids=np.empty(len(mesh.polygons),np.int32)
        mesh.polygons.foreach_get('material_index',ids)
        ids=np.clip(ids,0,len(materials)-1)
        lookup=np.zeros(len(materials),np.int32)
        for j in np.flatnonzero(np.bincount(ids)):
            lookup[j]=names.setdefault(materials[j],len(names))
        ids=lookup[ids]
        if number in omit and tyre not in ids: continue
        verts=np.empty(len(mesh.vertices)*3,np.float32)
        mesh.vertices.foreach_get('co',verts)
        matrix=transform @ np.array(e.matrix_world,np.float32)[:3,:]
        p=verts.reshape(-1,3) @ matrix[:,:3].T + matrix[:,3]
        t=np.empty(len(mesh.loop_triangles)*3,np.int32)
        mesh.loop_triangles.foreach_get('vertices',t)
        t=t.reshape(-1,3)
        if np.linalg.det(matrix[:,:3])<0: t=t[:,::-1]
        poly=np.empty(len(t),np.int32)
        mesh.loop_triangles.foreach_get('polygon_index',poly)
        ids=ids[poly]
        if key=='Leaf':
            # The single material uses six byte colours for its finish mask.
            color=mesh.color_attributes[0]
            rgba=np.empty(len(color.data)*4,np.float32)
            color.data.foreach_get('color',rgba)
            assert color.domain=='CORNER' and len(rgba)==12*len(poly)
            ids=np.rint(255*rgba[::12]**(1/2.2)).astype(np.int32)
        if key=='Octavia':
            # The file stores Combi panels exactly 20 m behind the liftback.
            # Retain the shared floor, front doors and forward shell.
            alternate=p[:,0]<-10
            p[alternate,0]+=20
            x,y,z=p[t].mean(1).T
            rear=(x<-1.49)&(z>.692)
            replace=rear|((x<-3.15)&(z>.262))|((x<-.29)&(z>.88)&(ids==8))
            replace|=(ids==5)&(x<-.42)&(z>.77)
            replace|=(ids==19)&(z>.32)
            variant=alternate[t[:,0]]
            valid=(variant|~replace)&(z<1.5)
            valid&=~(variant&(ids==8)&(z<.69)&(x>-2.97))
            # Recess the shared quarter-panel return behind the new skin.
            inner=(~alternate)&(p[:,0]<-2.94)&(p[:,0]>-3.25)&(p[:,2]<.72)
            p[inner,1]*=.994
            t=t[valid]; ids=ids[valid]
        if tyre is not None and tyre in ids:
            running.append(p[t[ids==tyre].ravel()])
        if number in omit: continue
        keep=~np.isin(ids,list(remove))
        if not keep.any(): continue
        ids=ids[keep]; t=t[keep]
        attrs=np.array([palette.get(i,9) for i in range(max(256,len(names)))],np.int32)[ids]
        if key=='Leaf':
            pts=p[t].mean(1)
            x,y,z=pts.T
            attrs[(ids==87)&(z>21.91)&(x<-69.25)&(x>-72.63)&(z<22.435)]=1
            attrs[(ids==251)&(z<21.65)]=7
        if key=='Octavia':
            pts=p[t].mean(1)
            attrs[(ids==19)&(pts[:,2]<.72)]=15
            attrs[(ids==14)&(pts[:,2]<.4)]=7
        if key=='M4' and number not in (26,27,61): attrs[ids==10]=2
        if key=='RS5' and 0 in ids:
            rs5_panels(p,t,attrs)
        if key=='Panamera':
            # Native DRLs, rear strip and outer window covers are separate faces.
            px,py,pz=p[t].mean(1).T
            if number==1: attrs[pz<3.5]=2
            if number==2:
                attrs[pz<3.0]=11
                attrs[px>16]=4
            if number==5:
                # Sample the pinned blue body atlas separately from lamps,
                # ducts, sills and bright trim sharing its material slot.
                mat=obj.material_slots[0].material
                shader=next(n for n in mat.node_tree.nodes if n.type=='BSDF_PRINCIPLED')
                img=shader.inputs['Base Color'].links[0].from_node.image
                uv=np.empty(2*len(mesh.loops),np.float32)
                mesh.uv_layers.active.data.foreach_get('uv',uv)
                uv=uv.reshape(-1,3,2).mean(1)%1.
                w,h=img.size
                pixels=np.empty(4*w*h,np.float32)
                img.pixels.foreach_get(pixels)
                u,v=(uv*np.array([w,h])).astype(int).T
                red,green,blue=pixels.reshape(h,w,4)[v,u,:3].T
                attrs[(blue>.4)&(blue>red*2)&(blue>green*1.12)]=0
                attrs[(red>.115)&(green>.112)&(blue>.11)]=6
                attrs[(red>.035)&(green<red*.52)&(px<3.7)]=15
                attrs[(red<.004)&(blue<.004)]=11
                attrs[(px>12.4)&(px<12.88)&(abs(py-112.102)>3.28)&(red>.18)]=13
        if key=='STO':
            xx,yy,zz=p[t].mean(1).T
            attrs[(ids==1)&(xx<0)]=3
            attrs[(ids==2)&(np.abs(xx)>1.4)]=2
            attrs[(ids==3)&(np.abs(yy)>1.)&(xx<.545)]=14
            attrs[(ids==8)&(xx<-.94)]=6
            if number in (6,11,15):
                keep=~(((np.abs(yy)<.74)&(xx>-.69)&(xx<.94)&(zz>.21)&(zz<1.08))|(zz<.076))
                t=t[keep]; attrs=attrs[keep]
        xyz.append(p); indices.append(t+offset); pigments.append(attrs)
        offset+=len(p)
    p=np.concatenate(xyz); t=np.concatenate(indices); attrs=np.concatenate(pigments)
    if tyre is None:
        if key=='GT3': return p,t,attrs,(-1.236,1.201,-.0016,-.0028)
        if key=='Senna': return p,t,attrs,(-2.048,1.752,0.,0.)
        raise ValueError(key)
    wheels=np.concatenate(running)
    lo=wheels.min(0); hi=wheels.max(0); mid=(lo+hi)*.5
    if key=='M750':
        # The library's rear wheel group is offset from its actual arch.
        return p,t,attrs,(-1.043,1.414,mid[1],lo[2])
    def center(a): return (a.min()+a.max())*.5
    return p,t,attrs,(center(wheels[wheels[:,0]<mid[0],0]),center(wheels[wheels[:,0]>mid[0],0]),mid[1],lo[2])

def senna_lights(p,t,a):
    # The artist used a single emissive material for the entire headlamp.
    # Separate the six optical cups on each side from their common bezel.
    front=np.flatnonzero((a==4)&(p[t,0].mean(1)>1.6))
    tri=t[front]
    pts=p[tri]
    x,y,z=pts.mean(1).T
    hi=z>.5
    _,local=np.unique(tri[hi],return_inverse=True)
    local=local.reshape(-1,3)
    labels=np.arange(local.max()+1)
    while True:
        before=labels.copy()
        first=labels[local].min(1)
        for j in range(3):
            np.minimum.at(labels,local[:,j],first)
        labels=labels[labels]
        if np.array_equal(labels,before):
            break
    islands=labels[local[:,0]]
    count=np.bincount(islands)[islands]
    assert (count==200).sum()==2*6*200
    u,v,w=pts.transpose(1,0,2)
    normals=np.cross(v-u,w-u)
    normals/=np.maximum(np.linalg.norm(normals,axis=1)[:,None],1.e-10)
    a[front[hi]]=np.where(count>200,FINISH_NAMES.index('piano'),FINISH_NAMES.index('smoke'))
    a[front[hi][(count==200)&(normals[hi,0]>.52)]]=FINISH_NAMES.index('ice')
    # The lower unit combines a continuous guide and five reflector
    # segments above a dark separator. Follow its rising outer edge.
    reflector=(~hi)&(z>.43+.082*(np.abs(y)-.62))
    a[front[reflector]]=FINISH_NAMES.index('metal')

def fit(key):
    f=FRAMES[key]
    p,t,a,(rear,front,axis,ground)=raw(key)
    pts=p[t.ravel()]
    low=pts.min(0); high=pts.max(0)
    print('FITTING',key,low,high,rear,front,axis,ground,flush=True)
    x,y,z=p.T
    z-=ground
    z*=f.roof/(high[2]-ground)
    y-=axis
    band=pts[(pts[:,2]-ground)<.59*(high[2]-ground)]
    width=np.percentile(np.abs(band[:,1]-axis),99.95)
    y*=f.width/width
    # Keep a continuously varying slope between wheel centres and bumpers.
    x-=(rear+front)/2
    scale=2*f.axle/(front-rear)
    x*=scale
    for sign,end in ((-1,low[0]),(1,high[0])):
        stop=sign*(end-(front+rear)/2)*scale
        u=np.clip((sign*x-f.axle)/(stop-f.axle),0,1)
        x+=sign*(f.half-stop)*u*u*(3-2*u)
    if key=='Huayra':
        pts=p[t].mean(1)
        a[(a==1)&((pts[:,2]<.66)|(abs(pts[:,0])>1.62))]=2
    if key=='Senna':
        a[(a==4)&(p[t,0].mean(1)<0)]=3
    if key=='F812':
        # The LED chips and two projector bowls behind the separate front
        # covers share chrome with the side mirrors and the rear badging.
        px,py,pz=p[t].mean(1).T
        a[(a==5)&(px>1.63)&(abs(py)>.62)&(pz>.61)]=4
    if key=='Octavia':
        # Keep the high-mounted stop lamp and activate the actual wagon
        # corner lenses. The lower reflectors remain unlit ruby trim.
        px,py,pz=p[t].mean(1).T
        a[(a==15)&(px<-1.85)&(abs(py)>.54)&(pz>.66)]=3
    # The game draws both sides of a pane. A second, inward-facing copy
    # from a solidified Blender shell would apply the film twice.
    glazing=np.flatnonzero(a==1)
    assert len(glazing)>0,key
    panes=p[t[glazing]]
    normals=np.cross(panes[:,1]-panes[:,0],panes[:,2]-panes[:,0])
    centre=panes.mean(1)
    centre[:,2]-=.745
    centre[:,0]*=.65
    inward=np.sum(normals*centre,axis=1)<0
    if key in {'GT3','M4','Huayra','Chiron','ZR1','Senna','M5','Challenger','RS6','Divo','STO','Panamera'}:
        # Preserve enclosed side windows which have only one layer. Test
        # the actual two faces locally rather than cutting by position.
        from mathutils.bvhtree import BVHTree
        tree=BVHTree.FromPolygons(p.tolist(),t[glazing[~inward]].tolist(),all_triangles=True)
        keep=np.ones(len(t),dtype=bool)
        for j in np.flatnonzero(inward):
            point=panes[j].mean(0)
            hit,direction,_,distance=tree.find_nearest(point,.026)
            if hit is not None and direction.dot(V(normals[j]).normalized())<-.84:
                keep[glazing[j]]=False
            else:
                t[glazing[j]]=t[glazing[j],::-1]
        t=t[keep]; a=a[keep]
    else:
        t[glazing[inward]]=t[glazing[inward],::-1]
    # Discard wheel hardware which shares the body's material assignment.
    dx=abs(x)-f.axle
    dz=z-f.tyre
    radial=np.hypot(dx,dz)
    near=abs(y)>f.track-tyre_half(f)-.09
    hidden=near & (radial<f.tyre*.97)
    keep=~hidden[t].all(1)
    t=t[keep]; a=a[keep]
    clearance=f.tyre+.022
    move=near & (radial<clearance) & (radial>f.tyre*.72)
    k=clearance/radial[move]-1
    x[move]+=np.sign(x[move])*dx[move]*k
    z[move]+=dz[move]*k
    # Weld UV splits at micrometre tolerance before reducing the topology.
    used,inv=np.unique(t.ravel(),return_inverse=True)
    _,unique,remap=np.unique(np.rint(p[used]*1e5).astype('i4'),axis=0,return_index=True,return_inverse=True)
    p=p[used[unique]]
    t=remap[inv].reshape(-1,3).astype('u4')
    if key=='Senna':
        senna_lights(p,t,a)
    return p,t,a

def prepare(key):
    p,t,a=fit(key)
    folder=WORK/key
    folder.mkdir(exist_ok=True)
    p.astype('f4').tofile(folder/'xyz.bin')
    order=np.argsort(a)
    t[order].tofile(folder/'indices.bin')
    # Keep the narrow guides and clear covers at full precision up close.
    # Independent simplification can push dark backing through a lens.
    optical={'ice','lens','smoke'} if key in ('Divo','Senna') else set()
    groups=[(i,int(n)*3,FINISH_NAMES[i] in optical) for i,n in enumerate(np.bincount(a)) if n]
    (folder/'groups.json').write_text(json.dumps(groups))
    print('GROUPS',key,groups,flush=True)
    subprocess.run(['node',str(HERE/'reduce.mjs'),str(folder),
                    str(WORK/'node_modules/meshoptimizer/meshopt_simplifier.module.js')],check=True)

def geometry(key,lod):
    folder=WORK/key
    p=np.fromfile(folder/'xyz.bin','f4').reshape(-1,3)
    raw=np.fromfile(folder/f'{lod}.bin','u4')
    cursor=0
    rows=[]; groups=[]
    while cursor<len(raw):
        slot,size=map(int,raw[cursor:cursor+2])
        cursor+=2
        t=raw[cursor:cursor+size].reshape(-1,3)
        cursor+=size
        rows.append(t); groups.append(np.full(len(t),slot,'i4'))
    t=np.concatenate(rows); a=np.concatenate(groups)
    corners=p[t]
    d=corners[:,1]-corners[:,0]; e=corners[:,2]-corners[:,0]
    area=np.linalg.norm(np.cross(d,e),axis=1)
    longest=np.maximum.reduce([np.sum(r*r,1) for r in (d,e,d-e)])
    valid=area>np.maximum(.001*longest,2e-9)
    # Collapsed coincident surfaces can produce repeated triangles.
    t=t[valid]; a=a[valid]
    _,take=np.unique(np.sort(t,axis=1),axis=0,return_index=True)
    take.sort()
    used,ix=np.unique(t[take].ravel(),return_inverse=True)
    return p[used],ix.reshape(-1,3),a[take]
