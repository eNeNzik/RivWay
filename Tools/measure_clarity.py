"""Compare fixed game cameras, measured separately from UI and temporal stability.
Run with the same gallery and frame hold in each case. Do not rescale captures.
Colour differences use display luminance (0..255). Gradients and band
energy are texture/detail proxies. They can also increase with shimmer or
sharpening. Inspect the original captures and the temporal errors as well.
"""
from pathlib import Path
from argparse import ArgumentParser
import csv
import re
from statistics import median
import numpy as np
from PIL import Image
from scipy.ndimage import gaussian_filter, sobel, maximum_filter, minimum_filter, uniform_filter


def frame(file):
    with Image.open(file) as im:
        return np.asarray(im.convert('L'),dtype=np.float32)


def regions(name):
    # Chase camera at 16:9. The top corners in Traverse contain HUD text.
    # Keep them and all four instruments out of the scene measurements.
    if name.startswith(('Route','Traffic')):
        yield 'distance',(.185,.194,.698,.369)
    else:
        yield 'distance',(.074,.097,.938,.36)
    yield 'vehicle',(.374,.491,.61,.779)
    yield 'left',(.155,.482,.329,.743)
    yield 'right',(.66,.522,.806,.741)


def cut(im,box):
    h,w=im.shape
    l,t,r,b=box
    return im[round(t*h):round(b*h),round(l*w):round(r*w)]


def energy(x):
    q=gaussian_filter(x,.72)
    lo=gaussian_filter(x,1.86)
    grad=np.hypot(sobel(q,0)*.125,sobel(q,1)*.125)
    band=np.abs(x-q)
    # Clip only high contrasts to prevent a single specular streak from
    # overwhelming a region. Report detail separately from edge overshoot.
    return np.minimum(band,32).mean(),np.minimum(grad,38).mean(),np.minimum(np.abs(q-lo),50).mean()


def analyse(name,ref,test,truth):
    if ref.shape!=test.shape or (truth is not None and truth.shape!=ref.shape):
        raise ValueError('Native output sizes differ for '+name)
    for region,box in regions(name):
        a,b=cut(ref,box),cut(test,box)
        old,old_grad,old_mid=energy(a)
        new,new_grad,new_mid=energy(b)
        assert old>.01 and old_grad>.01 and old_mid>.01
        row=dict(view=name,area=region,fine=new/old,edge=new_grad/old_grad,mid=new_mid/old_mid,
                 before=old,after=new,luma=b.mean()-a.mean(),
                 near_white=(b>=250.).mean()-(a>=250.).mean(),
                 near_black=(b<4.).mean()-(a<4.).mean())
        if truth is not None:
            target=cut(truth,box)
            # Geometry and exposure are identical. Exclude pixels with a large difference in
            # the local average such as sparks and the moving cloud layer.
            low=gaussian_filter(target,1.8)
            gradient=np.hypot(sobel(low,0),sobel(low,1))*.125
            keep=(np.abs(gaussian_filter(a,1.8)-low)<14.) & (gradient>3.)
            # Featureless sky and cloud regions may have few useful edges.
            if keep.sum()<max(20,a.size*.0008):
                keep=(np.abs(gaussian_filter(a,1.8)-low)<12.) & (gradient>1.)
            assert keep.sum()>10,(name,region,'no stable edge pixels')
            low=minimum_filter(target,5)
            high=maximum_filter(target,5)
            def quality(x):
                mae=np.abs(target-x)[keep].mean()
                ring=(np.maximum(0.,x-high-3.)+np.maximum(0.,low-x-3.))[keep].mean()
                return mae,ring
            before,old_ring=quality(a)
            after,new_ring=quality(b)
            row.update(before_error=before,after_error=after,error_ratio=after/max(.001,before),
                       halo_change=new_ring-old_ring,edge_px=keep.sum())
        yield row


def viewset(directory):
    files={}
    for path in directory.glob('*.png'):
        if re.search(r'_b\d{3}$', path.stem): continue
        stem=re.sub(r'^(View|Rolling|Traffic|Route)\d_',r'\1_',path.stem)
        if not stem.startswith(('View_','Rolling_','Traffic_','Route_')): continue
        if stem in files: raise ValueError('Multiple graphic levels in one folder')
        files[stem]=path
    return files


