"""Verify the shipped renderer, not just its configuration or simulation.

Use 1080p Ultra. The moving, off and film checks use Traverse@33x2.
The scaling pair uses the complete Traverse gallery with -RivWayRasterAudit.
Use -RivWayShowcase -RivWayGraphicsPage for --switches on a Nanite device.
The other checks require -RivWayLightAudit.
"""
from argparse import ArgumentParser
from pathlib import Path
from statistics import median
import re


def numbers(line):
    return {key: float(value) for key, value in re.findall(r'(\w+)=(-?[\d.]+)', line)}


def read(path, detail=3):
    log = path.read_text(encoding='utf8', errors='replace')
    errors = re.search(r'Fatal error:|Ensure condition failed:|Failed to compile Material|'
                       r'LogOutputDevice: Error:|LogMaterial: Error:|Shader compilation failures|'
                       r'RivWay gallery FAIL|RivWay HDRI missing|Texture streaming pool over', log)
    assert not errors, (path, errors.group() if errors else '')
    assert 'LogExit: Exiting.' in log, ('incomplete runtime log', path)
    views = [int(n) for n in re.findall(r'RivWay gallery \w+ PASS \| views=(\d+)', log)]
    assert views and sum(views) > 0, path
    cubes = re.search(r'RivWay HDRI \| clear=(\d+) cloud=(\d+) probe=(\d+)', log)
    assert cubes and min(map(int, cubes.group(1, 2))) >= 256 and int(cubes[3]) >= 128, ('cooked HDRI', path)
    frames, lights, shade = {}, {}, []
    frame = scene = None
    for line in log.splitlines():
        if 'RivWay optics |' in line:
            frame = numbers(line)
        if 'RivWay canopy |' in line:
            shade.append(numbers(line))
        m = re.search(r'RivWay meter (\w+) ', line)
        if m:
            scene = m[1]
            assert frame and frame['ao'] > .5, (scene, frame)
            frames[scene] = frame
        if 'RivWay lighting |' in line:
            assert scene, path
            lights[scene] = numbers(line)
    assert len(frames) == sum(views), (path, len(frames), views)
    # Ground and shoulders take the mask on every preset. Dense grass
    # adds one more receiver only when the understory has been built.
    world = re.search(r'RivWay picture \| preset=\d+ world=(\d+) ', log)
    assert world and int(world[1]) == detail, (path, detail)
    assert shade and min(s['surfaces'] for s in shade) >= (3 if detail >= 2 else 2), path
    assert max(s['total'] for s in shade) > 1000 and max(s['local'] for s in shade) > 0, path
    print(path.stem, len(frames), 'views,', len(shade), 'canopy updates, median GPU upload submission',
          round(median(s['ms'] for s in shade), 3), 'ms')
    return log, frames, lights


def climate(path, detail):
    log, frames, lamps = read(path, detail)
    water = (0, 1, 1, 2)[detail]
    assert re.search(fr'RivWay picture \| preset={detail} .*? water={water} ', log)
    assert 'RivWay gallery Weather PASS' in log and 'RivWay gallery Climate PASS' in log
    day, rain, night, dusk = (lamps[k] for k in ('ClearValley', 'Downpour', 'WetNight', 'HarvestMoon'))
    for label in ('ClearValley', 'Downpour', 'WetNight', 'HarvestMoon'):
        f = frames[label]
        assert f['blur'] == f['shutter'] == f['max'] == 0., (label, f)
        assert lamps[label]['grade'] == 1, label
    assert day['blend'] == 0. and rain['blend'] > .9
    assert day['sun'] < rain['sun'] and day['soft'] < rain['soft']
    assert rain['fog'] > day['fog'] and day['intensity'] == 0.
    assert night['beam'] > dusk['beam'] > 0. and night['intensity'] > rain['intensity'] > 0.
    for label in ('Downpour', 'WetNight', 'HarvestMoon', 'LampRain'):
        assert lamps[label]['sockets'] == 1, (label, lamps[label])
    assert frames['WetNight']['contrast'] < frames['ClearValley']['contrast']
    planes = dict((k, (int(w), int(h))) for k, w, h in
                  re.findall(r'RivWay planar \| surface=(\w+) target=(\d+)x(\d+)', log))
    if water == 0:
        assert not planes, planes
    else:
        assert set(planes) == {'ocean', 'lake', 'river'}, planes
        if water == 1:
            assert set(planes.values()) == {(768, 480)}, planes
        else:
            assert all(w >= 1024 and 5*w == 8*h for w,h in planes.values()), planes
    print('Climate PASS | sun, penumbra, probes, fog, lenses, stopped camera,', planes)


