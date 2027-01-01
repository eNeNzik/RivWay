"""Audit actual D3D texture formats, residency and UI invariants in a gallery log."""
from collections import Counter,defaultdict
from pathlib import Path
import argparse
import importlib.util
import re

root=Path(__file__).resolve().parents[1]
source=importlib.util.spec_from_file_location('texture_plan',root/'Tools/scenery/texture_plan.py')
policy=importlib.util.module_from_spec(source)
source.loader.exec_module(policy)
# These are the only disk-backed T_* exceptions. Vector icons and the
# generated per-texel planting and yard lookup tables never enter the pool.
garage=(root/'Source/RivWay/Garage.h').read_text(encoding='utf-8')
cars=set(re.findall(r'^\s*\{"[^"]+","[^"]+","(\w+)",\d{4},',garage,re.M))
assert len(cars)==20,cars
civil=(root/'Source/RivWay/CivilFleet.h').read_text(encoding='utf-8')
models=cars | set(re.findall(r'^\s*\{"[^"]+","[^"]+","(\w+)",\d{4},',civil,re.M))
assert len(models)==30,models
body_maps={prefix+model:fmt for model in models
           for prefix,fmt in [('ORM','DXT1'),('Donor','DXT1'),('Normal','BC5')]}
texture=re.compile(r'RivWay texture (\S+) T_(\w+) size=(\d+)x(\d+) fmt=(\S+) resident=(\d+) total=(\d+) fixed=(\d) virtual=(\d)')
pools=re.compile(r'RivWay pool (\S+) enabled=(\d) streamingMiB=([\d.]+) fixedMiB=([\d.]+) poolMiB=([\d.]+) pending=(-?\d+) screen=([\d.]+)')

def audit(log):
    # UE can complete the drive even after a handled streaming ensure.
    # Packaged fast-built HLODs have no editor pass to fill in UV density.
    assert not re.search(r'Ensure condition failed:|LogOutputDevice: Error:|RivWay retaining terrain children',log), \
        'Runtime failure or missing static terrain parent. Inspect the captured log.'
    # FleetView loads the matching AM garage shot with each installed
    # cabin. Previews retain their base names. Keep exactly two per car,
    # also when checking older comparison runs or partial installations.
    installed=set(re.findall(r'RivWay (\w+) AM \| full cabin and independent wheels',log))
    portraits={model+'AM' if model in installed else model for model in cars}
    portraits.update('Preview'+model for model in cars)
    entries=defaultdict(dict)
    for label,key,w,h,fmt,res,mips,pinned,tiles in texture.findall(log):
        w,h,res,mips=map(int,(w,h,res,mips))
        where=(label,key,fmt,res,mips)
        assert 0<res<=mips,where
        if key=='IslandAtlas' or key in portraits:
            assert pinned=='1' and tiles=='0' and fmt=='B8G8R8A8' and res==mips,where
            assert (w,h)==((4096,4096) if key=='IslandAtlas' else (1440,688)),where
        elif key in body_maps:
            assert (w,h)==(2048,2048) and mips==12,where
            assert pinned=='0' and tiles=='0' and fmt==body_maps[key],where
        else:
            rule=policy.plan(key)
            assert fmt==rule.format and pinned=='0' and int(tiles)==int(rule.virtual),where
            assert mips==max(w,h).bit_length(),where
        entries[label][key]=(fmt,res,mips,tiles)
    pool=pools.findall(log)
    assert entries and len(entries)==len(pool),'Use -RivWayMeter -RivWayTextureAudit'
    art=portraits|{'IslandAtlas'}
    for label,enabled,used,fixed,size,pending,scale in pool:
        assert enabled=='1' and float(size)>0 and float(used)>0,(label,enabled,size)
        images=entries[label]
        assert not art-images.keys(),(label,art-images.keys())
        assert not body_maps.keys()-images.keys(),(label,body_maps.keys()-images.keys())
        assert len(images)>len(art)+len(body_maps)+95,(label,len(images))
        if label.startswith(('View','Rolling','Traffic','Route')):
            for key in ('Haven_Asphalt_Base','Haven_Asphalt_N','Haven_Asphalt_ORM',
                        'Haven_Racing_Base','Haven_Racing_N','Haven_Racing_ORM',
                        'RoadWear_N','RoadWear_ORM','Aggregate_N','Aggregate_ORM',
                        'Crowns','Botany','Botany_N','Meadow','Twill'):
                fmt,res,mips,_=images[key]
                assert res==mips,(label,key,res,mips)
    # A component count alone doesn't prove the fast path. Check the
    # timestamps of the meshes actually submitted by the game viewport.
    hierarchy=re.search(r'RivWay terrain HLOD \| parents=(\d+) children=(\d+) source=(\d+) distant=(\d+)',log)
    if hierarchy and 'RivWayNoTerrainHLOD' not in log and 'RivWay terrain draw' in log:
        parents,children,full,far=map(int,hierarchy.groups())
        assert parents and children==parents*2 and 0<far<full*.75,hierarchy.groups()
        draws=re.findall(r'RivWay terrain draw (\S+) children=(\d+) parents=(\d+) overlaps=(\d+)',log)
        assert len(draws)==len(pool) and not any(int(row[3]) for row in draws),draws
        if len(draws)>=12 and any(row[0].startswith(('Route','Rolling')) for row in draws):
            assert any(int(row[2]) for row in draws) and any(int(row[1]) for row in draws),draws
    merged={k:v for row in entries.values() for k,v in row.items() if k not in art}
    counts=Counter(t[0] for t in merged.values())
    assert all(counts[k] for k in ('BC4','DXT1','BC5','BC7')),counts
    assert not re.search(r'(?:RivWay load .*overBudget=[1-9]|Failed to compile Material|Texture streaming pool over|Nanite.*[Oo]verflowed)',log)
    return (f'{len(entries)} views, {len(merged)} world textures {dict(counts)}, '
            f'{sum(t[3]=="1" for t in merged.values())} virtual, {len(art)} full-resolution UI, '
            f'peak stream {max(float(row[2]) for row in pool):.1f} MiB')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log',type=Path,nargs='+')
    for path in parser.parse_args().log:
        print('RivWay residency PASS',path.stem,audit(path.read_text(encoding='utf8',errors='replace')))
