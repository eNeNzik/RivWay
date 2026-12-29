"""Summarize a -RivWayTimings drive. Use real frame times, never an average of percentiles."""
import argparse
import csv
import html
import json
import math
from pathlib import Path
import re
from collections import defaultdict

HERE=Path(__file__).resolve().parents[1]/'Saved'/'Tests'
CAMERA=re.compile(r'(Traffic|Route)([0-4])_(\w+)')
TRACES=re.compile(r'RivWay frame (\w+) index=(\d+) ms=([\d.]+) game=([\d.]+) render=([\d.]+) rhi=([\d.]+) gpu=([\d.]+) calls=(\d+) primitives=(\d+)')
TARGET=1000/60
NAMES={'Fork':'Розвилка','RedCut':'Червоні скелі','FirShoulder':'Узлісся','ChalkBank':'Крейдяний схил',
       'Meadow':'Луки','Conifers':'Хвойний ліс','Highway':'Шосе','Estuary':'Узбережжя'}
LEVELS=['Low','Medium','High','Ultra','Custom']

def adapter(log):
    device=re.search(r'RivWay GPU \| (.+?) RTX=',log)
    if not device:
        raise ValueError('No device name in log')
    return device[1].strip()

def stats(times):
    if not times or min(times)<=0 or not all(math.isfinite(t) for t in times):
        raise ValueError('Frame times must be positive and finite')
    ordered=sorted(times)
    n=len(times)
    def q(fraction):
        return ordered[math.ceil(fraction*n)-1]
    return dict(frames=n,fps=1000*n/sum(times),p50=q(.50),p95=q(.95),p99=q(.99),
                maximum=ordered[-1],over16=sum(t>TARGET for t in times),over33=sum(t>2*TARGET for t in times))

def analyze(csv_file,log):
    device=adapter(log)
    if ' FG=1' in log or ' FG=0' not in log or 'RivWay gallery Traverse PASS' not in log:
        raise ValueError('Need completed Traverse and disabled frame generation')
    tracks=defaultdict(list)
    for m in TRACES.finditer(log):
        if CAMERA.fullmatch(m[1]):
            tracks[m[1]].append([int(m[2]),*map(float,m.groups()[2:-2]),int(m[8]),int(m[9])])
    if not tracks:
        raise ValueError('Add --option RivWayTimings and --reel Traverse to bench_graphics.py')
    all_times=[]
    rows=[]
    seen=set()
    levels=set()
    samples=use=0
    for line in csv.DictReader(csv_file):
        key=line.pop('scene')
        match=CAMERA.fullmatch(key)
        if not match:
            continue
        levels.add(int(match[2]))
        row={k:float(v) for k,v in line.items() if v}
        if not all(math.isfinite(v) for v in row.values()) or key in seen or row['screen']!=100:
            raise ValueError('Need one finite row per view at native scale: '+key)
        seen.add(key)
        trace=tracks[key]
        if len(trace)!=row['frames'] or not trace or any(b[0]!=a[0]+1 for a,b in zip(trace,trace[1:])):
            raise ValueError('Missing or repeated samples: '+key)
        times=[r[1] for r in trace]
        report=stats(times)
        for k in ('p50','p95','p99','fps'):
            if abs(report[k]-row[k])>.02:
                raise ValueError('Inconsistent meter and trace for '+key+' '+k)
        # The engine counts misses *before* rounding samples to microseconds.
        # Report that exact count. Sanity-check the rounding ambiguity.
        low=sum(t>TARGET+.0005 for t in times)
        high=sum(t>TARGET-.0005 for t in times)
        if not low<=row['over16']<=high:
            raise ValueError('Inconsistent frame budget in '+key)
        label=NAMES.get(match[3],'Ділянка '+match[3])
        row.update(label=label,key=key,trace=trace,over33=report['over33'])
        rows.append(row)
        all_times.extend(times)
        if 'readings' in row:
            samples+=row['readings']
            use+=row['readings']*row['gpuPercent']
    if not rows or set(tracks)!=seen or len(levels)!=1:
        raise ValueError('Mismatched log and CSV or mixed graphics presets')
    baseline={(r.get('beforeGpu'),r.get('beforeMiB')) for r in rows}
    if len(baseline)!=1:
        raise ValueError('Mixed adapter baselines')
    load,used=baseline.pop()
    if (load is None)!=(used is None) or load is not None and (not 0<=load<=100 or used<0):
        raise ValueError('Invalid adapter baseline')
    budgets=[r['budgetMiB'] for r in rows if r.get('budgetMiB',0)>0]
    summary=stats(all_times)
    summary.update(over16=int(sum(r['over16'] for r in rows)),adapter=device,level=LEVELS[levels.pop()],
        gpu=use/samples if samples else None,readings=int(samples),peak=max(r['peakMiB'] for r in rows),
        vram=max((r['adapterMiB'] for r in rows if 'adapterMiB' in r),default=None),
        beforeGpu=load,beforeMiB=used,minBudget=min(budgets,default=None),maxBudget=max(budgets,default=None),
        worst=min(r['fps'] for r in rows),overBudget=int(sum(r['overBudget'] for r in rows)))
    return summary,rows

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('label')
    args=parser.parse_args()
    name=args.label
    if not re.fullmatch('[a-zA-Z0-9_-]+',name):
        parser.error('Choose an alphanumeric label.')
    log=(HERE/(name+'.log')).read_text(encoding='utf8',errors='replace')
    with (HERE/(name+'.csv')).open(encoding='utf8',newline='') as f:
        result,rows=analyze(f,log)
    print(json.dumps(dict(views=len(rows),**{k:round(v,3) if isinstance(v,float) else v for k,v in result.items()})))
    device=html.escape(result.pop('adapter'))
    output=HERE/(name+'-frames.html')
    data=json.dumps([result,rows],ensure_ascii=False,separators=(',',':'),allow_nan=False)
    output.write_text(PAGE.replace('@@NAME@@',name).replace('@@TRACE@@',data.replace('<',r'\u003c'))
                      .replace('@@DEVICE@@',device),encoding='utf8')
    print(output)


