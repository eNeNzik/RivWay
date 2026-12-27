"""Measure motion with five fixed-camera samples from -RivWayGallery=Wind.
Pass folders for the default wind and the -RivWayNoWind control in that order.
The control includes anti-aliasing, clouds and text so a visual difference by
itself isn't enough to pass. This script reads PNGs and never changes them.
"""
from pathlib import Path
import argparse
from PIL import Image
import numpy as np

def read_span(folder, name):
    frames=[]
    for index in range(5):
        with Image.open(folder/f'Wind_{name}_{index}.png') as frame:
            frames.append(np.asarray(frame.convert('L')))
    sequence=np.stack(frames)
    assert min(sequence.shape[1:])>=360, 'Use at least 640x360'
    assert float(np.std(sequence))>6., f'Blank shot at {name}'
    return np.max(sequence,axis=0)-np.min(sequence,axis=0)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('motion',type=Path)
    p.add_argument('still',type=Path)
    args=p.parse_args()
    problems=[]
    for name in ('Shrub','Straw','Trees','Sock','Turbine'):
        motion=read_span(args.motion,name)
        control=read_span(args.still,name)
        assert motion.shape==control.shape
        # Temporal AA may leave a little noise on high-contrast edges.
        # Compare the area with significant movement to the control.
        moving=float(np.mean(motion>18))
        still=float(np.mean(control>18))
        print(f'{name:>9}  moving {moving:7.3%}   control {still:7.3%}')
        if moving<still*1.20+.0006:
            problems.append(name)
    if problems:
        raise SystemExit('Check wind motion in: '+', '.join(problems))
    print('Wind PASS: 25 moving frames and 25 control frames')

if __name__=='__main__':
    main()
