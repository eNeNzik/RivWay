"""Seamless procedural surface maps. No external image files are inputs.
R = occlusion, G = microsurface roughness, B = albedo detail or caustics.
The normal maps are signed gradients of the same height signal.
"""
from pathlib import Path
import sys
import numpy as np
from PIL import Image

OUT = Path(__file__).resolve().parents[2]/'Saved/Scenery/Textures'
OUT.mkdir(parents=True,exist_ok=True)

class Field:
    def __init__(self,n,seed):
        self.n=n
        self.random=np.random.default_rng(seed)
        self.x=np.arange(n,dtype=np.float32)[None,:]/n
        self.y=self.x.T

    def noise(self,k,h=None):
        w,h=k,h or k
        if w==h==self.n:
            return self.random.standard_normal((h,w),dtype=np.float32)
        # Wrap a cubic filter across the tile boundary before scaling.
        a=self.random.standard_normal((h,w),dtype=np.float32)
        e=2
        img=Image.fromarray(np.pad(a,e,mode='wrap'))
        return np.asarray(img.resize((self.n,self.n),Image.Resampling.BICUBIC,
                                     box=(e,e,w+e,h+e)),np.float32)

    def grains(self,period,warp=0.):
        a=self.random.random((period,period,2),dtype=np.float32)
        p=self.x*period + (warp*self.noise(7) if warp else 0)
        q=self.y*period + (warp*self.noise(7) if warp else 0)
        u,v=np.floor(p).astype(np.int32),np.floor(q).astype(np.int32)
        near=second=np.full((self.n,self.n),10.,dtype=np.float32)
        for i in (-1,0,1):
            for j in (-1,0,1):
                d=a[(v+j)%period,(u+i)%period]
                delta=(p-u-i-d[:,:,0])**2+(q-v-j-d[:,:,1])**2
                second=np.minimum(second,np.maximum(near,delta))
                near=np.minimum(near,delta)
        return np.sqrt(near),np.sqrt(second)-np.sqrt(near)

    def write(self,name,height,rough,detail,strength=1.,cavity=0.):
        def save(suffix,*channels):
            data=np.stack(channels,axis=-1)
            assert np.isfinite(data).all()
            data=np.rint(np.clip(data,0.,1.)*255).astype('uint8')
            assert all(ch.std()>=1. for ch in data.transpose(2,0,1)[:2])
            Image.fromarray(data).save(OUT/('T_'+name+'_'+suffix+'.png'),compress_level=3)
        def grad(axis):
            return (np.roll(height,1,axis)-np.roll(height,-1,axis))*strength
        dx,dy=grad(1),grad(0)
        inv=1/np.sqrt(1+dx*dx+dy*dy)
        horizon=0.
        for step in (2,7,23):
            local=sum(np.roll(height,step*s,axis) for s in (-1,1) for axis in (0,1))*.25
            horizon+=np.maximum(0.,local-height)*(.22 if step<10 else .13)
        save('N',dx*inv*.5+.5,.5+dy*inv*.5,inv*.5+.5)
        save('ORM',.985-horizon-cavity,rough,detail)
        print(name,self.n,'rms',round(float(dx.std()),3))

def road():
    f=Field(2048,971)
    gravel,gap=f.grains(461)
    bed=f.noise(109)*.35+f.noise(265)*.5+f.noise(840)*.24
    pits=np.maximum(0,f.noise(623)-1.34)**1.25
    fleck=f.noise(f.n)
    exposed=np.maximum(0.,.38-gravel)*1.85
    bitumen=.10*f.noise(9)+.05*f.noise(26)+.025*f.noise(62)
    cracks=np.maximum(0.,1-f.grains(7,.41)[1]*85)**2*np.clip(f.noise(13)+.3,0,1)
    wear=np.clip(-.6+f.noise(52,12)+.7*f.noise(132,21),0,1)
    height=.43*exposed+.12*bed+.064*fleck-.27*pits-.43*cracks+.06*wear
    detail=.445+bitumen*.52+bed*.058+fleck*.042+exposed*.24-pits*.22-.39*cracks+.038*wear
    f.write('Aggregate',height,.79+bitumen+.09*bed-.20*exposed,detail,.85,.28*cracks)