def compare(ref,trial,truth,report):
    before,after=viewset(ref),viewset(trial)
    target=viewset(truth) if truth else {}
    if not after or not set(after)<=set(before) or (truth and not set(after)<=set(target)):
        raise ValueError((ref,trial,'no matching reference for all views'))
    rows=[]
    for key in sorted(after):
        rows.extend(analyse(key,frame(before[key]),frame(after[key]),frame(target[key]) if truth else None))
    if report:
        with report.open('w',newline='',encoding='utf-8') as f:
            dest=csv.DictWriter(f,list(rows[0]))
            dest.writeheader()
            dest.writerows(rows)
    for moving in (False,True):
        for area in ('distance','vehicle','road'):
            part=[x for x in rows if (not x['view'].startswith('View_'))==moving and
                  (x['area']==area or (area=='road' and x['area'] in ('left','right')))]
            if not part: continue
            def mid(key): return median(float(x[key]) for x in part)
            def ratio(key): return (mid(key)-1)*100.
            label='moving' if moving else 'static'
            text=(f"{label:>6} {area:<8} n={len(part):2} fine {ratio('fine'):+5.1f}% "
                  f"gradient {ratio('edge'):+4.1f}% mid {ratio('mid'):+4.1f}% light {mid('luma'):+.2f}")
            if truth: text+=f" error {ratio('error_ratio'):+.2f}% overshoot {mid('halo_change'):+.3f}"
            print(text)


def burst(folder,main):
    other=sorted(folder.glob(main.stem+'_b[0-9][0-9][0-9].png'),reverse=True)
    for index,path in enumerate(other):
        if not path.stem.endswith(f'_b{len(other)-index:03}'):
            raise ValueError('Missing frame in '+str(folder/main.name))
    return other+[main]


def replay(folder,files):
    """Verify shot times and camera positions when using bench_graphics."""
    if not folder.name.endswith('Views'):
        raise ValueError('Use the capture directory produced by Tools/bench_graphics.py')
    log=folder.with_name(folder.name[:-5]+'.log').read_text(encoding='utf-8',errors='replace')
    if not re.search(r' -benchmark\b',log) or not re.search(r' -fps=60\b',log):
        raise ValueError('Capture consecutive frames at a fixed 60 Hz for '+str(folder))
    if re.search(r'Fatal error|RivWay .* FAIL|Ensure condition failed|LogOutputDevice: Error:',log):
        raise ValueError('Invalid capture '+str(folder))
    hold=int(re.search(r'RivWayGalleryHold=(\d+)',log)[1])
    poses=dict(re.findall(r'RivWay detail frame (\w+) (error=\S+ heading=\S+)',log))
    driving=dict(re.findall(r'RivWay traverse (\w+) (x=\S+ y=\S+ model=\d+)',log))
    stamps=dict((n,int(f)) for n,f in re.findall(r'RivWay burst (\w+) frame=(\d+)',log))
    result={}
    for scene,file in files.items():
        ticks=[stamps[path.stem] for path in burst(folder,file)]
        if len(ticks)<2 or any(a+1!=b for a,b in zip(ticks,ticks[1:])):
            raise ValueError('Incomplete sequence '+file.stem)
        result[scene]=(hold,poses[file.stem],driving.get(file.stem),len(ticks))
    return result


def lighting(baseline,candidate):
    """Find large lighting changes outside the sharpness sampling boxes.

    Use a local luminance mean so antialiasing of individual leaves and
    subpixel paint does not hide a missing shadow or a brightened cliff.
    Include the entire frame, then compare consecutive changes to the
    reference to catch a cascade disappearing for only one frame.
    """
    ref,tst=map(viewset,(baseline,candidate))
    if not ref or ref.keys()!=tst.keys() or replay(baseline,ref)!=replay(candidate,tst):
        raise ValueError('Lighting comparison requires the same replay and camera set')
    for key in sorted(ref):
        history=[]
        previous=None
        for a,b in zip(burst(baseline,ref[key]),burst(candidate,tst[key])):
            x,y=frame(a),frame(b)
            if x.shape!=y.shape: raise ValueError('Output resolution differs for '+key)
            side=2*round(x.shape[0]/270)+1
            residual=uniform_filter(y-x,size=side)
            # Report each direction separately. Bright and dark regions
            # cancel if only the signed average of the frame is measured.
            lighter=100.*np.mean(residual>25.)
            darker=100.*np.mean(residual< -25.)
            change=0. if previous is None else np.mean(np.abs(residual-previous))
            history.append((lighter,darker,change))
            previous=residual
        bright,dark,step=np.max(history,axis=0)
        print(f'{key} lighting {len(history)} frames, max area brighter {bright:.3f}% '
              f'darker {dark:.3f}% peak temporal error {step:.3f}/255')


