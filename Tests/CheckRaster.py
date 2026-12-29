"""Validate a native Win64 gallery, its actual 3D rectangles and image dimensions.

Capture without resolution overrides with --size desktop --option RivWayRasterAudit.
For a deliberate window use --size WxH for both tools. Never infer the opaque
extent simply by multiplying the requested resolution by r.ScreenPercentage.
"""
from argparse import ArgumentParser
from pathlib import Path
import re
import struct


def dimensions(file):
    with file.open('rb') as stream:
        header = stream.read(24)
    assert len(header) == 24 and header[:8] == b'\x89PNG\r\n\x1a\n', file
    return struct.unpack('>II', header[16:])


def verify(path, size, percent, aa, sharp, dpi, folder):
    log = path.read_text(encoding='utf-8', errors='replace')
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
    expected = (w*percent/100., h*percent/100.)
    assert any(max(abs(x-expected[0]), abs(y-expected[1])) < 3 for x, y in rects), (rects, expected)
    print(f'Raster PASS | {len(views)} native PNGs at {size}, {percent:g}% primary, AA={aa}, opaque={sorted(rects)}')


if __name__ == '__main__':
    parser = ArgumentParser(description=__doc__)
    parser.add_argument('log', type=Path)
    parser.add_argument('--size', default='desktop')
    parser.add_argument('--views', type=Path)
    parser.add_argument('--dpi', type=int)
    parser.add_argument('--percent', type=float, default=100)
    parser.add_argument('--aa', type=int, choices=[0, 2, 4], default=4)
    parser.add_argument('--sharp', type=float)
    args = parser.parse_args()
    verify(args.log, args.size, args.percent, args.aa, args.sharp, args.dpi,
           args.views or args.log.with_name(args.log.stem+'Views'))
