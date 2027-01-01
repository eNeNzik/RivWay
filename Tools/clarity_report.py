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

# The contact solver can report -0.00 at rest and negative speeds on rebound.
KMH = r'kmh=(-?\d+(?:\.\d+)?)(?=\s|$)'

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


def race_pace(log, scene):
    return re.findall(r'RivWay pace '+re.escape(scene)+r' index=(\d+) tick=(\d+) passed=(\d+) '+KMH, log)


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
            r'RivWay burst (\w+) frame=(\d+) '+KMH, self.log)}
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
        route = {3723: (9, 2474), 10353: (27, 6894), 10407: (27, 6932), 11080: (27, 7380)}.get(self.hold)
        impact = self.hold == 11080
        scene = 'AfterContact' if impact else 'LinePassed'
        replay = 'RaceContact' if impact else 'RouteSigns'
        if not route or list(self.rows) != [scene] or self.gpu != expected_gpu:
            raise ValueError(self.name+' needs the full race on the same GPU')
        if (f'RivWay gallery {replay} PASS' not in self.log
                or ' FG=0' not in self.log or '-RivWayBurst=' in self.log
                or '-RivWayGPULog' in self.log or '-RivWayMarkerAudit' in self.log):
            raise ValueError(self.name+' has debug captures or an invalid timing mode')
        finish = re.search(r'RivWay sign run '+scene+r' step=(\d+) race=(\d+) passed=(\d+) '
                           r'gates=(\d+) '+KMH+r' phase=3 crashes='+str(int(impact))+r'\b', self.log)
        if not finish or finish[3] != finish[4] or int(finish[2]) != 1 or int(finish[3]) != route[0] or not route[1]-1 <= int(finish[1]) <= route[1]+2:
            raise ValueError(self.name+' did not finish the expected race')
        indices = [int(i) for i in re.findall(r'RivWay frame '+scene+r' index=(\d+)', self.log)]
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
            limits = re.search(r'RivWay resolve '+scene+r' .*?adaptive=2 floor=(\d+) ceiling=100 budget=16\.67', self.log)
            if not limits or self.method([scene]) != 'TSR' or float(row['primary']) != 100:
                raise ValueError(self.name+' needs a verified adaptive TSR profile')
            sizes = primary_views(self.log, self.size, {scene:len(samples)}, floor=int(limits[1]))[scene]
            metrics['scales'] = [round(x*100/self.size[0], 1) for x, y in sizes]
            limits = [min(metrics['scales']), max(metrics['scales'])]
            metrics['aa'] = 'TSR · Авто '+('–'.join(f'{x:g}' for x in sorted(set(limits))))+'%'
        if '-RivWayTimeOfDay=4' in self.log and '-RivWayWeather=5' in self.log:
            if not (re.search(r'RivWay front \| mode=5 .*?storm=([1-9]|0\.[1-9])', self.log)
                    and re.search(r'RivWay weather \| .*?alt=-[\d.]+ .*?rain=(?:0\.[89]\d+|1\.0+) .*?lamp=1', self.log)):
                raise ValueError(self.name+' has no confirmed storm and headlights at the finish')
            metrics['weather'] = 'Нічна гроза'
        elif '-RivWayTimeOfDay=4' in self.log and '-RivWayWeather=3' in self.log:
            if not re.search(r'RivWay weather \| .*?alt=-[\d.]+ .*?rain=(?:0\.9\d+|1\.0+) .*?lamp=1', self.log):
                raise ValueError(self.name+' has no confirmed rainy night at the finish')
            metrics['weather'] = 'Нічна злива'
        elif '-RivWayTimeOfDay=2' in self.log and '-RivWayWeather=1' in self.log:
            metrics['weather'] = 'Ясний день'
        metrics['optimize'] = self.optimized
        metrics['race'] = [int(finish[i]) for i in (1,2,3)]
        pace = race_pace(self.log, scene)
        if self.hold >= 10407 and (not pace or int(finish[1]) != len(indices)):
            raise ValueError(self.name+' needs every step from start through finish')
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

