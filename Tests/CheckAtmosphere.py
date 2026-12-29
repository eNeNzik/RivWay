"""Check in-engine VFX telemetry, including performance settings.
Run on logs from Tracks (240 frames), WheelPass (144 frames) and/or Wildlife (192 frames).
"""
from argparse import ArgumentParser
from pathlib import Path
import re


def measurements(log, key):
    table = {}
    for match in re.finditer(r'RivWay ' + key + r' (\S+) (.+)', log):
        table[match[1]] = {k: float(v) for k, v in re.findall(r'(\w+)=([\d.]+)', match[2])}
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


def main():
    args = ArgumentParser(description=__doc__)
    args.add_argument('logs', nargs='+', type=Path)
    args.add_argument('--wheel-views', type=Path, help='WheelPass folder with native 1080p images')
    args.add_argument('--wildlife-views', type=Path, help='Wildlife folder with bird close-ups')
    selected = args.parse_args()
    for path in selected.logs:
        log = path.read_text(encoding='utf-8', errors='replace')
        assert not re.search(r'(Ensure condition failed:|LogOutputDevice: Error:|Shader compilation failures|'
                             r'Failed to compile Material|RivWay gallery FAIL|Fatal error:)', log), path
        assert any('RivWay '+key+' ' in log for key in ('tracks', 'airborne', 'wheelpass')), path
        if 'RivWay wheelpass ' in log:
            wheelpass(log)
        if 'RivWay tracks ' in log:
            tracks(log)
        if 'RivWay airborne ' in log:
            wildlife(log)
    if selected.wheel_views:
        smoke_images(selected.wheel_views)
    if selected.wildlife_views:
        wildlife_images(selected.wildlife_views)


if __name__ == '__main__':
    main()
