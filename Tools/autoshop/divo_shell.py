"""Assemble the six CC BY Divo panels using their shared registration mark.

The pinned Collada conversions contain thousands of tiny grille meshes.
Read their indexed triangle lists in bulk before creating the Blender mesh.
"""
import hashlib
import json
import struct

import numpy as np

# Source material index -> label in source_mesh.FINISHES. The door glass
# and the clear headlamp covers must remain separate for the tint slider.
SURFACES = {
    'Divo02': 'carbon trim steel rubber paint piano chrome glass trim cut chrome',
    'Divo08': 'cut ruby rubber trim piano cut ruby carbon smoke steel piano lens ice cut',
    'Divo09': 'cut cut trim rubber chrome trim trim carbon metal mirror paint carbon glass cut',
    'Divo10': 'cut cut trim rubber chrome trim trim carbon metal mirror paint carbon glass cut',
    'Divo13': 'cut steel cut rubber piano carbon cut',
    'Divo16': 'steel cut steel cut metal cut cut',
}


def panel(path, digest):
    raw = path.read_bytes()
    if hashlib.sha256(raw).hexdigest() != digest:
        raise ValueError(f'Unexpected Divo part revision: {path}')
    size = struct.unpack_from('<I', raw, 12)[0]
    gltf = json.loads(raw[20:20+size])
    data = memoryview(raw)[28+size:]

    def read(index, width):
        accessor = gltf['accessors'][index]
        view = gltf['bufferViews'][accessor['bufferView']]
        dtype = {5126: '<f4', 5123: '<u2', 5125: '<u4', 5121: 'u1'}[accessor['componentType']]
        assert view['buffer'] == 0 and 'sparse' not in accessor
        assert view.get('byteStride') in (None, np.dtype(dtype).itemsize*width)
        offset = view.get('byteOffset', 0) + accessor.get('byteOffset', 0)
        return np.frombuffer(data, dtype, accessor['count']*width, offset).reshape(-1, width)

    vertices, faces, slots = [], [], []
    count = 0

    def visit(index, parent):
        nonlocal count
        node = gltf['nodes'][index]
        assert not {'rotation', 'translation', 'scale'}.intersection(node)
        world = parent
        if 'matrix' in node:
            world = parent @ np.reshape(node['matrix'], (4, 4)).T
        for child in node.get('children', []):
            visit(child, world)
        if 'mesh' not in node:
            return
        for primitive in gltf['meshes'][node['mesh']]['primitives']:
            if primitive.get('mode', 4) != 4:
                continue  # Some parts also carry wire outlines.
            pts = read(primitive['attributes']['POSITION'], 3)
            indices = read(primitive['indices'], 1).reshape(-1, 3).astype(np.int32)
            if np.linalg.det(world[:3, :3]) < 0:
                indices = indices[:, ::-1]
            vertices.append(pts @ world[:3, :3].T + world[:3, 3])
            faces.append(indices+count)
            slots.append(np.full(len(indices), primitive['material'], np.int32))
            count += len(pts)

    for node in gltf['scenes'][gltf.get('scene', 0)]['nodes']:
        visit(node, np.eye(4))
    p, t, a = np.vstack(vertices)*1000, np.vstack(faces), np.concatenate(slots)
    marker = p[t, 1].max(1) < .2
    assert marker.sum() == 4  # double-sided quad
    corners = p[t[marker].ravel()]
    p -= (corners.min(0)+corners.max(0))*.5
    return p, t[~marker], a[~marker]


def body(folder, records, finishes):
    vertices, triangles, pigments = [], [], []
    offset = 0
    for key, materials in SURFACES.items():
        p, t, a = panel(folder/(key+'.glb'), records[key]['sha256'])
        slots = np.array([finishes.index(name) for name in materials.split()], np.int32)[a]
        # These are physical light elements below clear outer lenses.
        if key == 'Divo08':
            _, height, x = p[t].mean(1).T
            slots[(a == 9) & (x > 115) & (height < 53)] = finishes.index('ice')
            # Light only the tips of the individual fins. The grille backing
            # and fins' reverse faces share the shape but are not emitters.
            slots[(a == 6) & (height > 39)] = finishes.index('piano')
            red = (a == 4) & (x < -154) & (height > 40)
            u, v, w = p[t[red]].transpose(1, 0, 2)
            normal = np.cross(v-u, w-u)
            slots[red] = np.where(normal[:,2] < -.74*np.linalg.norm(normal, axis=1),
                                  finishes.index('lamp'), finishes.index('ruby'))
            slots[(a == 11) & (x < 0)] = finishes.index('ruby')
        if key in ('Divo09','Divo10','Divo13','Divo16'):
            # Discard the isolated locator triangle below the right door.
            keep = np.linalg.norm(p[t].mean(1)-[65.35, 16.9, 56.2], axis=1) > .45
            t, slots = t[keep], slots[keep]
        vertices.append(p[:, [2, 0, 1]])
        triangles.append(t+offset)
        pigments.append(slots)
        offset += len(p)
    p = np.vstack(vertices).astype(np.float32)
    t = np.vstack(triangles)
    a = np.concatenate(pigments)
    # Wheel centres on the measured front and rear arch loops.
    return p, t, a, (-117.9, 98.75, 0., 0.)