def pair(a, b, scene, name, focus, speed=None, *, other=None):
    other = other or scene
    pa, pb = a.path(scene), b.path(other)
    if png(ROOT / pa) != b.size or png(ROOT / pb) != b.size or a.size != b.size:
        raise ValueError('Output resolutions do not match for '+scene)
    if a.hold != b.hold or a.rows[scene]['frames'] != b.rows[other]['frames']:
        raise ValueError('Mismatched hold times for '+scene)
    if a.pose.get(scene) != b.pose.get(other) or a.drive.get(scene) != b.drive.get(other):
        raise ValueError('Mismatched route for '+scene)
    return dict(left=pa, right=pb, title=name, focus=focus, speed=speed,
                key=scene, size=b.size)

def marker_shots(a, b):
    group = []
    for scene, (title, style) in RACES.items():
        if scene not in b.rows:
            continue
        frame, speed = b.race[scene]
        if a.race[scene][1] != speed:
            raise ValueError('Mismatched replay for '+scene)
        focus = b.cards[frame, style] if style is not None else [b.size[0]*.5, b.size[1]*.4]
        group.append(pair(a, b, scene, title, focus, round(speed)))
    return group


def build(args):
    data, measured = [], []
    all_runs = [Run(n) for n in args.signs]
    if args.small:
        all_runs.append(Run(args.small))
    end = all_runs[1]
    for i in range(len(all_runs)-1):
        a, b = all_runs[i:i+2]
        group = marker_shots(a, b)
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
    report = dict(tabs=data, metrics=measured, gpu=end.gpu, display=display)
    write_report(args.out or 'Clarity.html', report, 'Чіткість у русі', args.race)


def races(names, gpu):
    runs = [Run(key).full_race(gpu) for key in names]
    if any((run['race'],run.get('marks'),run.get('speed')) !=
           (runs[0]['race'],runs[0].get('marks'),runs[0].get('speed')) for run in runs):
        raise ValueError('Complete replays must follow the same race')
    return runs


def route_scale(fixed, auto):
    """Compare the same Ultra scene at 100% and with a 60 FPS scene budget."""
    profile = 'world=3 shadows=3 filter=16 water=2 aa=1 percent=100.00 reflex=1 DLSS=0 FG=0 adaptive='
    for r, mode in ((fixed, '0'), (auto, '1')):
        if (not r.optimized or r.gpu != fixed.gpu or profile+mode not in r.log or
                '-RivWayTimeOfDay=2' not in r.log or '-RivWayWeather=1' not in r.log):
            raise ValueError('Different graphics, daylight or weather for '+r.name)
    # Custom uses quality ID 4 in the filename even when the only change
    # since Ultra is enabling dynamic resolution. Pair by route and camera.
    other = {k: re.sub(r'3_', '4_', k, count=1) for k in fixed.rows}
    if list(other.values()) != list(auto.rows) or set(auto.pose) != set(auto.rows):
        raise ValueError('Different routes for '+auto.name)
    counts = {key: int(float(row['frames'])) for key, row in auto.rows.items()}
    minimum = 60 if auto.size[0]*auto.size[1] > 2560*1080 else 75
    frames = primary_views(auto.log, auto.size, counts, floor=minimum)
    shots = []
    titles = {'Rolling': 'Рух', 'View': 'Зупинка', 'Traffic': 'Рух з HUD', 'Route': 'Ділянка'}
    for left in sorted(fixed.rows, key=lambda k: float(fixed.rows[k]['fps'])):
        right = other[left]
        group, place = left.split('3_', 1)
        title = titles[group]+' · '+PLACES.get(place, place)
        shot = pair(fixed, auto, left, title, [x*.5 for x in fixed.size], other=right)
        shot['times'] = [fixed.summary([left]), auto.statistics([right])]
        shot['scale'] = round(100*mean(w for w, _ in frames[right])/auto.size[0], 1)
        shots.append(shot)
    # Use unrounded per-scene times to count passes at the 60 FPS boundary.
    def passing(run):
        return sum(mean(run.times[k]) <= 1000/60 for k in run.rows)
    overview = auto.statistics(auto.rows)
    overview.update(base=passing(fixed), passed=passing(auto))
    return dict(title='Автомасштаб', left='100%', right='Авто · 60 FPS', shots=shots, overview=overview,
                caption='Спочатку показано найважчі ділянки при 100%. Обидва режими залишають HUD у рідній роздільності.')


