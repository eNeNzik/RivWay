"""Add contact resolution to the exported AM fleet without reshaping its panels.

blender -b --factory-startup --disable-autoexec --python-exit-code 1 \
    -P Tools/dense_panels.py -- [M4 F8 ...]

The input remains in Saved/Scenery. Outputs and sidecars go to Saved/Dense.
Coordinates in these binary FBXs are centimetres in the axle frame.
"""
import argparse
import json
from pathlib import Path
import re
import shutil
import sys

import numpy as np
from io_scene_fbx import parse_fbx, encode_bin


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT/'Saved/Scenery/Vehicles'
DEST = ROOT/'Saved/Dense/Vehicles'
NEXT = [1, 2, 0]
ATTRIBUTES = {
    b'LayerElementNormal': (b'Normals', b'NormalsIndex', 3),
    b'LayerElementBinormal': (b'Binormals', None, 3),
    b'LayerElementTangent': (b'Tangents', None, 3),
    b'LayerElementUV': (b'UV', b'UVIndex', 2),
    b'LayerElementColor': (b'Colors', b'ColorIndex', 4),
}
TYPES = dict(zip('BCZYILFDRSilfdbc', (
    'bool','char','int8','int16','int32','int64','float32','float64','bytes','string',
    'int32_array','int64_array','float32_array','float64_array','bool_array','byte_array')))


def child(node, name):
    return next(c for c in node.elems if c.id == name)


def encode(node):
    result = encode_bin.FBXElem(node.id)
    for code, value in zip(node.props_type, node.props):
        getattr(result, 'add_'+TYPES[chr(code)])(value)
    result.elems = [encode(item) for item in node.elems]
    return result


def edge_key(a, b):
    return (np.minimum(a,b).astype(np.int64) << 32) | np.maximum(a,b)


def geometry(root):
    meshes = [g for g in child(root,b'Objects').elems if g.id == b'Geometry']
    assert len(meshes) == 1 and meshes[0].props[2] == b'Mesh'
    return meshes[0]


def read(geo):
    xyz = np.asarray(child(geo,b'Vertices').props[0]).reshape(-1,3)
    tri = np.array(child(geo,b'PolygonVertexIndex').props[0]).reshape(-1,3)
    assert (tri[:,2]<0).all() and (tri[:,:2]>=0).all()
    tri[:,2] = ~tri[:,2]
    material = np.asarray(child(child(geo,b'LayerElementMaterial'),b'Materials').props[0])
    assert len(tri)==len(material)
    return xyz, tri, material


def templates():
    # Local triangle corners 0..2, edge midpoints 3..5. Split both faces
    # sharing an edge, including across UV cuts or separate material slots.
    out = {7:[[0,3,5],[3,1,4],[5,4,2],[3,4,5]]}
    for i in range(3):
        a,b,c = i,(i+1)%3,(i+2)%3
        x,y = a+3,b+3
        out[1<<a] = [[a,x,c],[x,b,c]]
        two = (1<<a)|(1<<b)
        out[two] = [[x,b,y],[a,x,c],[x,y,c]]
        out[two+8] = [[x,b,y],[a,x,y],[a,y,c]]
    return out


PATTERNS = templates()


def length2(x):
    return np.einsum('...j,...j->...',x,x)


