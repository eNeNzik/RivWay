"""Author seamless vehicle micro-surface tiles. Run with Blender -b -P.

The interior repeats over an 18–33 cm patch. The outer finish is in car
space, with a 24 cm period. All values are linear, including packed masks.
"""
from pathlib import Path
import sys
import numpy as np
import bpy
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scenery'))
from kit import OUT, init

SIZE=1024
folder=OUT/'Textures'
rng=np.random.default_rng(4105)
y,x=np.indices((SIZE,SIZE),dtype=np.float32)/SIZE


def write(name,channels):
    values=np.stack(channels,axis=-1)
    assert values.shape==(SIZE,SIZE,3) and np.isfinite(values).all()
    pixels=np.ones((SIZE,SIZE,4),np.float32)
    pixels[:,:,:3]=np.clip(values,0.,1.)
    im=bpy.data.images.new(name,SIZE,SIZE,alpha=False,float_buffer=False)
    im.colorspace_settings.name='Non-Color'
    im.pixels.foreach_set(pixels.ravel())
    im.file_format='PNG'
    im.filepath_raw=str(folder/('T_'+name+'.png'))
    im.save()
    bpy.data.images.remove(im)
    saved=bpy.data.images.load(str(folder/('T_'+name+'.png')),check_existing=False)
    saved.colorspace_settings.name='Non-Color'
    test=np.empty_like(pixels)
    saved.pixels.foreach_get(test.ravel())
    assert np.max(abs(test[:,:,:3]-pixels[:,:,:3]))<.005
    print('RIV TILE',name, np.round(test[:,:,:3].std((0,1)),4))
    bpy.data.images.remove(saved)


def field(freq):
    # Gaussian band limit with an exactly periodic boundary.
    f=np.fft.fftfreq(SIZE)*SIZE
    noise=np.fft.fft2(rng.standard_normal(x.shape))
    low=np.exp(-.5*(f[:,None]**2+f**2)/freq**2)
    out=np.fft.ifft2(noise*low).real
    return ((out-out.mean())/out.std()).astype(np.float32)


def normal(name,h,strength):
    dx=(np.roll(h,1,1)-np.roll(h,-1,1))*strength
    # Encode DirectX normals for Unreal. Blender's first row is the bottom.
    dy=(np.roll(h,-1,0)-np.roll(h,1,0))*strength
    nz=.5/np.sqrt(dx*dx+dy*dy+1.)
    write(name,[.5+dx*nz,.5+dy*nz,.5+nz])


def hide():
    # Jittered creases in a stretched hide, closed periodically on both axes.
    u=63*x+.18*field(6)
    v=81*y+.21*field(7)
    seeds=rng.uniform(.07,.93,(81,63,2))
    a=b=np.full_like(x,8.)
    for i in (-1,0,1):
        for j in (-1,0,1):
            p=np.floor(u).astype(int)+i
            q=np.floor(v).astype(int)+j
            du,dv=seeds[q%81,p%63].transpose(2,0,1)
            dist=(p+du-u)**2+(q+dv-v)**2
            b=np.minimum(b,np.maximum(a,dist))
            a=np.minimum(a,dist)
    depth=np.sqrt(b)-np.sqrt(a)
    return np.clip(.62-.42*np.exp(-depth*15.)-.11*a+.054*field(66)+.056*field(256),0,1)


def main():
    init()
    folder.mkdir(exist_ok=True)
    grain=hide()
    u=48*x
    v=60*y
    hole=(np.mod(u+.5*np.floor(v),1)-.5)**2+(.8*(np.mod(v,1)-.5))**2
    yarn=np.cos(2*np.pi*128*(x+y))*.08+np.sin(2*np.pi*128*(x-y))*.082
    seat=np.clip(.62+yarn+.043*field(233)-.56*np.exp(-hole*47.)+.096*np.exp(-hole*9.),0.,1.)
    # Discrete aluminium flakes and a subtle slower orange peel layer.
    flake=np.clip(.32+.11*field(245)+.044*field(42),.02,1.)
    flake+=.49*(rng.random(x.shape)>.968)
    write('Trim_ORM',[grain,seat,flake])
    normal('Hide_N',grain,.56)
    normal('Lacquer_N',.28*field(24)+.047*field(95)+.11*flake,.21)
    print('RIV TILES PASS')


if __name__=='__main__':
    main()