def night_tab(day, night, scale_tab):
    """Change time and forecast, leaving the automatic scene budget intact."""
    signature = re.search(r'RivWay picture \| (.*)', day.log)[1]
    if (night.gpu != day.gpu or not night.optimized or signature not in night.log
            or '-RivWayTimeOfDay=4' not in night.log or '-RivWayWeather=3' not in night.log
            or list(day.rows) != list(night.rows)):
        raise ValueError('Unexpected night setup for '+night.name)
    conditions = re.findall(r'RivWay weather \| .*?alt=-[.\d]+ .*?rain=([.\d]+) .*?arid=([.\d]+) .*?lamp=1', night.log)
    if (len(conditions) != len(night.rows) or not any(float(rain) > .9 for rain, _ in conditions)
            or any(float(rain) > 0 and float(dry) > .42 for rain, dry in conditions)):
        raise ValueError('Missing headlamps, storm or desert rain exclusion in '+night.name)
    counts = {k: int(float(r['frames'])) for k, r in night.rows.items()}
    minimum = 60 if night.size[0]*night.size[1] > 2560*1080 else 75
    primary_views(night.log, night.size, counts, floor=minimum)
    shots = []
    for item in scale_tab['shots']:
        key = item['key'].replace('3_', '4_', 1)
        shot = pair(day, night, key, item['title'], item['focus'])
        shot['times'] = [day.statistics([key]), night.statistics([key])]
        shots.append(shot)
    scale_tab['overview']['night'] = night.statistics(night.rows)
    return dict(title='День і ніч', left='День', right='Ніч', shots=shots,
                caption='Той самий маршрут у режимі «Авто». Уночі ввімкнено дощ. У пустелі вітер піднімає пісок, асфальт сухий.')


def canopy_tab(gpu, off, on):
    flags = ('-benchmark ', '-fps=60', '-RivWayNoWind', '-RivWayTimeOfDay=2', '-RivWayWeather=1')
    for run in (off, on):
        if (run.gpu != gpu or run.quality[1] != '3' or not all(f in run.log for f in flags)
                or ('-RivWayNoCanopyShade' in run.log) != (run is off)
                or ('RivWay canopy |' in run.log) != (run is on)):
            raise ValueError('Expected an isolated canopy comparison for '+run.name)
    plots = [('Scree', 'Кам’янистий схил', .92, .42), ('Forest', 'Під деревами', .14, .47),
             ('Verge', 'Лісове узбіччя', .73, .36), ('Alpine', 'Гірський схил', .92, .36),
             ('Meadow', 'Луки', .92, .15), ('Sand', 'Відкритий пісок', .5, .5)]
    shots = [pair(off, on, 'Plot3_'+name, caption, [on.size[0]*u, on.size[1]*v])
             for name, caption, u, v in plots]
    return dict(title='Крони', left='Без затінення від крон', right='Із затіненням', shots=shots,
                caption='Зверніть увагу на траву біля стовбурів. Прямі тіні від сонця є на обох знімках. Вітер зупинено.')


