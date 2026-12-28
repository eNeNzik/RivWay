"""Original coastal scenery for RivWay. Water is at Z=0 in local metres.
The jetty extends in +X from the shore. Vessels face +X. Only the four
floating craft and channel marker follow the wind at runtime.
"""
import sys
from pathlib import Path
from random import Random
from math import cos,sin,pi,exp
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import V,X,Y,Z,TAU,coat,shade,export_variants
from geology import lump,stone

pine=coat(0x8c6d51,.82)
oak=coat(0x684530,.843)
cap=coat(0x473831,.92)
rope=coat(0xad946f,.892)
fibre=coat(0xe5dec9,.741)
linen=coat(0xf6f2de,.723)
teak=coat(0xa57b4f,.716)
steer=coat(0xe5dec2,.372,.147)
buoy=coat(0xf25620,.416,.14)
antifoul=coat(0x822626,.515)
zinc=coat(0x99a4a6,.347,.653)
brass=coat(0xa77d42,.314,.811)
blue=coat(0x28657d,.318,.21)
royal=coat(0x15405d,.345,.377)
yellow=coat(0xecad47,.473,.319)
red=coat(0xaf2e1d,.361,.247)
fresh=coat(0x448881,.481,.14)
steel=coat(0x414851,.367,.78)
rubber=coat(0x232525,.83)
glass=coat(0x183541,.129,.739)
plank=coat(0x776358,.739)
burn=coat(0xffc378,.23,.093,2.713,slot='EnamelSign')
port=coat(0xff3827,.23,.113,1.716,slot='EnamelSign')
starboard=coat(0x55f3a8,.23,.113,1.513,slot='EnamelSign')