def cinder():
    # Rough seal coat / chip relief, eight metres per tile. The two
    # aggregate populations share a surface but have different breakage.
    f=Field(2048,40172)
    stones,border=f.grains(274,.88)
    fines,chips=f.grains(439,.42)
    def crown(distance,rim):
        return np.clip((.603-distance)*3.54,0.,1.)*np.clip((rim-.012)*5.63,0.,1.)
    exposure=np.clip(.552+f.noise(31)*.203+f.noise(107)*.22,.0,1.)
    large=crown(stones,border)
    small=crown(fines,chips)
    chip=np.maximum(exposure*large,(1.-.63*exposure)*small)
    grain=f.noise(236)*.081+f.noise(645)*.091+f.noise(2048)*.042
    stria=np.maximum(f.noise(106,415)*.511+f.noise(88,781)*.274-.314,0.)
    pits=np.clip(.823*f.noise(110)+.267*f.noise(344)-1.339,0.,1.)
    dragged=np.clip(.769*f.noise(121,11)+.223*f.noise(278,39),-1.,1.)
    h=.598*chip+grain*.584+.107*stria-.35*pits+.033*dragged
    shade=.411+.318*chip+grain*.467+.149*stria-.223*pits+.041*dragged
    rough=.749-.252*chip-.113*stria+.136*pits+.063*dragged
    f.write('Cinder',h,rough,shade,1.13,.132*pits)

def bark():
    # Approximately one and a half metres of circumference and three
    # metres up the bole. Ridges fork lengthwise around younger scales.
    f=Field(2048,7921)
    u=f.x+.015*f.noise(5,4)+.0056*f.noise(17,13)+.0019*f.noise(37,28)+.0009*f.noise(98,74)
    v=f.y+.019*f.noise(7,8)+.0081*f.noise(23,34)+.0027*f.noise(52,113)
    def plates(across,rings,lip):
        centres=f.random.random((rings,across,2),dtype=np.float32)
        u0=u*across
        v0=v*rings
        x=np.floor(u0).astype(np.int32)
        y=np.floor(v0).astype(np.int32)
        u0=u0-x.astype(np.float32)
        v0=v0-y.astype(np.float32)
        near=second=np.full_like(u,23.)
        for j in range(-1,2):
            for i in range(-1,2):
                a=centres[(y+j)%rings,(x+i)%across]
                dist=(u0-i-a[:,:,0])**2+(v0-j-a[:,:,1])**2
                second=np.minimum(second,np.maximum(near,dist))
                near=np.minimum(near,dist)
        edge=np.sqrt(second)-np.sqrt(near)
        return np.clip(1.-np.maximum(0.,edge-.018)/lip,0.,1.)**1.38
    seams=plates(23,9,.313)
    scales=plates(49,27,.349)
    fibres=plates(151,34,.37)
    crest=.225*f.noise(28,8)+.093*f.noise(67,19)
    rough=.134*f.noise(187,46)+.116*f.noise(413,109)
    fissure=np.clip(.741+crest-.67*rough,.12,1.24)
    pock=np.clip(.43*f.noise(618,545)-.32,0.,1.)
    pores=.058*f.noise(1297)+.023*f.noise(2048)
    depth=(.746*seams+.245*scales)*fissure+.203*fibres
    height=crest+.63*rough+pores-depth-.141*pock
    # Thin pale edges on peeling scales and shaded longitudinal furrows.
    detail=.62+.304*crest+.406*rough+pores-depth*.567-.103*pock
    sheen=.85+rough*.21-depth*.143+pores*.41
    f.write('Rind',height,sheen,detail,1.13,depth*.264)