def lighting(before, after, optics=None, scaling=None, markers=None, canopy=None, night=None):
    """Compare shipped builds at a fixed step for images and uncapped for timing."""
    tabs, metrics = [], []
    gpu = None
    for reel in ('Light', 'Air', 'Tread', 'Run', 'Ink'):
        a, b = (Run(prefix + reel) for prefix in (before, after))
        gpu = gpu or a.gpu
        extras = [Run(n) for n in optics] if optics and reel == 'Tread' else []
        for run in (a, b, *extras):
            if (not gpu or run.gpu != gpu or not run.optimized or run.method(run.rows) != 'TSR'
                    or run.quality[1] != '3' or 'FG=0 adaptive=0' not in run.log
                    or any(float(row['screen']) != 100 for row in run.rows.values())):
                raise ValueError('Mismatch in hardware or graphics profile for '+run.name)
            if reel != 'Run' and not ('-benchmark ' in run.log and '-fps=60' in run.log):
                raise ValueError(run.name+' needs a fixed 60 Hz step')
        if any(list(r.rows) != list(b.rows) or r.hold != b.hold for r in (a, *extras)):
            raise ValueError('Different capture sequences for '+reel)

        def group(title, note, views, timing=None, left='До', right='Після', sources=None):
            first, second = sources or (a, b)
            shots = []
            for item in views:
                key, label, *focus = item
                px = [v*extent for v, extent in zip(focus or (.50, .48), b.size, strict=True)]
                speed = None
                if reel == 'Ink':
                    speed = b.race[key][1]
                    if a.race[key][1] != speed:
                        raise ValueError('Different race speed for '+key)
                shot = pair(first, second, key, label, px, round(speed) if speed is not None else None)
                if timing:
                    shot['times'] = [r.summary([key]) for r in (first, second)]
                shots.append(shot)
            tabs.append(dict(title=title, caption=note, shots=shots, left=left, right=right, timing=timing))

        if reel == 'Light':
            group('Освітлення', 'Зіставте світло фар, півтіні, колір неба та дрібні відблиски на асфальті.',
                  [('WetNight', 'Фари під дощем'), ('HarvestMoon', 'Поля в сутінках'), ('ClearValley', 'Ясне небо'),
                   ('Downpour', 'Злива'), ('RedDusk', 'Захід сонця'), ('Grove', 'У затінку дерев'),
                   ('LampRain', 'Світло ліхтарів'), ('InsideBore', 'Тунель'), ('VioletPass', 'Гірський перевал'),
                   ('WestLight', 'Контрове світло'), ('CrossSand', 'Пісок над дорогою'),
                   ('HillWind', 'Листя біля заправки')])
            group('Вода', 'Оцініть лінію берега у відбитті та зміну блиску хвиль на відстані.',
                  [('Lagoon','Лагуна'), ('Shoals','Мілина'), ('Upstream','Річка'), ('Tide','Приплив'),
                   ('RainPool','Калюжі на дорозі'), ('Causeway','Підвісний міст')])
        elif reel == 'Air':
            group('Частинки', 'Рух листя, насіння й пилу відтворено з однаковим кроком симуляції 1/60 с.',
                  [('OrchardFall','Листя'), ('ConiferSeeds','Насіння'), ('DuneDust','Пісок'),
                   ('ConvoyDust','Пил за колоною'), ('Lockup','Гальмування'), ('PatrolSlide','Занос')])
        elif reel == 'Tread':
            group('Сліди шин', 'Увімкніть збільшення 2× для огляду доріжок протектора позаду машини.',
                  [('Route3_26','Протектор на асфальті',.275,.70), ('Route3_25','Початок сліду',.44,.65)])
            if extras:
                raw, film, dark = extras
                for run, flags in ((raw, ('Grade=0', 'Motion=0')), (film, ('Grade=2', 'Motion=10')),
                                   (dark, ('Weather=3', 'TimeOfDay=4'))):
                    if any('-RivWay'+flag not in run.log for flag in flags):
                        raise ValueError('Unexpected lighting controls for '+run.name)
                group('Ефекти', 'Одна швидкість, крайні значення розмиття й кольорокорекції. Простежте за узбіччям і цифрами спідометра.',
                      [('Route3_25','Узбіччя',.81,.25), ('Route3_26','Відбійник',.22,.59),
                       ('Route3_26','Спідометр',.85,.90)], left='0% · Без корекції', right='100% · Кіно', sources=(raw, film))
                group('Фари', 'Той самий поворот удень та вночі під дощем. Фари машин освітлюють зливу й скелі.',
                      [('Route3_25','Серпантин'), ('Route3_26','Пряма')],
                      left='День', right='Нічна злива', sources=(b, dark))
        elif reel == 'Run':
            def measure(title, keys):
                row = dict(title=title, size='×'.join(map(str,b.size)), times=[r.summary(keys) for r in (a,b)])
                metrics.append(row)
                return row
            measure('Усі ділянки', list(b.rows))
            for prefix, title in [('Rolling', 'Рух'), ('View', 'Зупинка'), ('Traffic', 'Рух з HUD'), ('Route', 'Трафік')]:
                keys = [n for n in b.rows if n.startswith(prefix)]
                if not keys:
                    raise ValueError('Missing route group '+prefix)
                labels = [(n, PLACES.get(n.split('_')[1], 'Ділянка '+n.split('_')[1])) for n in keys]
                group(title, 'Виміри без обмеження FPS. Час запису знімків виключено з вибірки.',
                      labels, measure(title, keys))
            if scaling:
                day = Run(scaling)
                scale_tab = route_scale(b, day)
                tabs.append(scale_tab)
        else:
            group('Маркери', 'У масштабі 1:1 літери видно в рідній роздільності.',
                  [(k, RACES[k][0], .5, .34) for k in ('LastRush', 'GateRush', 'FastBend', 'GateFar', 'GateHold')])
    if markers:
        full, small = [Run(n) for n in markers]
        percent = round(float(next(iter(small.rows.values()))['primary']))
        if not 0 < percent < 100 or not set(RACES).issubset(full.rows) or full.rows.keys() != small.rows.keys():
            raise ValueError('Capture RouteSigns at 100% and at a reduced scene scale')
        for run, scale in ((full, 100), (small, percent)):
            if run.gpu != gpu or run.method(run.rows) != 'TSR':
                raise ValueError('Different display backend for '+run.name)
            counts = {k: int(float(r['frames'])) for k, r in run.rows.items()}
            primary_views(run.log, run.size, counts, fixed=scale)
        tabs.append(dict(title='Чіткість HUD', left='Сцена 100%', right=f'Сцена {percent}%',
                         shots=marker_shots(full, small), local=True,
                         caption='Перевірте контури літер на швидкості. Масштаб 1:1 показує кожен піксель у вихідній роздільності.'))
    if canopy:
        tabs.append(canopy_tab(gpu, *(Run(key) for key in canopy)))
    if night:
        if not scaling:
            raise ValueError('Night roads need a matching daytime --scaling capture')
        tabs.append(night_tab(day, Run(night), scale_tab))
    return dict(tabs=tabs, metrics=metrics, gpu=gpu, display=None)


