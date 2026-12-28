"""Rebuild source copies of the CC0 material maps used in RivWay.

The game and packaging scripts rely only on committed Unreal textures.
Use --download on a clean development machine to obtain missing sources
from Poly Haven. Without --download this only verifies or stages local maps.
The versioned manifest fixes name, artist, capture scale and file digests.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import urllib.request
import urllib.parse

ROOT=Path(__file__).resolve().parents[2]
CACHE=ROOT/'Saved/Scenery/Library'
DEST=ROOT/'Saved/Scenery/Textures'
MANIFEST=Path(__file__).with_name('polyhaven.json')
BASE='https://dl.polyhaven.org/file/ph-assets/Textures/jpg/'
TYPE={'Base':'Diffuse','N':'nor_dx','ORM':'arm'}

def fetch(asset,size,entry):
    filename=entry['file']
    assert re.fullmatch(r'[a-zA-Z0-9_]+',asset)
    assert size in ('1k','2k','4k') and re.fullmatch(r'[a-zA-Z0-9_]+\.jpg',filename)
    url=BASE+size+'/'+asset+'/'+filename
    req=urllib.request.Request(url,headers={'User-Agent':'RivWay/1.0 (Unreal racing environment)'})
    print('Retrieving',url,flush=True)
    with urllib.request.urlopen(req,timeout=90) as fp:
        response=urllib.parse.urlsplit(fp.geturl())
        if (response.scheme,response.hostname)!=('https','dl.polyhaven.org'):
            raise ValueError('Unexpected host for '+asset)
        return fp.read(min(100_000_000,entry['bytes'])+1)

def stage(collection,download=False):
    manifest=json.loads(MANIFEST.read_text(encoding='utf8'))
    DEST.mkdir(exist_ok=True,parents=True)
    count=volume=0
    for name in collection or manifest:
        assert re.fullmatch(r'[A-Za-z0-9_]+',name)
        record=manifest[name]
        asset,res=record['asset'],record['resolution']
        assert re.fullmatch(r'[a-z0-9_]+',asset)
        for slot,item in record['files'].items():
            src=CACHE/asset/(res+'_'+TYPE[slot]+'.jpg')
            dest=DEST/('T_Haven_'+name+'_'+slot+'.jpg')
            if dest.exists():
                data=dest.read_bytes()
            elif src.exists():
                data=src.read_bytes()
            elif download:
                data=fetch(asset,res,item)
            else:
                raise FileNotFoundError('Missing '+asset+'. Check the source cache or run with --download')
            if len(data)!=item['bytes'] or hashlib.sha256(data).hexdigest()!=item['sha256']:
                raise ValueError('Unexpected contents for '+item['file'])
            if not dest.exists():
                dest.write_bytes(data)
            count+=1
            volume+=len(data)
        print(name,asset,res,record['metres'],'m')
    print('RIVWAY POLY HAVEN PASS',count,'maps,',volume,'bytes')

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('materials',nargs='*')
    p.add_argument('--download',action='store_true')
    args=p.parse_args()
    stage(args.materials,args.download)