PAGE="""<!doctype html><html lang="uk"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>RivWay · Час кадру в русі</title>
<style>
:root{color-scheme:dark;--fg:#ecf5f7;--dim:#afbcc9;--hi:#79dfbc;--line:#303941;--amber:#ffb463}
*{box-sizing:border-box}
body{background:#101519;color:var(--fg);font:15px/1.5 'Segoe UI',sans-serif;margin:0;font-variant-numeric:tabular-nums}
main{max-width:1360px;margin:auto;padding:30px 4vw 60px}
header,hgroup,.stats,nav,.line{display:flex;align-items:center;gap:16px;flex-wrap:wrap;justify-content:space-between}
header{border-bottom:1px solid var(--line);padding-bottom:20px;letter-spacing:.1em}
header strong,em,a{color:var(--hi);font-style:normal} small,th,p,label,footer{color:var(--dim)}
h1,h2{font-weight:500;margin:23px 0 0} h1{font-size:clamp(24px,3vw,34px)}
h2{font-size:23px;margin:21px 0 14px} p{margin:5px 0 17px}
.stats{border-block:1px solid var(--line);padding:21px 0}
.stats strong{display:block;font-size:clamp(19px,1.7vw,26px);font-weight:560}
select,button{font:inherit;cursor:pointer;border:0;background:#23303a;color:inherit;padding:7px 14px;border-radius:4px}
nav{margin:25px 0 10px}
section{overflow:auto;max-height:480px}
table{border-spacing:0;width:100%;white-space:nowrap}
th,td{text-align:right;border-bottom:1px solid var(--line);padding:8px 14px}
th{font-weight:500;font-size:13px;position:sticky;top:0;background:#171f28}
th:first-child,td:first-child{text-align:left}
tr[aria-current=true]{background:#21383c}
td button{padding:0;background:none}
.hot{color:var(--amber)}
figure{margin:15px 0;display:grid;grid-template-columns:1fr 1fr;gap:24px;align-items:center}
#chart{width:100%;height:auto;display:block;cursor:crosshair;background:#141c22}
#chart:focus-visible{outline:2px solid var(--hi)}
img{display:block;max-width:100%;aspect-ratio:16/9}
a{font-size:14px} hgroup{margin:0} footer{font-size:14px;margin-top:24px}
.line{padding-block:9px;font-size:14px;gap:9px}
@media(max-width:960px){figure{grid-template-columns:auto;gap:8px}.stats div{width:30%}}
@media(max-width:560px){.stats div{width:45%}main{padding:18px 12px}header small{letter-spacing:0}}
</style>
<main>
<header><strong>RIVWAY &nbsp; / &nbsp; ТЕСТ У РУСІ</strong><small>@@DEVICE@@</small></header>
<h1>Час кадру на дорогах острова</h1>
<p id="desc"></p>
<div id="stats" class="stats"></div>
<p id="pressure"></p>
<nav><label>Ділянка &nbsp;<select id="scene"></select></label><button id="peak">Найдовший кадр</button></nav>
<figure>
<div><svg viewBox="0 0 660 322" role="slider" aria-label="Перегляд кадрів" tabindex="0" id="chart"></svg>
<div class="line" id="sample"></div></div>
<div><a id="file" target="_blank"><img id="photo" alt="Кадр ділянки з гри"></a>
<div class="line"><small>Огляд ділянки після вимірювання</small><a target="_blank" id="raw">Відкрити PNG ↗</a></div></div>
</figure>
<p id="inside"></p>
<hgroup><h2>Результати за ділянками</h2><label>Сортування &nbsp;<select id="order">
<option value="p99">За P99</option><option value="fps">За FPS</option><option value="maxMs">За найдовшим кадром</option>
<option value="over16">За перевищеннями</option><option value="key">За назвою</option></select></label></hgroup>
<section><table><thead><tr><th>Ділянка</th><th>FPS</th><th>GPU</th><th>VRAM</th>
<th>GPU, мс</th><th>P95, мс</th><th>P99, мс</th><th>Пік, мс</th><th>&gt; 16,67 мс</th><th>&gt; 33,33 мс</th></tr></thead><tbody id="list"></tbody></table></section>
<footer><p>Кожен проїзд відбувається за визначеною траєкторією з трафіком та HUD. Кожен крок камери становить 1,08 м, що відповідає 233 км/год за 60 Гц. Прогрів і створення знімків виключені. P95 та P99 показують час, у який уклалися відповідно 95% і 99% кадрів. Наведи вказівник на графік або перейди до нього клавішею Tab і користуйся стрілками.</p>
<p>На графіку показано час між послідовними кадрами. Середнє завантаження адаптера включає інші програми. Дані отримано через nvidia-smi. VRAM у таблиці показує пік локальної пам’яті процесу в Unreal. Таймери потоків і відеокарти відображають останні завершені вимірювання та можуть відставати на кілька кадрів.</p>
<a href="@@NAME@@.csv">Завантажити CSV</a></footer>
</main>
<script>
const [data,rows]=@@TRACE@@, el=id=>document.getElementById(id);
const f=(v,n=1)=>Number(v).toLocaleString('uk-UA',{minimumFractionDigits:n,maximumFractionDigits:n});
const pc=v=>v==null?'—':f(v)+'%', mem=v=>f(v/1024,2)+' ГіБ', budget=1000/60;
const mark=(s,v)=>'<div><small>'+s+'</small><strong>'+v+'</strong></div>';
el('desc').textContent=data.level+' · 1920 × 1080 · 100% · без генерації кадрів · '+rows.length+' проїздів · '+f(data.frames,0)+' кадрів';
el('stats').innerHTML=mark('Середня частота',f(data.fps)+' FPS')+mark('P95',f(data.p95,2)+' мс')+
 mark('P99',f(data.p99,2)+' мс')+mark('До 16,67 мс',f(100*(1-data.over16/data.frames),2)+'%')+
 mark('Завантаження GPU',pc(data.gpu))+mark('Пік VRAM',mem(data.peak));
const memory=[];
if(data.beforeGpu!=null)memory.push('Перед запуском GPU працював на '+pc(data.beforeGpu)+', було зайнято '+mem(data.beforeMiB)+'.');
if(data.vram!=null)memory.push('Пік на всій відеокарті за показами драйвера — '+mem(data.vram)+'.');
if(data.minBudget!=null)memory.push('Бюджет гри в кінці проїздів — '+mem(data.minBudget)+
 (data.maxBudget-data.minBudget>=10.24?' – '+mem(data.maxBudget):'')+'.');
memory.push('Кадрів понад бюджет пам’яті — '+f(data.overBudget,0)+'.');
el('pressure').textContent=memory.join(' ');
if(data.overBudget)el('pressure').style.color='#ffb577';
let selected=rows.reduce((a,b)=>a.p99>b.p99?a:b), focus=0, X=()=>0;
const svg=el('chart');
for(const row of rows)el('scene').add(new Option(row.label,row.key));
function sample(i){
 const r=selected.trace;
 focus=Math.min(r.length-1,Math.max(0,Math.round(i)));
 const [n,wall,game,render,rhi,gpu]=r[focus],x=X(focus);
 el('stick').setAttribute('d','M'+x+' 20V285');
 svg.setAttribute('aria-valuenow',n); svg.setAttribute('aria-valuetext',n+' · '+f(wall,2)+' мс');
 el('sample').innerHTML='<b>№ '+n+' · '+f(wall,2)+' мс</b><small>Гра '+f(game)+' · Рендер '+f(render)+' · RHI '+f(rhi)+' · GPU '+f(gpu)+' мс</small>';
}
function table(){
 const order=el('order').value;
 const list=el('list');list.replaceChildren();
 for(const row of [...rows].sort((a,b)=>order==='key'?a.label.localeCompare(b.label,'uk'):order==='fps'?a.fps-b.fps:b[order]-a[order])){
  const tr=document.createElement('tr'),button=document.createElement('button');
  tr.setAttribute('aria-current',row===selected);
  button.textContent=row.label;button.onclick=()=>{select(row);svg.focus()};
  tr.insertCell().append(button);
  for(const v of [f(row.fps),pc(row.gpuPercent),mem(row.peakMiB),f(row.gpu,2)])tr.insertCell().textContent=v;
  for(const key of ['p95','p99','maxMs','over16','over33']){
   const cell=tr.insertCell(),count=key.startsWith('over');
   cell.textContent=f(row[key],count?0:2);
   if(row[key]>(count?0:budget))cell.className='hot';
  }
  list.append(tr);
 }
}
function select(row){
 selected=row;el('scene').value=row.key;
 el('photo').src=el('file').href=el('raw').href='@@NAME@@Views/'+row.key+'.png';
 const t=row.trace,top=Math.max(20,Math.ceil(row.maxMs*1.09/5)*5);
 X=i=>50+584*i/Math.max(1,t.length-1);
 const Y=ms=>285-ms*260/top, limit=Y(budget);
 let art='';
 for(let k=0;k<=4;k++){
  const ms=k*top/4,y=Y(ms);
  art+='<path stroke="#2c3b45" d="M50 '+y+'H634"/><text x="39" y="'+(y+5)+'" text-anchor="end" fill="#b2c1cd" font-size="14">'+f(ms,ms%1===0?0:1)+'</text>';
 }
 art+='<path stroke="#ffb463" stroke-dasharray="6 5" d="M50 '+limit+'H634"/><text x="54" y="'+(limit-6)+'" font-size="14" fill="#ffb463">60 FPS</text>';
 art+='<polyline stroke="#79dfbc" stroke-linejoin="round" stroke-width="2" fill="none" points="'+t.map((v,i)=>X(i)+','+Y(v[1])).join(' ')+'"/>';
 for(let i=0;i<t.length;i++) if(t[i][1]>budget)
  art+='<circle cx="'+X(i)+'" cy="'+Y(t[i][1])+'" r="3" fill="#ffb463"/>';
 svg.innerHTML=art+'<path id="stick" stroke="white" opacity=".75"/><g fill="#b2c1cd" font-size="14"><text x="10" y="13">мс</text><text x="50" y="310">№ '+t[0][0]+'</text><text x="634" y="310" text-anchor="end">№ '+t.at(-1)[0]+'</text></g>';
 svg.setAttribute('aria-valuemin',t[0][0]);svg.setAttribute('aria-valuemax',t.at(-1)[0]);
 el('inside').textContent=row.label+' · '+f(row.fps)+' FPS · '+row.over16+' з '+row.frames+' кадрів довші за 16,67 мс · пік '+f(row.maxMs,2)+' мс';
 const maximum=Math.max(...t.map(k=>k[1]));sample(t.findIndex(s=>s[1]===maximum));table();
}
el('peak').onclick=()=>select(rows.reduce((a,b)=>a.maxMs>b.maxMs?a:b));
el('scene').onchange=e=>select(rows.find(s=>s.key===e.target.value));
el('order').onchange=table;
svg.onpointermove=e=>{const p=svg.getBoundingClientRect();sample(((e.clientX-p.left)*660/p.width-50)*(selected.trace.length-1)/584)};
svg.onkeydown=e=>{
 if(['ArrowRight','ArrowLeft','Home','End'].includes(e.key)){
  e.preventDefault();sample(e.key==='Home'?0:e.key==='End'?selected.trace.length:focus+(e.key==='ArrowRight'?1:-1));
 }
};
select(selected);
</script></html>"""

if __name__=='__main__':
    main()