def motion(baseline,candidate,truth):
    """Measure static flicker and edge trails using real consecutive frames.

    Match by simulation step at a fixed timebase. Include only pixels that
    are flat/stable in the supersampled reference when measuring shimmer.
    On a moving reveal, look for residual contrast in the direction of the
    previous pixel. This is a diagnostic proxy, not an absolute ghost count.
    """
    ref,tst,target=map(viewset,(baseline,candidate,truth))
    rb,rc,rt=map(replay,(baseline,candidate,truth),(ref,tst,target))
    for key in sorted(tst):
        if rb[key]!=rc[key] or rb[key]!=rt[key]:
            raise ValueError('Camera, duration or traffic differs for '+key)
        files=[burst(root,items[key]) for root,items in
               ((baseline,ref),(candidate,tst),(truth,target))]
        count=len(files[0])
        if count<2 or not all(len(a)==count for a in files):
            raise ValueError((key,'capture the same --option RivWayBurst=N (N>=2) in all runs'))
        for k in range(count):
            stems=[p[k].stem for p in files]
            if len(set(stems))!=1:
                raise ValueError(('Mismatched presets or frames',stems))
        prev=None
        total=np.zeros((3,2))
        samples=np.zeros(3)
        for paths in zip(*files):
            cur=[cut(frame(p),(.14,.18,.86,.64)) for p in paths]
            if len({x.shape for x in cur})!=1:
                raise ValueError('Output dimensions changed in a burst')
            if prev is not None:
                change=np.abs(cur[2]-prev[2])
                # Reveal after a moving high-contrast edge, away from the
                # immediate footprint of its new position.
                flat=maximum_filter(cur[2],3)-minimum_filter(cur[2],3)<9.
                reveal=(change>24.) & flat
                steady=(change<.75) & (cur[2]>8.) & (cur[2]<239.)
                turn=change>8.
                for i in range(2):
                    step=cur[i]-prev[i]
                    residual=np.maximum(0.,(cur[i]-cur[2])*np.sign(prev[2]-cur[2]))
                    total[0,i]+=np.abs(step[steady]).sum(dtype=np.float64)
                    total[1,i]+=residual[reveal].sum(dtype=np.float64)
                    total[2,i]+=np.abs((step-cur[2]+prev[2])[turn]).sum(dtype=np.float64)
                samples+=(steady.sum(),reveal.sum(),turn.sum())
            prev=cur
        report=[]
        for i,label in enumerate(('static delta','trail proxy','motion delta error')):
            if samples[i]>200:
                a,b=total[i]/samples[i]
                report.append(f'{label} {a:.2f} -> {b:.2f} (n={int(samples[i])})')
        print(key,count,'frames,',', '.join(report))


if __name__=='__main__':
    parser=ArgumentParser(description=__doc__)
    parser.add_argument('baseline',type=Path)
    parser.add_argument('candidate',type=Path)
    parser.add_argument('--reference',type=Path,help='Same-size full-detail spatial supersample')
    parser.add_argument('--csv',type=Path)
    parser.add_argument('--motion',action='store_true',help='Measure native frame sequences against --reference')
    parser.add_argument('--lighting',action='store_true',help='Compare full-frame lighting in matched 60 Hz sequences')
    a=parser.parse_args()
    compare(a.baseline,a.candidate,a.reference,a.csv)
    if a.lighting:
        lighting(a.baseline,a.candidate)
    if a.motion:
        if not a.reference: parser.error('--motion requires --reference')
        motion(a.baseline,a.candidate,a.reference)
