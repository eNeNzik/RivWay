"""Periodic fastener metal, cast concrete, timber and paint finishes.

Tiles share one draw section on the highway and on structures. Each 1920 px
interior has 64 px of wrapped border. The material takes its derivatives from
the unwrapped coordinates. Build with python -I Tools/scenery/craft_maps.py.
"""
from pathlib import Path
import sys
import numpy as np
from PIL import Image
sys.path.insert(0,str(Path(__file__).resolve().parent))
from textures import Field,OUT

SIZE=1920
EDGE=64
N=SIZE+2*EDGE

def mask(a):
    return np.clip(a,0.,1.)

def zinc(f):
    # Zinc spangles, roll marks, light abrasion and a little dark oxidation.
    a,seams=f.grains(124,.17)
    field=f.noise(4,7)*.48+f.noise(19,14)*.25+f.noise(39,81)*.17
    grind=f.noise(18,1472)*.56+f.noise(11,613)*.29
    cross=f.noise(526,27)*.38+f.noise(262,93)*.2
    rain=mask(.73*f.noise(38,5)+.413*f.noise(74,8)+.17*cross-.743)
    salt=mask(.54*field+.67*f.noise(119)+.24*grind-1.38)
    scratches=mask(f.noise(9,772)-1.947)*mask(.62+f.noise(27))
    chip=mask(1.09-a*2.1)*mask(seams*6.5)
    flecks=f.noise(SIZE)
    h=.079*chip+.031*grind+.027*cross+.017*flecks-.067*salt-.15*scratches+.029*field
    r=.515+.094*field+.07*chip+.046*grind+.081*rain+.15*salt-.15*scratches
    detail=.496+.116*chip-.057*cross+.032*flecks+.067*grind-.211*rain-.25*salt+.064*field
    return h,r,detail,1.04,.111*salt+.091*scratches

def form(f):
    # Plank-cast concrete. Fine sand, bugholes, lift lines and thin
    # calcite streaks are independent so the same mould can be tinted.
    broad=f.noise(5,4)*.43+f.noise(11,8)*.382+f.noise(48)*.154
    runoff=mask(f.noise(39,5)*.64+f.noise(111,8)*.317-.573)
    casting=np.abs(np.sin(8*np.pi*(f.y+.00023*f.noise(31)+.00016*f.noise(514))))
    joint=np.exp(-casting*58.)*mask(.809+.286*f.noise(31))
    step=mask(np.sin(8*np.pi*f.y)*11.2)
    pores=f.noise(403)*.64+f.noise(702)*.281+f.noise(94)*.19
    holes=mask((pores-1.12)*1.93)
    gravel,fractures=f.grains(211,.389)
    chips=mask((.563-gravel)*4.)*mask(fractures*6.)
    grains=f.noise(SIZE)
    board=f.noise(28,377)*.28+f.noise(81,773)*.24
    vein=mask(f.noise(57,8)*.55+f.noise(296,32)*.249-1.019)
    h=.098*board+.074*chips+.061*grains-.514*holes-.249*joint+.072*step+.063*broad
    r=.528+.037*chips+.082*pores-.127*runoff-.073*vein+.051*grains
    detail=.497+.107*broad+.064*board+.065*grains+.041*chips-.307*holes-.18*runoff+.166*vein-.217*joint
    return h,r,detail,1.22,.233*holes+.099*joint

