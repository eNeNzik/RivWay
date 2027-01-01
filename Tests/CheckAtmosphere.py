"""Check in-engine VFX telemetry, including performance settings.
Run on logs from Tracks (240 frames), WheelPass (144 frames), Wildlife (192 frames)
and/or Climate+Strikes (162 frames). Supply both dry and wet Strikes captures
(-RivWayWeather=1 and =3) to compare collisions under different conditions.
RaceContact@0x1+RaceContact@2x1 covers both hits during one real race.
Use --option RivWayBurst=12 at 60 Hz for its camera check.
RaceContact@3x1 (480 frames) and RaceContact@1x1 (11080 frames) with
--option RivWayRaceMix also check stereo and timing.
"""
from argparse import ArgumentParser
from pathlib import Path
import re


def measurements(log, key):
    table = {}
    for match in re.finditer(r'RivWay ' + key + r' (\S+) (.+)', log):
        table[match[1]] = {k: float(v) for k, v in re.findall(r'(\w+)=(-?\d+(?:\.\d+)?)(?=\s|$)', match[2])}
    return table


def tracks(log):
    samples = measurements(log, 'tracks')
    assert 'RivWay gallery Tracks PASS' in log and len(samples) == 12, samples.keys()
    for scene in ('CleanRun', 'PassingWake'):
        s = samples[scene]
        assert not (s['rubber'] or s['film'] or s['debris'] or s['ruts'] or s['dust']), (scene, s)
        assert s['particles'] > 0, (scene, s)
    for scene in ('Lockup', 'Rotation', 'PatrolSlide'):
        s = samples[scene]
        assert s['rubber'] > 6 and s['particles'] > 0 and not s['dust'], (scene, s)
    for scene in ('FarmlandDust', 'DuneDust', 'ConvoyDust', 'SplitTyres'):
        s = samples[scene]
        assert s['dust'] > 0 and s['ruts'] > 0 and not s['rubber'], (scene, s)
    assert samples['ConvoyDust']['bot'] > .12 and not samples['ConvoyDust']['film']
    assert .01 < samples['SplitTyres']['film'] < samples['FarmlandDust']['film']
    assert samples['DuneDust']['debris'] > 0 and samples['DuneDust']['sand'] > .9
    assert samples['FarmlandDust']['debris'] > 0 and samples['FarmlandDust']['sand'] < .1
    assert samples['MudClose']['film'] > .35 and not samples['Washed']['film']
    assert samples['SandClose']['film'] > .35 and samples['SandClose']['sand'] > .9
    print('Tracks PASS | 12 shots | soil %.3f, sand %.3f, after wash %.3f' %
          (samples['MudClose']['film'], samples['SandClose']['film'], samples['Washed']['film']))


def wheelpass(log):
    samples = measurements(log, 'wheelpass')
    assert 'RivWay gallery WheelPass PASS' in log and len(samples) == 4, samples.keys()
    for clean, skid in (('FreeRoll', 'SlideBy'), ('PatrolRoll', 'PatrolBy')):
        a, b = samples[clean], samples[skid]
        for s in (a, b):
            assert not (s['ruts'] or s['dust'] or s['debris'] or s['film'] or s['bot']), s
        assert not a['rubber'] and b['rubber'] > 6, (a, b)
        assert 0 < a['particles'] < b['particles'], (a, b)
    print('WheelPass PASS | 4 shots | high speed straight and sliding, driver and patrol')


def wildlife(log):
    samples = measurements(log, 'airborne')
    assert 'RivWay gallery Wildlife PASS' in log and len(samples) == 9, samples.keys()
    detail = int(samples['0']['level'])
    assert all(s['level'] == detail for s in samples.values())
    for key, s in samples.items():
        i = int(key)
        assert bool(s['brush']) == (i in (3, 8)), (i, s)
        assert (1 <= s['birds'] <= 4 if 4 <= i <= 7 else s['birds'] == 0), (i, s)
        if detail < 2:
            assert not s['live'], (i, s)
        elif i <= 2:
            assert s['live'] > 0 and s['quads'] > 0, (i, s)
            assert s[('leaves', 'needles', 'petals')[i]] > 0, (i, s)
    print('Wildlife PASS | 9 shots | quality %d, trees, meadow, dry brush and four bird species' % detail)


