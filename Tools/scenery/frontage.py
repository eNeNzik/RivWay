"""Facade surfaces and room coordinates, local X left, Y in, Z up."""
from math import ceil,cos,sin,pi
from kit import X,Y,Z,V,Finish,coat,shade,civil

# Page order shared with facades.py. Dimensions follow the original scans.
BRICK,RENDER,BOARD,PRECAST,SHUTTER,SLATE,CLAY,SCREED=range(8)
TILES=(1.5,1.998,1.13,2.102,2.,3.,2.6,2.)
HOME,OFFICE,SHOP,CAFE,PARTS,BAY,DISPATCH,LOBBY,STORAGE,HOTEL=0,4,8,9,10,11,12,13,14,15

def finish(treatment,paint,horizontal=False,tile=None):
    assert 0<=treatment<len(TILES)
    a=paint if isinstance(paint,Finish) else coat(paint)
    return a._replace(treatment=-treatment if horizontal else treatment,
                      tile=tile or TILES[treatment],slot='Cladding')

def panes(m,x,y,z,w,h,count,room=None,sill=None,dim=1.,pair=None):
    """Place interior images by room, independently of the mullion count.

    UV0 names a continuous rectangle even across several panes. UV1 carries
    the dimensions of the actual room and UV2 its plan and stable variation.
    """
    if room is None: room=getattr(m,'room',OFFICE)
    if sill is None:
        sill=.11 if h>2.77 else .972 if h<1.09 else min(.841,max(.126,2.658-h))
    full=h+sill+.207
    if h<.87: full=max(full,2.735)
    step=w/count
    across=max(1,min(count,round(1.674*full/step)))
    if count>1 and count%across and count/(ceil(count/across))<.82*across:
        across+=1
    rooms=ceil(count/across)
    side=x-w*.5
    if isinstance(room,tuple):
        # Long shop windows can see different departments. Keep the
        # partition aligned with a real mullion at every LOD.
        assert len(room)==rooms,(room,rooms)
    for j in range(rooms):
        plan=room[j] if isinstance(room,tuple) else room
        if rooms>1 and not isinstance(room,tuple):
            # Give the cashier, kitchen, concierge and waiting room their
            # own bays. Keep the entrance open between the two frontages.
            outer=j==0 if x<0 else j==rooms-1
            if room==LOBBY: plan=(CAFE if x>0 else OFFICE) if outer else LOBBY
            if room==CAFE: plan=SHOP if outer else CAFE
            if room==SHOP: plan=STORAGE if outer else SHOP
        light=plan in (SHOP,PARTS,CAFE,LOBBY)
        tint=0xdde3ec if light else 0xbed3dc if plan in (OFFICE,DISPATCH) else 0xf1d9bd
        a=side+round(count*j/rooms)*step
        b=side+round(count*(j+1)/rooms)*step
        rw=max((b-a)+.093,full*1.495)
        # A narrow window still looks into an ordinary width room.
        u=.5*(1.-(b-a)/rw)
        v0=max(.012,1.-(h+sill)/full)
        v1=min(.995,1.-sill/full)
        dx=0. if pair is None else ((a+b)*.5-pair)/rw
        assert u>abs(dx),(w,full,rw,dx)
        centre=m.pose@V(((a+b)*.5 if pair is None else pair,y,z))
        seed=(centre.x*.7767+centre.y*.8779+centre.z*.3269+.79841)%1.
        pigment=shade(tint,dim*(.812+.188*cos(18.41*seed) if not light else .947+.059*sin(seed*7.61)))
        mat=Finish(pigment.rgb,rw,full,float(plan),seed,'Window')
        m.poly([(b,y,z+h/2),(a,y,z+h/2),(a,y,z-h/2),(b,y,z-h/2)],mat,-Y,False,
               [(u-dx,v0),(1.-u-dx,v0),(1.-u-dx,v1),(u-dx,v1)])

def gasket(m,x,y,z,w,h,panels,accent):
    if m.lod or w<.48: return
    neoprene=coat(0x202023,.798,ao=.713)
    flashing=civil(0,0x9a9e9d,.414,.336)
    for s in (-1,1):
        m.box((x,y-.078,z+s*(h*.5-.094)),(w-.061,.046,.021),neoprene)
        m.box((x+s*(w*.5-.092),y-.078,z),(.018,.043,h-.128),neoprene)
    if h<.812: return
    # Extruded sill with folded edge, flashing and pairs of drain notches.
    m.box((x,y-.234,z-h*.5-.018),(w+.086,.227,.027),flashing,roll=.112)
    m.box((x,y-.338,z-h*.5-.046),(w+.079,.026,.069),accent)
    for panel in range(panels):
        u=x-w*.5+(panel+.5)*w/panels
        for side in (-1,1):
            m.box((u+side*w*.311/panels,y-.356,z-h*.5-.046),(.039,.014,.013),neoprene)
        if panel:
            for s in (-1,1):
                m.box((u-w*.5/panels+s*.036,y-.083,z),(.013,.047,h-.112),neoprene)
