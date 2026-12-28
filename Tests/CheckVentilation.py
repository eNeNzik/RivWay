"""Compare fixed close-ups from -RivWayGallery=Tunnels against -RivWayStillFans."""
from pathlib import Path
import argparse
from PIL import Image
import numpy as np


def sweep(folder):
    samples=[]
    for i in range(13,17):
        with Image.open(folder/f'BoreDetail{i:02d}.png') as frame:
            samples.append(np.asarray(frame.convert('L')))
    sequence=np.stack(samples)
    _,h,w=sequence.shape
    assert h>=360 and np.std(sequence)>6.
    # The camera is stationary. The rotating blades are between the fixed
    # central bearing and the outer lip. Compare against an identical view
    # with time advancing normally but the electric motors disconnected.
    y,x=np.ogrid[:h,:w]
    r=np.hypot(x-.5*w,y-.5*h)/h
    motion=np.ptp(sequence,axis=0)>16
    return float(np.mean(motion[(r>.167)&(r<.431)])),float(np.mean(motion[r>.766]))


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('active',type=Path)
    p.add_argument('still',type=Path)
    args=p.parse_args()
    moving,rim=sweep(args.active)
    stopped,control=sweep(args.still)
    print(f'Duct movement {moving:.3%}, stopped {stopped:.3%}, casing {rim:.3%} / {control:.3%}')
    assert moving>.048+2*stopped and rim<control+.021
    print('Ventilation PASS')