def tread_image(folder):
    """Measure actual road contrast where the front and rear tracks overlap.
    Use Traverse@33x2, Ultra, 244 frames at 60 simulation ticks/s, 1080p.
    """
    import numpy as np
    from PIL import Image

    with Image.open(folder / 'Route3_26.png') as image:
        assert image.size == (1920, 1080), image.size
        light = np.asarray(image.convert('L'), dtype=np.float32)
    # The NPC leaves the print, so running all of Traverse changes the
    # earlier traffic history. Use only @33x2, with a fixed 60 Hz step.
    # Below the yellow dash the left tyre runs through (595,816) and
    # (450,990). Keep both reference strips clear of the car and minimap.
    y = np.arange(812, 992)
    centre = np.rint(595 - .834 * (y - 816)).astype(int)
    mark = light[y[:, None], centre[:, None] + np.arange(-10, 11)]
    for side, direction in (('left', -1), ('right', 1)):
        road = light[y[:, None], centre[:, None] + direction * np.arange(46, 64)]
        assert np.median(road) > 45, ('dark control or wrong camera', side, np.median(road))
        relative = mark / road.mean(axis=1, keepdims=True).clip(min=1)
        median = float(np.median(relative))
        dark = float((relative < .25).mean())
        rows = np.median(relative, axis=1)
        coverage = float(((rows > .30) & (rows < .78)).mean())
        assert .30 < median < .78 and dark < .12, ('solid or missing skid', side, median, dark)
        assert coverage > .85, ('interrupted skid', side, coverage)
        print(f'Tread PASS | {side} | median {median:.1%} of road luminance | '
              f'dark area {dark:.1%} | coverage {coverage:.1%}')


def smoke_images(folder):
    """Side-on WheelPass captures at 1080p. Simulation counts alone cannot
    catch plumes hidden below the road or holes between billboards."""
    import numpy as np
    from PIL import Image

    def luminance(shot):
        with Image.open(folder / (shot + '.png')) as image:
            assert image.size == (1920, 1080), (shot, image.size)
            return np.asarray(image.convert('L'), dtype=np.int16)

    for steady, sliding in (('FreeRoll', 'SlideBy'), ('PatrolRoll', 'PatrolBy')):
        change = luminance(sliding) - luminance(steady)
        # Camera is fixed to travel, independent of body yaw. Inspect only
        # the asphalt behind the rear bumper, excluding the car and sky.
        lane = change[529:642, 780:1860]
        reference = change[697:918, 780:1860]
        strips = np.stack(np.split(lane, 27, axis=1))
        covered = (strips > 8).mean(axis=(1, 2))
        background = (np.abs(reference) > 8).mean()
        assert background < .17, (sliding, 'mismatched frames', background)
        assert covered.min() > .18 and covered.mean() > .34, (sliding, 'broken plume', covered)
        print(f'{sliding} PASS | 27 sections | faintest coverage {covered.min():.1%}, '
              f'background change {background:.1%}')


def wildlife_images(folder):
    """A bird can be alive in the simulation and still fly out of the review
    camera. Check the four sky shots against their local sky brightness."""
    import numpy as np
    from PIL import Image

    for name in ('Gulls', 'Rooks', 'Swifts', 'Hawk'):
        with Image.open(folder / (name + '.png')) as image:
            w, h = image.size
            luma = np.asarray(image.convert('L'))
        centre = luma[round(h * .28):round(h * .72), round(w * .34):round(w * .66)]
        # In white gulls the dark wing tips and tail are the only contrast.
        # Ignore isolated pixels, fine cloud detail and the edge of the view.
        count = np.count_nonzero(centre < np.median(luma) - 40)
        assert count > .00008 * w * h, (name, 'missing central silhouette', count)
        print(f'{name} PASS | {count} dark pixels in central sky')


