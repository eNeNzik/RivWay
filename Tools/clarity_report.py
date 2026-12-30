"""Build a local, pixel-for-pixel comparison of Win64 gallery captures.

python -I Tools/clarity_report.py --pair LegacyHD FocusHD --pair LegacyQHD FocusQHD \
    --signs InkOld NativeSigns --small NativeHalfSigns --motion MotionTAA MotionTSR
Use the same graphics level, replay and tick count within each pair. The
HTML reads original screenshots from sibling directories. No service needed.
"""
from argparse import ArgumentParser
import csv
from collections import defaultdict
import json
from math import ceil
from pathlib import Path
import re
from statistics import mean
import struct

ROOT = Path(__file__).resolve().parents[1] / 'Saved' / 'Tests'

PLACES = {
    'Fork': 'Розвилка', 'RedCut': 'Червоний каньйон', 'FirShoulder': 'Хвойний ліс',
    'ChalkBank': 'Скелястий схил', 'Meadow': 'Луки', 'Conifers': 'Сосни',
    'Highway': 'Магістраль', 'Estuary': 'Узбережжя'
}
RACES = {
    'GateRush': ('Контрольна точка', 0), 'LastRush': ('Фініш', 0),
    'GateFar': ('Далека точка', 0), 'FastBend': ('Поворот', 0),
    'GateClose': ('Зближення', 0), 'GateHold': ('Точка на зупинці', 0),
    'LastHold': ('Фініш на зупинці', 0), 'StartBoard': ('Старт події', 1),
    'RepairTag': ('Заправка', 4), 'HomeTag': ('Сховище', 4),
    'LinePassed': ('Після фінішу', None)
}

def png(path):
    with path.open('rb') as f:
        head = f.read(24)
    if not head.startswith(b'\x89PNG\r\n\x1a\n'):
        raise ValueError(path)
    return struct.unpack('>II', head[16:])

def primary_views(log, size, counts, *, fixed=100., floor=None):
    """Expand contiguous measured render frames. Exclude all warm-up and UI views."""
    w, h = size
    views = {name: [] for name in counts}
    for name, first, frames, x, y in re.findall(
            r'RivWay raster (\w+) from=(\d+) frames=(\d+) primary=(\d+)x(\d+)', log):
        first, frames, x, y = map(int, (first, frames, x, y))
        if name not in counts or first != len(views[name]) or frames < 1 or first+frames > counts[name]:
            raise ValueError('Invalid sequence of primary views for '+name)
        if floor is not None:
            if not (w*floor/100-2 <= x <= w+2 and h*floor/100-2 <= y <= h+2 and abs(x-y*w/h) < 5):
                raise ValueError(f'{name} changed aspect or left the dynamic range at {x}x{y}')
        elif max(abs(x-w*fixed/100), abs(y-h*fixed/100)) >= 3:
            raise ValueError(f'{name} rendered an unexpected {x}x{y} at {fixed}%')
        views[name].extend([(x,y)]*frames)
    if not views or any(len(views[n]) != count or count <= 0 for n, count in counts.items()):
        raise ValueError('The measured primary render extents do not cover the whole run')
    return views


