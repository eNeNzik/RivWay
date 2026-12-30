"""Validate packaged vehicle texture residency and publish the unscaled QA stills.

python -I Tools/check_vehicle_surfaces.py Trim4060 TrimDonors --before Wheels4060
Uses logs and original PNGs from bench_graphics.py. No image recompression.
"""
import argparse
import csv
import html
import json
from pathlib import Path
import re
import struct

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'Saved/Tests'
TILES={'Hide_N':'BC5','Lacquer_N':'BC5','Trim_ORM':'BC7'}


def roster():
    cars=[]
    for header in ('Garage','CivilFleet'):
        for line in (ROOT/f'Source/RivWay/{header}.h').read_text(encoding='utf-8').splitlines():
            if re.match(r'\s*\{"[^"]+","[^"]+","\w+",\d{4},',line):
                make,model,key,year=next(csv.reader([line.strip().strip(',{}')]))[:4]
                cars.append(dict(name=f'{make} {model}',key=key,year=year))
    assert len(cars)==len(set(car['key'] for car in cars))==30
    return cars


def audit(label,direct):
    log=(OUT/(label+'.log')).read_text(encoding='utf-8',errors='replace')
    assert 'RivWay body sets | direct=30 coachwork=30 previews=20 usingDirect='+str(int(direct)) in log
    assert all(w not in log for w in ('Failed to compile Material','Default Material will be used',
                                      'RivWay WheelAudit FAIL','Fatal error','LogOutputDevice: Error:'))
    with (OUT/(label+'.csv')).open(newline='') as fp:
        views={r['scene'] for r in csv.DictReader(fp)}
    rows=re.findall(r'RivWay texture (\w+) T_(\w+) size=(\d+x\d+) fmt=(\w+) resident=(\d+) total=(\d+) fixed=(\d)',log)
    for name,fmt in TILES.items():
        seen=set()
        for view,key,size,codec,count,total,fixed in rows:
            if key!=name:
                continue
            assert size=='1024x1024' and codec==fmt and count==total=='11' and fixed=='1',(view,key,size,codec,count,total,fixed)
            seen.add(view)
        assert views and seen==views,(name,views-seen)
    if direct:
        for car in roster()[:20]:
            key=car['key']
            for prefix in ('Donor','Normal','ORM'):
                # By the rear three-quarter shot the selected vehicle has
                # been in the showroom for two complete hold intervals.
                matches=[p for p in rows if p[:2]==(key+'Rear',prefix+key)]
                assert len(matches)==1 and matches[0][4]==matches[0][5],(key,prefix,matches)
    print(label,'PASS',len(views),'scenes, full resolution',', '.join(TILES))
    return views


def still(label,name):
    path=OUT/(label+'Views')/(name+'.png')
    with path.open('rb') as f:
        data=f.read(24)
        assert data[:8]==b'\x89PNG\r\n\x1a\n' and struct.unpack('>II',data[16:24])==(1920,1080),path
        f.seek(-8,2)
        assert f.read(4)==b'IEND',path
    return path.relative_to(OUT).as_posix()


