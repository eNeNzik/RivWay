"""Periodic road repairs at centimetre scale, in the road's local frame.

Red stores the opening of a fissure, green the tar sealed along it and
blue the tone of the resurfacing patch. The normal field uses the same
height profile as the visible chips. No photography or font is used.
"""
from pathlib import Path
from random import Random
from math import sin,cos,pi
import numpy as np
from PIL import Image,ImageDraw,ImageFilter

OUT=Path(__file__).resolve().parents[2]/'Saved/Scenery/Textures'
W,H=2048,4096
UNIT=128 # texels per metre, 16 by 32 m
rng=Random(715692)
noise=np.random.default_rng(853)

def field(a,b):
    base=Image.fromarray(np.pad(noise.standard_normal((b,a),dtype=np.float32),2,mode='wrap'))
    return np.asarray(base.resize((W,H),Image.Resampling.BICUBIC,box=(2,2,a+2,b+2)))

def output(key,*components):
    target=OUT/('T_RoadWear_'+key+'.png')
    data=np.rint(255*np.clip(np.stack(components,axis=-1),0.,1.)).astype(np.uint8)
    assert np.isfinite(data).all() and np.min(data.std(axis=(0,1))[:2])>1
    Image.fromarray(data).save(target,compress_level=3)
    print(target.name,W,H,'rms',data.std(axis=(0,1)).round(2))

def periodic(layer,points,tone,width=0):
    x,y=points[0]
    x0,y0=int(x//W),int(y//H)
    for h in range(y0-1,y0+2):
        for w in range(x0-1,x0+2):
            pts=[(a-w*W,b-h*H) for a,b in points]
            if width: layer.line(pts,tone,width,joint='curve')
            else: layer.polygon(pts,tone)

def distress():
    cuts=Image.new('L',(W,H))
    tar=Image.new('L',(W,H))
    slab=Image.new('L',(W,H),128)
    fracture,seal,repair=[ImageDraw.Draw(k) for k in (cuts,tar,slab)]
    # Fracture fronts are mostly longitudinal. Newer repairs contain a
    # raised band of tar with an irregular bead at each end.
    def split(x,y,heading,reach,depth,kind=0):
        angle=heading
        path=[(x,y)]
        count=max(3,round(reach/9.7))
        for i in range(count):
            angle=.91*angle+.09*heading+rng.uniform(-.38,.38)
            stride=rng.uniform(.48,1.36)*reach/count
            x+=cos(angle)*stride
            y+=sin(angle)*stride
            path.append((x,y))
            if depth and rng.random()<.116:
                turn=rng.choice((-1.,1.))*rng.uniform(.375,1.192)
                split(x,y,angle+turn,rng.uniform(.065,.27)*reach,depth-1)
        if kind:
            periodic(seal,path,rng.randint(165,255),rng.randint(4,9))
            if rng.random()>.312: return
        periodic(fracture,path,rng.randint(90,194) if kind else rng.randint(109,251),
                 rng.randint(2,4) if depth>=2 else 1+depth)
    for i in range(43):
        split(rng.randrange(W),rng.randrange(H),rng.choice((0.,pi*.5,pi*.5,pi))+
              rng.uniform(-.44,.44),rng.uniform(94,731),2,int(i%4==1))
    for i in range(47):
        x,y=rng.randrange(W),rng.randrange(H)
        angle=rng.random()*pi
        for j in range(rng.randint(3,13)):
            split(x+rng.uniform(-61,61),y+rng.uniform(-48,48),angle+j*1.409,rng.uniform(25,157),1)
    for i in range(15):
        x,y=rng.randrange(W),rng.randrange(H)
        w,h=rng.uniform(53,249),rng.uniform(97,395)
        lip=rng.uniform(5,38)
        points=[(x,y),(x+w*.71,y),(x+w,y+lip*.17),(x+w,y+h),
                (x+lip,y+h),(x+lip,y+h*.68),(x,y+h*.68)]
        periodic(repair,points,rng.choice((45,87,93,176,198,210)))
        border=points+points[:1]
        periodic(seal,border,rng.randint(76,235),rng.randint(2,4))
        periodic(fracture,border,rng.randint(89,124),1)
    def blurred(im,sigma):
        return np.asarray(im.filter(ImageFilter.GaussianBlur(sigma)),np.float32)/255.
    def warp(im,sigma):
        raw=blurred(im,sigma)
        return raw[dy,dx]
    # The distance to each crack fluctuates at the size of individual
    # stones. Sealant retains its rounded shoulders even at that scale.
    def coordinate(length,base):
        return (base+np.rint(.43*field(1348,2459)+.88*field(249,426)).astype(np.int32))%length
    dx=coordinate(W,np.arange(W,dtype=np.int32)[None,:])
    dy=coordinate(H,np.arange(H,dtype=np.int32)[:,None])
    line=warp(cuts,.57)
    joint=warp(tar,.73)
    patch=warp(slab,1.025)
    speck=field(1162,2212)
    line*=np.clip(.959+.288*speck,.43,1.24)
    joint*=np.clip(.938+.109*speck,.71,1.102)
    patch+=.019*field(63,118)+.008*speck
    profile=-line*.573+joint*.234+np.abs(patch-.5)*(.153+.026*speck)
    # Blend in a wider trough under open fractures.
    profile-=.179*warp(cuts,2.16)
    output('ORM',line,joint,patch)
    gx=np.roll(profile,1,axis=1)-np.roll(profile,-1,axis=1)
    gy=np.roll(profile,1,axis=0)-np.roll(profile,-1,axis=0)
    z=1./np.sqrt(1+gx*gx+gy*gy)
    output('N',gx*z*.5+.5,gy*z*.5+.5,z*.5+.5)
    print('RIVWAY ROAD WEAR PASS')

if __name__=='__main__':
    OUT.mkdir(exist_ok=True,parents=True)
    distress()