def driving(path, shutter, look):
    log, frames, _ = read(path)
    for name in ('Route3_25', 'Route3_26'):
        f = frames[name]
        assert f['blur'] == int(bool(shutter)) and f['fps'] == 60, (name, f)
        assert abs(f['shutter'] - .03001*shutter) < .003, (name, f)
        assert f['max'] <= 1.55 and (shutter or f['max'] == 0.), (name, f)
        if look == 0:
            assert f['contrast'] == f['saturation'] == 1., f
        elif look == 1:
            assert 1.02 < f['contrast'] < 1.05 and .96 < f['saturation'] < .98, f
        else:
            assert 1.05 < f['contrast'] < 1.08 and .93 < f['saturation'] < .96, f
    for suffix, fmt in (('N','BC5'),('ORM','DXT1')):
        signature = f'T_Contact_{suffix} size=256x2048 fmt={fmt} resident=12 total=12 fixed=0'
        assert signature in log, signature
    print('Drive PASS | setting', shutter, 'profile', look, 'actual shutter', f['shutter'])


def canopy(off, on):
    """Compare the same sunlit ground with only the extra tree mask toggled."""
    import numpy as np
    from PIL import Image

    for path in (off, on):
        log = path.read_text(encoding='utf8', errors='replace')
        assert all(v in log for v in ('-RivWayNoWind', '-RivWayTimeOfDay=2', '-RivWayWeather=1',
                                      '-benchmark ', '-fps=60', 'RivWay gallery Plots PASS'))
        assert ('-RivWayNoCanopyShade' in log) == (path == off)
        assert ('RivWay canopy |' in log) == (path == on)

    def blocks(path, label):
        file = path.with_name(path.stem+'Views')/('Plot3_'+label+'.png')
        with Image.open(file) as image:
            assert image.size == (1920, 1080), file
            light = np.asarray(image.convert('L'), dtype=np.float32)
        # Average 60px patches to suppress TSR jitter and quantization.
        return light.reshape(18, 60, 32, 60).mean(axis=(1, 3))

    for label in ('Forest', 'Scree', 'Verge', 'Alpine', 'Meadow', 'Sand', 'Badlands'):
        base, shaded = (blocks(p, label) for p in (off, on))
        fall = base - shaded
        peak = fall.argmax()
        fraction = fall.flat[peak]/max(1., base.flat[peak])
        if label in ('Sand', 'Badlands'):
            assert np.abs(fall).max() < .8, ('open ground should not darken', label)
        else:
            assert .025 < fraction < .26 and fall.mean() > .05, (label, fraction)
            assert fall.min() > -.7, ('unexpected brightening', label)
        print(f'{label} canopy PASS | strongest patch {fraction:.1%} darker')


def speed_digits(rgb):
    # Native 1080p speedometer strokes. Drop the moving road and the dial.
    return rgb[958:1027, 1583:1672].min(axis=2) > 212


def scaling(fixed, auto):
    """The 3D scene changes size. All 48 speedometer captures stay native."""
    import numpy as np
    from PIL import Image

    def scenes(path, adaptive):
        log = path.read_text(encoding='utf8', errors='replace')
        assert f'FG=0 adaptive={int(adaptive)}' in log and 'LogExit: Exiting.' in log
        assert 'RivWay gallery Traverse PASS' in log
        widths = [int(v) for v in re.findall(r'RivWay raster (?:Route|Traffic)\w+ .*?primary=(\d+)x',log)]
        assert widths and (min(widths) < 1900 if adaptive else set(widths) == {1920})
        return {k: path.with_name(path.stem+'Views')/(k+'.png')
                for k in re.findall(r'RivWay meter ((?:Traffic|Route)\w+) ',log)}

    def mask(file):
        with Image.open(file) as image:
            assert image.size == (1920, 1080), (file, image.size)
            ink = speed_digits(np.asarray(image.convert('RGB')))
        assert 900 < ink.sum() < 2000, (file, ink.sum())
        return ink

    native, dynamic = scenes(fixed, False), scenes(auto, True)
    assert len(native) == len(dynamic) == 48
    overlaps = []
    for name in native:
        a, b = mask(native[name]), mask(dynamic[name.replace('3_', '4_', 1)])
        overlaps.append((a & b).sum() / (a | b).sum())
    assert min(overlaps) > .985, min(overlaps)
    print(f'Scaling PASS | {len(overlaps)} moving HUD pairs, minimum overlap {min(overlaps):.2%}')


def compare_motion(*paths):
    """Compare final pixels of fixed HUD, player and moving scenery at 233 km/h."""
    import numpy as np
    from PIL import Image

    for scene in ('Route3_25', 'Route3_26'):
        ink, edge, panel = [], [], []
        for path in paths:
            with Image.open(path.with_name(path.stem+'Views')/(scene+'.png')) as image:
                assert image.size == (1920, 1080), (scene, image.size)
                rgb = np.asarray(image.convert('RGB'))
            ink.append(speed_digits(rgb))
            # Horizontal changes in brightness across the passing guardrail
            # and the centre of the player's rear bumper at native resolution.
            def detail(roi):
                return np.std(np.diff(roi.mean(axis=2), axis=1))
            edge.append(detail(rgb[551:651, 3:401]))
            panel.append(detail(rgb[728:833, 765:1123]))
        assert 900 < ink[0].sum() < 2000, scene
        overlap = min((mask & ink[0]).sum()/(mask | ink[0]).sum() for mask in ink[1:])
        assert overlap > .985, ('HUD strokes changed', scene, overlap)
        assert min(panel) > .92*max(panel), ('body lost contrast', scene, panel)
        assert edge[2] < edge[1] < edge[0] and edge[2] < .8*edge[0], ('missing motion', scene, edge)
        print(f'{scene} pixels PASS | HUD overlap {overlap:.2%}, '
              f'bumper detail {min(panel)/max(panel):.1%}, guardrail {edge[2]/edge[0]:.1%}')