def page(before,after,alt):
    cars=roster()
    for i,row in enumerate(cars):
        k=row['key']
        views={'Збоку':f'WheelAudit_{i:02}_{k}'}
        if i<20:
            views.update({'Спереду':k+'Nose','Ззаду':k+'Rear','Салон':'Cabin_'+k,'Траса':'Chase_'+k})
        row['shots']={angle:[still(src,name) for src in
                     ([before,after] if angle in ('Салон','Траса') else [before,after,alt])]
                     for angle,name in views.items()}
    title='RivWay · Кузови, скло та салони'
    markup="""<!doctype html><html lang="uk"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>__TITLE__</title>
<style>
*{box-sizing:border-box}body{margin:auto;max-width:1820px;background:#101416;color:#f1f7f8;padding:2vw;font:16px system-ui}
header,nav,footer{display:flex;align-items:center;flex-wrap:wrap;gap:.6em;margin:.8em 0}
header strong{color:#9be9d2;letter-spacing:.26em}header span,footer{color:#b7c2c8}
h1{font-size:clamp(22px,2.2vw,42px);margin:.28em 0;letter-spacing:-.03em}
button,select,a{font:inherit;background:#1c2429;color:inherit;border:1px solid #44545b;border-radius:9px;padding:.49em .85em;cursor:pointer}
button:hover,a:hover,select:hover{border-color:#9be9d2}button[aria-pressed=true]{background:#9be9d2;color:#0c2322}
a{text-decoration:none}header a{margin-left:auto}select{max-width:80vw}
main{position:relative;overflow:hidden;background:#050708;border-radius:12px}
figure{position:relative;margin:0;width:100%;aspect-ratio:16/9}
img{display:block;width:100%;position:absolute;inset:0}main.large{overflow:auto}main.large figure{width:1920px}
#old{clip-path:inset(0 100% 0 0)}#line{height:100%;position:absolute;top:0;width:2px;background:#9be9d2;pointer-events:none}
input{width:min(52vw,700px);accent-color:#9be9d2}footer span{margin-left:auto}p{color:#a7b7be;font-size:14px}
</style><header><strong>RIVWAY</strong><span>WINDOWS x64 · 1920 × 1080</span>
<a id="original" target="_blank" rel="noopener">Відкрити оригінал кадру ↗</a></header>
<h1 id="name"></h1>
<nav><button id="prev" aria-label="Попередня машина">←</button><select id="car" aria-label="Машина"></select>
<button id="next" aria-label="Наступна машина">→</button><span id="index"></span></nav>
<nav id="views"></nav>
<nav><button id="stock">До змін</button><button id="current">Оновлена RivWay</button>
<button id="alternate">Оновлена F7</button><button id="zoom">Масштаб 1∶1</button></nav>
<main id="window"><figure><img id="new" alt="Оновлена модель"><img id="old" alt="Попередня збірка"><div id="line"></div></figure></main>
<footer>До<input type="range" id="wipe" min="0" max="100" value="0" aria-label="Порівняння">Після
<span id="info"></span></footer>
<p>Переміщуйте повзунок для порівняння. Клавіші ← і → змінюють авто. У режимі 1∶1 прокручуйте кадр, щоб роздивитися деталі.
Цивільні авто показані на дорозі. З місця водія обидва набори використовують той самий салон.</p>
<script>
const cars=__DATA__, el=id=>document.getElementById(id), box=el('car'), wipe=el('wipe');
let i=2, angle='Ззаду', mode=1, active=1;
cars.forEach((c,n)=>box.add(new Option(c.name,n)));
function press(target,yes){target.setAttribute('aria-pressed',String(yes))}
function slide(){
 const v=+wipe.value;
 el('old').style.clipPath='inset(0 '+(100-v)+'% 0 0)';
 el('line').style.left=v+'%'; el('line').hidden=v===100||v===0;
 press(el('stock'),v===100);press(el('current'),v!==100&&active===1);press(el('alternate'),v!==100&&active===2);
 el('original').href=el(v===100?'old':'new').src;
 el('info').textContent=v===100?'Попередня збірка':(active===2?'Кузов F7':'Кузов RivWay');
}
function show(){
 const c=cars[i]; box.value=i; el('name').textContent=c.name+' · '+c.year;
 el('index').textContent=(i+1)+' / '+cars.length;
 const views=el('views');views.replaceChildren();
 if(!c.shots[angle])angle='Збоку';
 for(const name of Object.keys(c.shots)){
   const b=document.createElement('button');b.textContent=name;press(b,name===angle);
   b.onclick=()=>{angle=name;show()};views.append(b)
 }
 const photos=c.shots[angle];active=photos[mode]?mode:1;
 el('alternate').hidden=photos.length<3;
 el('old').src=photos[0];el('new').src=photos[active];slide();
}
function step(n){i=(n+cars.length)%cars.length;show()}
el('prev').onclick=()=>step(i-1);el('next').onclick=()=>step(i+1);box.onchange=()=>step(+box.value);
document.onkeydown=e=>{if(e.target===wipe||e.target===box)return;if(e.key==='ArrowLeft')step(i-1);if(e.key==='ArrowRight')step(i+1)};
el('zoom').onclick=()=>press(el('zoom'),el('window').classList.toggle('large'));
el('stock').onclick=()=>{wipe.value=100;slide()};wipe.oninput=slide;
el('current').onclick=()=>{wipe.value=0;mode=1;show()};el('alternate').onclick=()=>{wipe.value=0;mode=2;show()};show();
</script></html>"""
    target=OUT/'VehicleSurfaces.html'
    target.write_text(markup.replace('__TITLE__',html.escape(title)).replace('__DATA__',
        json.dumps(cars,ensure_ascii=False).replace('<',r'\u003c')),encoding='utf-8')
    print(target,'PASS',sum(len(p) for car in cars for p in car['shots'].values()),'PNG views')


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('current')
    parser.add_argument('alternate')
    parser.add_argument('--before')
    opt=parser.parse_args()
    audit(opt.current,False)
    audit(opt.alternate,True)
    if opt.before:
        page(opt.before,opt.current,opt.alternate)
