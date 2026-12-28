"""A local, dependency-free side-by-side report for two bench_graphics runs.

The comparison links the untouched gallery PNGs. Only recordings with
matching camera motion, internal scale and resolution are paired.
"""
from pathlib import Path
import csv
import argparse
import json
import html
import re
import struct

HERE=Path(__file__).resolve().parents[1]/'Saved'/'Tests'
NAMES={
    'Fork':'Гірська розвилка','RedCut':'Червоні скелі','FirShoulder':'Узлісся',
    'ChalkBank':'Крейдяний схил','Meadow':'Луки','Conifers':'Хвойний ліс',
    'Highway':'Шосе','Estuary':'Узбережжя',
}
def read(label):
    if not re.fullmatch('[a-zA-Z0-9_-]+',label):
        raise ValueError(label)
    data={}
    with (HERE/(label+'.csv')).open(newline='',encoding='utf8') as file:
        for row in csv.DictReader(file):
            scene=row.pop('scene')
            m=re.fullmatch(r'(Rolling|View)(\d+)_(\w+)',scene)
            if not m or m[3] not in NAMES:
                continue
            path=HERE/(label+'Views')/(scene+'.png')
            with path.open('rb') as f:
                h=f.read(24)
            if h[:4]!=b'\x89PNG' or struct.unpack('>II',h[16:])!=(1920,1080):
                raise ValueError(path)
            sample={k:float(v) for k,v in row.items() if v}
            if sample.get('overBudget') or sample['screen']!=100 or sample['frames']<24:
                raise ValueError('Not a native run or over budget: '+scene)
            data[scene]=dict(sample,img=path.relative_to(HERE).as_posix(),
                             name=NAMES[m[3]],rolling=m[1]=='Rolling')
    if len(data)!=2*len(NAMES):
        raise ValueError(f'{label}: expected the full RoadViews+Rolling sweep')
    return data

def combine(before,after):
    first=read(before)
    second=read(after)
    if first.keys()!=second.keys():
        raise ValueError('Use the same world profile for both sweeps')
    for k,a in first.items():
        b=second[k]
        if a['frames']!=b['frames']:
            raise ValueError(f'{k}: the drive must have the same length in frames')
    return [dict(a=first[k],b=second[k]) for k in first]

def device(label):
    log=(HERE/(label+'.log')).read_text(encoding='utf8',errors='replace')
    gpu=re.search(r'RivWay GPU \| (.+?) RTX=',log)
    if not gpu or ' FG=1' in log:
        raise ValueError('Need the original log and real frames: '+label)
    return gpu[1].strip()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('before')
    p.add_argument('after')
    p.add_argument('--output',default='Graphics')
    args=p.parse_args()
    if not re.fullmatch('[a-zA-Z0-9_-]+',args.output):
        p.error('invalid report name')
    pairs=combine(args.before,args.after)
    gpu=device(args.before)
    if gpu!=device(args.after):
        p.error('Use two recordings on the same graphics adapter')
    path=HERE/(args.output+'.html')
    path.write_text(PAGE.replace('@@DATA@@',json.dumps(pairs,ensure_ascii=False))
                    .replace('@@BEFORE@@',args.before).replace('@@AFTER@@',args.after).replace('@@GPU@@',html.escape(gpu)),encoding='utf8')
    print(path)
    for key in ('a','b'):
        for moving in (False,True):
            rows=[pair[key] for pair in pairs if pair[key]['rolling']==moving]
            frames=sum(r['frames'] for r in rows)
            fps=1000*frames/sum(r['wall']*r['frames'] for r in rows)
            slow=sum(r['over16'] for r in rows)
            peak=max(r['peakMiB'] for r in rows)
            print(f'{key} {"rolling" if moving else "still"} {fps:.2f} FPS, worst {min(r["fps"] for r in rows):.2f}, '
                  f'{slow:.0f}/{frames:.0f} > 16.67 ms, peak {peak:.0f} MiB')

