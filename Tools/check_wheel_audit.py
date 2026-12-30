"""Check packaged WheelAudit world transforms, optionally collecting paired screenshots.

Use -RivWayGallery=WheelAudit -RivWayGalleryHold=30 -RivWayWheelPair.
Run python -I Tools/check_wheel_audit.py Saved/Tests/Wheels.log --gallery
<packaged project>/Saved/Screenshots/Gallery after the game exits.
"""
import argparse
import csv
import json
from math import degrees
from pathlib import Path
import re
import shutil
import struct

ROOT=Path(__file__).resolve().parents[1]


def write_gallery(dest,roster,samples):
    angles={int(i):float(roll.split(',')[0]) for i,roll,*_ in samples}
    records=[dict(name=key,file=f'WheelAudit_{i:02}_{key}',radius=round(r*1000),angle=angles[i])
             for i,(key,r) in enumerate(roster)]
    page="""<!doctype html><html lang="uk"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>RivWay · Колеса в русі</title><style>
body{font:16px system-ui;color:#eff5ff;background:#10151a;margin:auto;padding:2vw;max-width:1360px}
header,nav,footer{display:flex;gap:12px;align-items:center;flex-wrap:wrap;margin:14px 0}
header strong{color:#a5efd2;letter-spacing:.12em}h1{font-size:clamp(1.2rem,3vw,2.3rem);margin:0}
button,select{cursor:pointer;font:inherit;color:inherit;border:1px solid #4c5a66;background:#202832;border-radius:9px;padding:9px 14px}
button:hover,button:focus-visible,button[aria-pressed=true]{background:#a5efd2;color:#142129}
figure{margin:0;display:grid;background:#090c10;border-radius:14px;overflow:hidden}
img{grid-area:1/1;display:block;width:100%;height:auto}footer{justify-content:space-between;color:#b8cad4}
small{color:#a5efd2}nav label{margin-left:auto}a{color:#a5efd2}
</style><header><strong>RIVWAY</strong><h1>Колеса в русі</h1><small>WIN64 · 1080p</small></header>
<nav><button id="prev" aria-label="Попереднє авто">←</button><select id="car" aria-label="Автомобіль"></select>
<button id="next" aria-label="Наступне авто">→</button><label>Кадр</label>
<button id="a">04</button><button id="b">24</button><button id="play">Чергувати</button></nav>
<figure><img id="one" alt="До повороту колеса"><img id="two" alt="Після повороту колеса"></figure>
<footer><div id="result"></div><div>Передні колеса повернуті на 13,75° · супорти не обертаються з дисками</div></footer>
<p>Два кадри з гри з інтервалом 0,33 с. Між ними машина проїхала 60 см.
Натисніть на зображення, щоб перемкнути кадр. Стрілки ліворуч і праворуч змінюють авто.</p>
<script>
const rows=__CARS__,el=id=>document.getElementById(id),box=el('car');
let pos=2,late=true,timer;
rows.forEach((row,i)=>box.add(new Option(String(i+1).padStart(2,'0')+'   '+row.name,i)));
function phase(b){
  late=b;el('two').style.opacity=b?1:0;
  el('a').setAttribute('aria-pressed',String(!b));el('b').setAttribute('aria-pressed',String(b))
}
function show(i){
  pos=(i+rows.length)%rows.length;const row=rows[pos];box.value=pos;
  el('one').src=row.file+'_Start.png';el('two').src=row.file+'.png';
  el('result').textContent='Радіус '+row.radius+' мм · кут обертання на кадрі 24 від початку руху '+row.angle.toLocaleString('uk')+'°';
}
function stop(){clearInterval(timer);timer=null;el('play').textContent='Чергувати'}
box.onchange=()=>show(+box.value);el('prev').onclick=()=>show(pos-1);el('next').onclick=()=>show(pos+1);
el('a').onclick=()=>{stop();phase(false)};el('b').onclick=()=>{stop();phase(true)};
el('play').onclick=()=>{if(timer)return stop();timer=setInterval(()=>phase(!late),660);el('play').textContent='Пауза'};
document.querySelector('figure').onclick=()=>{stop();phase(!late)};
document.onkeydown=e=>{if(e.target===box)return;if(e.key==='ArrowLeft')show(pos-1);if(e.key==='ArrowRight')show(pos+1)};
show(pos);phase(true);
</script></html>"""
    (dest/'index.html').write_text(page.replace('__CARS__',json.dumps(records)),encoding='utf-8')


def cars():
    for header,field in [('Garage',12),('CivilFleet',6)]:
        body=(ROOT/f'Source/RivWay/{header}.h').read_text(encoding='utf-8')
        for line in body.splitlines():
            if re.match(r'\s*\{"[^"]+","[^"]+","\w+",\d{4},',line):
                fields=next(csv.reader([line.strip().strip(',{}')]))
                yield fields[2],float(fields[field])


def check(log,gallery):
    data=log.read_text(encoding='utf-8',errors='replace')
    roster=list(cars())
    assert len(roster)==30 and len(set(key for key,_ in roster))==30
    assert 'RivWay WheelAudit FAIL' not in data
    assert 'RivWay gallery WheelAudit PASS | views=30' in data
    samples=re.findall(r'RivWay WheelAudit PASS \| model=(\d+) frame=24 spin=(\S+) steer=(\S+) brake=(\S+)',data)
    assert sorted(int(s[0]) for s in samples)==list(range(30)),len(samples)
    dest=log.with_name(log.stem+'Views')
    if gallery:
        dest.mkdir(exist_ok=True)
    for model,roll,yaw,brake in samples:
        key,radius=roster[int(model)]
        expected=degrees(.72/radius)
        for raw,angles in [(roll,[expected]*4),(yaw,[degrees(.24)]*2+[0.,0.]),(brake,[0.]*4)]:
            actual=list(map(float,raw.split(',')))
            assert len(actual)==4 and all(abs(a-b)<.011 for a,b in zip(actual,angles)),(key,actual,angles)
        if gallery:
            previous=None
            for suffix in ['_Start','']:
                path=gallery/f'WheelAudit_{int(model):02}_{key}{suffix}.png'
                pixels=path.read_bytes()
                assert pixels[:8]==b'\x89PNG\r\n\x1a\n' and struct.unpack('>II',pixels[16:24])==(1920,1080),path
                assert previous!=pixels,path
                previous=pixels
                if path.resolve()!=(dest/path.name).resolve():
                    shutil.copyfile(path,dest/path.name)
    if gallery:
        write_gallery(dest,roster,samples)
    print('RIVWAY WHEEL AUDIT PASS | 30 bodies, 120 rolling wheels, 60 steering hubs, 120 brake carriers')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('log',type=Path)
    parser.add_argument('--gallery',type=Path)
    args=parser.parse_args()
    check(args.log,args.gallery)
