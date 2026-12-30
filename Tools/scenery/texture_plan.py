"""One desktop texture policy for both reimports and existing game packages.

Packed channels remain linear. Virtual tiles are reserved for sparse 4K
pages whose coordinates come from standard material texture expressions.
TextureObject / SampleGrad paths and alpha-tested foliage stay conventional.
"""
from typing import NamedTuple

class Texture(NamedTuple):
    compression: str
    sampler: str
    format: str
    alpha: bool=False
    virtual: bool=False

def plan(short,tiles=True):
    vt=tiles and (short in ('Furniture','Recess') or short.startswith('Haven_Clifftop_'))
    if short.endswith('_N'):
        return Texture('TC_NORMALMAP','NORMAL','BC5',virtual=vt)
    if short=='Trim_ORM':
        # Independent linear leather, fabric and flake data. Do not use
        # a shared BC1 colour ramp for three unrelated height fields.
        return Texture('TC_BC7','LINEAR_COLOR','BC7')
    if short.endswith('_ORM'):
        return Texture('TC_MASKS','MASKS','DXT1',virtual=vt)
    if short=='Twill':
        return Texture('TC_ALPHA','ALPHA','BC4')
    opaque=short.endswith('_Base') or short=='Recess'
    assert opaque or short in ('Furniture','Crowns','Meadow','Botany'),short
    return Texture('TC_BC7','COLOR','BC7',not opaque,vt)