def race(path):
    """Match the 3D post process state to the exact native marker captures."""
    log, _, _ = read(path)
    assert 'RivWay gallery RouteSigns PASS' in log
    captures = {name: (int(tick), float(speed)) for name, tick, speed in
                re.findall(r'RivWay burst (\w+) frame=(\d+) kmh=(-?\d+(?:\.\d+)?)(?=\s|$)', log)}
    frames = {}
    for line in log.splitlines():
        if 'RivWay optics |' in line:
            state = numbers(line)
            if state['ink']:
                frames[int(state['ink'])] = state
    for key in ('GateRush', 'LastRush', 'GateHold', 'LastHold', 'DepthHide', 'DepthEdge', 'DepthOpen'):
        tick, speed = captures[key]
        state = frames[tick]
        if key.endswith('Rush'):
            assert speed > 240 and state['blur'] == 1 and .09 < state['shutter'] <= .096, state
        else:
            assert speed == state['blur'] == state['shutter'] == state['max'] == 0, state
    # The checkpoint and finish are kilometres apart. A stationary shadow
    # tile here means we sent the inspection camera instead of the player.
    changes = log.count('RivWay canopy |')
    assert changes >= 7, ('stale canopy during race', changes)
    print('Race optics PASS |', len(captures), 'captures,', changes, 'canopy updates')


def switches(path):
    """The menu must release every depth batch when its source is hidden."""
    log = path.read_text(encoding='utf8', errors='replace')
    assert 'RivWay showcase PASS' in log and 'LogExit: Exiting.' in log, path
    assert not re.search('Ensure condition failed:|RivWay graphics ranges differ|Fatal error:', log)
    rocks = [numbers(line) for line in log.splitlines() if 'RivWay rock shadows |' in line]
    views = [numbers(line) for line in log.splitlines() if 'RivWay detail |' in line]
    assert len(rocks) == len(views) >= 6, (path, len(rocks), len(views))
    # Ignore the boot preset and only inspect the deliberate menu sequence.
    start = next(i for i in range(len(views) - 5)
                 if [v['level'] for v in views[i:i+6]] == [0, 1, 2, 3, 3, 3])
    batch = rocks[start:start+6]
    assert [r['optimized'] for r in batch] == [0, 0, 1, 1, 0, 1], batch
    for r in batch:
        if r['optimized']:
            assert r['instances'] >= r['groups'] > 0 and r == batch[2], batch
        else:
            assert r['instances'] == r['groups'] == 0, r
    ultra = views[start+3:start+6]
    assert ultra[0] == ultra[1] == ultra[2], ultra
    assert ultra[0]['unlimited'] == ultra[0]['groups'] >= ultra[0]['source'] > 0, ultra
    print('Rock shadow switches PASS |', int(batch[2]['groups']), 'batches,',
          int(batch[2]['instances']), 'shadow instances, Ultra visibility unchanged')


def main():
    options = ArgumentParser()
    for key in ('climate','drive','off','film','traffic','race','switches'):
        options.add_argument('--'+key, type=Path)
    options.add_argument('--canopy', nargs=2, type=Path, metavar=('OFF', 'ON'))
    options.add_argument('--scaling', nargs=2, type=Path, metavar=('NATIVE', 'AUTO'))
    options.add_argument('--climate-level', type=int, choices=range(4), help='Expected preset for --climate, default Ultra')
    args = options.parse_args()
    if args.climate_level is not None and not args.climate:
        options.error('--climate-level needs --climate')
    if not any(vars(args).values()):
        options.error('Supply at least one tagged packaged log')
    if args.switches:
        switches(args.switches)
    if args.canopy:
        canopy(*args.canopy)
    if args.scaling:
        scaling(*args.scaling)
    if args.climate:
        climate(args.climate, 3 if args.climate_level is None else args.climate_level)
    for log, shutter, profile in ((args.drive,3,1), (args.off,0,0), (args.film,10,2)):
        if log:
            driving(log, shutter, profile)
    if args.drive and args.off and args.film:
        compare_motion(args.off, args.drive, args.film)
    if args.race:
        race(args.race)
    if args.traffic:
        _, _, data = read(args.traffic)
        active = [l['traffic'] for l in data.values()]
        assert active and 1 <= max(active) <= 4, active
        print('Traffic PASS | peak simultaneous passing beams', int(max(active)))


if __name__ == '__main__':
    main()
