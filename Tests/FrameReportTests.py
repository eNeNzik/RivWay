"""Check that graphics reports keep real spikes and reject stale or partial traces."""
from io import StringIO
from pathlib import Path
from runpy import run_path

tools=run_path(str(Path(__file__).resolve().parents[1]/'Tools/frame_report.py'))
analyze=tools['analyze']
meter=tools['stats']
header='scene,frames,screen,over16,overBudget,peakMiB,gpuPercent,readings,fps,p50,p95,p99\n'
lines=['RivWay GPU | Sample Device RTX=0','RivWay picture | percent=100.00 FG=0']
def add_scene(key,times,load,readings):
    summary=meter(times)
    for index,ms in enumerate(times):
        lines.append(f'RivWay frame {key} index={index+17} ms={ms:.3f} game=2 render=7 rhi=1 gpu=9 calls=10 primitives=77')
    return (f'{key},{len(times)},100,{summary["over16"]},0,3300,{load},{readings},{summary["fps"]:.2f},'
            f'{summary["p50"]},{summary["p95"]},{summary["p99"]}\n')

a=add_scene('Traffic3_Fork',[10]*97+[17,30,140],88,3)
b=add_scene('Route3_02',[14]*100,96,1)
lines.append('RivWay gallery Traverse PASS | views=2')
data=header+a+b
log='\n'.join(lines)
summary,rows=analyze(StringIO(data),log)
assert summary['frames']==200 and summary['over16']==3 and summary['over33']==1
assert summary['p95']==14 and summary['p99']==17 and summary['maximum']==140
assert summary['gpu']==90 and summary['adapter']=='Sample Device'
assert summary['level']=='Ultra' and rows[0]['label']=='Розвилка'
assert rows[0]['trace'][-1]==[116,140,2,7,1,9,10,77]
assert abs(summary['fps']-200000/2557)<1.e-9

cases=[
    (data,log.replace('FG=0','FG=1')),
    (data,log.replace('index=18 ','index=19 ')),
    (data,log.replace('index=18 ','missing ')),
    (data,log.split('RivWay gallery')[0]),
    (data.replace('100,100,3','100,80,3'),log),
    (data.replace('100,100,3','100,100,2'),log),
    (data+a,log),
    (header+a,log),
    (data,log.replace('ms=140.000','ms=14.000')),
    (data.replace('3300','nan'),log),
]
for i,(csv_text,recording) in enumerate(cases):
    try:
        analyze(StringIO(csv_text),recording)
    except ValueError:
        continue
    raise AssertionError('accepted invalid trace '+str(i))
print(f'Frame report PASS: 200 frames and {len(cases)} invalid traces')
