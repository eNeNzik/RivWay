"""Pair only comparable native 1080p frames in all three review modes."""
from pathlib import Path
from runpy import run_path
from struct import pack
from tempfile import TemporaryDirectory

report=run_path(str(Path(__file__).resolve().parents[1]/'Tools/graphics_report.py'))
combine=report['combine']
device=report['device']
scenes=[mode+'3_'+place for mode in ('View','Rolling','Traffic') for place in report['NAMES']]
scenes+=['Route3_%02d'%i for i in range(40)]
log='RivWay GPU | Test RTX=1\nRivWay picture | FG=0\n-RivWayGalleryHold=240\n'
for i,key in enumerate(scenes[16:]):
    log+=f'RivWay detail frame {key} error=0.000 heading=-2.3100\n'
    log+=f'RivWay traverse {key} x={i}.00 y=120.00 model=4\n'
log+='RivWay gallery Traverse PASS | views=48\n'
header='scene,frames,screen,wall,fps,overBudget,peakMiB\n'
data=header+''.join(f'{name},154,100,10,100,0,4120\n' for name in scenes)
png=b'\x89PNG\r\n\x1a\n'+pack('>I4sII',13,b'IHDR',1920,1080)

with TemporaryDirectory() as directory:
    root=Path(directory)
    combine.__globals__['HERE']=root
    def record(name,trace,table):
        (root/(name+'.log')).write_text(trace,encoding='utf8')
        (root/(name+'.csv')).write_text(table,encoding='utf8')
    for label in ('A','B'):
        record(label,log,data)
        target=root/(label+'Views')
        target.mkdir()
        for key in scenes:
            (target/(key+'.png')).write_bytes(png)
    assert len(combine('A','B'))==16 and device('A')=='Test'
    pairs=combine('A','B',True)
    assert len(pairs)==64 and sum(p['a']['mode']=='traffic' for p in pairs)==48
    assert pairs[-1]['b']['name']=='Ділянка 39'
    cases=[
        (log.replace('model=4','model=3'),data),
        (log.replace('x=0.00','x=0.05'),data),
        (log.replace('heading=-','heading='),data),
        (log.replace('views=48','views=47'),data),
        (log.replace('Hold=240','Hold=239'),data),  # same number of measured frames
        (log.replace('FG=0','FG=1'),data),
        (log,data.replace('154,100','154,90')),
        (log,data.replace('154,100','153,100')),
        (log,data.replace('4120','nan')),
        (log,data.replace('0,4120','1,4120')),
        (log,data+data.splitlines()[-1]),
        (log,data[:data.index('Route3_39')]),
    ]
    for i,(trace,table) in enumerate(cases):
        record('B',trace,table)
        try:
            device('B')
            combine('A','B',True)
        except ValueError:
            continue
        raise AssertionError('accepted mismatched pair '+str(i))
print(f'Graphics report PASS: 64 paired images and {len(cases)} invalid recordings')