PAGE="""<!doctype html>
<html lang="uk"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>RivWay · Порівняння графіки</title>
<style>
:root{color-scheme:dark;--fg:#f7f8fc;--dim:#aab8c6;--hi:#78e2bc;--bg:#101418;--line:#2c353f}
*{box-sizing:border-box}
body{background:var(--bg);font:15px/1.5 'Segoe UI',sans-serif;margin:0;color:var(--fg)}
main{max-width:1460px;margin:auto;padding:32px 4vw 55px}
header,nav,.stats,.tags,.row{display:flex;align-items:center;gap:20px;flex-wrap:wrap;justify-content:space-between}
header{border-bottom:1px solid var(--line);padding-bottom:18px}
strong{letter-spacing:.19em;font-size:14px}
h1{font-weight:540;font-size:clamp(23px,3vw,36px);margin:21px 0 0}
p{margin:6px 0 18px;color:var(--dim);max-width:1040px}
button,a,select{cursor:pointer;color:inherit;border:none;font:inherit;border-radius:4px;background:transparent}
button,select{padding:7px 15px;background:#212930}
a:hover,button:hover{color:var(--hi)}
button[aria-pressed=true]{color:#08251c;background:var(--hi)}
nav{margin:22px 0 12px}
select{min-width:220px}
.tags{gap:6px}
.stats{padding:14px 0 16px;gap:12px}
small{font-size:13px;color:var(--dim)}
.stat{min-width:145px}
.stat b{display:block;font-size:19px;font-weight:520;font-variant-numeric:tabular-nums}
figure{margin:0;position:relative;isolation:isolate;width:100%;aspect-ratio:16/9;overflow:hidden;background:black;--pos:50%}
figure img,.drag{position:absolute;inset:0;width:100%;height:100%;object-fit:contain;user-select:none}
figure img:nth-child(2){clip-path:inset(0 calc(100% - var(--pos)) 0 0)}
#bar{left:var(--pos);position:absolute;top:0;bottom:0;border-left:2px solid #ffffffd9;pointer-events:none}
#bar:after{content:'↔';position:absolute;left:0;top:50%;transform:translate(-50%,-50%);width:34px;line-height:32px;text-align:center;color:black;background:white;border-radius:50%;font-weight:bold}
.drag{margin:0;opacity:0;cursor:ew-resize;touch-action:pan-y}
figure:focus-within{outline:2px solid var(--hi)}
figure span{position:absolute;background:#101418bd;top:14px;padding:5px 12px;left:14px;font-size:13px;letter-spacing:.1em}
figure span+span{left:auto;right:14px}
.row{padding:10px 0;font-size:13px;color:var(--dim)}
section{overflow:auto}
table{width:100%;font-variant-numeric:tabular-nums;border-collapse:collapse;white-space:nowrap}
th,td{padding:9px 12px;text-align:right;border-bottom:1px solid var(--line)}
th{font-size:13px;color:var(--dim);font-weight:500}
td:first-child,th:first-child{text-align:left}
td button{padding:0;background:none}
td:nth-child(3),em,a{color:var(--hi);font-style:normal}
tr[aria-current=true]{background:#1d332c}
h2{font-size:22px;font-weight:520;margin:28px 0 7px}
footer{font-size:13px;color:var(--dim);margin-top:25px}
@media(max-width:650px){header,nav{gap:10px}.stat{min-width:42%}.row small{display:none}main{padding:18px 3vw}}
</style>
<main>
<header><strong>RIVWAY &nbsp; / &nbsp; ГРАФІКА</strong><small>@@GPU@@ &nbsp; · &nbsp; 1920 × 1080 &nbsp; · &nbsp; 100% масштабу сцени</small></header>
<h1>Графіка до й після оптимізації</h1>
<p>Однакові ракурси на восьми ділянках карти. Без генерації кадрів. Перетягни білу лінію або скористайся стрілками.</p>
<nav><div class="tags"><button id="still">З місця</button><button id="move">У русі</button></div>
<select id="place" aria-label="Ділянка карти"></select></nav>
<figure><img id="after" alt="Після оптимізації"><img id="before" alt="До оптимізації">
<span>ДО</span><span>ПІСЛЯ</span><div id="bar"></div>
<input type="range" min="0" max="100" value="50" class="drag" aria-label="Межа порівняння" id="slider"></figure>
<div class="row"><a target="_blank" id="rawA">Оригінал до ↗</a><small>Необроблені кадри з гри</small><a target="_blank" id="rawB">Оригінал після ↗</a></div>
<div class="stats" id="stats" aria-live="polite"></div>
<h2 id="heading"></h2>
<p id="average"></p>
<section><table><thead><tr><th>Ділянка</th><th>FPS до</th><th>FPS після</th><th>Зміна</th><th>P95, мс</th><th>P99, мс</th><th>Понад 16,67 мс</th><th>GPU</th><th>Пік VRAM</th></tr></thead><tbody id="rows"></tbody></table></section>
<footer><p>Час кадру, завантаження GPU і пік VRAM у таблиці стосуються нового варіанта. P95 і P99 показують час, у який уклалися 95% і 99% кадрів. Завантаження всієї відеокарти зчитано через nvidia-smi. Пік VRAM охоплює лише локальну пам’ять процесу за лічильником Unreal.</p>
<a href="@@BEFORE@@.csv">Дані до (CSV)</a> &nbsp; · &nbsp; <a href="@@AFTER@@.csv">Дані після (CSV)</a></footer>
</main>
<script>
const pairs=@@DATA@@, el=id=>document.getElementById(id);
const format=(v,d=1)=>Number(v).toLocaleString('uk-UA',{minimumFractionDigits:d,maximumFractionDigits:d});
let moving=true, scene='Хвойний ліс';
const all=pairs.filter(p=>p.a.rolling);
for(const {a} of all)el('place').add(new Option(a.name,a.name));
const gpu=v=>v.gpuPercent==null?'—':format(v.gpuPercent)+'%';
const mem=v=>format(v.peakMiB/1024,2)+' ГіБ';
function display(){
 const set=pairs.filter(p=>p.a.rolling===moving),pair=set.find(p=>p.a.name===scene);
 const {a,b}=pair;
 el('place').value=scene;
 el('still').setAttribute('aria-pressed',!moving);
 el('move').setAttribute('aria-pressed',moving);
 el('before').src=el('rawA').href=a.img;
 el('after').src=el('rawB').href=b.img;
 el('stats').innerHTML=[['Середня частота, FPS',format(a.fps),format(b.fps)],['P95, мс',format(a.p95),format(b.p95)],
 ['GPU',gpu(a),gpu(b)],['Пік VRAM',mem(a),mem(b)]].map(([t,x,y])=>'<div class="stat"><small>'+t+'</small><b>'+x+' → <em>'+y+'</em></b></div>').join('');
 el('heading').textContent=(moving?'У русі':'З місця')+' · '+b.frames+' кадрів на ділянку';
 const results=side=>{
  const group=set.map(p=>p[side]),n=group.reduce((s,r)=>s+r.frames,0);
  return [format(n*1000/group.reduce((s,r)=>s+r.wall*r.frames,0)),group.reduce((s,r)=>s+r.over16,0),n];
 };
 const [fpsA,slowA]=results('a'),[fpsB,slowB,n]=results('b');
 el('average').textContent='Усі вісім ділянок · середня частота '+fpsA+' → '+fpsB+' FPS · довше за 16,67 мс '+slowA+' → '+slowB+' із '+n+' кадрів';
 el('rows').replaceChildren();
 for(const {a,b} of set){
   const tr=document.createElement('tr'),diff=(b.fps/a.fps-1)*100;
   tr.setAttribute('aria-current',a.name===scene);
   const button=document.createElement('button');
   button.textContent=a.name;button.onclick=()=>{scene=a.name;display()};
   tr.insertCell().append(button);
   for(const value of [format(a.fps),format(b.fps),(diff>=0?'+':'')+format(diff,0)+'%',format(b.p95),format(b.p99),b.over16+' / '+b.frames,gpu(b),mem(b)])tr.insertCell().textContent=value;
   el('rows').append(tr);
 }
}
el('slider').oninput=e=>document.querySelector('figure').style.setProperty('--pos',e.target.value+'%');
el('place').onchange=e=>{scene=e.target.value;display()};
el('still').onclick=()=>{moving=false;display()};
el('move').onclick=()=>{moving=true;display()};
display();
</script></html>"""

if __name__=='__main__':
    main()
