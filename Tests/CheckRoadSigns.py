"""Check the small, physical roadside signs in a 233 km/h Traverse capture.

Use daylight, --frames 244, --reel Traverse@33x2+Traverse@41x1. These tests
inspect the sign faces on the map, independent of the projected HUD labels.
"""
from argparse import ArgumentParser
from pathlib import Path
import re

from PIL import Image
import numpy as np


def check(log):
    trace = log.read_text(encoding='utf-8', errors='replace')
    assert '-RivWayGalleryHold=244' in trace and 'RivWay gallery Traverse PASS' in trace
    frames = log.with_name(log.stem+'Views')
    labels = dict(re.findall(r'RivWay traverse (Route\d+_(\d+)) ', trace))
    shots = {key: label for label, key in labels.items()}
    assert {'25','33'} <= shots.keys(), shots

    def area(key, left, top, right, bottom):
        with Image.open(frames/(shots[key]+'.png')) as image:
            assert image.size in [(1920,1080), (2560,1440)]
            box = tuple(round(x*image.width/1920) for x in (left,top,right,bottom))
            return np.asarray(image.crop(box).convert('L'), dtype=float)

    # Eight has three dark horizontal strokes. Zero has two and an
    # open counter. Relative contrast tolerates slight exposure changes.
    plate = area('25',1072,324,1088,336)
    h, w = plate.shape

    def tone(x1,y1,x2,y2):
        return plate[round(y1*h/12):round(y2*h/12),round(x1*w/16):round(x2*w/16)].mean()

    white = tone(11,4,13,8)
    strokes = [tone(3,1,6,3), tone(3,5,6,7), tone(3,9,6,11),
               tone(10,1,13,3), tone(10,9,13,11)]
    assert white > 110 and max(strokes) < white*.77, (white, strokes)
    # POLICE has a white C in the penultimate position, below the star.
    star = area('33',1105,358,1113,365)
    letter = area('33',1116,373,1119,381)
    assert (star>70).sum() >= 3 and star.max() > 90, star
    assert (letter>56).sum() >= 2 and letter.max() > 80, letter
    print(f'Road signs PASS | digit contrast {white-max(strokes):.1f}, '
          f'police badge peak {star.max():.0f}, C peak {letter.max():.0f}')


if __name__ == '__main__':
    p = ArgumentParser(description=__doc__)
    p.add_argument('log', type=Path)
    check(p.parse_args().log)
