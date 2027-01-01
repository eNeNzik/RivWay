"""Regression tests on *rendered* RouteSigns races and one occlusion sequence.

Keep the same graphics preset, camera replay, hold and output resolution.
Each --option RivWayBurst=N series should be captured with -benchmark -fps=60.
Use --option RivWayMarkerAudit in all native comparisons.
"""
from argparse import ArgumentParser
from collections import defaultdict
from dataclasses import dataclass
from pathlib import Path
import re
from statistics import mean

import numpy as np
from PIL import Image
from scipy.ndimage import map_coordinates, gaussian_filter, shift


@dataclass(frozen=True)
class Card:
    frame: int
    style: int
    width: int
    height: int
    x: float
    y: float
    w: float
    h: float
    depth: float
    span: float=0.
    ux: float=0.
    vy: float=0.
    uw: float=0.
    vw: float=0.


class Capture:
    def __init__(self,path):
        self.folder=path.with_name(path.stem+'Views')
        log=path.read_text(encoding='utf-8',errors='replace')
        assert 'RivWay gallery RouteSigns PASS' in log, path
        assert not re.search(r'Fatal error|Ensure condition failed|LogOutputDevice: Error:|'
                             r'Failed to compile Material|Shader compilation failures|RivWay .* FAIL',log),path
        self.replays={}
        self.speeds={}
        for name,step,race,passed,gates,speed,phase,crashes in re.findall(
                r'RivWay sign run (\w+) step=(\d+) race=(-?\d+) passed=(\d+) gates=(\d+) kmh=([\d.]+) phase=(\d+) crashes=(\d+)',log):
            assert name not in self.replays and int(crashes)==0,(name,crashes,path)
            self.replays[name]=(int(step),int(race),int(passed),int(gates),float(speed),int(phase))
        self.cards=defaultdict(list)
        for row in re.findall(
                r'RivWay marker frame=(\d+) style=(\d+) native=(\d+)x(\d+) x=(-?[\d.]+) y=(-?[\d.]+) w=([\d.]+) h=([\d.]+) dist=([\d.]+)(?: span=([\d.]+))?'
                r'(?: axes=([-\d.]+),([-\d.]+),([-\d.]+),([-\d.]+))?',log):
            item=Card(*map(int,row[:4]),*map(float,[v or 0 for v in row[4:]]))
            assert item.w>0 and item.h>0 and item.depth>0,item
            if item.style in (0,3,4):
                assert .01<item.span<=1.,item
            self.cards[item.frame].append(item)
        self.shots={}
        for name,tick,speed in re.findall(r'RivWay burst (\w+) frame=(\d+) kmh=(-?\d+(?:\.\d+)?)(?=\s|$)',log):
            assert name not in self.shots, name
            self.shots[name]=int(tick)
            self.speeds[name]=float(speed)
        assert self.replays and self.shots,path
        assert self.replays.keys()<=self.shots.keys(),path

    def pixels(self,name):
        with Image.open(self.folder/(name+'.png')) as im:
            rgb=np.asarray(im.convert('RGB'))
        return rgb

    def card(self,name,style=0):
        items=[s for s in self.cards[self.shots[name]] if s.style==style]
        assert len(items)==1,(name,style,self.shots[name],items)
        return items[0]


def style(name):
    if name.startswith('StartBoard'): return 1
    if name.startswith(('RepairTag','HomeTag')): return 4
    return 0


def sample(rgb,name,card):
    """Read the interior of the panel at original pixel size. No resizing."""
    h,w=rgb.shape[:2]
    assert (w,h)==(card.width,card.height), (name,w,h,card)
    # Stay off the feather, white pillar and neighbouring interiors.
    fraction=.11 if name.startswith('Last') else .346
    if card.style==1: fraction=.456
    if card.style==4: fraction=.311
    if 0.<card.span<1.:
        fraction=min(.48,.472*card.span)
    x,y=round(card.x),round(card.y)
    u,v=round(card.w*fraction),round(card.h*.37)
    assert u>5 and v>3 and u<=x<w-u and v<=y<h-v,(name,card)
    roi=rgb[y-v:y+v,x-u:x+u]
    return roi.min(axis=2).astype(np.float32)


