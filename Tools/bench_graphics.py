"""Offscreen Win64 frame and memory comparison. No profile or Steam writes.
Metering and slow GPU profiler captures run separately. An NVIDIA driver
adds a timestamped, sampled adapter trace. RHI counters are process-local.
"""
import argparse
import csv
from datetime import datetime,timezone
from pathlib import Path
import re
import shutil
from statistics import mean
import subprocess as sp
import sys
import time
import struct

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'Saved'/'Tests'
UE=Path.home()/'Epic Games/UE_5.9/Engine/Binaries/Win64/UnrealEditor-Cmd.exe'

def stats(path):
    points=[]
    if path.exists():
        with path.open(newline='') as f:
            for row in csv.reader(f):
                if len(row)!=4:
                    continue
                try:
                    # nvidia-smi timestamps are local, UE log stamps UTC.
                    t=datetime.strptime(row[0].strip(),'%Y/%m/%d %H:%M:%S.%f').timestamp()
                    points.append((t,*map(float,row[1:])))
                except ValueError:
                    continue
    return points

def preflight(driver,flags):
    # Query the same adapter as the running sampler before creating the
    # game process. Do not infer idle load from a dip during a loading screen.
    try:
        result=sp.run([driver,'--query-gpu=utilization.gpu,memory.used',
                       '--format=csv,noheader,nounits','-i','0'],
                      stdout=sp.PIPE,stderr=sp.DEVNULL,check=True,timeout=5,creationflags=flags)
        gpu,mib=map(int,result.stdout.split(b','))
    except (OSError,sp.SubprocessError,ValueError):
        return b''
    if not 0<=gpu<=100 or mib<0:
        return b''
    return f'RivWay adapter before launch gpu={gpu} usedMiB={mib}\n'.encode('ascii')

def process(log,trace):
    records={}
    # Keep the original sample even when regenerating an old report.
    before=re.search(r'^RivWay adapter before launch gpu=(\d+) usedMiB=(\d+)\s*$',log,re.M)
    for line in log.splitlines():
        hit=re.search(r'\[(\d{4}\.\d{2}\.\d{2}-\d\d\.\d\d\.\d\d:\d+)\].*RivWay (meter|load|pool|optics) (\S+) (.*)$',line)
        if not hit:
            continue
        utc,event,scene,values=hit.groups()
        data=records.setdefault(scene,dict(scene=scene))
        if before:
            data.update(beforeGpu=int(before[1]),beforeMiB=int(before[2]))
        data.update((k,float(v)) for k,v in re.findall(r'(\w+)=(-?[\d.]+)',values))
        if event=='meter':
            end=datetime.strptime(utc,'%Y.%m.%d-%H.%M.%S:%f').replace(tzinfo=timezone.utc).timestamp()
            begin=end-data['frames']*data['wall']/1000
            local=[pt for pt in trace if begin<=pt[0]<=end]
            if local:
                data['gpuPercent']=round(mean(pt[1] for pt in local),1)
                data['adapterMiB']=max(pt[2] for pt in local)
                data['clockMHz']=round(mean(pt[3] for pt in local))
                data['readings']=len(local)
    return [r for r in records.values() if 'wall' in r]

def capture(args,root):
    if args.package:
        command=[str(args.package.resolve())]
    else:
        command=[str(args.editor),str(root/'RivWay.uproject'),'-game']
    commands=['t.MaxFPS '+str(args.limit)]
    if args.percent:
        commands+=['r.ScreenPercentage '+str(args.percent)]
    commands+=args.set
    window=[]
    if args.size!='desktop':
        x,y=args.size.split('x')
        window=['-windowed','-ForceRes','-ResX='+x,'-ResY='+y]
    command+=['-unattended','-NoSplash','-DisablePlugins=ModelContextProtocol','-NoMessaging',
              '-NoSound','-NoLiveCoding','-NoP4','-stdout','-FullStdOutLogOutput','-NoScreenMessages',
              '-RenderOffscreen','-NoVSync',*window,
              '-ExecCmds='+','.join(commands),'-RivWayMeter','-RivWayTextureAudit',
              '-RivWayGallery='+args.reel,'-RivWayGraphics='+str(args.detail),
              '-RivWayOptimize='+str(args.optimize),'-RivWayGalleryHold='+str(args.frames),
              '-ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreads=11,[DevOptions.Shaders]:PercentageUnusedShaderCompilingThreads=70,[DevOptions.Shaders]:NumUnusedShaderCompilingThreadsDuringGame=11,[DevOptions.Shaders]:bAllowAsynchronousShaderCompiling=False']
    command+=['-'+k for k in args.option]
    driver=shutil.which('nvidia-smi')
    probe=None
    flags=getattr(sp,'CREATE_NO_WINDOW',0)
    with (OUT/(args.name+'.gpu')).open('wb') as file,(OUT/(args.name+'.log')).open('wb') as log:
        if driver:
            log.write(preflight(driver,flags))
            log.flush()
            probe=sp.Popen([driver,'--query-gpu=timestamp,utilization.gpu,memory.used,clocks.gr',
                            '--format=csv,noheader,nounits','-i','0','-lms','160'],
                           stdout=file,stderr=sp.DEVNULL,creationflags=flags)
        try:
            code=sp.call(command,creationflags=flags,stdout=log,stderr=sp.STDOUT,cwd=ROOT)
        finally:
            if probe:
                if probe.poll() is None:
                    probe.terminate()
                probe.wait()
    if code:
        raise SystemExit(f'RivWay exited with {code}. See {args.name}.log')