def grit():
    f=Field(1024,442)
    fine=f.noise(1024)
    pock=np.maximum(0,f.noise(217)-1.22)**1.4
    stone=f.noise(32)*.09+f.noise(8)*.1+f.noise(86)*.08
    hair=.045*f.noise(170,21)+.03*f.noise(416,37)
    height=stone+.06*fine-pock*.36+hair
    f.write('Grain',height,.63+stone*.55+.15*pock+hair,.51+height*.59,.87)

def outcrop():
    # Sub-metre fractures between phenocrysts in weathered rock. A 1.1 m
    # patch retains a coarse host matrix behind mica, quartz and small pits.
    f=Field(2048,704921)
    grains,grain_rim=f.grains(102,.417)
    flecks,fleck_rim=f.grains(253,.812)
    warp=f.noise(7)*.035+f.noise(29)*.0093+f.noise(103)*.0031
    cross=f.noise(83,27)*.17+f.noise(216,53)*.081+f.noise(421,195)*.054
    quartz=np.clip(.477+f.noise(48)*.38+cross+.15*f.noise(163),0.,1.)
    edge=np.minimum(1.,np.maximum(.0,grain_rim-.034)*5.617)
    chips=np.clip(1.-grains*1.619,.0,1.)**.67*edge
    local=f.noise(72)*.38+f.noise(193)*.227+f.noise(475)*.194
    crystal=np.clip((.438-flecks)*2.94,.0,1.)*np.clip(fleck_rim*7.23,.0,1.)
    frost=np.clip(.47+f.noise(23)*.29+f.noise(55)*.171,.0,1.)
    feldspar=crystal*quartz+chips*(1.-quartz*.91)
    flake=f.noise(418,815)*.28+f.noise(f.n)*.307
    faults=np.exp(-33.*np.abs(f.noise(7,4)+f.noise(23,14)*.197+warp))*np.clip(.36+local,.0,1.)
    vein=np.clip(.93-np.abs(f.noise(7,6)+f.noise(29,17)*.16+f.noise(67)*.071)*13.,0.,1.)
    pinholes=np.clip(f.noise(165)*.814+local*.78-1.138,.0,1.)
    pockets=np.clip(f.noise(73)+.37*f.noise(184)-.72,0.,1.)
    h=.342*feldspar+.093*local+.326*flake-.361*pinholes-.74*faults+.18*vein-.162*pockets
    v=.451+.281*feldspar+.086*local+.167*flake-.21*pinholes-.312*faults+.26*vein-.128*pockets
    f.write('Flint',h,.783-.208*feldspar-.091*frost+.066*local-.125*vein,
            v,.976,.163*pinholes+.161*faults+.063*pockets)

    # Flow through joint openings and the beds they cut. Distort the
    # longitudinal phase with a much finer perpendicular family of seams.
    f=Field(2048,728811)
    x=f.x+.023*f.noise(4,3)+.014*f.noise(9,7)+.0038*f.noise(24,13)+.00048*f.noise(145,103)
    y=f.y+.017*f.noise(5,4)+.0039*f.noise(8,23)+.0023*f.noise(24,29)+.00031*f.noise(217,361)
    variation=f.noise(4)+.479*f.noise(11)+.173*f.noise(42)
    flow=f.noise(61,9)*.344+f.noise(137,14)*.198+f.noise(64,19)*.121
    pitch=np.sin(2*np.pi*(y*13+x*2)+variation+.083*flow)
    strata=f.noise(5,57)*.364+f.noise(19,143)*.247+f.noise(108,297)*.164
    sand=np.sin(2*np.pi*(y*33+x*4)+f.noise(6,12)*.84+variation)
    fault=np.maximum(.0,1.-np.abs(np.sin(np.pi*(x*8+y+variation*.16)))*5.45)
    short=np.clip(f.noise(19,13)*.766+flow+.21,.0,1.)
    seam=fault*short
    cross=np.maximum(.0,1.-np.abs(np.sin(np.pi*(y*11-x*2+flow*.051)))*11.71)
    overhang=np.maximum(.0,f.noise(11,39)*.77+.277*variation-.466)
    groups=f.noise(19,29)*.27+f.noise(31,83)*.139+.098*f.noise(101)+.081*f.noise(256)
    etch=f.noise(364,714)*.081+f.noise(691,763)*.043
    breaks=.479*overhang+.848*seam+.31*cross
    depth=.67*groups+.219*flow+.154*pitch+.343*strata+.061*sand+etch-breaks
    v=.477+.204*groups+.078*flow+.048*pitch+.12*strata+.031*sand+.42*etch+.049*variation-.212*breaks
    f.write('RockBed',depth,.763+.091*groups-.056*variation+.106*flow,v,1.54,.227*breaks)