class Run:
    def __init__(self, name):
        if not re.fullmatch(r'[A-Za-z0-9_-]+', name):
            raise ValueError(name)
        self.name = name
        with (ROOT / (name+'.csv')).open(encoding='utf-8', newline='') as f:
            self.rows = {row['scene']: row for row in csv.DictReader(f)}
        if not self.rows:
            raise ValueError(name)
        self.log = (ROOT / (name+'.log')).read_text(encoding='utf-8', errors='replace')
        if re.search(r'FG=1|Fatal error|RivWay .* FAIL|Ensure condition failed|LogOutputDevice: Error:', self.log):
            raise ValueError(name+' is not a clean run without frame generation')
        self.size = png(ROOT / self.path(next(iter(self.rows))))
        self.hold = int(re.search(r'-RivWayGalleryHold=(\d+)', self.log)[1])
        self.quality = re.search(r'RivWay picture \| preset=(\d+) .*? aa=(\d+) ', self.log)
        self.optimized = ' optimized=1 ' in self.log
        self.times = defaultdict(list)
        for label, ms in re.findall(r'RivWay frame (\w+) index=\d+ ms=([\d.]+)', self.log):
            self.times[label].append(float(ms))
        self.drive = dict(re.findall(r'RivWay traverse (\w+) (x=\S+ y=\S+ model=\d+)', self.log))
        self.pose = dict(re.findall(r'RivWay detail frame (\w+) (error=\S+ heading=\S+)', self.log))
        self.race = {n: (int(frame), float(velocity)) for n, frame, velocity in re.findall(
            r'RivWay burst (\w+) frame=(\d+) kmh=([\d.]+)', self.log)}
        self.cards = {(int(f), int(s)): [float(x), float(y)] for f, s, x, y in re.findall(
            r'RivWay marker frame=(\d+) style=(\d+) native=\d+x\d+ x=([-\d.]+) y=([-\d.]+)', self.log)}
        gpu = re.search(r'RivWay GPU \| (.*?) RTX=', self.log)
        self.gpu = gpu[1] if gpu else ''

    def path(self, scene):
        if not re.fullmatch(r'\w+', scene):
            raise ValueError(scene)
        return self.name+'Views/'+scene+'.png'

    def method(self, labels):
        ids = {int(float(self.rows[n]['aaMethod'])) for n in labels if self.rows[n].get('aaMethod')}
        if not ids and self.quality:  # Before the raster audit was added.
            ids.add((2, 4)[int(self.quality[2])])
        if len(ids) != 1 or not ids <= {2, 4}:
            raise ValueError('Expected one native AA method for '+self.name)
        return {2: 'TAA', 4: 'TSR'}[ids.pop()]

    def summary(self, labels):
        if not self.optimized or not self.quality or self.quality[1] != '3' or ' adaptive=1' in self.log:
            raise ValueError(self.name+' is not the optimized Ultra preset')
        if any(float(self.rows[n]['screen']) != 100 for n in labels):
            raise ValueError(self.name+' is not at native resolution')
        if any(n not in self.pose or (n.startswith('Route') and n not in self.drive) for n in labels):
            raise ValueError(self.name+' is missing camera coordinates')
        return self.statistics(labels)

    def full_race(self, expected_gpu):
        # Retain archived nine-gate captures alongside the extended circuit.
        # One third of each recording warms the renderer, six frames go to I/O.
        route = {3723: (9, 2474), 10353: (27, 6894)}.get(self.hold)
        scene = 'LinePassed'
        if not route or list(self.rows) != [scene] or self.gpu != expected_gpu:
            raise ValueError(self.name+' needs the full race on the same GPU')
        if ('RivWay gallery RouteSigns PASS' not in self.log
                or ' FG=0' not in self.log or '-RivWayBurst=' in self.log
                or '-RivWayGPULog' in self.log or '-RivWayMarkerAudit' in self.log):
            raise ValueError(self.name+' has debug captures or an invalid timing mode')
        finish = re.search(r'RivWay sign run LinePassed step=(\d+) race=(\d+) passed=(\d+) '
                           r'gates=(\d+) kmh=([\d.]+) phase=3 crashes=0\b', self.log)
        if not finish or finish[3] != finish[4] or int(finish[2]) != 1 or int(finish[3]) != route[0] or not route[1]-1 <= int(finish[1]) <= route[1]+2:
            raise ValueError(self.name+' did not finish the expected race')
        indices = [int(i) for i in re.findall(r'RivWay frame LinePassed index=(\d+)', self.log)]
        if indices != list(range(self.hold//3+1, self.hold-5)):
            raise ValueError(self.name+' has a missing, reordered or repeated frame')
        row = self.rows[scene]
        if int(float(row['overBudget'])) or not self.quality:
            raise ValueError(self.name+' exceeds the memory budget or has no profile')
        metrics = self.statistics([scene])
        samples = self.times[scene]
        if min(samples) <= 0 or any(abs(float(row[key])-metrics[key]) > .06 for key in ('p95','p99','fps')):
            raise ValueError(self.name+' has inconsistent frame statistics')
        metrics['over33'] = sum(ms > 2000/60 for ms in samples)
        metrics['worst'] = round(max(samples), 2)
        metrics['level'] = ('Low', 'Medium', 'High', 'Ultra', 'Custom')[int(self.quality[1])]
        metrics['resolution'] = '×'.join(map(str, self.size))
        metrics['aa'] = self.method([scene])+' '+str(round(float(row['primary'])))+'%'
        if 'FG=0 adaptive=1' in self.log:
            limits = re.search(r'RivWay resolve LinePassed .*?adaptive=2 floor=(\d+) ceiling=100 budget=16\.67', self.log)
            if not limits or self.method([scene]) != 'TSR' or float(row['primary']) != 100:
                raise ValueError(self.name+' needs a verified adaptive TSR profile')
            sizes = primary_views(self.log, self.size, {scene:len(samples)}, floor=int(limits[1]))[scene]
            metrics['scales'] = [round(x*100/self.size[0], 1) for x, y in sizes]
            limits = [min(metrics['scales']), max(metrics['scales'])]
            metrics['aa'] = 'TSR · Авто '+('–'.join(f'{x:g}' for x in sorted(set(limits))))+'%'
        metrics['optimize'] = self.optimized
        metrics['race'] = [int(finish[i]) for i in (1,2,3)]
        pace = re.findall(r'RivWay pace LinePassed index=(\d+) tick=(\d+) passed=(\d+) kmh=([\d.]+)', self.log)
        if pace:
            if ([int(frame) for frame, *_ in pace] != indices
                    or any(int(tick) != min(j+1, int(finish[1])) for j, (_,tick,_,_) in enumerate(pace))):
                raise ValueError(self.name+' is not a continuous drive')
            gates = [int(item[2]) for item in pace]
            if gates != sorted(gates) or sorted(set(gates)) != list(range(int(finish[3])+1)):
                raise ValueError(self.name+' missed a checkpoint')
            metrics['marks'] = [gates.index(i) for i in range(1, int(finish[3])+1)]
            metrics['speed'] = [round(float(item[3])) for item in pace]
            fast = [ms for ms, item in zip(samples,pace) if float(item[3]) >= 250]
            if not fast:
                raise ValueError(self.name+' is missing the high-speed segment')
            metrics['fast'] = dict(frames=len(fast), fps=round(1000/mean(fast),1),
                                   p95=round(sorted(fast)[ceil(.95*len(fast))-1],2))
        metrics['trace'] = samples
        return metrics

    def statistics(self, labels):
        if '-benchmark ' in self.log:
            raise ValueError(self.name+' uses a fixed time step')
        samples = []
        for label in labels:
            n = int(float(self.rows[label]['frames']))
            if len(self.times[label]) != n:
                raise ValueError(self.name+' needs RivWayTimings for '+label)
            samples.extend(self.times[label])
        samples.sort()
        readings = sum(float(self.rows[n].get('readings') or 0) for n in labels)
        load = sum(float(self.rows[n].get('readings') or 0)*float(self.rows[n].get('gpuPercent') or 0)
                   for n in labels)
        # The microsecond trace loses some precision on the 16.667 ms boundary.
        late = sum(int(float(self.rows[n]['over16'])) for n in labels)
        if not sum(t>1000/60+.0005 for t in samples) <= late <= sum(t>1000/60-.0005 for t in samples):
            raise ValueError(self.name+' contains mismatched frame data')
        def values(key):
            return [float(self.rows[n][key]) for n in labels if self.rows[n].get(key)]
        return dict(
            fps=round(1000/mean(samples), 1),
            p95=round(samples[ceil(.95*len(samples))-1], 2),
            p99=round(samples[ceil(.99*len(samples))-1], 2),
            miss=round(100*late/len(samples), 1),
            load=round(load/readings, 1) if readings else None,
            vram=round(max(values('peakMiB'))) if values('peakMiB') else None,
            frameCount=len(samples), scenes=len(labels))

def pair(a, b, scene, name, focus, speed=None):
    pa, pb = a.path(scene), b.path(scene)
    if png(ROOT / pa) != b.size or png(ROOT / pb) != b.size or a.size != b.size:
        raise ValueError('Output resolutions do not match for '+scene)
    if a.hold != b.hold or a.rows[scene]['frames'] != b.rows[scene]['frames']:
        raise ValueError('Mismatched hold times for '+scene)
    if a.pose.get(scene) != b.pose.get(scene) or a.drive.get(scene) != b.drive.get(scene):
        raise ValueError('Mismatched route for '+scene)
    return dict(left=pa, right=pb, title=name, focus=focus, speed=speed,
                key=scene, size=b.size)

def build(args):
    data, measured = [], []
    all_runs = [Run(n) for n in args.signs]
    if args.small:
        all_runs.append(Run(args.small))
    end = all_runs[1]
    for i in range(len(all_runs)-1):
        a, b = all_runs[i:i+2]
        group = []
        for scene, (title, style) in RACES.items():
            if scene not in b.rows:
                continue
            frame, speed = b.race[scene]
            if a.race[scene][1] != speed:
                raise ValueError('Mismatched replay for '+scene)
            focus = b.cards[frame, style] if style is not None else [b.size[0]*.5, b.size[1]*.4]
            group.append(pair(a, b, scene, title, focus, round(speed)))
        if not i:
            text = 'Той самий заїзд із водієм-ботом. Ліворуч напис рендериться зі світом. Праворуч гра додає його після згладжування та враховує глибину сцени.'
            tabs = ('Написи', 'До · '+a.method(a.rows), 'Після · '+b.method(b.rows))
        else:
            def percent(run):
                return int(float(next(iter(run.rows.values()))['primary']))
            text = 'Однакова вихідна роздільність. Змінюється масштаб рендерингу тривимірного світу. Звірте краї літер і цифри спідометра.'
            tabs = ('Масштаб', f'Сцена {percent(a)}%', f'Сцена {percent(b)}%')
        if group:
            data.append(dict(title=tabs[0], left=tabs[1], right=tabs[2], shots=group,
                             caption=text, local=True))
    if 'DepthOpen' in end.rows:
        shots = []
        for key,title in [('DepthEdge','Край кузова'),('DepthHide','За кузовом')]:
            item = pair(end, end, key, title, [end.size[0]*.5,end.size[1]*.5])
            item['left'] = end.path('DepthOpen')
            shots.append(item)
        data.append(dict(title='Перекриття', left='Відкрито', right='За автомобілем',
                         shots=shots, local=True,
                         caption='Три точки огляду біля нерухомого авто. Частину напису перекриває видимий кузов.'))
    if args.motion:
        low, high = (Run(n) for n in args.motion)
        def method(run):
            optics = next(iter(run.rows.values()))
            return run.method(run.rows)+' '+str(round(float(optics['primary'])))+'%'
        shots = []
        for scene in ('GateRush', 'LastRush', 'GateFar', 'FastBend'):
            title, style = RACES[scene]
            if scene not in high.rows:
                continue
            shot = pair(low, high, scene, title, [0, 0])
            seq = [key for key in high.race if key == scene or key.startswith(scene+'_b')]
            frames = []
            if any(high.race[left][0]+1 != high.race[right][0] for left,right in zip(seq,seq[1:])):
                raise ValueError('Missing frames in '+scene)
            if len(seq) < 2:
                raise ValueError('Use --option RivWayBurst=N to capture sequences')
            for key in seq:
                t, speed = high.race[key]
                f, other = low.race[key]
                if speed != other or f-low.race[scene][0] != t-high.race[scene][0]:
                    raise ValueError('Mismatched simulation frames for '+key)
                pos = high.cards[t, style]
                if pos != low.cards[f, style]:
                    raise ValueError('Mismatched projection for '+key)
                for run in (low, high):
                    if png(ROOT/run.path(key)) != high.size:
                        raise ValueError('Mismatched output size for '+key)
                frames.append(dict(left=low.path(key), right=high.path(key),
                                   speed=round(speed), focus=pos))
            shot['frames'] = frames
            shots.append(shot)
        if shots:
            data.append(dict(title='Покадрово', left=method(low), right=method(high),
                             shots=shots, local=True,
                             caption='Сусідні кадри з інтервалом 1/60 с. У режимі 1:1 камера перегляду стежить за написом. Відкрийте весь кадр, щоб оцінити рух на екрані.'))
    for before, after in args.pair:
        a, b = Run(before), Run(after)
        if not a.gpu or a.gpu != b.gpu:
            raise ValueError('GPU changed between captures')
        size = '×'.join(map(str,b.size))
        for prefix, activity in [('Rolling','Рух'), ('View','Зупинка'), ('Route','Трафік')]:
            scenes = [n for n in b.rows if n.startswith(prefix)]
            if not scenes:
                continue
            samples = [a.summary(scenes), b.summary(scenes)]
            frame = dict(title=activity, size=size, times=samples)
            measured.append(frame)
            shots = []
            for n in scenes:
                tag = n.split('_',1)[1]
                place = PLACES.get(tag,'Відрізок '+tag)
                x, y = ((.39,.303) if tag=='FirShoulder' else (.50,.345))
                shots.append(pair(a, b, n, place, [b.size[0]*x,b.size[1]*y]))
            shots.sort(key=lambda s: 'FirShoulder' not in s['key'])
            data.append(dict(title=activity+' '+str(b.size[1])+'p', left='До · '+a.method(scenes),
                             right='Після · '+b.method(scenes), shots=shots, local=False, timing=frame,
                             caption='Ті самі позиції камери й напрямки. Частоту кадрів виміряно окремо від серійної зйомки написів.'))
    if not data:
        raise ValueError('No matched shots')
    if not re.fullmatch(r'[\w-]+\.html', args.out):
        raise ValueError(args.out)
    display = None
    if args.desktop:
        old, new = [Run(value) for value in args.desktop]
        message = re.search(r'RivWay display \| desktop=(\d+)x(\d+) dpi=(\d+)', new.log)
        if not message or tuple(map(int, message.groups()[:2])) != new.size:
            raise ValueError('The new window does not match its monitor')
        for run in (old, new):
            if re.search(r'(?i)(?:^|\s)-(?:ResX=|ResY=|Res=|ForceRes\b)', run.log):
                raise ValueError('Use --size desktop without overrides')
        name = next(iter(old.rows))
        if (old.hold != new.hold or name not in new.rows or name not in old.pose or old.pose[name] != new.pose[name]
                or old.rows[name]['frames'] != new.rows[name]['frames']):
            raise ValueError('The startup shots need the same route and hold')
        display = dict(dpi=round(int(message[3])*100/96), before=old.size, after=new.size,
                       a=old.path(name), b=new.path(name))
    runs = [Run(key).full_race(end.gpu) for key in args.race]
    if any((run['race'],run.get('marks'),run.get('speed')) !=
           (runs[0]['race'],runs[0].get('marks'),runs[0].get('speed')) for run in runs):
        raise ValueError('Complete replays must follow the same race')
    report = dict(tabs=data, metrics=measured, gpu=end.gpu, display=display, runs=runs)
    result = ROOT / args.out
    result.write_text(PAGE.replace('__CAPTURES__',json.dumps(report, ensure_ascii=False).replace('<','\\u003c')),encoding='utf-8')
    print(result, len(data), 'groups', sum(len(s['shots']) for s in data), 'pairs')

PAGE = r"""<!doctype html>
<html lang="uk">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>RivWay • Чіткість у русі</title>
<style>
*{box-sizing:border-box}html{background:#0b1013;color:#f2f7f8;color-scheme:dark;font:15px/1.4 "Segoe UI",sans-serif;
--ink:#a2b4bc;--edge:#304048;--hi:#94f2da}
body{margin:0 auto;width:min(94vw,1520px);padding:22px 0 42px}
header,.bar,.tools,.links{display:flex;align-items:center;gap:14px;flex-wrap:wrap}
header{justify-content:space-between;padding-bottom:13px}
h1,h2,p{margin:0}h1{font-size:clamp(22px,2vw,31px);font-weight:640;letter-spacing:-.03em}
small,.subtitle{color:var(--ink);font-size:14px}h2{font-size:20px;letter-spacing:-.015em}
.brand{font-size:18px;color:var(--hi);font-weight:720;font-style:italic;letter-spacing:.09em}
nav{display:flex;overflow-x:auto;gap:3px;border-block:1px solid var(--edge);scrollbar-width:thin}
button,select,a{font:inherit;border:1px solid var(--edge);background:#11191e;color:inherit;cursor:pointer;
border-radius:7px;padding:8px 13px;text-decoration:none;transition:background .1s,color .1s}
button:hover,select:hover,a:hover{background:#263135}
nav button{position:relative;background:transparent;border:0;white-space:nowrap;color:var(--ink);padding:11px;font-size:14px;border-radius:0}
nav [aria-pressed=true]{background:#122320;color:var(--hi);box-shadow:inset 0 -2px var(--hi)}
button:focus-visible,input:focus-visible,select:focus-visible,a:focus-visible{outline:2px solid var(--hi);outline-offset:-2px}
.bar{justify-content:space-between;padding:14px 0}
.tools{gap:6px}#status{color:var(--hi);font-variant-numeric:tabular-nums}
select{max-width:53vw}a{background:transparent;color:var(--hi);font-size:14px}
#stage{position:relative;overflow:hidden;width:100%;height:min(64vh,52.87vw);background:#121b20;isolation:isolate;
border-radius:11px;--split:50%}
#stage.local{height:clamp(300px,50vh,560px)}
#stage figure{margin:0;position:absolute;inset:0;overflow:hidden}
#stage img{position:absolute;max-width:none;user-select:none;-webkit-user-drag:none}
#after{clip-path:inset(0 0 0 var(--split))}
.bug{position:absolute;z-index:1;top:14px;padding:5px 13px 6px;background:#080e12a6;border-radius:16px;line-height:1.2;
font-size:13px;pointer-events:none;text-shadow:0 1px 2px #0009}
#l{left:14px}#r{right:14px;color:var(--hi)}
#split{position:absolute;inset:0;width:100%;height:100%;margin:0;cursor:ew-resize;opacity:0;z-index:3;touch-action:pan-y}
#divider{left:var(--split);top:0;bottom:0;position:absolute;width:1px;background:#f3fffc;box-shadow:0 0 4px #040709aa;z-index:2}
#divider span{position:absolute;left:-19px;bottom:8%;font:bold 21px/35px 'Segoe UI';text-align:center;border:1px solid #fff9;
width:39px;height:39px;border-radius:100%;background:#07191ce6;color:white}
#stage:focus-within #divider span{outline:3px solid var(--hi)}
#stage:has(input:focus-visible){outline:2px solid var(--hi)}
#steps{display:flex;align-items:center;gap:12px;margin-top:13px;font-variant-numeric:tabular-nums}
#steps[hidden]{display:none}#pos{flex:1;accent-color:var(--hi);min-width:48px}#count{min-width:55px}
#note{max-width:850px;color:#ccd8de}
.links{margin-left:auto;gap:7px}
#desktop{display:flex;gap:6px;align-items:center;flex-wrap:wrap}
#desktop[hidden]{display:none}
#metrics{margin-top:14px;padding-top:19px;border-top:1px solid var(--edge)}
.scroll{overflow:auto;margin:11px 0}table{width:100%;font-variant-numeric:tabular-nums;white-space:nowrap;border-collapse:collapse}
th,td{text-align:right;border-bottom:1px solid #213039;padding:9px 11px}th{font-weight:500;color:#bed0d9;background:#121c21}
th:first-child,td:first-child{text-align:left}td b{color:var(--hi);font-weight:600}
td span{color:#82979f}tr.active td{background:#172927}
#foot{max-width:990px;color:var(--ink);font-size:14px}
@media(max-width:800px){body{padding:12px 0}.links{margin-left:0}.bar{gap:8px}
#stage{border-radius:6px}.bug{font-size:11px}nav button{font-size:13px}h1{font-size:20px}header{gap:6px}}
#race{margin-top:20px;padding-top:19px;border-top:1px solid var(--edge)}
#race label{color:#c8d9db}.trace{position:relative;height:221px;background:#10171d}
#graph,#cursor{position:absolute;inset:0;width:100%;height:100%}
#cursor{border:0;margin:0;padding:0;opacity:0;cursor:crosshair;touch-action:pan-y}
.trace:focus-within{outline:1px solid var(--hi)}#readout{font-variant-numeric:tabular-nums;padding:10px 3px;color:#d8efed}
#race h2{margin:0 0 9px}#lap{max-width:calc(100vw - 150px)}#laps tr{cursor:pointer}#laps tr:hover td{background:#20323a}
</style>
<header><div class="tools"><span class="brand">RIVWAY</span>　<h1>Чіткість у русі</h1></div><div class="subtitle" id="machine"></div></header>
<nav id="tabs" aria-label="Серія знімків"></nav>
<div class="bar">
 <div class="tools"><button id="prev" aria-label="Попередній кадр">←</button><select id="shot" aria-label="Місце зйомки"></select><button id="next" aria-label="Наступний кадр">→</button></div>
 <span id="status"></span>
 <div class="tools"><button id="all">Увесь кадр</button><button id="one" title="Один піксель зображення на один фізичний піксель">1:1</button><button id="two">2×</button></div>
</div>
<div id="stage">
 <figure><img id="a" alt="Лівий кадр"></figure><figure id="after"><img id="b" alt="Правий кадр"></figure>
 <div id="l" class="bug"></div><div id="r" class="bug"></div>
 <input type="range" id="split" min="0" max="1000" value="500" aria-label="Межа між кадрами">
 <div id="divider"><span>↔</span></div>
</div>
<div id="steps" hidden>
 <button id="back" aria-label="На кадр назад">−1</button><input type="range" id="pos" min="0" max="17" step="1" value="0" aria-label="Кадр із гонки">
 <span id="count"></span><button id="ahead" aria-label="На кадр уперед">+1</button>
</div>
<div class="bar"><p id="note"></p>
<div class="links"><a id="sourceA" target="_blank" rel="noopener">Лівий PNG ↗</a>
<a id="sourceB" target="_blank" rel="noopener">Правий PNG ↗</a></div></div>
<p class="subtitle" id="desktop" hidden></p>
<section id="metrics"><h2>Час кадру та навантаження</h2>
<p class="subtitle">Ліве число показує результат до оновлення, праве — після. Ultra, оптимізацію ввімкнено, генерацію кадрів вимкнено.</p>
<div class="scroll"><table><thead><tr><th>Режим</th><th>Розмір</th><th>Кадрів</th><th>FPS</th><th>P95, мс</th><th>P99, мс</th>
<th>&gt; 16,67 мс, %</th><th>GPU, %</th><th>Відеопам’ять, МіБ</th></tr></thead><tbody id="rows"></tbody></table></div>
<div id="foot">FPS обчислено за сумарним часом кадрів. P95 та P99 показують час, у який вклалися 95% і 99% кадрів. Для 60 FPS на кадр є 16,67 мс. Завантаження GPU виміряне на всьому адаптері. Відеопам’ять показана за піковим значенням процесу гри. Серія «Трафік» охоплює вибрані складні ділянки.</div>
</section>
<section id="race" hidden>
<h2>Від старту до фінішу</h2>
<p class="subtitle" id="course"></p>
<div class="scroll"><table><thead><tr><th>Розмір</th><th>Якість</th><th>Сцена</th><th>FPS</th><th>P95, мс</th><th>P99, мс</th>
<th>&gt; 16,67 мс, %</th><th>&gt; 33,33 мс, кадрів</th><th>GPU, %</th><th>Відеопам’ять, МіБ</th></tr></thead><tbody id="laps"></tbody></table></div>
<div class="bar">
 <div class="tools"><label for="lap">Час кадру</label><select id="lap"></select></div>
 <span class="subtitle"><span style="color:#fcc887">┄ 16,67 мс</span>　·　<span style="color:var(--hi)">━ Середнє за 60 кадрів</span></span>
</div>
<div class="trace"><canvas id="graph" aria-label="Час кожного кадру вздовж маршруту і середнє за 60 кадрів"></canvas>
<input id="cursor" type="range" min="0" max="6895" aria-label="Кадр у заїзді"></div>
<div id="readout" role="status"></div>
<p id="speed"></p>
<p class="subtitle">Перетягніть курсор над графіком або скористайтеся стрілками. Сірі піки показують окремі кадри. Для порівняння в усіх прогонах бот робить один крок симуляції на кадр. Час рендерингу виміряно без обмеження до 60 FPS, генерації кадрів і серійного запису зображень.</p>
</section>
<script>
const data=__CAPTURES__,get=s=>document.getElementById(s),stage=get("stage"),a=get("a"),b=get("b");
let tab=0,index=0,zoom=0,step=0;
const active=()=>data.tabs[tab],photo=()=>active().shots[index];
const current=()=>Object.assign({},photo(),photo().frames?.[step]);
function size(){
 const f=current();if(!f)return;
 const [width,height]=f.size, box=stage.getBoundingClientRect();
 const s=zoom?zoom/(devicePixelRatio||1):Math.min(box.width/width,box.height/height);
 const clamp=(x,w,center)=>w*s<=x?(x-w*s)/2:Math.max(x-w*s,Math.min(0,x/2-s*center));
 const pos=[clamp(box.width,width,f.focus[0]),clamp(box.height,height,f.focus[1])];
 const dpr=devicePixelRatio||1;
 for(const i of [a,b])Object.assign(i.style,{width:width*s+"px",height:height*s+"px",
 left:(Math.round((pos[0]+box.left)*dpr)/dpr-box.left)+"px",top:(Math.round((pos[1]+box.top)*dpr)/dpr-box.top)+"px"});
}
function draw(){
 const page=active(),f=current();
 get("shot").value=index;
 get("steps").hidden=!f.frames;
 if(f.frames){
    const last=f.frames.length-1;
    get("pos").max=last;get("pos").value=step;
    get("count").textContent=(step+1)+" / "+(last+1);
    get("back").disabled=step===0;get("ahead").disabled=step===last;
 }
 for(const [id,side,file,img] of [["l","left","left",a],["r","right","right",b]]){
    get(id).textContent=page[side];
    img.alt=f.title+" · "+page[side];img.src=f[file];get(id==="l"?"sourceA":"sourceB").href=f[file];
 }
 get("status").textContent=f.size.join(" × ")+(f.speed===null?"":"　·　"+f.speed+" км/год");
 get("note").textContent=page.caption;
 history.replaceState(null,"","#"+tab+"-"+index+"-"+zoom+(f.frames?"-"+step:""));
 size();
}
function level(z){
 zoom=z;stage.classList.toggle("local",!!z);
 ["all","one","two"].forEach((id,j)=>get(id).style.color=z===j?"var(--hi)":"");
 draw();
}
function choose(j,k=0,z=null,p=0){
 tab=j;index=k;step=photo().frames?.[p]?p:0;
 const page=active();
 for(const [i,button] of [...get("tabs").children].entries())button.setAttribute("aria-pressed",i===j);
 get("shot").replaceChildren(...page.shots.map((f,n)=>new Option(f.title,n)));
 for(const [i,row] of [...get("rows").children].entries()){
    const m=data.metrics[i];row.classList.toggle("active",!!page.timing&&m.title===page.timing.title&&m.size===page.timing.size);
 }
 level(z===null?(page.local?1:0):z);
}
if(data.display){
 const d=data.display,row=get("desktop");
 const link=(file,label,dims)=>{
    const a=document.createElement("a");a.href=file;a.target="_blank";a.rel="noopener";
    a.textContent=label+" "+dims.join(" × ")+" ↗";return a;
 };
 row.hidden=false;
 row.append("Запуск за масштабу Windows "+d.dpi+"% без заданого розміру вікна　",
            link(d.a,"До",d.before),"　",link(d.b,"Після",d.after));
}
get("machine").textContent=data.gpu+"　/　Windows x64";
const fmt=n=>n===null?"—":n.toLocaleString("uk-UA",{maximumFractionDigits:2});
for(const m of data.metrics){
 const tr=get("rows").insertRow();
 for(const v of [m.title,m.size,m.times[0].frameCount])tr.insertCell().textContent=v;
 for(const k of ["fps","p95","p99","miss","load","vram"]){
    const td=tr.insertCell();
    const v=fmt(m.times[0][k]),w=fmt(m.times[1][k]);
    td.innerHTML="<span>"+v+"　</span><b>"+w+"</b>";
 }
}
get("metrics").hidden=!data.metrics.length;
if (data.runs.length){
 const laps=data.runs, graph=get("graph"), cursor=get("cursor"), combo=get("lap");
 const info=laps[0];
 get("race").hidden=false;
 get("course").textContent=fmt(info.frameCount)+" кадрів у кожному заїзді. Пройдено "+info.race[2]+" з "+info.race[2]+" точок. До вимірювання гра прогрівається на стартовій решітці.";
 const level=m=>m.level+(m.optimize?"":" без оптимізації");
 for (const [i,m] of laps.entries()){
    const tr=get("laps").insertRow();
    for (const v of [m.resolution,level(m),m.aa,m.fps,m.p95,m.p99,m.miss,m.over33,m.load,m.vram]){
       const cell=tr.insertCell();cell.textContent=typeof v==="string"?v:fmt(v);
    }
    combo.add(new Option([m.resolution,level(m),m.aa].join(" · "),i));
    tr.onclick=()=>{combo.value=i;chart()};
 }
 const scale=Math.ceil(Math.max(26,...laps.map(m=>m.worst))/5)*5;
 function chart(){
   const which=+combo.value,m=laps[which],items=m.trace;
   cursor.max=items.length-1;
   const where=+cursor.value;
   for(const [i,row] of [...get("laps").children].entries())row.classList.toggle("active",i===which);
   const ctx=graph.getContext("2d"),box=graph.getBoundingClientRect(),w=box.width,h=box.height,dpr=devicePixelRatio||1;
   graph.width=Math.round(w*dpr);graph.height=Math.round(h*dpr);ctx.scale(dpr,dpr);
   const x=i=>w*i/(items.length-1),y=ms=>h-8-(h-18)*ms/scale;
   ctx.lineWidth=1;ctx.strokeStyle="#243239";ctx.beginPath();
   for(let j=5;j<scale;j+=5){ctx.moveTo(0,y(j));ctx.lineTo(w,y(j))}
   ctx.stroke();
   if(m.marks){
     ctx.strokeStyle="#36545d";ctx.fillStyle="#9abbbf";ctx.font="12px Segoe UI, sans-serif";
     m.marks.forEach((tick,i)=>{
        ctx.fillText((i+1)+"",Math.min(x(tick)+5,w-14),16);ctx.beginPath();
        ctx.moveTo(x(tick),0);ctx.lineTo(x(tick),h);ctx.stroke();
     });
   }
   ctx.strokeStyle="#8796a6";ctx.lineWidth=.8;ctx.beginPath();
   items.forEach((v,i)=>ctx.lineTo(x(i),y(v)));ctx.stroke();
   ctx.strokeStyle="#fcc887";ctx.setLineDash([6,5]);ctx.lineWidth=1.6;ctx.beginPath();
   ctx.moveTo(0,y(1000/60));ctx.lineTo(w,y(1000/60));ctx.stroke();ctx.setLineDash([]);
   ctx.strokeStyle="#83f6de";ctx.lineWidth=2;ctx.beginPath();
   let sum=0,mean=0;
   items.forEach((v,i)=>{
      sum+=v;if(i>=60)sum-=items[i-60];
      const ms=sum/Math.min(i+1,60);ctx.lineTo(x(i),y(ms));if(i===where)mean=ms;
   });ctx.stroke();
   ctx.strokeStyle="#eee";ctx.lineWidth=1;ctx.beginPath();ctx.moveTo(x(where),0);ctx.lineTo(x(where),h);ctx.stroke();
   ctx.fillStyle="#fff";ctx.beginPath();ctx.arc(x(where),y(items[where]),3.8,0,Math.PI*2);ctx.fill();
   ctx.fillStyle="#b9ced6";ctx.font="12px Segoe UI, sans-serif";ctx.fillText(fmt(scale)+" мс",8,16);
   get("speed").textContent=m.fast?
      "Від 250 км/год　·　"+fmt(m.fast.frames)+" кадрів　·　"+fmt(m.fast.fps)+" FPS　·　P95 "+fmt(m.fast.p95)+" мс. Цифри вгорі позначають контрольні точки та фініш.":"";
   const kmh=m.speed?"　·　"+fmt(m.speed[where])+" км/год":"";
   const extent=m.scales?"　·　сцена "+fmt(m.scales[where])+"%":"";
   get("readout").textContent="Кадр "+fmt(where+1)+kmh+extent+"　·　"+fmt(items[where])+" мс　·　"+fmt(Math.round(10000/mean)/10)+" FPS за останні "+Math.min(where+1,60)+" кадрів　·　найдовший кадр "+fmt(m.worst)+" мс";
   cursor.setAttribute("aria-valuetext",get("readout").textContent);
 }
 cursor.value=info.trace.indexOf(Math.max(...info.trace));cursor.oninput=chart;combo.onchange=chart;
 addEventListener("resize",chart);chart();
}
data.tabs.forEach((p,j)=>{const n=document.createElement("button");n.textContent=p.title;n.onclick=()=>choose(j);get("tabs").append(n)});
function frame(n){if(photo().frames?.[n]){step=n;draw()}}
get("pos").oninput=e=>frame(+e.target.value);
get("back").onclick=()=>frame(step-1);get("ahead").onclick=()=>frame(step+1);
function move(i){step=0;const n=active().shots.length; index=(i+n)%n;draw()}
get("prev").onclick=()=>move(index-1);get("next").onclick=()=>move(index+1);
get("shot").onchange=e=>move(+e.target.value);
get("all").onclick=()=>level(0);get("one").onclick=()=>level(1);get("two").onclick=()=>level(2);
get("split").oninput=e=>stage.style.setProperty("--split",(+e.target.value/10)+"%");
addEventListener("resize",size);
const [t,n,z,p]= location.hash.slice(1).split("-").map(Number);
if(data.tabs[t]?.shots[n]&&[0,1,2].includes(z))choose(t,n,z,p);else choose(0);
</script>
</html>"""


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('--pair', nargs=2, action='append', default=[])
    p.add_argument('--signs', nargs=2, required=True)
    p.add_argument('--small')
    p.add_argument('--desktop', nargs=2, metavar=('BEFORE', 'AFTER'))
    p.add_argument('--motion', nargs=2, metavar=('LOW','HIGH'))
    p.add_argument('--race', action='append', default=[], help='Full RouteSigns@6x1 timed drive with --frames 10353')
    p.add_argument('--out', default='Clarity.html')
    build(p.parse_args())
