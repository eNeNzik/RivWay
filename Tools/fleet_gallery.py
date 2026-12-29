"""Build a standalone Ukrainian vehicle contact sheet from RivWay renders.

Generate all portraits in Blender with Tools/fleet_preview.py, passing the
civilian mesh keys explicitly for traffic. Pass --views <gallery directory>
after capturing Cars+MotorPool to enable two in-engine angles per vehicle.
"""
import argparse
import base64
import csv
from io import BytesIO
import json
from pathlib import Path
import re
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ROOT / "Saved" / "Scenery"
# The display order is independent of the three permanent legacy save slots.
TRAFFIC = "Maverick Clio E450 Octavia Corolla CRV Leaf Golf Soul ZAZ".split()


def rows(header, count):
    cars = []
    for line in (ROOT / "Source/RivWay" / header).read_text(encoding="utf-8").splitlines():
        if line.strip().startswith('{"'):
            fields = next(csv.reader([line.strip().strip(",{}")]))
            if len(fields) == count:
                cars.append(fields)
    return cars


def picture(path, studio):
    with Image.open(path) as source:
        if studio and source.size != (1440, 688):
            raise ValueError(f"Unexpected portrait {path} {source.size}")
        out = BytesIO()
        source.save(out, "WEBP", quality=95 if studio else 91, method=4)
        return "data:image/webp;base64," + base64.b64encode(out.getvalue()).decode("ascii")


def catalog(views):
    playable = rows("Garage.h", 19)
    civilians = {r[2]: r for r in rows("CivilFleet.h", 9)}
    if len(playable) != 20 or set(civilians) != set(TRAFFIC):
        raise ValueError("Check vehicle rosters")
    shots = []
    for i, r in enumerate(playable + [civilians[k] for k in TRAFFIC]):
        make, model, key, year = r[:4]
        traffic = i >= 20
        dims = r[4:8] if traffic else r[10:14]
        images = [picture(ASSETS / "Portraits" / f"T_{key}.png", True)]
        if views:
            for end in ("Nose", "Tail" if traffic else "Rear"):
                tag = ("Road" if traffic else "") + key + end
                images.append(picture(views / (tag + ".png"), False))
        triangles = []
        for lod in ("", "_LOD1", "_LOD2", "_LOD3"):
            def polys(prefix):
                file = ASSETS / "Vehicles" / f"SM_{prefix}{key}{lod}.json"
                return int(json.loads(file.read_text(encoding="utf-8"))["tris"])
            triangles.append(polys("") + 4 * polys("Wheel"))
        if any(a <= b for a, b in zip(triangles, triangles[1:])):
            raise ValueError(f"Invalid detail levels for {key}")
        shots.append(dict(make=make, model=model, key=key, year=int(year), photos=images,
                          mm=[round(float(s)*1000) for s in dims], mesh=triangles,
                          drive=[] if traffic else [float(s) for s in r[4:10]],
                          price=None if traffic else int(r[15])))
    if len({car["key"] for car in shots}) != len(shots):
        raise ValueError("Repeated model")
    return shots