def climate(log):
    # Meter and terrain are evaluated in the same frame as the weather
    # marker. A combined reel may also contain unrelated camera stations.
    scene = None
    samples, fronts, pending = {}, {}, {}
    for line in log.splitlines():
        meter = re.search(r'RivWay meter (\w+) ', line)
        if meter:
            scene = meter[1]
        if 'RivWay front |' in line or 'RivWay weather |' in line:
            kind = 'front' if 'RivWay front |' in line else 'weather'
            row = {k: float(v) for k, v in re.findall(r'(\w+)=(-?[\d.]+)', line)}
            pending[kind] = row
            if scene:
                (fronts if kind == 'front' else samples)[scene] = row
        # Also accept a normal gallery run without the meter. Use the
        # terminal capture, which follows the camera's weather sample.
        shot = re.search(r'Tracing Screenshot "(\w+)"', line)
        if shot and 'weather' in pending:
            samples[shot[1]] = pending['weather']
            if 'front' in pending:
                fronts[shot[1]] = pending['front']
            pending.clear()
            scene = None
    assert 'RivWay gallery Climate PASS' in log
    links = re.search(r'RivWay sky bindings \| dome=1 road=(\d+) water=(\d+) foliage=(\d+)', log)
    assert links and min(map(int, links.groups())) > 0, 'Missing dynamic material binding'
    for name in ('CrossSand', 'RainShadow', 'RedDusk'):
        s = samples[name]
        assert s['arid'] > .52 and s['sand'] > 0 and s['motes'] > 0, (name, s)
        assert s['rain'] == s['pools'] == s['drops'] == s['spray'] == 0, (name, s)
    for name in ('Downpour', 'WetNight', 'PassRain', 'RainPool', 'LampRain'):
        s = samples[name]
        assert s['rain'] > .8 and s['pools'] > .8 and s['drops'] > 50, (name, s)
        assert s['lamp'] and not s['sand'], (name, s)
    assert samples['Downpour']['spray'] and samples['PassRain']['spray']
    drying = samples['AfterRain']
    assert drying['rain'] < .001 and .4 < drying['pools'] < 1. and drying['drops'] == 0, drying
    for name in ('ClearValley', 'DryPool', 'HarvestMoon', 'Sodium'):
        s = samples[name]
        assert s['rain'] == s['pools'] == s['drops'] == 0, (name, s)
    for name in ('Sodium', 'BlueHour', 'HarvestMoon', 'VioletPass', 'WetNight'):
        assert samples[name]['alt'] < 0 and samples[name]['lamp'], name
    assert samples['VioletPass']['street'] > 0 and not samples['ClearValley']['street']
    assert samples['ClearValley']['alt'] > 30 and not samples['ClearValley']['lamp']
    assert 0 < samples['WestLight']['alt'] < 8
    # World detail controls the large tumbling blades and petals. Sand
    # and pollen still use a reduced particle field on Low and Medium.
    levels = set(map(int, re.findall(r'RivWay picture \| preset=\d+ world=(\d+)', log)))
    assert len(levels) == 1 and levels <= {0, 1, 2, 3}, ('world detail', levels)
    detailed = next(iter(levels)) >= 2
    assert samples['Rye']['motes'] and not samples['HillWind']['sand']
    if detailed:
        assert samples['Rye']['chaff'] and samples['HillWind']['leaves']
    else:
        assert all(s['chaff'] == s['leaves'] == 0 for s in samples.values())
    assert samples['BayRain']['roof'] == 1 and samples['BayRain']['rain'] > .8
    tunnel = samples['InsideBore']
    assert tunnel['roof'] == tunnel['lamp'] == 1 and tunnel['drops'] == tunnel['spray'] == 0
    if 'Drizzle' in samples or fronts:
        assert fronts and all(name in fronts for name in samples), 'Missing weather-front telemetry'
        assert 0 < samples['Drizzle']['rain'] < .56 and samples['Drizzle']['drops'] > 0
        for name in ('StormFront', 'FastRain', 'NightStorm'):
            wet, air = samples[name], fronts[name]
            assert wet['rain'] > .6 and air['storm'] > .5 and air['mist'] > 0, (name, wet, air)
            assert not air['grit'] and not wet['sand'], (name, wet, air)
        assert fronts['StormFront']['fog'] > fronts['Drizzle']['fog'] > fronts['ClearValley']['fog']
        for name in ('Anvil', 'CloudLight'):
            assert fronts[name]['flash'] > .12, (name, fronts[name])
        for name in ('DustFront', 'Grit', 'BlowingSand', 'FastDust'):
            dry, air = samples[name], fronts[name]
            assert air['loft'] > .4 and air['grit'] > 0 and dry['sand'] > 0, (name, dry, air)
            assert dry['rain'] == dry['pools'] == dry['spray'] == dry['drops'] == 0, (name, dry)
        bore = samples['BoreStorm']
        assert bore['roof'] == 1 and bore['drops'] == bore['spray'] == fronts['BoreStorm']['mist'] == 0
        print('Fronts PASS | drizzle, lightning, wet tunnels and airborne desert grit')
    if 'PoolWake' in samples or 'DryWake' in samples:
        wheel = measurements(log, 'crossing')
        wet, dry = wheel['PoolWake'], wheel['DryWake']
        assert wet['pool'] > 0 and wet['spray'] >= wet['pool'] and wet['beads'] > .65, wet
        assert dry['pool'] == dry['spray'] == dry['beads'] == 0, dry
        print('Puddle crossing PASS | wet wake and independent dry paint at the same position')
    print('Climate PASS | dry desert, pollen, shelters, headlights, wet pavement,',
          'leaves and straw' if detailed else 'reduced particle field')