def lumber(f):
    # Ripples around branch knots displace the cut of successive rings.
    x,y=f.x,f.y
    grain=y+.0068*f.noise(4,9)+.0031*f.noise(8,35)+.00064*f.noise(28,212)
    knot=np.zeros((SIZE,SIZE),np.float32)
    wet=np.zeros_like(knot)
    for i in range(13):
        px,py=f.random.uniform(.041,.975,2)
        w=f.random.uniform(.029,.091)
        u=((x-px+.5)%1.-.5)/w
        v=((y-py+.5)%1.-.5)/w
        d=u*u*.45+v*v*2.437
        radial=np.exp(-d*2.873)
        grain+=v*w*np.exp(-d*.814)*.678+radial*.012
        knot+=radial*(.729+.122*np.cos(d*32))
        wet+=np.exp(-d*.81)*.273
    bands=np.sin(2*np.pi*(grain*127+.084*f.noise(12,244)+.057*f.noise(57,547)))
    lines=(.5+.5*bands)**3
    rough=f.noise(7,181)*.371+f.noise(19,461)*.297+f.noise(37,812)*.236
    cracks=mask(f.noise(5,351)*.781+f.noise(13,624)*.247-1.67)*mask(f.noise(13,23))
    grain=f.noise(SIZE)
    green=f.noise(13,7)*.31+f.noise(9,29)*.26
    h=.128*lines-.251*cracks-.093*knot+.112*rough+.034*grain
    r=.53+.084*rough+.055*lines+.043*grain-.117*wet+.064*green
    detail=.557+.197*rough-.165*lines+.051*grain-.41*cracks-.411*knot+.108*green
    return h,r,detail,1.15,.167*cracks+.168*knot

def enamel(f):
    # Edge chips where a painted plate has corroded. The roughness
    # channel carries the edge of the oxide halo into the material.
    rain=f.noise(32,7)*.37+f.noise(74,9)*.294+f.noise(211,37)*.182
    body=f.noise(8,11)*.27+f.noise(24,32)*.22+f.noise(74)*.18
    fleck=f.noise(671)*.18+f.noise(SIZE)*.103
    scratch=mask(.779*f.noise(33,421)+.312*f.noise(59,670)-1.727)
    spot=mask((body+.731*rain+fleck+.417*scratch-.875)*3.21)
    exposed=mask((spot-.31)*1.471)
    peel=mask(1.-np.abs(spot-.29)*4.)
    h=.027*rain+.033*body-.241*exposed+.101*peel+.097*fleck-.093*scratch
    r=.436+.055*rain+.103*body+.161*fleck+.413*spot+.087*scratch
    detail=.518+.125*body-.112*rain-.286*spot+.121*peel-.173*scratch+.083*fleck
    return h,r,detail,1.14,.113*spot+.066*peel

def main():
    maps=[np.empty((2*N,2*N,3),np.uint8) for _ in range(2)]
    for index,recipe in enumerate((zinc,form,lumber,enamel)):
        h,r,detail,scale,pits=recipe(Field(SIZE,17191+index*831))
        dx,dy=[(np.roll(h,1,k)-np.roll(h,-1,k))*scale for k in (1,0)]
        ao=.984-pits
        for distance in (3,11,23):
            other=sum(np.roll(h,k*distance,a) for a in (1,0) for k in (-1,1))*.25
            ao-=np.maximum(other-h,0)*.219
        nz=1./np.sqrt(1.+dx**2+dy**2)
        print(recipe.__name__,'relief',round(float(dx.std()),4),round(float(dy.std()),4),
              'ambient',round(float(ao.mean()),3),'roughness',round(float(r.mean()),3),flush=True)
        for page,channels in zip(maps,((.5+.5*dx*nz,.5+.5*dy*nz,.5+.5*nz),(ao,r,detail))):
            data=mask(np.stack(channels,axis=-1))
            # BC5 keeps X and Y. Z approaches one on polished surfaces.
            required=channels[:2] if page is maps[0] else channels
            assert np.isfinite(data).all() and all(ch.std()>.003 for ch in required)
            x=index%2*N
            y=index//2*N
            tile=np.pad(np.rint(255.*data).astype(np.uint8),((EDGE,EDGE),(EDGE,EDGE),(0,0)),mode='wrap')
            page[y:y+N,x:x+N]=tile
    for page,layer in zip(maps,('N','ORM')):
        Image.fromarray(page).save(OUT/('T_Craft_'+layer+'.png'),compress_level=2)
    print('RIVWAY CRAFT PASS')

if __name__=='__main__':
    main()
