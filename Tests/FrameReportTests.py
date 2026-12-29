"""Check that graphics reports keep real spikes and reject stale or partial traces."""
from io import StringIO
from pathlib import Path
from runpy import run_path
from subprocess import CompletedProcess,TimeoutExpired
from unittest.mock import patch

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
assert summary['beforeGpu'] is None and summary['minBudget'] is None

bench=run_path(str(Path(__file__).resolve().parents[1]/'Tools/bench_graphics.py'))
def mock_sample(value):
    with patch('subprocess.run',return_value=CompletedProcess([],0,value)):
        return bench['preflight']('nvidia-smi',0)
before=mock_sample(b'7, 1061\r\n').decode()
assert not mock_sample(b'[N/A], 0\n') and not mock_sample(b'101, 1061\n')
with patch('subprocess.run',side_effect=TimeoutExpired('nvidia-smi',5)):
    assert not bench['preflight']('nvidia-smi',0)
record='[2026.12.29-08.25.27:125]LogTemp: Display: RivWay meter Traffic3_Fork frames=100 wall=11.57'
legacy=bench['process'](record,[])
assert 'beforeGpu' not in legacy[0]
observed=bench['process'](before+record,[])[0]
assert observed['beforeGpu']==7 and observed['beforeMiB']==1061
measured=(header.rstrip()+',beforeGpu,beforeMiB,budgetMiB\n'+a.rstrip()+',7,1061,7189\n'+
          b.rstrip()+',7,1061,3534\n')
summary,_=analyze(StringIO(measured),log)
assert summary['beforeGpu']==7 and summary['beforeMiB']==1061
assert summary['minBudget']==3534 and summary['maxBudget']==7189

cases=[
    (measured.replace(',7,1061,3534',',3,2999,3534'),log),
    (measured.replace(',7,1061,',',110,1061,'),log),
    (measured.replace(',7,1061,',',7,,'),log),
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
