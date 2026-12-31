"""Run in Blender with -b --factory-startup -P Tests/PanelDensityTests.py."""

from pathlib import Path
import sys

import numpy as np
from io_scene_fbx.parse_fbx import FBXElem

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'Tools'))
from dense_panels import child, interpolate, refine


def channel(kind, stream, data, index=None):
    def pair(key, value):
        return FBXElem(key, [value], None, [])
    fields = [pair(b'MappingInformationType', b'ByPolygonVertex'), pair(stream, data.ravel())]
    if index:
        fields.append(pair(index, np.arange(len(data), dtype=np.int32)))
    return FBXElem(kind, [], None, fields)


def seam(duplicate, length):
    # The two adjacent triangles use different UV islands, tangent frames
    # and resolution targets. Repeat with both split and shared control points.
    original = np.array([[0., 0., 0.], [length, 0., 0.], [6., 21., 0.],
                         [0., 0., 0.], [length, 0., 0.], [44., -10., 0.]])
    tri = np.array([[0, 1, 2], [4, 3, 5] if duplicate else [1, 0, 5]], dtype=np.int32)
    xyz, faces, corners, owners, blends = refine(original, tri, np.array([True, False]), 8.)
    p = xyz[faces]
    lengths = np.linalg.norm(p-np.roll(p, 1, axis=1), axis=2)
    assert lengths[owners==0].max()<=8.
    assert np.all(np.cross(p[:,1]-p[:,0], p[:,2]-p[:,0])[:,2]>0.)
    # Check all spans along the common crease match, not merely the endpoints.
    def cuts(i):
        q = p[owners==i].reshape(-1,3)
        return np.unique(q[q[:,1]==0.,0])
    assert np.array_equal(cuts(0), cuts(1))
    if not duplicate:
        def seam_ids(i):
            q = faces[owners==i].ravel()
            return np.unique(q[xyz[q,1]==0.])
        assert np.array_equal(seam_ids(0), seam_ids(1))
    # Both UV islands must still contain the original affine projection.
    offsets = np.array([[0., 0.], [10., 3.]])
    uv = original[tri,:2].reshape(-1,2)/length+np.repeat(offsets,3,axis=0)
    layer = channel(b'LayerElementUV', b'UV', uv, b'UVIndex')
    interpolate(layer, 6, corners, blends)
    values = child(layer,b'UV').props[0].reshape(-1,2)
    indices = child(layer,b'UVIndex').props[0].reshape(-1,3)
    assert np.allclose(values[indices],p[:,:,:2]/length+offsets[owners,None])
    tangent = np.array([[1., 0., 0.], [0., 1., 0.]])
    basis = channel(b'LayerElementTangent', b'Tangents', np.repeat(tangent,3,axis=0))
    interpolate(basis, 6, corners, blends)
    assert np.all(child(basis,b'Tangents').props[0].reshape(-1,3,3)==tangent[owners,None])


if __name__=='__main__':
    for duplicate in (True, False):
        for length in (8., 8.01, 37., 175., 491.):
            seam(duplicate,length)
    print('RIVWAY PANEL SEAMS PASS 10 split and shared topology cases')
