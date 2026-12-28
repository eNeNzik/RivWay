"""Stratified cliff shelves, scree beds, boulders and decaying wood."""
import sys
from pathlib import Path
from functools import partial
from math import sin,cos,pi
from random import Random
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import V,Z,TAU,shade,export_variants
from trees import axis,ANGLE
from forestfloor import floor
from quarry import (ellipsoid,cliff,mineral,counts,GRANITE,QUARTZ,BASALT,
                    LIME,SAND,SLATE,MOSS,IRON,WET,FORMATIONS)

ROCKS={
    'Granite':(0x757679,1.28,.92,1.04,.89),
    'Basalt':(0x495354,.85,.94,1.29,.59),
    'Limestone':(0xb2ada2,1.412,.881,.916,.76),
    'RedRock':(0x9f5741,1.68,1.01,.91,.49),
    'Shale':(0x596061,1.84,.717,.721,.58),
    'Quartz':(0xbdaf9c,1.17,.916,1.07,.71),
    'MossStone':(0x627258,1.32,.97,.878,.932),
    'Sandstone':(0xb4794b,1.17,.989,1.18,.61),
}
WALLS=[name for name in FORMATIONS if name.endswith('Cut')]
LITTER=['Shingle','Talus','Gravel','DryLeaves','Needles','Pinecones','BranchPile','Log','Stump',
        'ShelfFungi','Driftwood','Snag','Cairn','MossPatch']

def stone(color):
    return mineral(color,WET)


def lump(m,p,radius,height,color,rand,shape=.77,small=False,tilt=0):
    # Small weathered stones and other waterline fragments.
    seed=rand.randint(1,7731197)
    angle=rand.random()*TAU
    size=max(radius)
    n=counts(m,6 if size>.3 else 4,3,2,1) if small else counts(m,16,8,4,2)
    ellipsoid(m,p,(*radius,height),color,seed,n,2.13/shape,angle,tilt,rough=1.11)


def rock(m,name):
    rgb,w,d,h,profile=ROCKS[name]
    kind={'Granite':GRANITE,'Basalt':BASALT,'Limestone':LIME,'RedRock':IRON,
          'Shale':SLATE,'Quartz':QUARTZ,'MossStone':MOSS,'Sandstone':SAND}[name]
    r=Random(rgb)
    tone=mineral(rgb,kind)
    dip=r.uniform(-.351,.418)
    yaw=r.uniform(-.263,.269)
    # Each species has its own discontinuities and break pattern. All
    # detail levels use the same object space and the same fracture planes.
    split=kind in (SLATE,IRON)
    count=4 if split else 1
    for k in range(count):
        elevation=(-.59+.431*k)*h if split else .0
        span=(1.-.044*k+.079*sin(k*3.28)) if split else 1.
        thickness=h*(.343 if split else 1.)
        value=r.uniform(.847,1.131)
        origin=(r.uniform(-.093,.117),r.uniform(-.118,.101),elevation)
        ellipsoid(m,origin,(w*span,d,thickness),shade(tone,value),rgb+517*k,
                  counts(m,18,9,4,2) if split else counts(m,34,17,7,4),
                  power=2.27/profile,angle=yaw+.047*k,tilt=dip*.53,pitch=-.149,
                  column=6 if kind==BASALT else 0,rough=1.114 if kind==QUARTZ else .919,
                  dip=dip,rounding=.066 if split else .104)
    if kind==QUARTZ:
        # Partly exposed six-sided prisms growing from the parent mass.
        for j in range(11):
            direction=axis(j*ANGLE)
            p=direction*r.uniform(.41,.769)+Z*r.uniform(.456,.779)
            a=r.uniform(.108,.237)
            ellipsoid(m,p,(a,a,r.uniform(.243,.417)),shade(tone,r.uniform(1.,1.257)),
                      11931+j,counts(m,6,4,2,1),column=6,rough=.256,rounding=.038)
    for k in range(13):
        span=r.uniform(.092,.424)
        x=cos(k*ANGLE)*w*r.uniform(.631,.953)
        y=sin(k*ANGLE)*d*r.uniform(.674,1.128)
        p=V((x,y,r.uniform(-.115,.069)))
        color=shade(tone,r.uniform(.706,1.248))
        scale=min(1.21,w)*span
        ellipsoid(m,p,(scale,d*span,span*h*1.117),color,rgb+361*k,counts(m,6,3,2,1),
                  power=r.uniform(2.,4.53),angle=r.uniform(-.39,.369),
                  tilt=dip*.596,pitch=.109,rough=1.224)
    if m.lod>1: return
    # Spalls and chips lie in the same low mud skirt as the parent stone.
    for j in range(32 if not m.lod else 13):
        a=ANGLE*j+.315
        p=V((cos(a)*w*r.uniform(.842,1.18),sin(a)*d*r.uniform(.819,1.271),-.011))
        scale=r.uniform(.041,.148)
        ellipsoid(m,p,(scale,r.uniform(.51,.83)*scale,.547*scale),
                  shade(tone,r.uniform(.582,1.362)),rgb+137*j,counts(m,3,2),3.693,
                  r.uniform(-pi,pi),rough=1.418)

MODELS={name:(partial(fn,name=name),4 if family!=LITTER else 3) for family,fn in ((ROCKS,rock),(WALLS,cliff),(LITTER,floor))
        for name in family}
if __name__=='__main__':
    export_variants('Debris',MODELS,sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ())