def arc(m,name):
    # Each ring is one eroded bed. Height changes across a joint, with
    # a stronger undercut around the tide line and long vertical fissures.
    seed,color={'SeaArch':(951,0x73685b),'SeaStack':(475,0x575556),
                'Skerry':(817,0x595f61)}[name]
    shape=Random(seed)
    detail=Random(97*seed)
    tier=m.lod
    def column(x,y,h,rx,ry,drift,angle,step=0.,foot=-24.,n=21):
        n=[n,max(7,n//2),6][tier]
        bands=[21,10,5][tier]
        waves=shape.uniform(.073,.241)
        phase=shape.random()*TAU
        col=shade(stone(color),shape.uniform(.882,1.135))
        skew=shape.uniform(-.116,.121)
        samples=[((i+detail.uniform(-.21,.217))*TAU/n,detail.uniform(.811,1.116))
                 for i in range(n)]
        # A few bands lower than sea level hide changes in the wave profile.
        sections=[foot]+[step+(h-step)*j/bands for j in range(bands+1)]
        rows=[]
        for j,z in enumerate(sections):
            t=(z-step)/(h-step)
            v=max(0.,min(1.,t))
            radius=1.-.274*v-.163*v**6+.057*cos(z*1.537+phase)
            radius-=.134*exp(-((z-1.)/2.72)**2)
            row=[]
            for i,(a,r) in enumerate(samples):
                cross=1.+waves*sin(4.*a+phase+.491*t)+.047*sin(9.*a+t*.275)
                d=radius*r*cross*(1.+detail.uniform(-.078,.062))
                xx=rx*cos(a)*d
                yy=ry*sin(a)*d
                px=x+v*drift+xx*cos(angle)-yy*sin(angle)
                py=y+xx*sin(angle)+yy*cos(angle)+.339*sin(phase+v*8.1)
                pz=z+xx*skew+(.54+.321*v)*sin(a*3.49+v)+detail.uniform(-.236,.236)
                row.append((px,py,pz))
            rows.append(row)
        for j in range(len(rows)-1):
            tide=.578 if sections[j+1]<1.43 else .771 if sections[j+1]<3.64 else 1.
            bed=.941+.078*sin(sections[j+1]*1.58)
            for i in range(n):
                b=(i+1)%n
                pa,pb,pc,pd=rows[j][i],rows[j][b],rows[j+1][b],rows[j+1][i]
                face=shade(col,tide*bed*detail.uniform(.823,1.126))
                m.poly((pa,pb,pd),face)
                m.poly((pb,pc,pd),shade(face,detail.uniform(.934,1.062)))
        for ring,q,up in [(rows[0],(x,y,foot-.531),-Z),(rows[-1],(x+drift,y,h+.951),Z)]:
            for j in range(n):
                m.poly((ring[j-1],ring[j],q),shade(col,detail.uniform(.972,1.186)),up)
    def buttress(x,y,h,w,d,tilt):
        column(x,y,h,w,d,tilt,shape.uniform(-.35,.35))
        for j in range(5):
            a=j*TAU/5+shape.uniform(-.41,.41)
            k=shape.uniform(.321,.761)
            column(x+w*.673*cos(a),y+d*.593*sin(a),h*k,w*.51,d*.654,
                   tilt*k*.971,a,n=13)
    if name=='SeaArch':
        buttress(-15,0,32.,9.8,11.4,4.2)
        buttress(16,1.8,28.,10.4,12.7,-3.54)
        # The soffit is above the tide. Build an actual opening at low level.
        column(0,.28,27.43,16.7,9.46,-1.21,.117,19.1,17.19,24)
        for i in range(-3,4):
            column(i*3.64,shape.uniform(-4.12,4.56),shape.uniform(26.2,31.4),
                   4.77,5.51,shape.uniform(-1.37,1.78),-.12,21.43,17.946-.653*i*i,n=12)
    elif name=='SeaStack':
        buttress(0,0,36,11.1,10.7,-3.261)
        column(-6,2,42.,6.14,6.473,-2.71,.417)
        column(11.4,3.119,12.38,6.72,8.68,-2.964,.739)
    else:
        for i in range(-3,4):
            h=shape.uniform(4.8,13.8)*(.61+.653*cos(i*.489))
            column(i*4.5,shape.uniform(-4.9,5.6),h,6.912,7.39,1.97,.125)
    if tier<2:
        for j in range(23 if not tier else 9):
            a=j*2.3999632
            x=cos(a)*shape.uniform(11,24 if name=='SeaArch' else 17)
            if name=='SeaArch' and abs(x)<7: continue
            y=sin(a)*shape.uniform(7,14)
            w=shape.uniform(2.76,6.24)
            lump(m,(x,y,-1.16),(w,w*.89),w*shape.uniform(.76,1.615),
                 shade(stone(color),.871),detail,.57,True)

def lamp(m,p):
    with m.local(p):
        m.cylinder((0,0,.054),.177,.092,steel,12)
        m.cylinder((0,0,.201),.109,.206,burn,12)
        m.cylinder((0,0,.344),.161,.07,steel,12)
        if not m.lod:
            for i in range(5):
                a=TAU*i/5.
                m.cylinder((.135*cos(a),.135*sin(a),.194),.011,.256,steel,6)

def jetty(m):
    mid=m.lod<2
    near=not m.lod
    r=Random(972)
    # Timber end grain, tied pile caps, salt marks and sacrificial tyres.
    for j in range(9):
        x=-3.71+j*3.638
        for k in (-1,1):
            y=k*2.11
            mast=j in (4,8)
            m.cylinder((x,y,-8.75),.234,21.18,cap,12 if near else 7)
            m.cylinder((x,y,1.591),.236,1.647,pine,13 if near else 7)
            m.cylinder((x,y,2.413),.27,.089,zinc,12 if near else 7)
            if mid:
                for z in (1.075,1.74,2.173):
                    m.cylinder((x,y,z),.249,.105,steel,12)
                if j%2==0:
                    m.torus((x,y+k*.321,.747),Y,.526,.159,rubber,18,7)
                    m.beam((x,y,1.92),(x,y+k*.311,1.19),.058,.062,rope)
                if j<8:
                    m.beam((x,y,-1.62),(x+3.638,y,1.2),.176,.227,oak)
                    m.beam((x,y,1.2),(x+3.638,y,-1.62),.179,.214,oak)
                    if j<4:
                        m.tube([(x+t*3.638,y,2.19-.271*sin(pi*t))
                                for t in (0,.143,.286,.43,.57,.714,.857,1)],.04,rope,6)
            if mast:
                m.cylinder((x,y,3.59),.076,2.37,steel,9)
                lamp(m,(x,y,4.701))
        m.box((x,0,.741),(.31,4.83,.32),oak)
    for side in (-1,1):
        m.box((10.85,side*1.67,1.018),(30.09,.264,.317),plank)
        m.box((10.85,side*2.161,1.177),(30.09,.114,.212),pine)
    if near:
        for i in range(105):
            x=-4.061+.287*i
            m.box((x,0,1.288),(.279,4.10,.169),shade(pine,r.uniform(.817,1.134)),.013)
            if i%2==0:
                for s in (-1,1):
                    m.cylinder((x,1.68*s,1.375),.027,.012,steel,7)
        for i in range(7):
            m.torus((23.76,.61,1.421+i*.047),Z,.384,.032,rope,22,5)
        for i in range(3):
            m.torus((2.34+i*.58,1.562,1.421),Z,.271,.042,rope,17,6)
    else:
        m.box((10.851,0,1.288),(30.12,4.11,.169),pine)
    for i in range(4):
        x=19.6+i*.923
        m.box((x,-1.45,1.736),(.854,.942,.753),fresh if i==2 else plank,.043)
        if mid:
            m.box((x,-1.45,2.121),(.919,.974,.068),zinc,.01)
            for k in (-1,1):
                m.box((x+.291*k,-1.45,1.746),(.061,.952,.765),steel)
    if mid:
        for z in (1.62,2.857):
            m.box((.877,2.29,z),(1.422,.099,.107),plank)
        m.torus((.877,2.21,2.241),Y,.482,.109,buoy,18,9)
        for i in range(4):
            a=i*pi/2.
            m.box((.877+.477*cos(a),2.21,2.241-.477*sin(a)),(.24,.247,.127),fibre,pitch=a)

def lighthouse(m,marker=False):
    # A navigation buoy floats on its boot stripe. Larger daymarks are fixed
    # to a concrete caisson on a shallow reef and have a service ladder.
    k=18 if not m.lod else 10
    if marker:
        m.lathe((0,0,0),Z,[(-1.,.24),(-.53,.664),(-.129,1.016),(.313,.944),
                    (.579,.66),(.741,.526)],lambda i,j:rubber if i<2 else yellow if i==3 else buoy,k,True)
        m.cylinder((0,0,1.096),.233,1.211,red,k)
        m.cylinder((0,0,1.282),.243,.271,fibre,k)
        m.lathe((0,0,0),Z,[(1.621,.431),(2.135,.079)],red,k,True)
        if not m.lod:
            for i in (-1,1):
                m.torus((0,.569*i,.602),Y,.127,.036,steel,12,6)
        lamp(m,(0,0,2.092))
        return
    mortar=coat(0x898579,.743)
    m.lathe((0,0,0),Z,[(-23,3.75),(-1.3,3.42),(1.2,3.31),(2.2,2.611),
            (2.67,2.64),(2.85,2.86),(3.01,2.861)],mortar,k,True)
    m.lathe((0,0,0),Z,[(3.,2.28),(3.441,2.17),(6,1.87),(8.67,1.55),(11.51,1.223),(11.86,1.45)],
        lambda i,j: [steel,red,linen,red,steel][i],k,True)
    m.cylinder((0,0,11.989),2.073,.29,zinc,k)
    m.cylinder((0,0,12.792),.882,1.393,burn,k)
    m.lathe((0,0,0),Z,[(13.49,1.243),(13.71,1.244),(14.632,.104)],red,k,True)
    m.cylinder((0,0,14.829),.074,1.179,zinc,8)
    m.box((0,-2.121,4.112),(1.08,.101,2.146),royal,pitch=0,roll=-.113)
    if m.lod<2:
        for a in (TAU*j/12 for j in range(12)):
            for d in (.894,1.972):
                m.cylinder((cos(a)*d,sin(a)*d,12.741),.047,1.312,steel,6)
        for h in (12.63,13.19):
            m.torus((0,0,h),Z,1.988,.042,steel,24,6)
        for i in (-1,1):
            m.beam((2.273,.395*i,3.4),(1.611,.395*i,11.85),.057,.064,zinc)
        for i in range(25):
            m.box((2.273-.02647*i,0,3.55+.332*i),(.057,.827,.054),zinc)
        for i in range(3):
            a=1.03+i*1.84
            with m.local(yaw=a):
                m.box((1.786,0,7.396),(.157,.619,1.01),steel,.037,pitch=.133)
                m.box((1.876,0,7.396),(.077,.476,.799),glass,.026,pitch=.133)

def hut(m):
    # A weatherboard equipment shed on the wide end of a pontoon.
    # Its footing plane coincides with the deck boards.
    cladding=coat(0xab4435,.823)
    roof=coat(0x435155,.464,.477)
    m.box((0,0,.146),(4.154,3.75,.294),plank)
    m.box((0,0,1.388),(3.951,3.411,2.25),cladding)
    for s in (-1,1):
        m.poly([(2.*s,-1.72,2.415),(2.*s,1.72,2.415),(2.*s,0,3.572)],cladding,X*s)
        m.box((0,s*.984,2.966),(4.683,2.357,.177),roof,roll=-.531*s)
        m.box((0,s*1.991,2.261),(4.691,.147,.194),linen)
        for k in (-1,1):
            m.box((s*1.979,k*1.709,1.312),(.153,.159,2.463),fibre)
            m.beam((s*2.354,0,3.61),(s*2.354,k*2.041,2.355),.096,.19,fibre)
        if m.lod<2:
            for j in range(14):
                m.box((0,s*1.712,.356+.157*j),(3.946,.057,.047),shade(cladding,.87))
            for j in range(14):
                m.beam((-2.164+j*.331,0,3.684),(-2.164+j*.331,s*1.95,2.501),.061,.052,steel)
        m.box((.239,s*1.774,1.553),(1.576,.153,1.03),linen)
        m.box((.239,s*1.858,1.553),(1.441,.027,.886),glass)
        if m.lod<2:
            for x in (-.035,.466):
                m.box((x,s*1.888,1.553),(.048,.047,.891),fibre)
            m.box((.239,s*1.891,1.553),(1.451,.046,.043),fibre)
    m.box((-2.028,0,1.38),(.134,1.351,2.205),linen)
    m.box((-2.126,0,1.303),(.127,1.123,2.107),fresh)
    m.box((-2.21,.457,1.187),(.141,.061,.179),brass)
    m.box((1.113,.62,3.606),(.457,.346,1.683),plank)
    m.box((1.113,.62,4.473),(.616,.582,.111),zinc)
    lamp(m,(-2.092,0,2.48))

def boat_hull(m,length,width,height,paint,boot,deck,block=False):
    # Longitudinal sections curve toward the bow. Each skin includes a
    # chine, curved bilge, anti-fouling paint, boot stripe and rubbing rail.
    n=[34,18,10][m.lod]
    gunwales=[]
    for side in (-1,1):
        rows=[]
        rail=[]
        for j in range(n+1):
            t=j/n
            # t=0 at transom, 1 at stem.
            u=2*t-1
            b=t**(8.15 if block else 3.71)
            y=width*.5*side*max(.009,(1.-.153*max(-u,0.)**3)*(1.-b**1.31))
            x=u*length*.5
            z=height*(1.-.251*sin(t*pi)+b*.332)
            section=[(-.67,.111),(-.581,.534),(-.31,.84),(-.1,.901),(.0,.931),(.149,.958),
                     (.221,.962),(.771,.997),(.779,1.008),(.919,1.008),(.923,1.),(1.,1.)]
            if m.lod==2:
                section=[section[i] for i in [0,2,4,6,7,11]]
            pts=[]
            for dz,factor in section:
                altered=max(0.,1-dz)
                dx=length*(.027*(1.-t)**6-.077*b)*altered
                pts.append((x+dx,y*factor,z*dz))
            rows.append(pts)
            rail.append(V(pts[-1]))
        def skin(i,j):
            if m.lod==2: return [antifoul,antifoul,boot,paint,fibre][j]
            return [antifoul,antifoul,antifoul,antifoul,boot,fibre,paint,steel,rubber,
                    steel,fibre][j]
        m.sheet(rows,skin,Y*side,smooth=True)
        gunwales.append(rail)
        for j,k in [(0,-1),(-1,1)]:
            for i in range(len(section)-1):
                a,b=rows[j][i:i+2]
                m.poly((a,b,(b[0],0,b[2]),(a[0],0,a[2])),skin(j,i),X*k)
        for j in range(n):
            a,b=rows[j][0],rows[j+1][0]
            m.poly((a,b,(b[0],0,b[2]),(a[0],0,a[2])),antifoul,-Z)
        if not m.lod:
            m.tube(rail,min(.068,.022*width),zinc,7)
            for i in range(2,n-6,4):
                a=rail[i]
                m.box(a+Z*.048,(.256,.079,.096),steel,.022)
    low,high=gunwales
    for i in range(n):
        m.poly((low[i],low[i+1],high[i+1],high[i]),deck,Z)
    return gunwales

def lifelines(m,edges,height,post):
    if m.lod>1: return
    for curve in edges:
        n=len(curve)
        for i in range(1,n,3 if not m.lod else 2):
            m.cylinder(curve[i]+Z*(height*.5),post,height,zinc,6)
        m.tube([p+Z*height for p in curve],post,zinc,5)
        if not m.lod:
            m.tube([p+Z*height*.52 for p in curve],post*.62,zinc,5)

def skiff(m):
    boat_hull(m,4.75,1.72,.536,fibre,blue,teak)
    m.box((-.071,0,.397),(3.362,1.183,.19),oak)
    for j in range(3):
        m.box((-1.58+j*1.132,0,.574),(.294,1.292,.066),plank,.01)
    for d in (-1,1):
        m.beam((-1.502,.534*d,.629),(.163,.379*d,.7),.046,.051,pine)
        m.box((-1.548,.542*d,.619),(.58,.171,.051),teak,.017,yaw=-.076*d)
    m.box((-2.401,0,.55),(.332,.334,.469),steel,.112)
    m.box((-2.439,0,.153),(.206,.193,.657),rubber)
    if not m.lod:
        for j in range(5):
            m.torus((.773,0,.567+j*.017),Z,.136,.012,rope,15,6)

def sloop(m):
    edges=boat_hull(m,12.41,3.886,1.197,royal,red,teak)
    lifelines(m,edges,.653,.021)
    m.box((-.048,0,1.192),(5.924,2.57,.566),linen,.115)
    m.box((-.242,0,1.513),(4.874,2.233,.23),glass,.083)
    m.box((-.276,0,1.667),(5.136,2.417,.152),fibre,.068)
    m.box((.897,0,1.76),(.913,.781,.081),steel,.052)
    m.box((.897,0,1.82),(.778,.655,.038),glass,.034)
    m.cylinder((.45,0,8.371),.094,13.728,zinc,11)
    m.cylinder((-1.921,0,2.819),.079,4.846,royal,9,X)
    a,b,c=V((.421,0,15.117)),V((.42,0,2.893)),V((-4.424,0,2.884))
    def sail(top,start,end,amount):
        n=[22,11,5][m.lod]
        for j in range(n):
            def at(k,i):
                p=start.lerp(end,float(i)/n)
                bend=sin(pi*i/n)*amount
                return p.lerp(top,k/n)+Y*(bend*(n-k)/n)
            for i in range(n):
                face=(at(j,i),at(j,i+1),at(j+1,i+1),at(j+1,i))
                if j==n-1: face=face[:3]
                mat=blue if i==0 or j==0 else red if .638<=j/n<.713 else linen if i%5 else fibre
                m.poly(face,mat,Y,True)
                m.poly([p-Y*.014 for p in face],mat,-Y,True)
        if not m.lod:
            m.tube([top,end],.018,rope,5)
    sail(a,b,c,1.083)
    sail(V((.62,.066,13.776)),V((5.78,.06,1.913)),V((1.359,.066,2.73)),.857)
    if m.lod<2:
        for side in (-1,1):
            m.tube([a,(.435,side*1.836,1.07)],.014,steel,5)
            m.tube([a,(-5.79,side*.749,1.153)],.013,steel,5)
            for j in range(4):
                m.box((-1.876+j*1.1,1.137*side,1.511),(.054,.072,.256),fibre)
            m.box((-4.791,side*.952,1.264),(1.725,.511,.279),linen,.059)
        m.tube([a,(6.12,0,1.558)],.016,steel,6)
        m.tube([c,(-4.24,0,1.147)],.024,rope,6)
        m.cylinder((-4.797,0,1.386),.092,.719,zinc)
        m.torus((-4.557,0,1.681),X,.478,.023,steel,16,6)
        for a0 in range(3):
            t=TAU*a0/3.
            m.beam((-4.786,0,1.681),(-4.557,.477*sin(t),1.681+.477*cos(t)),.021,.028,zinc)
        lamp(m,(.45,0,15.237))

def trawler(m):
    edges=boat_hull(m,17.464,5.246,1.762,blue,antifoul,plank)
    lifelines(m,edges,.723,.046)
    m.box((1.921,0,2.093),(4.49,3.716,1.62),fibre,.092)
    m.box((1.621,0,3.184),(3.834,3.52,1.237),glass,.117)
    m.box((1.651,0,3.908),(4.316,4.073,.351),linen,.077)
    m.box((1.647,0,4.121),(4.324,4.121,.123),royal,.024)
    m.box((-.806,1.254,3.468),(.649,.686,3.981),steel,.095)
    m.cylinder((-.831,1.258,5.74),.286,.98,rubber)
    for s in (-1,1):
        for j in range(4):
            m.box((-.243+1.229*j,1.799*s,3.316),(.132,.143,1.194),steer)
        for j in range(4):
            m.box((1.618+s*1.894,-1.642+j*1.102,3.313),(.127,.118,1.197),fibre)
        m.box((1.461,s*2.068,4.112),(.389,.112,.21),port if s==-1 else starboard)
        m.beam((-6.42,2.195*s,1.493),(-6.943,2.133*s,5.738),.223,.307,yellow,.032)
        m.beam((-5.121,2.091*s,1.406),(-6.868,2.123*s,4.933),.137,.171,yellow,.024)
        if m.lod<2:
            m.tube([(-7.244,s*2.117,5.53),(-2.289,s*2.02,3.26),(.11,s*1.788,4.104)],.046,steel,6)
            for i in range(4):
                x=-5.376+2.819*i
                y=2.586*(1.-.021*(i%2))*s
                m.torus((x,y,1.124),Y,.416,.141,rubber,17,8)
                m.tube([(x,y,1.571),(x,2.33*s,2.116)],.04,rope,6)
            for j in range(4):
                m.cylinder((3.034-j*.836,s*1.896,2.228),.181,.085,brass,13,Y)
                m.cylinder((3.034-j*.836,s*1.962,2.228),.136,.078,glass,12,Y)
    m.beam((-6.964,-2.24,5.743),(-6.964,2.24,5.743),.298,.254,yellow)
    m.tube([(1.151,0,4.015),(.953,0,7.56)],.111,steel,8)
    m.box((1.028,0,6.757),(.181,2.221,.136),zinc)
    m.cylinder((1.131,0,5.601),.473,.438,fibre,15)
    lamp(m,(.966,0,7.571))
    if m.lod<2:
        for s in (-1,1):
            m.tube([(.953,0,7.33),(2.974,1.615*s,4.133)],.021,steel,5)
            m.tube([(-6.982,2.094*s,5.641),(-7.38,2.124*s,3.519),(-6.34,2.137*s,1.602)],.042,rubber,6)
        m.torus((-.35,-1.824,2.379),Y,.415,.094,buoy,21,8)
        for i in range(3):
            x=-3.44+i*.873
            for j in (-1,1):
                m.box((x,j*1.131,1.733),(.866,1.199,.822),fresh if i else yellow,.052)
                m.box((x,j*1.131,2.101),(.88,1.235,.153),zinc,.033)
        for x in (5.443,-5.931):
            m.cylinder((x,0,2.063),.624,2.03,steel,13,Y)
            for y in (-1.063,1.063):
                m.cylinder((x,y,2.063),.757,.141,zinc,15,Y)
            if not m.lod:
                for i in range(15):
                    m.torus((x,-.935+i*.133,2.063),Y,.625,.071,rope,18,6)
        for j in range(2):
            m.tube([(1.367,-.74-j*.336,4.066),(1.356,-.761-j*.358,6.428+j*.772)],.021,steel,6)

def freighter(m):
    # A coastal feeder vessel. A 20 ft unit occupies a six-metre bay.
    edges=boat_hull(m,103.,17.526,5.662,royal,red,steel,True)
    lifelines(m,edges,.91,.083)
    m.box((-36.88,0,7.84),(11.3,14.7,7.114),fibre,.157)
    m.box((-35.76,0,11.61),(7.86,11.49,4.386),steer,.097)
    m.box((-35.43,0,14.01),(8.73,18.88,1.839),glass,.113)
    m.box((-35.43,0,15.077),(9.1,19.17,.41),fibre,.136)
    for j in range(9):
        m.box((-31.063,j*2.16-8.64,14.028),(.194,.147,1.86),fibre)
    for j in (-1,1):
        m.box((-41.733,j*4.641,13.22),(3.289,2.114,9.046),antifoul,.143,pitch=-.212)
        m.box((-42.664,j*4.641,17.351),(3.375,2.174,1.856),rubber,.138,pitch=-.212)
        m.box((-36.19,j*7.693,10.811),(6.387,1.631,1.553),buoy,.253)
        for z in (7.661,10.256,12.348):
            y=7.442 if z<11 else 5.801
            for i in range(5):
                m.box((-39.65+1.686*i,j*y,z),(.786,.159,.608),glass)
    r=Random(735)
    palette=(fresh,blue,royal,antifoul,red,brass,steer)
    for i in range(10):
        x=-26.55+6.211*i
        for j in (-2,-1,0,1,2):
            if i==9 and abs(j)>1: continue
            n=2+(1 if r.random()<.523 else 0)
            for k in range(n):
                y=j*2.642
                z=6.27+2.677*k
                color=r.choice(palette)
                m.box((x,y,z),(6.06,2.477,2.594),color,.052)
                if not m.lod and abs(j)==2:
                    for t in range(-6,7):
                        m.box((x+t*.451,y+(1.242 if j>0 else -1.242),z),(.066,.052,2.348),shade(color,.854))
    for x in (-35.,38.31):
        h=15.14 if x<0 else 5.197
        m.lathe((x,0,h),Z,[(0,.326),(8.67,.136)],linen,8,True)
        m.box((x,0,h+6.373),(.287,5.672,.269),linen)
        lamp(m,(x,0,h+8.638))
        if m.lod<2:
            for s in (-1,1):
                m.tube([(x-2.6,s*5.21,h),(x,0,h+7.891)],.061,steel,6)

ASSETS={
    'FishingPier':(jetty,3),'NetShed':(hut,3),'Daymark':(lighthouse,3),
    'ChannelBuoy':(lambda m:lighthouse(m,True),2),'Skiff':(skiff,2),
    'Sloop':(sloop,3),'Trawler':(trawler,3),'Freighter':(freighter,3)
}
for name in ('SeaArch','SeaStack','Skerry'):
    ASSETS[name]=(lambda m,n=name:arc(m,n),3)

if __name__=='__main__':
    export_variants('Harbour',ASSETS,sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ())
