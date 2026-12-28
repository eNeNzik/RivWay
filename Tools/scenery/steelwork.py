"""Hot-dip metalwork shared by the road, bridges and docks. Metres."""
from kit import X,Y,Z,V,civil,shade,pi,sin,cos,unit

zinc=civil(0,0xabbaBF,.367,.557,tile=1.65)
silver=civil(0,0xced4d2,.294,.691,tile=1.37)
steel=civil(0,0x63737c,.446,.613,tile=1.56)
iron=civil(3,0x29353d,.396,.571,tile=1.54)
dark=civil(0,0x243036,.517,.437,ao=.82)
seam=civil(1,0x1c2222,.831,0.,0.,.54)
paint=civil(3,0xd7972a,.485,.153,tile=1.28)
chalk=civil(3,0xe7e6dc,.482,.114,tile=1.71)
white=civil(0,0xfffdea,.231,.108,.471,tile=.86)
orange=civil(0,0xff9723,.248,.172,.503,tile=.86)
red=civil(0,0xc4301c,.221,.121,.397,tile=.86)
slab=civil(1,0x9f9d94,.814,tile=2.65)
wood=civil(2,0x977051,.791,tile=2.39)
upright=civil(-2,0x845b41,.849,tile=2.11)

def bolt(m,centre,normal,r=.016,tone=silver,*,nut=False,button=False,phase=.16):
    """Washer and cold-formed head. Origin is the mounting face."""
    p=V(centre)
    n=unit(normal)
    k=10 if not m.lod else 6
    if m.lod:
        m.lathe(p,n,[(-.26*r,1.17*r),(.76*r,1.17*r)],tone,k,True,
                smooth=False,phase=phase)
        return
    m.cylinder(p+n*(r*.054),r*1.47,.254*r,dark,12,n)
    m.lathe(p,n,[(.161*r,1.41*r),(.261*r,1.37*r)],shade(tone,.82),12,True)
    if button:
        m.lathe(p,n,[(.24*r,1.08*r),(.41*r,1.09*r),(.628*r,.862*r),
                      (.737*r,.623*r),(.79*r,.292*r)],tone,12,True)
        return
    m.lathe(p,n,[(.24*r,.922*r),(.38*r,1.115*r),(.92*r,1.115*r),
                 (1.05*r,.867*r)],tone,6,True,smooth=False,phase=phase)
    if nut:
        m.lathe(p,n,[(1.02*r,.587*r),(1.456*r,.579*r),(1.55*r,.451*r)],steel,k,True)
        for j in (0,1):
            m.cylinder(p+n*((1.167+.175*j)*r),r*.623,r*.082,silver,k,n)

def flange(m,p,axis,r,width,accent=steel,holes=8):
    # Split hub and two rows of through studs. The plate is centred
    # on its pin, and the studs follow the same tilted coordinate frame.
    d=unit(axis)
    c=V(p)
    h=width*.5
    m.lathe(c,d,[(-h,r*.95),(-h*.84,r),(h*.84,r),(h,r*.95)],accent,
            12 if m.lod else 24,True)
    if m.lod: return
    m.cylinder(c,r*1.006,h*.148,dark,24,d)
    u=X if abs(d.z)>.999999 else unit(d.cross(Z))
    v=d.cross(u)
    for i in range(holes):
        a=(i+.5)*2*pi/holes
        q=c+(u*cos(a)+v*sin(a))*r*.812
        bolt(m,q+d*h,d,min(.041,.061*r),nut=True,phase=a)
        bolt(m,q-d*h,-d,min(.041,.061*r),phase=a)

def i_section(m,a,b,width,height,web,rim,finish,roll=0.):
    # An actual I section, including its shadow channels and returns.
    from math import atan2,hypot
    a,b=V(a),V(b)
    d=b-a
    if m.lod>=2:
        m.beam(a,b,width,height,finish)
        return
    with m.local((a+b)*.5,atan2(d.y,d.x),-atan2(d.z,hypot(d.x,d.y)),roll):
        m.box((0,0,0),(d.length,web,height-rim),shade(finish,.878))
        for s in (-1,1):
            m.box((0,0,s*.5*(height-rim)),(d.length,width,rim),finish)

def cross_section(m,profile,tone,length,centre=0.):
    # Profile starts on the road face, winds up then around the back.
    m.sheet([[(centre+x,y,z) for y,z in profile] for x in (length*.5,-length*.5)],
            tone,ring=True,cap=True,smooth=False)

def reflector(m,x,top,reverse=False):
    # Enclosed prism array, deflected slightly toward the lane on each
    # side of the casting. Keep the two colours legible at speed.
    if m.lod>=2: return
    m.box((x,.017,top+.023),(.172,.204,.047),steel,.011)
    m.box((x,.009,top+.092),(.099,.155,.117),iron,.017)
    for s in (-1,1):
        lens=orange if (s>0)!=reverse else white
        with m.local((x+s*.056,.002,top+.092),-.094*s):
            m.box((0,0,0),(.021,.142,.09),dark,.007)
            m.box((s*.012,0,0),(.009,.124,.066),lens,.004)
            if m.lod: continue
            for i in range(5):
                m.box((s*.0163,i*.024-.048,0),(.002,.0021,.067),shade(lens,.734))
            m.box((s*.017,0,0),(.002,.121,.0021),shade(lens,.772))
        if not m.lod:
            bolt(m,(x+s*.058,.088,top+.043),Z,.0075,phase=1.)

def scupper(m,x,y,z,w,h,count=9):
    # Cast-iron inlet with a rolled upper lip, recessed throat, grate
    # and end flanges. -Y points toward the carriageway.
    m.box((x,y,z),(w,.025,h),seam,.008)
    if m.lod: return
    for s in (-1,1):
        m.box((x,y-.011,z+s*h*.462),(w+.034,.025,.017),steel,.004)
        m.box((x+s*w*.513,y-.011,z),(.032,.022,h*.927),iron,.004)
        for k in (-1,1):
            bolt(m,(x+s*w*.514,y-.022,z+k*h*.266),-Y,.0083)
    for i in range(count):
        at=(i-(count-1)*.5)*w/count
        m.box((x+at,y-.019,z),(.016,.021,h*.917),shade(iron,1.13),.003,
              roll=.036,pitch=.12)
    m.box((x,y-.014,z+.013),(w,.013,.009),iron)