def refine(xyz, original, body, limit):
    # An FBX may split the same physical seam into two vertex streams.
    # Quantisation is for matching edges only. Never weld the originals.
    key = np.rint(xyz*1e4).astype('<i4').view('V12').reshape(-1)
    same = np.unique(key, return_inverse=True)[1].reshape(-1).astype(np.int32)
    extent = np.max(np.abs(xyz),axis=0)
    # Use a constant target throughout each original triangle. Reclassifying
    # a narrow strip at its new midpoints can alternate between two limits.
    bound = np.abs(xyz[original]).max(axis=1)
    outside = ((bound[:,0]>extent[0]*.77) | (bound[:,1]>extent[1]*.73)) & (bound[:,2]>16.)
    targets = np.where(body,limit,np.where(outside,limit*1.45,limit*3.6))
    tri = original
    parent = np.arange(len(tri),dtype=np.int32)
    loops = np.arange(tri.size,dtype=np.int32).reshape(-1,3)
    count = loops.size
    ready, blends = [], []
    for level in range(14):
        a = xyz[tri]
        b = a[:,NEXT]
        mid = (a+b)*.5
        dist = length2(b-a)
        # Retain long spans on hidden cabin and floor trim. Fascias, sills
        # and outer bumpers on the common Coach slot follow the skin.
        target = targets[parent,None]
        candidates = dist>limit*limit
        selected = dist>target*target
        if not selected.any():
            ready.append((tri,loops,parent))
            break
        ids = same[tri]
        edges = edge_key(ids[candidates],ids[:,NEXT][candidates])
        # Copy a required cut to *all* other faces along the same edge.
        selected[candidates] = np.isin(edges,edges[selected[candidates]])
        cut = (selected @ np.array([1,2,4],np.int32))
        # For two marked edges, reduce thin triangles by choosing the
        # shorter of the two diagonals in the remaining quadrilateral.
        for i in range(3):
            j,k = (i+1)%3,(i+2)%3
            faces = np.flatnonzero(cut==((1<<i)|(1<<j)))
            first = length2(a[faces,k]-mid[faces,i])
            second = length2(a[faces,i]-mid[faces,j])
            cut[faces[second<first]] += 8
        keep = cut==0
        ready.append((tri[keep],loops[keep],parent[keep]))
        # Share a geometric midpoint only for topologically shared edges.
        # Loop attributes remain per face so hard lines and UVs survive.
        keys = edge_key(tri[selected],tri[:,NEXT][selected])
        _,first,inverse = np.unique(keys,return_index=True,return_inverse=True)
        v = np.zeros_like(tri)
        v[selected] = len(xyz)+inverse.reshape(-1)
        m = np.zeros_like(tri)
        m[selected] = np.arange(count,count+len(keys),dtype=np.int32)
        count += len(keys)
        blends.append((loops[selected], loops[:,NEXT][selected]))
        geometric = edge_key(ids[selected],ids[:,NEXT][selected])[first]
        same = np.concatenate((same,len(xyz)+np.unique(geometric,return_inverse=True)[1].reshape(-1).astype(np.int32)))
        xyz = np.concatenate((xyz,mid[selected][first]))
        verts, corners = np.hstack((tri,v)), np.hstack((loops,m))
        children = []
        for code, pattern in PATTERNS.items():
            rows = np.flatnonzero(cut==code)
            if rows.size:
                children.append((verts[rows][:,pattern].reshape(-1,3),
                                 corners[rows][:,pattern].reshape(-1,3),
                                 np.repeat(parent[rows],len(pattern))))
        tri,loops,parent = map(np.concatenate,zip(*children))
    else:
        raise RuntimeError('edge refinement did not converge')
    tri,loops,parent = map(np.concatenate,zip(*ready))
    order = np.argsort(parent,kind='stable')
    return xyz,tri[order],loops[order].ravel(),parent[order],blends


def interpolate(layer, source_count, remap, blends):
    attr, index, width = ATTRIBUTES[layer.id]
    data = child(layer,attr)
    original = np.asarray(data.props[0]).reshape(-1,width)
    assert child(layer,b'MappingInformationType').props==[b'ByPolygonVertex']
    if index:
        stream = child(layer,index)
        ids = np.asarray(stream.props[0])
        assert len(ids)==source_count
    else:
        assert len(original)==source_count
    # Each new corner is exactly between its two parents. Interpolate
    # source normal/tangent bases independently of face smoothing groups.
    extra_count = sum(len(a) for a,_ in blends)
    values = np.empty((len(original)+extra_count,width),dtype=np.float64)
    values[:len(original)] = original
    head = len(original)
    if index:
        mapping = np.empty(source_count+extra_count,dtype=np.int32)
        mapping[:source_count] = ids
    cursor = source_count
    for a,b in blends:
        if index:
            left,right = mapping[a],mapping[b]
            equal = left==right
            new_ids = mapping[cursor:cursor+len(a)]
            cursor += len(a)
            new_ids[equal] = left[equal]
            key,inv = np.unique(edge_key(left[~equal],right[~equal]),return_inverse=True)
            new_ids[~equal] = head+inv.reshape(-1)
            a,b = key>>32,key&0xffffffff
        row = (values[a]+values[b])*.5
        if width==3:
            length = np.sqrt(length2(row))
            valid = length>1e-8
            row[valid] /= length[valid,None]
            row[~valid] = values[a[~valid]]
        values[head:head+len(row)] = row
        head += len(row)
    if index:
        stream.props[0] = mapping[remap]
        data.props[0] = values[:head].ravel()
    else:
        data.props[0] = values[remap].ravel()


