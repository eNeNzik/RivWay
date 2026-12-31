"""Validate a native Win64 gallery, its actual 3D rectangles and image dimensions.

Capture without resolution overrides with --size desktop --option RivWayRasterAudit.
For a deliberate window use --size WxH for both tools. Never infer the opaque
extent simply by multiplying the requested resolution by r.ScreenPercentage.
"""
from argparse import ArgumentParser
from pathlib import Path
import re
from runpy import run_path
import struct

primary_views = run_path(str(Path(__file__).resolve().parents[1]/'Tools/clarity_report.py'))['primary_views']


def dimensions(file):
    with file.open('rb') as stream:
        header = stream.read(24)
    assert len(header) == 24 and header[:8] == b'\x89PNG\r\n\x1a\n', file
    return struct.unpack('>II', header[16:])


def profile(log, history, adaptive):
    # Check the active engine variables for each rendered view.
    choice = re.search(r'RivWay GPU .*? optimized=([01])', log)
    settings = re.search(r'RivWay picture .*? world=(\d+) shadows=(\d+) filter=(\d+)', log)
    assert choice and settings, 'Missing graphics selection'
    enabled = bool(int(choice[1]))
    shots = {}
    for scene, items in re.findall(r'RivWay resolve (\w+) (.*)', log):
        v = {k: float(n) for k, n in re.findall(r'(\w+)=(-?[\d.]+)', items)}
        assert v['staticCull'] == int(enabled) and v['reuse'] == 0, (scene, v)
        assert v['hardwareEdge'] == (80 if enabled else 32), (scene, v)
        assert v['adaptive'] == (2 if adaptive else 0), (scene, v)
        if adaptive:
            assert v['floor'] in (60, 75) and (v['ceiling'], v['budget']) == (100, 16.67), (scene, v)
        virtual = enabled and int(settings[1]) >= 2
        assert v['filter'] == 1 and v['shadowBias'] == (5.1 if virtual else 1), (scene, v)
        shots[scene] = v
    for scene, items in re.findall(r'RivWay optics (\w+) (.*)', log):
        v = {k: float(n) for k, n in re.findall(r'(\w+)=(-?[\d.]+)', items)}
        assert scene in shots and v['aniso'] == float(settings[3]), (scene, v)
        if v['aaMethod'] == 4:
            assert history is None or v['history'] == history, (scene, v)
            assert v['flicker'] == 1, (scene, v)
            assert v['velocity'] == 6 and v['update'] == (2 if enabled else 3), v
            assert shots[scene]['revive'] == 0 and shots[scene]['sampleCount'] == 3, shots[scene]
    assert shots, 'Enable -RivWayRasterAudit'
    print(f'Resolve PASS | {len(shots)} views | optimization={int(enabled)}')


def verify(path, size, percent, aa, sharp, dpi, folder, history=None, adaptive=False, adjusted=False):
    log = path.read_text(encoding='utf-8', errors='replace')
    if history is not None or adaptive:
        profile(log, history, adaptive)
    assert 'RivWay gallery ' in log and ' PASS ' in log
    assert not re.search(r'Fatal error|Ensure condition failed|LogOutputDevice: Error:|'
                         r'Failed to compile Material|Shader compilation failures|RivWay .* FAIL| FG=1', log)
    if size == 'desktop':
        display = re.search(r'RivWay display \| desktop=(\d+x\d+) dpi=(\d+)', log)
        assert display, 'Missing unforced launch measurement'
        size = display[1]
        if dpi is not None:
            assert int(display[2]) == dpi, display[0]
        assert not re.search(r'(?i)(?:^|\s)-(?:ResX=|ResY=|Res=|ForceRes\b)', log)
    w, h = map(int, size.split('x'))
    minimum = 60 if w*h > 2560*1080 else 75
    if adaptive:
        assert set(re.findall(r'RivWay resolve \w+ .*? floor=(\d+)', log)) == {str(minimum)}
    views = []
    for scene, values in re.findall(r'RivWay optics (\w+) (.*)', log):
        v = {k: float(n) for k, n in re.findall(r'(\w+)=(-?[\d.]+)', values)}
        assert (v['width'], v['height']) == (w, h), (scene, v)
        assert v['dpi'] == 1 and v['motion'] == 0 and v['secondary'] == 100, v
        assert abs(v['primary']-percent) < .1 and v['aaMethod'] == aa, v
        if sharp is not None:
            assert abs(v['sharpen']-sharp) < .002, v
        assert v['streamBias'] <= 0 and v['bias'] == 0, v
        assert v['aniso'] in (4, 8, 16), v
        assert dimensions(folder / (scene + '.png')) == (w, h), scene
        views.append(scene)
    assert views, path
    rects = {tuple(map(int, item)) for item in re.findall(r'RivWay opaque view (\d+)x(\d+)', log)}
    counts = {n: int(c) for n, c in re.findall(r'RivWay meter (\w+) frames=(\d+)', log)}
    if history is not None or adaptive or 'RivWay raster ' in log:
        assert set(counts) == set(views), (counts, views)
        measured = primary_views(log, (w,h), counts, fixed=percent, floor=minimum if adaptive else None)
        assert all(set(sizes) <= rects for sizes in measured.values()), rects
    if adaptive:
        assert aa == 4 and percent == 100 and 'FG=0 adaptive=1' in log
        widths = sorted(x for sizes in measured.values() for x, y in sizes)
        if adjusted:
            assert widths[0] < .99*w, widths[0]
        lo, mid, hi = (100*x/w for x in (widths[0], widths[len(widths)//2], widths[-1]))
        detail = f'{lo:.1f}..{hi:.1f}% dynamic, median {mid:.1f}% across {len(widths)} frames'
    else:
        expected = (w*percent/100., h*percent/100.)
        assert any(max(abs(x-expected[0]), abs(y-expected[1])) < 3 for x, y in rects), (rects, expected)
        detail = f'{percent:g}% primary, opaque={sorted(rects)}'
    print(f'Raster PASS | {len(views)} native PNGs at {size}, {detail}, AA={aa}')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('--size', default='desktop')
    parser.add_argument('--views', type=Path)
    parser.add_argument('--dpi', type=int)
    parser.add_argument('--percent', type=float, default=100)
    parser.add_argument('--aa', type=int, choices=[0, 2, 4], default=4)
    parser.add_argument('--sharp', type=float)
    parser.add_argument('--history', type=int, choices=[100, 200],
                        help='Also verify TSR history and graphics profile overrides')
    parser.add_argument('--adaptive', action='store_true', help='Expect automatic scene scale for a 60 FPS target')
    parser.add_argument('--adjusted', action='store_true', help='Also require an observed drop under load')
    args = parser.parse_args()
    verify(args.log, args.size, args.percent, args.aa, args.sharp, args.dpi,
           args.views or args.log.with_name(args.log.stem+'Views'), args.history,
           args.adaptive or args.adjusted, args.adjusted)