def soil():
    f=Field(2048,735)
    dust,edges=f.grains(122,.84)
    rock=np.maximum(.01,.52-dust)**.85
    pebble=np.clip(f.noise(79)*.5+.5,0,1)
    foliage=np.maximum(0.,f.noise(450,213))*.15+np.maximum(0.,f.noise(313,509))*.12
    base=f.noise(8)*.27+f.noise(13)*.14+f.noise(35)*.21+f.noise(132)*.14
    sand=.105*f.noise(f.n)
    height=rock*pebble+base+foliage+sand-np.maximum(0,.11-edges)
    f.write('Loam',height,.84+.08*base-.16*pebble,.43+base*.25+foliage*.47+sand*.54+rock*.2,1.15)

def strata():
    # Tilted bedding planes with erosion and two systems of fault lines.
    f=Field(2048,359)
    u,v=f.grains(10,.19)
    w,lines=f.grains(21,.315)
    height=f.y+.021*f.noise(5,6)+.0059*f.noise(13)+.00144*f.noise(79)
    seam=np.abs((height*13+.195*f.noise(4,13))%1.-.5)*2
    plane=np.sin(height*np.pi*18+f.noise(7,21)*.46)
    cracks=np.exp(-v*25)*np.clip(.73+.88*f.noise(6),0.,1.)
    detail=np.exp(-lines*47)*np.clip(.26+.69*f.noise(27),0.,1.)
    bed=np.maximum(0,1.-seam*6.31)**1.27
    flakes=(f.noise(38,64)*.191+f.noise(88,192)*.093+
            .071*f.noise(251)+.043*f.noise(781))
    scale=.48*f.noise(11)+.27*f.noise(37,64)+.14*f.noise(65,193)
    depth=(scale+.39*plane+flakes-(.40*u+.17*w)-cracks*1.97-detail*.83-bed*.681)
    variation=.523+.112*scale+.063*plane+.145*flakes-.32*cracks-.171*detail-.137*bed-.06*u
    f.write('Strata',depth,.748+.044*scale+.066*flakes-.055*plane,variation,1.205,
            .356*cracks+.25*detail+.16*bed)

def water():
    f=Field(1024,556)
    dist,edges=f.grains(12,.64)
    spray=np.maximum(0.,1-edges*10)
    curl=np.sin(2*np.pi*(27*f.y+6*f.x)+.32*f.noise(12))
    ripple=.1*f.noise(82,215)+.16*f.noise(47,13)
    waves=ripple+.37*f.noise(16,39)+.24*curl+.2*f.noise(41)
    f.write('Swell',waves,.16+.035*waves+.015*ripple,.89*spray**2+.08*dist,.99)