def check_finish(records,log):
    # Older galleries marked the screenshot series complete even if the
    # benchmark driver was still racing or had already lost the event.
    for record in records:
        label=record['scene']
        if label not in ('LinePassed','AfterContact'):
            continue
        states=re.findall(r'RivWay sign run '+label+r' step=\d+ race=1 passed=(\d+) gates=(\d+) '
                          r'kmh=[\d.]+ phase=3 crashes=(\d+)\b',log)
        if len(states)!=1 or states[0][0]!=states[0][1] or int(states[0][1])<=0 or int(states[0][2])!=int(label=='AfterContact'):
            raise ValueError(f'{label} did not complete the expected race. Check the gates, result and crash count.')

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('name')
    parser.add_argument('--project',type=Path,default=ROOT)
    parser.add_argument('--editor',type=Path,default=UE)
    parser.add_argument('--package',type=Path)
    parser.add_argument('--frames',type=int,default=210)
    parser.add_argument('--detail',type=int,default=3)
    parser.add_argument('--size',default='1920x1080',
                        help='Physical output size like 2560x1440, or desktop for an unforced start')
    parser.add_argument('--optimize',type=int,default=1,choices=[0,1])
    parser.add_argument('--percent',type=float,default=100)
    parser.add_argument('--limit',type=int,default=180)
    parser.add_argument('--reel',default='RoadViews+Rolling')
    parser.add_argument('--set',action='append',default=[])
    parser.add_argument('--option',action='append',default=[])
    parser.add_argument('--report',action='store_true')
    args=parser.parse_args()
    if not re.fullmatch('[a-zA-Z0-9_-]+',args.name) or not 24<=args.frames<=12000:
        parser.error('Choose an alphanumeric label and 24 to 12000 frames per view.')
    if args.size!='desktop' and not re.fullmatch('[1-9][0-9]{2,4}x[1-9][0-9]{2,4}',args.size):
        parser.error('Use a resolution like 1920x1080, or desktop.')
    root=args.project.resolve()
    OUT.mkdir(parents=True,exist_ok=True)
    start_ns=time.time_ns()
    if not args.report:
        capture(args,root)
    log=(OUT/(args.name+'.log')).read_text(encoding='utf-8',errors='replace')
    if args.size=='desktop':
        primary=re.search(r'RivWay display \| desktop=(\d+x\d+)',log)
        if not primary:
            primary=re.search(r'resolution: (\d+x\d+), work area: .*?\[PRIMARY\]',log)
        if not primary:
            sys.exit('No primary monitor in log. Cannot check a native display run.')
        size=primary[1]
    else:
        size=args.size
    expected=tuple(map(int,size.split('x')))
    records=process(log,stats(OUT/(args.name+'.gpu')))
    invalid=('Fatal error','Failed to compile Material','Default Material will be used in game',
             'LogOutputDevice: Error:','GPU Crashed','Shader compilation failures')
    if not records or any(message in log for message in invalid) or ' FG=1' in log:
        sys.exit(f'Check {args.name}.log before interpreting measurements.')
    check_finish(records,log)
    for reel in args.reel.split('+'):
        if 'RivWay gallery '+reel.split('@')[0]+' PASS' not in log:
            sys.exit(f'Incomplete {reel}. Check {args.name}.log.')
    target=OUT/(args.name+'Views')
    target.mkdir(exist_ok=True)
    if not args.report:
        if 'RivWayRaceMix' in args.option:
            sound=root/'Saved'/'RivWayRace.wav'
            if 'RivWay race audio |' not in log or not sound.is_file() or sound.stat().st_mtime_ns<start_ns:
                sys.exit('Missing or stale race audio.')
            shutil.copy2(sound,target/'RivWayRace.wav')
        images=[s['scene'] for s in records]
        burst=re.findall(r'RivWay burst (\w+_b\d+) frame=',log)
        if burst:
            if len(set(burst))!=len(burst):
                sys.exit('Burst views need unique names across the selected gallery.')
            images.extend(burst)
        for stem in images:
            image=stem+'.png'
            if not re.fullmatch(r'[a-zA-Z0-9_-]+\.png',image):
                raise ValueError(image)
            path=root/'Saved'/'Screenshots'/'Gallery'/image
            if path.stat().st_mtime_ns<start_ns:
                sys.exit(f'Stale screenshot {path}. Repeat {stem}.')
            with path.open('rb') as shot:
                header=shot.read(24)
            if header[:4]!=b'\x89PNG' or struct.unpack('>II',header[16:24])!=expected:
                sys.exit(f'Screenshot must be a {size} PNG: {image}')
            shutil.copyfile(path,target/image)
    with (OUT/(args.name+'.csv')).open('w',newline='') as file:
        fields=list(dict.fromkeys(key for row in records for key in row))
        writer=csv.DictWriter(file,fields)
        writer.writeheader()
        writer.writerows(records)
    print('View                   FPS     P95    P99     GPUms   GPU%   VRAM(MiB)  >16.67')
    for d in records:
        print(f"{d['scene']:<21} {1000/d['wall']:6.1f}   {d.get('p95',0):5.1f}  {d.get('p99',0):5.1f}    {d['gpu']:5.1f}  "
              f"{d.get('gpuPercent','n/a'):>5}   {d.get('peakMiB',0):7.1f}   {int(d.get('over16',0)):3}/{int(d['frames'])}")

if __name__=='__main__':
    main()