def build(path, limit):
    root,ver = parse_fbx.parse(str(path))
    geo = geometry(root)
    xyz,tri,materials = read(geo)
    info = json.loads(path.with_suffix('.json').read_text())
    assert len(tri)==info['tris']
    body = materials!=info['slots'].index('Coach')
    vertices,faces,remap,parent,blends = refine(xyz,tri,body,limit)
    assert (vertices.min(axis=0)==xyz.min(axis=0)).all()
    assert (vertices.max(axis=0)==xyz.max(axis=0)).all()
    peak = np.sqrt(length2(vertices[faces]-vertices[faces[:,NEXT]])[body[parent]].max())
    assert peak<=limit+1e-5,(path,peak)
    # Ensure no reversed, lost or inflated pieces on thin panels.
    def cross(p):
        return np.cross(p[:,1]-p[:,0],p[:,2]-p[:,0])
    src = cross(xyz[tri])
    dst = cross(vertices[faces])
    assert np.min(np.einsum('ij,ij->i',dst,src[parent]))>=-1e-8
    totals = np.bincount(parent,weights=np.sqrt(length2(dst)))
    assert np.allclose(totals,np.sqrt(length2(src)),rtol=1e-6,atol=1e-7)
    for layer in geo.elems:
        if layer.id in ATTRIBUTES:
            interpolate(layer,tri.size,remap,blends)
        elif layer.id in (b'LayerElementMaterial',b'LayerElementSmoothing'):
            key = b'Materials' if layer.id==b'LayerElementMaterial' else b'Smoothing'
            stream = child(layer,key)
            stream.props[0] = np.asarray(stream.props[0])[parent]
        elif layer.id.startswith(b'LayerElement'):
            raise ValueError(layer.id)
    child(geo,b'Vertices').props[0] = vertices.ravel()
    keys = edge_key(faces,faces[:,NEXT])
    child(geo,b'Edges').props[0] = np.sort(np.unique(keys,return_index=True)[1]).astype(np.int32)
    faces[:,2] = ~faces[:,2]
    child(geo,b'PolygonVertexIndex').props[0] = faces.ravel()
    out = DEST/path.name
    with encode_bin.FBXElem.enable_multithreading_cm():
        encoded = encode(root)
    encode_bin.write(str(out),encoded,ver)
    info['tris'] = len(faces)
    out.with_suffix('.json').write_text(json.dumps(info,indent=2)+'\n',encoding='utf-8')
    print(f'{path.stem} {len(tri)} -> {len(faces)}  +{100*(len(faces)/len(tri)-1):.1f}%  panel max {peak:.2f} cm',flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('names',nargs='*')
    args = parser.parse_args(sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else [])
    roster = []
    for file in ('Garage.h','CivilFleet.h'):
        roster.extend(re.findall(r'^\s*\{"[^"]+","[^"]+","(\w+)",\d{4},',
                                 (ROOT/'Source/RivWay'/file).read_text(encoding='utf-8'),re.M))
    assert len(roster)==len(set(roster))==30
    assert set(args.names)<=set(roster)
    DEST.mkdir(parents=True,exist_ok=True)
    names = args.names or roster
    for name in names:
        for level,limit in enumerate((8.,15.,None,None)):
            lod = '_LOD'+str(level) if level else ''
            if name=='Revuelto':
                for ext in ('.fbx','.json'):
                    wheel=SOURCE/('SM_WheelRevueltoAM'+lod+ext)
                    shutil.copyfile(wheel,DEST/wheel.name)
            path = SOURCE/('SM_'+name+'AM'+lod+'.fbx')
            if limit:
                build(path,limit)
            else:
                for f in (path,path.with_suffix('.json')):
                    shutil.copyfile(f,DEST/f.name)
    print('RIVWAY DENSE PANELS PASS',len(names))


if __name__=='__main__':
    main()