def erosion():
    # A metre-scale channel network over a whole face, plus broken bedding
    # and long talus streaks. Use a separate, compact atlas on the cliffs.
    f=Field(2048,714)
    def fluting(n,m):
        return np.abs(f.noise(n,m))-.651
    watercourse=.33*f.noise(7,9)+.216*f.noise(15,8)+.072*f.noise(35,21)
    ridges=(.46*fluting(7,4)+.33*fluting(18,7)+.259*fluting(51,12)+
            .114*fluting(96,21)+.086*fluting(115,44)+.079*fluting(291,108))
    beds=f.grains(23,.29)[1]
    meander=f.y+.026*f.noise(4)+.005*f.noise(14)+.001*f.noise(332)
    plate=.118*np.cos(meander*2*np.pi*21)+.044*f.noise(59,246)
    runoff=.37*fluting(144,26)+.22*fluting(286,43)+.157*fluting(614,63)
    fine=.052*f.noise(327)+.037*f.noise(759)+.024*f.noise(1244)
    cracks=np.exp(-beds*33)
    rock=ridges+.43*runoff+plate+watercourse+fine-.45*cracks
    albedo=.53+.41*ridges+.186*runoff+.197*plate+.181*watercourse+.87*fine-.281*cracks
    f.write('Erosion',rock,.728+.062*runoff-.14*plate+.17*fine+.084*watercourse,
            albedo,1.34,.2*cracks+.09*np.clip(-rock,0.,1.))

def clouds():
    # Wind-sheared, periodic density field. Pre-integrate sunlight through
    # successive ridges of the cumulus layer, leaving cirrus independent.
    f=Field(2048,8113)
    def swell(n):
        a=f.noise(n)
        return .82*a+.18*(1.-np.abs(a))
    body=(.47*swell(5)+.34*swell(8)+.26*swell(15)+.19*swell(31)
          +.111*swell(62)+.066*swell(134)+.042*swell(273)
          +.027*swell(497)+.014*swell(869))
    body=np.maximum(0.,body-.04)
    cover=1.-np.exp(-body*2.85)
    shade=np.zeros_like(cover)
    for n in (1,3,6,11,18,29,46,66,94,130,173,219):
        d=np.roll(body,(-n,n),(0,1))
        shade+=np.clip((d-body)*.58+.23*cover-n*.003,0,1)
    scatter=np.exp(-shade*.78)
    lit=(.758*scatter+.242*np.exp(-body*.72))
    cirrus=(.44*f.noise(12,28)+.29*f.noise(17,93)+.19*f.noise(19,187)
            +.135*f.noise(51,322)+.08*f.noise(96,528)+.045*f.noise(262,762))
    wisps=np.clip((cirrus+.18)*.68,0,1)
    channels=np.stack((cover,lit,wisps),-1)
    Image.fromarray(np.rint(np.clip(channels,0,1)*255).astype('uint8')).save(
        OUT/'T_Sky_ORM.png',compress_level=3)
    print('Cloud cover',round(float(cover.mean()),3))

def twill():
    # One linear coverage channel shared by the carbon panels. Each tile
    # closes after four courses, so the first and last repeats share a
    # thread. The mip chain converges to the mean under minification.
    n=256
    x=(np.arange(n,dtype=np.float32)[None,:]+.5)*4/n
    y=x.T
    over=np.where((np.floor(x)+2*np.floor(y))%4<2,1.,-1.)
    warp=np.cos(2*np.pi*x)*np.cos(2*np.pi*y)
    fibre=np.cos(2*np.pi*8*np.where(over>0,x,y))
    weight=.5+.228*over+.153*warp+.025*fibre
    assert abs(weight.mean()-.5)<.001 and weight.min()>0 and weight.max()<1
    Image.fromarray(np.rint(weight*255).astype('uint8')).save(OUT/'T_Twill.png')
    print('RIVWAY WEAVE PASS',n,round(float(weight.mean()),3))

if __name__=='__main__':
    for recipe in (grit,road,cinder,bark,outcrop,soil,strata,water,erosion,clouds,twill):
        if len(sys.argv)==1 or recipe.__name__ in sys.argv:
            recipe()