def strikes(log):
    samples = measurements(log, 'strike')
    assert 'RivWay gallery Strikes PASS' in log
    sites = ('SteelRail', 'TwoCars', 'Masonry', 'Timber', 'EarthBank', 'GreenBank', 'SandBank', 'CrashDrum')
    for coating, name in enumerate(sites):
        s = samples[name]
        assert s['material'] == coating, (name, s)
        if name in ('EarthBank', 'SandBank'):
            assert s['debris'] > 0 and s['dust'] > 0, (name, s)
            # Gravel throws solid pebbles as well as dust. Dunes only
            # eject fine grains and powder.
            assert (s['shards'] > 0) == (name == 'EarthBank'), (name, s)
        else:
            assert s['shards'] > 0, (name, s)
        assert (s['sparks'] > 0) == (coating < 2), (name, s)
    assert samples['SteelRail']['railmarks'] and not samples['TwoCars']['railmarks']
    assert samples['TwoCars']['shards'] > samples['SteelRail']['shards']
    assert samples['Timber']['shards'] > samples['Masonry']['shards']
    # A work crew covered a timber fence with concrete. The contact geometry
    # has not moved but the particles must match the currently visible face.
    s = samples['WorkZone']
    assert s['material'] == 2 and s['shards'] > 0 and s['sparks'] == 0, s
    print('Strikes PASS | eight materials, including concrete over a replaced timber run')

    return samples


def compare_impacts(dry, wet):
    """Rain cools sparks and dampens loose dust without removing the solid fragments."""
    for name in ('SteelRail', 'TwoCars', 'Masonry', 'Timber', 'EarthBank', 'CrashDrum'):
        a, b = dry[name], wet[name]
        assert b['spray'] > a['spray'] == 0 and b['beads'] > .6, (name, a, b)
        assert a['dust'] > b['dust'] and b['shards'] > 0, (name, a, b)
        if name in ('SteelRail', 'TwoCars'):
            assert 0 < b['sparks'] < a['sparks'], (name, a, b)
    assert wet['SandBank']['spray'] == wet['SandBank']['beads'] == 0
    print('Wet impacts PASS | spray, fewer sparks, less dust and a dry desert')


