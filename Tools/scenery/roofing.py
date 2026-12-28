"""Pitched roofs in local coordinates. +X runs from ridge to eaves."""
from math import ceil,cos,sin,pi
from random import Random
from kit import V,X,Y,Z,civil,shade
from frontage import finish,CLAY,SLATE

zinc=civil(0,0x696f72,.486,.514)
lead=civil(0,0x363e47,.518,.453)
pale=civil(0,0xa4afaf,.38,.563)

def tile(m,left,right,top,bottom,tint,rng,clay):
    # Pieces cross the strip below them. The lower nose has a drip edge
    # and a narrow, dark return. Geometry and shingle scans share the pitch.
    y0=left+.001
    y1=right-.001
    if y1-y0<.018: return
    x0=top-.041
    x1=bottom+rng.uniform(.014,.035)
    value=shade(tint,rng.uniform(.831,1.16))
    z=.124+rng.uniform(.001,.0039)
    path=(0.,.182,.373,.574,.817,1.) if clay else (0.,.12,.883,1.)
    heights=(.036,.072,.049,.019,.012,.035) if clay else (.003,.003,.003,.003)
    pens=[]
    for t,delta in zip(path,heights):
        y=y0+t*(y1-y0)
        x=x1 if clay else x1-.026*abs(t-.5)**6*64
        points=[(x0,y,z+delta-.008),(x,y,z+delta+.022),(x+.001,y,z+delta-.001)]
        pens.append(m.points(points))
    for i in range(len(pens)-1):
        a,b=pens[i:i+2]
        m.face((a[0],a[1],b[1],b[0]),value,Z)
        m.face((a[1],a[2],b[2],b[1]),shade(value,.724),X)
    for side,i in ((-1,0),(1,-1)):
        a=pens[i]
        m.face((a[0],a[1],a[2]),shade(value,.684),Y*side)

def slope(m,w,d,roof,clay,metal,spacing):
    surface=finish(CLAY if clay else SLATE,roof)
    if metal: surface=civil(0,roof.rgb,.539,.336)
    m.box((0,0,-.004),(w,d,.236),shade(surface,.771))
    # Analytic top UVs include the true slant rather than the footprint.
    xx,yy=w*.5,d*.5
    mat=surface if m.lod else shade(surface,.741)
    corners=[(-xx,-yy,.117),(xx,-yy,.117),(xx,yy,.117),(-xx,yy,.117)]
    m.poly(corners,mat,Z,uv=[(y/mat.tile,(x+xx)/mat.tile) for x,y,_ in corners])
    if m.lod>1: return
    if metal:
        n=ceil(d/spacing)
        for k in range(n+1):
            y=(k/n-.5)*d
            m.box((0,y,.137),(w,.024,.073),zinc)
            if not m.lod:
                m.box((0,y,.171),(w+.025,.041,.024),pale)
                for j in range(6):
                    m.cylinder((w*((j+.5)/6-.5),y-.054,.121),.014,.028,lead,6)
    elif not m.lod:
        rng=Random(1791+int(w*141.267))
        n=ceil(w/(.326 if clay else .274))
        columns=ceil(d/(.273 if clay else .231))
        for j in range(n):
            offset=.5*(j%2) if not clay else 0.
            for k in range(columns+int(offset>0)):
                y0=max(-yy,d*((k-offset)/columns-.5))
                y1=min(yy,d*((k+1-offset)/columns-.5))
                tile(m,y0,y1,(j/n-.5)*w,((j+1)/n-.5)*w,roof,rng,clay)
    # Folded sheet, snow clips and two interrupted timber purlins.
    m.box((xx-.079,0,.05),(.177,d+.027,.137),zinc,.017)
    if not m.lod:
        for row in (xx*.569,-xx*.414):
            m.box((row,0,-.177),(.17,d-.063,.169),lead)
        for j in range(ceil(d/.483)):
            y=d*((j+.5)/ceil(d/.483)-.5)
            m.box((0,y,-.169),(w-.193,.114,.113),lead)
            if not clay:
                m.box((xx-.466,y,.22),(.117,.046,.188),zinc, pitch=-.229)
                m.cylinder((xx-.482,y,.296),.025,.081,lead,9,Y)
        if not clay:
            m.cylinder((xx-.49,0,.311),.028,d-.176,pale,10,Y)

def trough(m,x,depth,z):
    if m.lod>=2: return
    # Open half-round gutter and straps bolted to the fascia.
    n=7 if m.lod else 13
    pairs=[(.113,0),(.109,-.041),(.081,-.089),(.042,-.117),(0,-.126),
           (-.056,-.109),(-.109,-.068),(-.116,0),(-.102,0),(-.094,-.061),
           (-.045,-.098),(0,-.112),(.034,-.101),(.069,-.081),(.096,-.036),(.098,0)]
    rows=[[(x+u,y,z+v) for u,v in pairs] for y in (-depth/2,depth/2)]
    m.sheet(rows,zinc,ring=True,smooth=False,cap=True)
    for side in (-1,1):
        m.cylinder((x+side*.111,0,z),.017,depth+.019,pale,n,Y)
    if m.lod: return
    count=ceil(depth/.751)
    for j in range(count):
        y=depth*((j+.5)/count-.5)
        m.tube([(x-.261,y,z-.026),(x-.149,y,z-.047),(x-.071,y,z-.121),
                (x,y,z-.144),(x+.089,y,z-.112),(x+.121,y,z-.047)],.015,lead,6)
        m.cylinder((x-.158,y,z-.049),.023,.036,pale,6,X)

def crest(m,z,depth,roof):
    if m.lod:
        m.cylinder((0,0,z+.193),.181,depth+.092,shade(roof,.837),10,Y)
        return
    n=ceil(depth/.398)
    step=depth/n
    for j in range(n):
        y=depth*((j+.5)/n-.5)
        m.lathe((0,y,z+.18),Y,[(-step/2-.024,.182),(-step/2,.204),(-step/2+.014,.202),
                                (-step/2+.021,.184),(step/2+.031,.156)],
                shade(roof,.872+.131*cos(j*4.126)),12,True)
