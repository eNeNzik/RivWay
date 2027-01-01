"""Check that the measured opaque scene can differ from the full-resolution HUD."""
from pathlib import Path
from runpy import run_path

report = run_path(str(Path(__file__).resolve().parents[1]/'Tools/clarity_report.py'))
views = report['primary_views']
size = 2560, 1440
counts = {'A': 5, 'B': 1}
log = """RivWay opaque view 128x128
RivWay opaque view 2560x1440
RivWay raster A from=0 frames=2 primary=1920x1080
RivWay raster A from=2 frames=3 primary=2123x1194
RivWay raster B from=0 frames=1 primary=2560x1440"""
result = views(log, size, counts, floor=75)
assert result == {'A': [(1920, 1080)]*2+[(2123, 1194)]*3, 'B': [size]}
fixed = log.replace('2123x1194', '1920x1080').replace('2560x1440', '1920x1080')
assert views(fixed, size, counts, fixed=75)['A'] == [(1920, 1080)]*5


def reject(text, floor=75):
    try:
        views(text, size, counts, floor=floor)
    except ValueError:
        return
    raise AssertionError(text)


reject(log, None)
reject(log.split('RivWay raster')[0])
for good, bad in [('from=2', 'from=3'), ('from=2', 'from=1'), ('frames=2', 'frames=0'),
                  ('frames=3', 'frames=4'), ('frames=3', 'frames=2'), ('raster B', 'raster C'),
                  ('2123x1194', '2123x1200'), ('1920x1080', '1760x990'), ('2560x1440', '2704x1521')]:
    reject(log.replace(good, bad))
print('Clarity report PASS | fixed, adaptive and 11 invalid or incomplete recordings')

pace = report['race_pace']
contact = """RivWay pace AfterContact index=9814 tick=6161 passed=24 kmh=0.08
RivWay pace AfterContact index=9815 tick=6162 passed=24 kmh=-0.00
RivWay pace AfterContact index=9816 tick=6163 passed=24 kmh=-0.21"""
rows = pace(contact, 'AfterContact')
assert [int(r[0]) for r in rows] == [9814, 9815, 9816]
assert [float(r[3]) for r in rows] == [.08, 0., -.21]
for invalid in ['-', '0.00.1', 'NaN', '--0.00', '12kmh']:
    damaged = contact.replace('-0.00', invalid)
    assert [int(r[0]) for r in pace(damaged, 'AfterContact')] == [9814, 9816]
print('Race pace PASS | signed zero, recoil and malformed velocity records')