PAGE = r"""<!doctype html>
<html lang="uk"><head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta name="color-scheme" content="dark">
<title>RivWay • Автопарк</title>
<style>
*{box-sizing:border-box}
html{--accent:#ffad60;--line:#ffffff23;--sub:#b9c4cc;background:#111821;color:#f2f6fa;font:16px "Segoe UI",Arial,sans-serif}
body{margin:0;min-height:100vh;background:radial-gradient(ellipse at 48% 26%,#34434f80,transparent 65%),linear-gradient(124deg,#131c24,#0d1218)}
main{max-width:1550px;width:94%;padding:clamp(15px,3vh,44px) 0 32px;margin:auto}
button{cursor:pointer;background:none;color:inherit;border:0;font:inherit;transition:.2s ease;padding:10px 13px}
button:hover{background:#ffffff0c}
:focus-visible{outline:2px solid var(--accent);outline-offset:2px}
button:disabled{opacity:.2;cursor:default;background:none}
button[aria-pressed=true]{color:var(--accent);box-shadow:inset 0 -2px var(--accent)}
header,.row,nav,aside,.moves,.numbers,.bar{display:flex;align-items:center}
header{gap:18px;justify-content:space-between;border-bottom:1px solid var(--line);flex-wrap:wrap}
.word{letter-spacing:-.075em;font-weight:900;font-size:clamp(23px,2.3vw,34px);font-style:italic}
.word i{color:var(--accent)}
header nav{gap:6px;font-weight:600}
header small,.flag,.counter,dt,.tag,.fine{font-size:12px;text-transform:uppercase;letter-spacing:.13em;color:var(--sub);font-weight:600}
.flag{display:inline-block;border-left:3px solid var(--accent);padding-left:11px;color:var(--accent)}
.row{justify-content:space-between;min-height:112px;gap:22px;margin:20px 0 10px}
h1{font-size:clamp(25px,3.25vw,50px);line-height:1.15;letter-spacing:-.039em;margin:6px 0 0;font-weight:600}
h1 span{font-weight:350;color:#d5dde6}
.moves button{padding:7px 16px;border:1px solid var(--line);font-size:25px}
.counter{margin:0 16px;white-space:nowrap;font-variant-numeric:tabular-nums}
section{display:grid;grid-template-columns:minmax(0,2.6fr) minmax(298px,1fr);gap:clamp(14px,2.6vw,44px);align-items:center}
.stage{position:relative;isolation:isolate;overflow:hidden;display:grid;place-items:center;aspect-ratio:16/9;background:linear-gradient(transparent 65%,#91adc50d 67%,transparent 98%);touch-action:pan-y}
.stage:before,.stage:after{content:"";position:absolute;z-index:-1}
.stage:before{background:radial-gradient(ellipse,#cedce74c,transparent 68%);inset:14% -5% -5%}
.stage:after{background:radial-gradient(ellipse,#000b 5%,#030b1199 37%,transparent 68%);height:29%;width:83%;top:66%;transform:rotate(-6deg)}
#photo{display:block;width:100%;height:100%;position:absolute;object-fit:contain}
#views[hidden], [hidden]{display:none}
.fade{animation:reveal .34s ease-out}
@keyframes reveal{from{opacity:.33;transform:translateX(9px)}to{opacity:1;transform:none}}
aside{flex-direction:column;align-items:stretch;gap:12px}
.price{font-size:clamp(23px,2.2vw,38px);font-weight:700;letter-spacing:-.03em;color:var(--accent)}
dl{margin:0;display:grid;grid-template-columns:1fr 1fr;column-gap:12px}
dl div{padding:10px 0;border-top:1px solid var(--line)}
dt{font-size:11px;letter-spacing:.08em}
dd{margin:3px 0 0;font-size:clamp(18px,1.6vw,28px);font-weight:560;font-variant-numeric:tabular-nums;white-space:nowrap}
dd small{font-size:14px;font-weight:400;margin-left:5px;color:var(--sub)}
#note,.caption{font-size:13px;line-height:1.5;color:var(--sub);margin:0}
.bar{gap:9px;justify-content:space-between;flex-wrap:wrap;margin:9px 0 24px}
#views{font-size:14px}
.tag{padding:0;text-transform:none;letter-spacing:.045em;font-variant-numeric:tabular-nums}
.bar summary{cursor:pointer}
.bar details{position:relative}
#counts{position:absolute;right:0;bottom:2em;padding:14px 20px;background:#10151ef7;border:1px solid var(--line);white-space:nowrap;font-variant-numeric:tabular-nums;font-size:14px;line-height:1.8}
#cars{display:grid;grid-template-columns:repeat(10,minmax(0,1fr));gap:5px}
#cars button{padding:7px 2px 12px;background:#c7d8ea07;border-top:1px solid var(--line);overflow:hidden;font-size:clamp(12px,1.1vw,16px);font-weight:560}
#cars button[aria-pressed=true],#cars button:hover{background:#bdddf017}
#cars img{display:block;width:100%;aspect-ratio:2.09;object-fit:contain;margin-bottom:8px}
#cars span{display:block;white-space:nowrap}
footer{display:flex;justify-content:space-between;flex-wrap:wrap;gap:12px;padding-top:24px}
@media(max-width:995px){#cars{grid-template-columns:repeat(5,1fr)}header small{display:none}section{grid-template-columns:minmax(0,1.6fr) minmax(246px,1fr)}}
@media(max-width:770px){section{display:flex;flex-direction:column;gap:6px;align-items:stretch}.stage{order:0}#views{display:flex;justify-content:center}aside{gap:10px}.row{min-height:88px;margin:12px 0 0}.moves button{padding:3px 9px}.counter{margin:0 8px}.row{gap:7px}header nav{font-size:14px;gap:1px}header button{padding:9px 6px}header{gap:12px}#cars button{font-size:11px}.bar{margin-bottom:15px}.fine{font-size:10px}dl{grid-template-columns:repeat(3,1fr)}}
@media(max-width:500px){.row{flex-wrap:wrap}.word{font-size:20px}.moves{width:100%;justify-content:space-between}.row h1{font-size:26px}header{justify-content:center;gap:2px}#cars{grid-template-columns:repeat(3,1fr)}#cars button{font-size:13px}dl{grid-template-columns:repeat(2,1fr)}}
@media(prefers-reduced-motion:reduce){.fade{animation:none}button{transition:none}}
</style></head>
<body><main>
<header><div class="word">RIV<i>WAY</i></div>
<nav id="roles" aria-label="Категорії"><button>Гонщики</button><button>Поліція</button><button>Цивільні</button></nav>
<small>Автопарк &nbsp; / &nbsp; 30 моделей</small></header>
<div class="row"><div aria-live="polite"><div class="flag" id="year"></div><h1 id="name"></h1></div>
<div class="moves"><button id="prev" aria-label="Попередня машина">←</button><span class="counter" id="index"></span><button id="next" aria-label="Наступна машина">→</button></div></div>
<section><div><div class="stage"><img id="photo" alt=""></div>
<nav id="views" aria-label="Ракурс"><button>Студія</button><button>Спереду</button><button>Ззаду</button></nav>
</div>
<aside><span class="price" id="price"></span><dl id="values"></dl><p id="note"></p></aside></section>
<div class="bar"><span class="fine" id="axles"></span><details><summary class="tag">Геометрія моделі</summary><div id="counts"></div></details></div>
<nav id="cars" aria-label="Машини категорії"></nav>
<footer><span class="caption">Характеристики в грі наближені. Міцність і нітро задано для гри.</span><span class="caption">← → &nbsp; Авто &nbsp; &nbsp; 1 – 3 &nbsp; Категорія</span></footer>
</main>
<script>
const fleet=__ROSTER__;
const el=id=>document.getElementById(id);
const labels=['Гонщик','Поліція','Цивільний рух'];
let [job,id,angle]=(location.hash.slice(1).match(/^[0-2]-[0-9]-[0-2]$/)?location.hash.slice(1):'0-0-0').split('-').map(Number);
const fmt=n=>n.toLocaleString('uk-UA');
const selected=(bar,at)=>[...el(bar).children].forEach((b,j)=>b.setAttribute('aria-pressed',j===at));
function change(i){
    if(i<0||i>9)return;
    id=i;
    const car=fleet[10*job+id],traffic=job===2, specs=car.drive;
    if(!car.photos[angle])angle=0;
    el('views').hidden=car.photos.length===1;
    selected('roles',job); selected('cars',id); selected('views',angle);
    el('prev').disabled=id===0; el('next').disabled=id===9;
    el('index').textContent=String(id+1).padStart(2,'0')+' / 10';
    el('year').textContent=labels[job]+'  ·  '+car.year;
    el('name').textContent=car.make+' ';
    const model=document.createElement('span');
    model.textContent=car.model;el('name').append(model);
    const photo=el('photo'); photo.alt=car.make+' '+car.model;
    photo.src=car.photos[angle]; photo.classList.remove('fade');
    void photo.offsetWidth;photo.classList.add('fade');
    el('price').textContent=traffic?'Трафік':car.price?fmt(car.price)+' SP':'Стартове авто';
    const rows=traffic?[['База',car.mm[0],'мм'],['Колія',car.mm[1],'мм'],['Висота',car.mm[3],'мм'],['Радіус шини',car.mm[2],'мм']]:
        [['Швидкість',specs[0],'км/год'],['0–100 км/год',specs[1],'с'],['Гальма 100–0',specs[3],'м'],['Зчеплення',specs[2],'g'],['Міцність',specs[4],''],['Нітро',specs[5],'с']];
    el('values').innerHTML=rows.map(([title,n,u])=>'<div><dt>'+title+'</dt><dd>'+fmt(n)+'<small>'+u+'</small></dd></div>').join('');
    el('note').textContent=traffic?'На вільній дорозі цивільні обирають швидкість від 38 до 72 км/год.':'У кожній кар’єрі покупки та поліпшення зберігаються окремо.';
    el('axles').textContent=traffic?'Розміри ігрової моделі':('Колісна база  '+fmt(car.mm[0])+' мм   ·   Висота  '+fmt(car.mm[3])+' мм');
    el('counts').innerHTML='Кузов і чотири колеса<br>'+car.mesh.map((n,i)=>'LOD '+i+' &nbsp; '+fmt(n)+' трикутників').join('<br>');
    history.replaceState(null,'','#'+[job,id,angle].join('-'));
}
function choose(i){
    job=i;
    document.documentElement.style.setProperty('--accent',['#ffad60','#7bd6ff','#75e2bb'][i]);
    el('cars').replaceChildren(...fleet.slice(i*10,i*10+10).map((car,j)=>{
        const b=document.createElement('button'),im=document.createElement('img'),t=document.createElement('span');
        im.alt='';im.src=car.photos[0];t.textContent=car.key==='E450'?'Mercedes':car.key==='Golf'?'VW':car.key==='Stingray'||car.key==='ZR1'?'Corvette':car.make;
        b.append(im,t);b.title=car.make+' '+car.model;b.onclick=()=>change(j);return b;
    }));
    change(id);
}
el('prev').onclick=()=>change(id-1);
el('next').onclick=()=>change(id+1);
[...el('roles').children].forEach((b,j)=>b.onclick=()=>choose(j));
[...el('views').children].forEach((b,j)=>b.onclick=()=>{angle=j;change(id)});
window.addEventListener('keydown',e=>{
    if(e.altKey||e.ctrlKey||e.metaKey)return;
    if(e.key==='ArrowRight')change(id+1);
    if(e.key==='ArrowLeft')change(id-1);
    if(/^[123]$/.test(e.key))choose(Number(e.key)-1);
});
let x=null;
el('photo').ondragstart=e=>e.preventDefault();
el('photo').onpointerdown=e=>{x=e.clientX;e.target.setPointerCapture(e.pointerId)};
el('photo').onpointerup=e=>{if(x!==null&&Math.abs(e.clientX-x)>45)change(id+Math.sign(x-e.clientX));x=null};
el('photo').onpointercancel=()=>{x=null};
choose(job);
</script></body></html>"""


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--views", type=Path)
    parser.add_argument("--out", type=Path, default=ROOT / "Saved/Tests/FleetGallery.html")
    args = parser.parse_args()
    data = catalog(args.views)
    payload = json.dumps(data, ensure_ascii=False, separators=(",", ":")).replace("<", r"\u003c")
    args.out.parent.mkdir(exist_ok=True, parents=True)
    args.out.write_text(PAGE.replace("__ROSTER__", payload), encoding="utf-8")
    print(f"RIVWAY GALLERY PASS {len(data)} cars / {sum(len(x['photos']) for x in data)} views", args.out)