def displacement(ref,frame,scale):
    """Estimate the *common* subpixel shift of all the letter edges.

    A lamp post crosses the lettering in FastBend. A global centre of mass
    moves as strokes are hidden even though the visible type is stationary.
    Fit a translation to spatial and temporal derivatives (Lucas-Kanade).
    Keep the unmodified frames for correlation, including all occlusions.
    """
    a,b=(gaussian_filter(x,.9) for x in (ref,frame))
    v,u=np.gradient(.5*(a+b))
    jac=np.column_stack((u.ravel(),v.ravel()))
    delta,_,rank,_=np.linalg.lstsq(jac,(a-b).ravel(),rcond=None)
    assert rank==2
    return np.linalg.norm(delta*scale)


def registered(rgb,card):
    """Follow the *projected* type, without aligning the image by its contents.

    Map a fixed glyph grid to each native frame by the actual homogeneous
    tangents logged by the renderer. This preserves expected scale, pitch
    and roll. A text wobble remains measurable against the world anchor.
    """
    u,v=np.meshgrid(np.linspace(-.47*card.span,.47*card.span,256),
                    np.linspace(-.36,.36,40))
    w=1.+card.uw*u+card.vw*v
    x=card.x+(card.w*u+card.vy*v)/w-.5
    y=card.y+(card.ux*u+card.h*v)/w-.5
    x0,y0=int(x.min())-1,int(y.min())-1
    assert x0>0 and y0>0 and x.max()<card.width-2 and y.max()<card.height-2
    src=rgb[y0:int(y.max())+3,x0:int(x.max())+3].min(axis=2).astype(np.float32)
    intensity=map_coordinates(src,[y-y0,x-x0],order=1)
    # Even against a bright sky the dark backing keeps white glyph
    # interiors distinct. Preserve fractional coverage at their edges.
    ink=np.clip((intensity-145.)/99.,0.,1.)
    return ink


def motion_test(sequences):
    for word,frames in sequences.items():
        if len(frames)<2:
            continue
        assert np.all(np.diff([v[0].frame for v in frames])==1),(word,'missing ticks')
        ref=np.median([x[1] for x in frames],axis=0)
        deltas=[]
        correlations=[]
        for card,image in frames:
            scale=[card.w*.94*card.span/(ref.shape[1]-1),card.h*.72/(ref.shape[0]-1)]
            deltas.append(displacement(ref,image,scale))
            correlations.append(np.corrcoef(ref.ravel(),image.ravel())[0,1])
        # Prove that the estimator responds to a single-pixel jump on
        # both axes, including when the word is short or low contrast.
        for axis in range(2):
            offset=np.eye(2)[axis]/scale
            shifted=shift(ref,offset[::-1],order=1,mode='nearest')
            measured=displacement(ref,shifted,scale)
            assert .7<measured<1.5,(word,axis,measured)
        print(f'{word} {len(frames)} frames | worst common glyph shift {max(deltas):.3f} px, '
              f'minimum registered correlation {min(correlations):.4f}')
        assert max(deltas)<.3 and min(correlations)>.945,(word,max(deltas),min(correlations))