def write_report(name, report, title, race_names):
    if not re.fullmatch(r'[\w-]+\.html', name):
        raise ValueError(name)
    report['runs'] = races(race_names, report['gpu'])
    result = ROOT / name
    data = json.dumps(report, ensure_ascii=False, allow_nan=False).replace('<', '\\u003c')
    result.write_text(PAGE.replace('__TITLE__', title).replace('__CAPTURES__', data), encoding='utf-8')
    tabs = report['tabs']
    print(result, len(tabs), 'groups', sum(len(s['shots']) for s in tabs), 'pairs')


PAGE = r"""<!doctype html>
<html lang="uk">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>RivWay • __TITLE__</title>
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
#automatic[hidden]{display:none}#automatic{font-variant-numeric:tabular-nums;padding:4px 0 14px}
#performance{max-width:950px;flex:1 1 360px}#viewAuto{color:var(--hi)}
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
<header><div class="tools"><span class="brand">RIVWAY</span>　<h1>__TITLE__</h1></div><div class="subtitle" id="machine"></div></header>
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
<div class="bar" id="automatic" hidden><p id="performance"></p><button id="viewAuto">Порівняти масштаб</button></div>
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
<input id="cursor" type="range" min="0" max="6935" aria-label="Кадр у заїзді"></div>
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
    const time=f.times?.[id==="l"?0:1];
    get(id).textContent=page[side]+(time?"　·　"+fmt(time.fps)+" FPS　·　P95 "+fmt(time.p95)+" мс":"");
    img.alt=f.title+" · "+page[side];img.src=f[file];get(id==="l"?"sourceA":"sourceB").href=f[file];
 }
 get("status").textContent=f.size.join(" × ")+(f.speed===null?"":"　·　"+f.speed+" км/год");
 get("note").textContent=page.caption+(f.scale?" У режимі «Авто» середній масштаб сцени на цій ділянці становив "+fmt(f.scale)+"%.":"");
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
const autoTab=data.tabs.findIndex(t=>t.overview);
if(autoTab!==-1){
 const o=data.tabs[autoTab].overview;
 get("automatic").hidden=false;
 get("performance").textContent="Після оновлення середніх 60 FPS досягнуто на "+o.base+" з "+o.scenes+
    " ділянок при масштабі 100% і на "+o.passed+" з "+o.scenes+" у режимі «Авто». Удень в «Авто» отримано "+
    fmt(o.fps)+" FPS. Час "+fmt(o.miss)+"% кадрів перевищив 16,67 мс.";
 if(o.night) get("performance").textContent+=" Уночі на тих самих ділянках отримано "+fmt(o.night.fps)+
    " FPS, за межі 16,67 мс вийшло "+fmt(o.night.miss)+"% кадрів.";
 get("viewAuto").onclick=()=>{choose(autoTab);get("tabs").scrollIntoView();get("shot").focus({preventScroll:true})};
}
if (data.runs.length){
 const laps=data.runs, graph=get("graph"), cursor=get("cursor"), combo=get("lap");
 const info=laps[0];
 get("race").hidden=false;
 get("course").textContent=fmt(info.frameCount)+" кадрів у кожному заїзді. Пройдено "+info.race[2]+" з "+info.race[2]+" точок. До вимірювання гра прогрівається на стартовій решітці.";
 const level=m=>m.level+(m.optimize?"":" без оптимізації")+(m.weather?" · "+m.weather:"");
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
    mode = p.add_mutually_exclusive_group(required=True)
    mode.add_argument('--signs', nargs=2)
    mode.add_argument('--lighting', nargs=2, metavar=('BEFORE_PREFIX','AFTER_PREFIX'))
    p.add_argument('--optics', nargs=3, metavar=('OFF', 'FILM', 'WET_NIGHT'))
    p.add_argument('--scaling', metavar='AUTO_RUN', help='Adaptive TSR replay of the 64 native Ultra views')
    p.add_argument('--marker-scale', nargs=2, metavar=('NATIVE', 'SCALED'), help='RouteSigns pair at two fixed scene scales')
    p.add_argument('--canopy', nargs=2, metavar=('OFF', 'ON'), help='Calm Plots with and without canopy occlusion')
    p.add_argument('--night', help='Night replay of the daytime --scaling route')
    p.add_argument('--small')
    p.add_argument('--desktop', nargs=2, metavar=('BEFORE', 'AFTER'))
    p.add_argument('--motion', nargs=2, metavar=('LOW','HIGH'))
    p.add_argument('--race', action='append', default=[], help='Timed RouteSigns@6x1 drive with --frames 10407 or RaceContact@1x1 with --frames 11080')
    p.add_argument('--out')
    args = p.parse_args()
    if args.night and not args.scaling:
        p.error('--night requires --scaling')
    if (args.optics or args.scaling or args.marker_scale or args.canopy) and not args.lighting:
        p.error('--optics, --scaling, --marker-scale and --canopy require --lighting')
    if args.lighting:
        report = lighting(*args.lighting, args.optics, args.scaling, args.marker_scale, args.canopy, args.night)
        write_report(args.out or 'Lighting.html', report, 'Світло й матеріали', args.race)
    else:
        build(args)