def race_audio(log, path, last_tick):
    """Use the raw callback output, without an audio device or the user's profile."""
    import wave
    import numpy as np
    report = re.search(r'RivWay race audio \| frames=(\d+) samples=(\d+) traffic=(\d+) track=(-?\d+)', log)
    assert report, 'Missing game mix'
    frames, samples, traffic, track = map(int, report.groups())
    assert samples == 800*frames and 1 <= traffic <= 7, report.groups()
    if '-RivWayRaceMusic' in log:
        assert 0 <= track < 13, track
    else:
        assert track == -1, track
    with wave.open(str(path), 'rb') as data:
        assert data.getnchannels() == 2 and data.getsampwidth() == 2 and data.getframerate() == 48000
        assert data.getnframes() == samples, data.getnframes()
        pcm = np.frombuffer(data.readframes(samples), '<i2').reshape(frames, 800, 2).astype(np.float32)/32768
    assert .02 < np.abs(pcm).max() < 1. and np.std(pcm[:,:,0]-pcm[:,:,1]) > .0005
    strikes = [(int(a), int(b), int(c), float(d), float(p)) for a,b,c,d,p in re.findall(
        r'RivWay mix hit frame=(\d+) sample=(\d+) material=(\d+) gain=[\d.]+ wet=([\d.]+) pan=(-?[\d.]+)', log)]
    # Simulation ticks start at 1. PCM blocks and render frames start at 0.
    # The final pose is at hold - 6 in both the recovery and finish captures.
    offset = frames - 6 - int(last_tick)
    if last_tick == 7381 and frames == 11080:
        assert np.std(pcm[offset+1:frames-5], axis=(1,2)).min() > .0008, 'Missing audio during race'
        if '-RivWayTimings' in log:
            ticks = re.findall(r'RivWay pace AfterContact index=(\d+) tick=(\d+)', log)
            assert len(ticks) == last_tick
            assert all(int(f) == offset+t and int(i) == t for t,(f,i) in enumerate(ticks, 1))
    for tick, material in [(6162,1),(6189,2)]:
        index = offset+tick
        contacts = [(w,p) for f,s,m,w,p in strikes if f == index and s == 800*f and m == material]
        assert contacts and index >= 0, (tick, index, strikes)
        wet, pan = zip(*contacts)
        assert (min(pan) < 0 if material == 1 else max(pan) > 0), (tick, pan)
        assert np.std(pcm[index:index+5]) > .008, (tick,'inaudible contact')
        if frames == 480 and track == -1 and material == 2 and (
                '-RivWayWeather=1' in log or '-RivWayWeather=5' in log):
            # A parapet impact to the right must come through the glass
            # and panel tails from the left. Compare adjacent 50 ms windows.
            attack = pcm[index:index+3]
            before = pcm[index-3:index]
            power = np.mean(attack**2, axis=(0,1))
            assert power[1] > power[0], ('Wrong direction of the wall strike', power)
            assert power.mean() > 1.15*np.mean(before**2), 'Masked wall strike'
        if '-RivWayWeather=5' in log:
            assert max(wet) > .6, (tick, wet)
        if '-RivWayWeather=1' in log:
            assert max(wet) < .1, (tick, wet)
    print(f'Race audio PASS | {frames} frames, {samples} stereo samples, {traffic} traffic voices, track {track}')