def proof(capture,other=None,legacy=None):
    if other:
        assert capture.replays==other.replays and capture.speeds==other.speeds
    for name,test in capture.replays.items():
        _,_,passed,gates,speed,phase=test
        if legacy and not name.startswith('Depth'):
            assert test==legacy.replays[name],name
        if name=='LinePassed':
            assert gates==passed and phase!=2 and not [c for c in capture.cards[capture.shots[name]] if c.style==0]
        else:
            assert phase==2 and passed<gates,(name,test)
            if name.startswith('Last'): assert passed+1==gates
            if name.endswith('Rush') or name in ('GateFar','GateClose','FastBend'):
                assert speed>(300 if name=='LastRush' else 240),(name,speed)
    stats=defaultdict(list)
    depth={}
    sequences=defaultdict(list)
    for shot in capture.shots:
        name=shot.partition('_b')[0]
        if name=='LinePassed':
            continue
        card=capture.card(shot,style(name))
        rgb=capture.pixels(shot)
        t=sample(rgb,name,card)
        ink=t>=215
        if name.startswith('Depth'):
            depth[name]=ink.sum()/ink.size
            continue
        if card.style in (0,4):
            assert .04<card.span<=1.,(shot,card)
        if card.style==0:
            sequences[name].append((card,registered(rgb,card)))
            if shot=='FastBend':
                # Two chevrons approach this word from underneath on the bend.
                # Detect orange arrows that would cut into the caption.
                x,y=round(card.x),round(card.y)
                dx,dy=round(.5*card.span*card.w),round(.39*card.h)
                r,g,b=np.moveaxis(rgb[y-dy:y+dy,x-dx:x+dx].astype(int),-1,0)
                assert np.count_nonzero((r>219)&(r-b>92)&(g-b>26))<4,shot
        if name in ('HomeTag','RepairTag'):
            assert capture.card(shot,2).depth==card.depth
        assert ink.sum()>20,(shot,ink.sum(),card)
        bg=np.percentile(t,18)
        fg=np.percentile(t,98)
        area=ink.mean()
        assert fg>235 and fg-bg>80,(name,bg,fg)
        if card.style==0:
            assert .12<area<.60,(name,area)
        stats[name].append((area,bg,fg))
        if other:
            other_card=other.card(shot,style(name))
            assert other.shots[shot]==capture.shots[shot] and other_card==card,(shot,other_card,card)
            alt=other.pixels(shot)
            q=sample(alt,name,other_card)
            diff=(q>=215)^ink
            same=1.-diff.sum()/((q>=215)|ink).sum()
            stats['mask'].append(same)
            if name in ('LastRush','GateRush','FastBend','GateClose','GateFar'):
                # Fixed 2D speed and unit labels, rendered by Canvas.
                x,y=rgb.shape[1]/1920.,rgb.shape[0]/1080.
                def hud(img):
                    return img[round(958*y):round(1027*y),round(1583*x):round(1672*x)].min(axis=2)>=210
                a,b=hud(rgb),hud(alt)
                stats['HUD'].append(1.-(a^b).sum()/max(1,(a|b).sum()))
        if legacy and card.style==0:
            old=sample(legacy.pixels(shot),name,card)
            def edge(x):
                dy,dx=np.gradient(x)
                return float(np.percentile(np.hypot(dx,dy),90))
            stats['edge'].append((edge(old),edge(t)))
    # An opaque bumper, the edge of the same car and a view beyond it.
    # Compare actual pixels. Mesh origins and ray hits cannot prove clipping.
    if depth:
        hidden,edge,visible=(depth['Depth'+k] for k in ('Hide','Edge','Open'))
        assert hidden<.025 and visible>.15 and .15*visible<edge<.87*visible,depth
    if other:
        assert min(stats['mask'])>.935 and mean(stats['mask'])>.978,stats['mask']
        if 'HUD' in stats:
            assert min(stats['HUD'])>.958,stats['HUD']
    motion_test(sequences)
    return stats,depth


def plate(capture,name):
    """Sample the two lateral feathers against the relatively even bright sky."""
    card=capture.card(name)
    assert .05<card.span<.99,card
    rgb=capture.pixels(name)
    mono=rgb.mean(axis=2)
    y=round(card.y)
    extent=round(.08*card.h)
    for side in (-1,1):
        x=card.x+side*.5*card.w*card.span
        indexes=np.rint(x+side*card.h*np.linspace(.0,.75,16)).astype(int)
        samples=np.median(mono[y-extent:y+extent+1,indexes],axis=0)
        sky=mean(samples[-3:])
        opacity=1.-samples/max(1.,sky)
        print(name,side,'max %.3f'%opacity.max(),np.round(opacity[::2],2))
        assert sky>115. and .25<=max(opacity)<=.54,(name,card,sky,samples)
        assert min(opacity[4:7])>.06 and max(opacity[7:10])<.34,(name,opacity)
        assert np.max(np.diff(opacity))<.062 and np.max(-np.diff(opacity))<.135,(name,opacity)


def report(stats,depth):
    for k,a in stats.items():
        if k in ('mask','HUD'):
            print(k,'IoU min/mean',round(min(a),4),round(mean(a),4))
        elif k=='edge':
            print('legacy / current 90th gradient',np.median(a,axis=0))
        else:
            print(k,len(a),'coverage, dark, bright',np.round(np.mean(a,axis=0),3))
    if depth:
        print('coverage',{k:round(float(x),4) for k,x in depth.items()})


if __name__=='__main__':
    p=ArgumentParser(description=__doc__)
    p.add_argument('log',type=Path)
    p.add_argument('--compare',type=Path)
    p.add_argument('--legacy',type=Path)
    args=p.parse_args()
    cap=Capture(args.log)
    report(*proof(cap,Capture(args.compare) if args.compare else None,
                  Capture(args.legacy) if args.legacy else None))
    if 'LastRush' in cap.shots:
        plate(cap,'LastRush')
    print('Race marker checks PASS')