def race_contact(log, folder):
    """A normal oncoming collision is followed by a moving hit on masonry."""
    hits = measurements(log, 'race contact')
    phases = measurements(log, 'sign run')
    assert 'RivWay gallery RaceContact PASS' in log
    assert hits and set(hits) <= {'OncomingHit', 'WallHit', 'AfterContact', 'Rejoined'}, hits.keys()
    if 'Rejoined' in hits:
        pose = phases['Rejoined']
        assert pose['step'] == 6405 and pose['phase'] == 2 and pose['crashes'] == 1, pose
        assert pose['gates'] == 27 and pose['passed'] >= 24 and pose['kmh'] > 0, pose
    if 'AfterContact' in hits:
        end = phases['AfterContact']
        assert end['passed'] == end['gates'] == 27 and end['crashes'] == 1, end
        assert end['step'] == 7381 and end['phase'] == 3, end
    if '-RivWayRaceMix' in log:
        assert len(hits) == 1 and set(hits) <= {'Rejoined', 'AfterContact'}, hits.keys()
        race_audio(log, folder / 'RivWayRace.wav', phases[next(iter(hits))]['step'])
    for label, step, material in [('OncomingHit', 6170, 1), ('WallHit', 6197, 2)]:
        if label not in hits:
            continue
        p, result = hits[label], phases[label]
        assert result['step'] == step and result['crashes'] == 1 and result['phase'] == 2, result
        assert result['passed'] == 24 and result['gates'] == 27, result
        assert p['material'] == material and p['shards'] > 0, p
        if material == 1:
            assert p['sparks'] and not p['railmarks'], p
        if p['beads'] > .6:
            assert p['spray'] > 0, p
    if 'OncomingHit' in hits and 'RivWay burst OncomingHit_b011 ' in log:
        import numpy as np
        from PIL import Image
        # Particle telemetry alone cannot prove the live lens followed the
        # car. A fixed inspection lens at the origin only sees the road bed.
        sequence = measurements(log, 'burst')
        keys = [f'OncomingHit_b{i:03d}' for i in range(11, 0, -1)] + ['OncomingHit']
        times = [sequence[key]['frame'] for key in keys]
        assert np.all(np.diff(times) == 1), times
        assert sequence[keys[0]]['kmh'] > 200 and sequence[keys[-1]]['kmh'] < 90, sequence
        def crop(name):
            with Image.open(folder / (name + '.png')) as shot:
                w, h = shot.size
                return np.asarray(shot.convert('RGB').crop((w//5, h//5, 4*w//5, 4*h//5)), dtype=np.float32)
        before, after = crop(keys[0]), crop(keys[-1])
        change = np.abs(after-before).mean()
        assert change > 6 and after.std() > 12, ('Check the crash camera', change, after.std())
        print(f'Race camera PASS | moving view through the crash, 12 frames, mean change {change:.1f}')
    if 'WallHit' in hits and 'RivWay burst WallHit_b011 ' in log and '-RivWayTimeOfDay=2' in log:
        import numpy as np
        from PIL import Image
        # In this daylight fixture the orange car is pointing screen right.
        # The old low shot still moved but the parapet filled the foreground.
        paint = []
        for key in ('WallHit_b008', 'WallHit'):
            with Image.open(folder / (key + '.png')) as shot:
                w, h = shot.size
                nose = shot.convert('RGB').crop((w//2, h//4, 3*w//4, 3*h//4))
                r, g, b = np.asarray(nose, dtype=np.float32).transpose(2, 0, 1)
                paint.append(((r>85) & (r>1.48*g) & (r>1.62*b)).mean())
        assert min(paint) > .045, ('Check the crash camera at the parapet', paint)
        print(f'Parapet PASS | visible nose at contact and after it, minimum orange area {min(paint):.1%}')
    print('RaceContact PASS |', ', '.join(hits))
    return hits


def panel_images(folder):
    """Check the uninterrupted copper paint ahead of the tail lamp. A
    material can retain the previous wet-state value despite dry telemetry."""
    import numpy as np
    from PIL import Image

    def highlights(name):
        with Image.open(folder / (name + '.png')) as shot:
            w, h = shot.size
            assert w >= 1280 and abs(w / h - 16 / 9) < .002, shot.size
            panel = np.asarray(shot.convert('L'), dtype=np.float32)[
                round(.414*h):round(.474*h), round(.563*w):round(.605*w)]
            centre = panel[2:-2, 2:-2]
            neighbours = .25 * (panel[:-4, 2:-2] + panel[4:, 2:-2] +
                                panel[2:-2, :-4] + panel[2:-2, 4:])
            return float((centre - neighbours > 12.).mean())

    wet, dry = highlights('PoolWake'), highlights('DryWake')
    assert wet > .005 and dry < .25 * wet, ('missing or stale rain beads', wet, dry)
    print(f'Panel PASS | highlights in wet patch {wet:.2%}, dry patch {dry:.2%}')


def weather_images(folder):
    import numpy as np
    from PIL import Image

    def frame(name):
        with Image.open(folder / (name + '.png')) as file:
            assert file.size == (1920, 1080), name
            return np.asarray(file.convert('RGB'), dtype=np.float32)
    panel_images(folder)
    day, rain, night = map(frame, ('ClearValley', 'Downpour', 'HarvestMoon'))
    assert day.mean() > rain.mean() + 5. > night.mean() + 12.
    assert night.mean() > 6. and np.quantile(night, .997) > 64.
    a, b = frame('DryPool')[642:], frame('RainPool')[642:]
    assert abs(a-b).mean() > 5., 'Dry and rainy pavement look identical'
    for name in ('WestLight', 'BlueHour', 'ColdFront'):
        sky = frame(name)[:376]
        assert np.ptp(sky) > 9., (name, 'flat sky')
    for name in ('SteelRail', 'TwoCars', 'Masonry', 'Timber', 'EarthBank', 'GreenBank', 'SandBank', 'CrashDrum', 'WorkZone'):
        shot = frame(name)
        assert shot.std() > 15., name
    print('Weather images PASS | 1920x1080, distinct dry, wet and night exposure')


def main():
    args = ArgumentParser(description=__doc__)
    args.add_argument('logs', nargs='+', type=Path)
    args.add_argument('--tread-views', type=Path, help='Traverse@33x2 at 1080p Ultra, 244 frames at 60 Hz')
    args.add_argument('--wheel-views', type=Path, help='WheelPass folder with native 1080p images')
    args.add_argument('--wildlife-views', type=Path, help='Wildlife folder with bird close-ups')
    args.add_argument('--weather-views', type=Path, help='Combined Climate+Strikes at 1080p')
    selected = args.parse_args()
    dry = wet = None
    race_dry = race_wet = None
    for path in selected.logs:
        log = path.read_text(encoding='utf-8', errors='replace')
        assert not re.search(r'(Ensure condition failed:|LogOutputDevice: Error:|Shader compilation failures|'
                             r'Failed to compile Material|RivWay gallery FAIL|Fatal error:)', log), path
        assert any('RivWay '+key+' ' in log for key in ('tracks', 'airborne', 'wheelpass', 'weather', 'strike', 'race contact')), path
        if 'RivWay gallery Climate PASS' in log:
            climate(log)
        if 'RivWay strike ' in log:
            impacts = strikes(log)
            beads = impacts['SteelRail'].get('beads')
            if beads == 0.:
                dry = impacts
            elif beads is not None and beads > .6:
                wet = impacts
        if 'RivWay race contact ' in log:
            race = race_contact(log, path.with_name(path.stem + 'Views'))
            if 'OncomingHit' in race:
                car = race['OncomingHit']
                if car['beads'] == 0.:
                    race_dry = car
                elif car['beads'] > .6:
                    race_wet = car
        if 'RivWay wheelpass ' in log:
            wheelpass(log)
        if 'RivWay tracks ' in log:
            tracks(log)
        if 'RivWay airborne ' in log:
            wildlife(log)
    if race_dry and race_wet:
        assert 0 < race_wet['sparks'] < race_dry['sparks']
        assert race_wet['spray'] > race_dry['spray'] == 0
        print('Wet race contact PASS | reduced spark count and more spray')
    if dry and wet:
        compare_impacts(dry, wet)
    if selected.weather_views:
        weather_images(selected.weather_views)
    if selected.tread_views:
        tread_image(selected.tread_views)
    if selected.wheel_views:
        smoke_images(selected.wheel_views)
    if selected.wildlife_views:
        wildlife_images(selected.wildlife_views)


if __name__ == '__main__':
    main()
