"""Analytic branch, leaf and grass masks used by the island's botanical kit.
All shapes come from a deterministic branching grammar and cubic profiles.
Generate once with CPython. No artist bitmaps, online resources or fonts.
"""
from pathlib import Path
from math import sin,cos,pi,atan2
from random import Random
from PIL import Image,ImageDraw,ImageFilter
import numpy as np

OUT=Path(__file__).resolve().parents[2]/'Saved/Scenery/Textures'
OUT.mkdir(parents=True,exist_ok=True)
R=Random(287199)
U=R.uniform
TONE=Random(89782)
SIZE=1024
S=2*SIZE
TAU=2*pi

def pigment(color,light):
    return tuple(int(min(255,max(0,c*light))) for c in color)+(255,)

def delta(p,a,length):
    return p[0]+length*cos(a),p[1]+length*sin(a)

def xy(p):
    return round(p[0]*S),round(p[1]*S)

def line(points,width,c):
    pts=[xy(p) for p in points]
    thick=max(1,round(width*S))
    draw.line(pts,fill=c,width=thick,joint='curve')
    height.line(pts,fill=181 if thick<=3 else 219,width=thick,joint='curve')

def path(points,c):
    pts=[xy(p) for p in points]
    draw.polygon(pts,fill=c)
    height.polygon(pts,fill=TONE.randint(92,165))

def arc(start,end,curve,thickness,tone):
    # Tapered midrib in the curved plane of the branch.
    dx=end[0]-start[0]
    dy=end[1]-start[1]
    def pt(t):
        bend=sin(pi*t)*curve
        return start[0]+dx*t-dy*bend,start[1]+dy*t+dx*bend
    old=pt(0)
    for i in range(10):
        p=pt((i+1)/10)
        line([old,p],thickness*(1-i*.077),tone)
        old=p
    return pt

def leaf(p,a,len_,ratio,col,style='oval'):
    w=len_*ratio
    bend=U(-.17,.17)
    def pt(x,y=0):
        return delta(delta(p,a,x*len_),a+pi*.5,(y+bend*sin(x*pi))*w)
    tip=pt(1.03)
    lum=U(.71,1.22)
    col=tuple(c*TONE.uniform(.943,1.056) for c in col[:3])
    for side in (-1,1):
        hull=[p]
        for j in range(1,14):
            t=j/14
            width=sin(t*pi)**.76*(1.12-.24*t)
            if style=='saw':
                width*=1.24-.56*t
                if j%2:
                    width*=.76
            elif style=='oak':
                width*=(.92+.31*sin(.85+t*7*pi))*(.52+.91*t)
            elif style=='maple':
                width=[.32,.97,.45,.55,1.32,1.01,1.04,.51,.64,.38,.28,.14,.04][j-1]
            hull.append(pt(t,width*side))
        value=lum*(1.1 if side==1 else .91)
        path(hull+[tip],pigment(col,value))
        if len_>.052:
            for j in range(1,7):
                base=.077+j*.109
                reach=.75-.48*base
                vein=pt(base+.106,reach*side*.68)
                end=pt(base+.155,reach*side)
                line((pt(base),vein,end),.000731,pigment(col,value*1.181))
                if j<5 and len_>.068:
                    line((vein,pt(base+.136,reach*side*1.12)),.00051,pigment(col,value*1.086))
            if TONE.random()<.32:
                dry=pt(TONE.uniform(.49,.78),TONE.uniform(.07,.42)*side)
                cx,cy=xy(dry)
                r=TONE.uniform(.39,1.51)*S*.001
                draw.ellipse((cx-r,cy-r,cx+r,cy+r),fill=pigment((126,97,56),lum))
    line((p,pt(.4),pt(.76)),max(.00063,w*.044),pigment(col,lum*1.23))

def broad(idx,color):
    style=['oval','oak','saw','maple'][idx-4] if 4<=idx<=7 else 'oval'
    stem=arc((.5,.984),(.5,.144),U(-.024,.024),.019,pigment((93,66,47),1.))
    for j in range(15):
        side=1 if j%2 else -1
        t=.112+.865*j/14
        a=-pi*.5+side*U(.739,1.2)
        length=U(.196,.351)*(.43+.87*sin(1.04+t*2.21))
        end=delta(stem(t),a,length)
        bol=arc(stem(t),end,side*.087,.008,pigment((113,87,58),1))
        for i in range(7):
            k=(i+1)/7
            offset=1 if i%2 else -1
            heading=a+offset*U(.41,1.19)
            tw=U(.054,.129)*(1.16-.38*t)
            start=bol(k)
            q=delta(start,heading,tw*.54)
            line((start,q),.0031,pigment((111,106,61),1))
            for s in (-1,1):
                ll=U(.048,.103) if idx!=11 else U(.049,.083)
                leaf(q,heading+s*U(.16,1.1),ll,U(.245,.425),pigment(color,.79+.32*k+.07*t)[:3],style)
            if idx==14 and i%3==0:
                flower(q,U(.023,.046),R.choice([(251,227,202),(239,235,211),(238,196,144)]))
    for j in range(8):
        leaf(stem(.94),U(-2.71,-.46),U(.06,.128),U(.27,.42),color,style)

def flower(p,size,col):
    offset=U(0,TAU)
    for k in range(5):
        a=offset+TAU*k/5
        leaf(p,a,size,.38,col)
    cx,cy=xy(p)
    r=S*size*.28
    draw.ellipse((cx-r,cy-r,cx+r,cy+r),fill=(229,164,51,255))

def conifer(idx,color):
    stem=arc((.5,.982),(.5,.081),U(-.052,.052),.018,pigment((89,69,52),1))
    for j in range(21):
        t=.072+j*.043
        side=-1 if j%2 else 1
        a=-pi/2+side*(1.24-.542*t+U(-.127,.126))
        l=U(.305,.442)*(1.03-.91*t**1.48)
        side_branch=arc(stem(t),delta(stem(t),a,l),-side*U(.03,.153),.0085,pigment((72,75,44),1))
        for i in range(8):
            b=side_branch(.128+i*.123)
            heading=a+(-1 if i%2 else 1)*U(.28,1.04)
            length=U(.074,.137)*(1.16-.57*t)
            c=delta(b,heading,length)
            line((b,c),.0041,pigment(color,.68))
            count=19 if idx!=2 else 15
            for n in range(count):
                pt=delta(b,heading,length*n/count)
                spread=U(.126,1.327)*(-1 if n%2 else 1)
                size=U(.016,.043)*[.86,1.11,1.26,.82][idx]
                h=heading+spread
                tone=pigment(color,U(.742,1.25)*(.73+.37*n/count+.173*t))
                w=size*[.062,.059,.125,.064][idx]
                middle=delta(pt,h,size*.52)
                tip=delta(middle,h+side*.181,size*.48)
                path([pt,delta(middle,h-pi*.5,w),tip,delta(middle,h+pi*.5,w)],tone)
                if n%5==3 and size>.023:
                    line((pt,middle,tip),.00059,pigment(tone[:3],1.201))
    for j in range(51):
        a=U(-pi+.22,-.19)
        line((stem(.956),delta(stem(.956),a,U(.063,.107))),U(.001,.005),pigment(color,U(.94,1.21)))

def willow(color):
    # A two to four metre hanging leader in the game. A mature leaf is
    # about the length of a finger. Several sprays grow along the taper.
    stem=arc((.482,.986),(.528,.037),U(-.053,.043),.0083,pigment((99,91,47),.957))
    for j in range(29):
        side=1 if j%2==0 else -1
        t=.021+.863*j/28
        origin=stem(t)
        angle=-pi/2+side*U(.646,1.29)
        length=U(.184,.428)*(.544+.53*sin(.571+t*pi))
        length=min(length,(1.-t)*.628)
        tip=delta(origin,angle,length)
        q=arc(origin,tip,U(-.211,.124),.0042,pigment((119,127,52),.934))
        for i in range(17):
            f=(i+.425)/17
            h=1 if i%2 else -1
            a=-pi*.5+side*.316+h*U(.303,.893)
            amount=U(.034,.063)*(1.-.193*t)
            p=delta(q(f),a,amount*.116)
            line((q(f),p),.00141,pigment((116,121,52),.867))
            leaf(p,a,amount,U(.195,.291),pigment(color,U(.832,1.133)+.071*f))
        leaf(tip,angle,.061,.216,color)

def frond(idx,color):
    start=(.5,.98)
    bow=U(-.042,.031)
    stem=arc(start,(.5,.053),bow,.017,pigment(color,.831))
    for i in range(50):
        t=.052+.927*i/50
        s=1 if i%2 else -1
        a=-pi*.5+s*(1.39-.73*t+U(-.173,.173))
        l=U(.295,.456)*(.55+.46*sin(t*pi))*(1-t**5)
        if idx==9:
            leaf(stem(t),a,l,.047,color)
        elif idx==8:
            a=-pi/2+s*U(.314,.994)
            leaf(stem(t),a,l*.698,.128,color)
        else:
            branch=arc(stem(t),delta(stem(t),a,l),-s*.061,.0038,pigment(color,.86))
            for j in range(13):
                leaf(branch((1+j)/14),a+(-1 if j%2 else 1)*.931,l*U(.109,.213),.287,color,'saw')

def grass(idx,color):
    for j in range(124 if idx==12 else 76):
        x=U(.2,.8)
        y=U(.936,.999)
        h=U(.248,.817) if j<50 else U(.174,.644)
        w=U(.004,.019)
        bend=U(-.269,.269)
        def point(t,side):
            return x+bend*t*t+w*(1-.978*t)*side,y-t*h
        tint=U(.72,1.21)
        for s in (-1,1):
            path([point(t/8,s) for t in range(9)]+[point(t/8,0) for t in range(8,-1,-1)],
                 pigment(color,tint*(.84 if s==1 else 1.04)))
        if idx==13 and j<40:
            q=point(1,0)
            a=atan2(-h,2*bend)
            for i in range(9):
                leaf(delta(q,a,i*.009),a+(-1 if i%2 else 1)*.47,U(.014,.039),.132,(217,179,113))

def normals(plate,alpha,index):
    # The veins, undersides and needle ridges are generated at the same
    # time as colour. Use a local height gradient for each half of a leaf.
    def layer(radius):
        return np.asarray(plate.filter(ImageFilter.GaussianBlur(radius)),np.float32)/255.
    relief=layer(.71)+.68*layer(1.81)+.61*layer(6.3)
    relief+=.28*(alpha/255.)
    x=(np.roll(relief,1,1)-np.roll(relief,-1,1))*.691
    y=(np.roll(relief,1,0)-np.roll(relief,-1,0))*.691
    # Gradual longitudinal corrugations on broad blades and fronds.
    if index in (4,5,6,7,8,9,10,11,14,15):
        y+=.107*np.sin(np.arange(SIZE)[:,None]*.164)
        x+=.074*np.sin(np.arange(SIZE)[None,:]*.231)
    z=1./np.sqrt(x*x+y*y+1.)
    xyz=np.stack([x*z,y*z,z],axis=-1)
    return Image.fromarray(np.rint(127.5+xyz*127.5).clip(0,255).astype(np.uint8))

COLORS=((102,131,88),(93,124,85),(87,125,101),(176,168,83),
        (127,154,86),(125,148,74),(151,173,95),(206,127,49),
        (132,157,88),(121,148,68),(115,141,81),(125,157,86),
        (142,167,81),(177,160,93),(119,151,81),(125,146,67))

if __name__=='__main__':
    atlas=Image.new('RGBA',(SIZE*4,SIZE*4))
    relief=Image.new('RGB',atlas.size)
    for i,color in enumerate(COLORS):
        tile=Image.new('RGBA',(S,S))
        draw=ImageDraw.Draw(tile)
        plate=Image.new('L',(S,S))
        height=ImageDraw.Draw(plate)
        if i<4:
            conifer(i,color)
        elif i==8:
            # Preserve the random streams of all other botanical sheets.
            # Only the willow cell changes when rebuilding the atlas.
            frond(i,color)
            tile=Image.new('RGBA',(S,S))
            plate=Image.new('L',(S,S))
            draw=ImageDraw.Draw(tile)
            height=ImageDraw.Draw(plate)
            previous=R.getstate(),TONE.getstate()
            willow(color)
            R.setstate(previous[0])
            TONE.setstate(previous[1])
        elif i in (9,10):
            frond(i,color)
        elif i in (12,13):
            grass(i,color)
        else:
            broad(i,color)
        tile=tile.resize((SIZE,SIZE),Image.Resampling.LANCZOS)
        # Supply leaf hues in the transparent gutter for bilinear and mip filtering.
        pixels=np.array(tile)
        pixels[pixels[:,:,3]<7,:3]=color
        edge=13
        for axis in (pixels,pixels.transpose(1,0,2)):
            axis[:edge,:,3]=0
            axis[-edge:,:,3]=0
        coverage=float((pixels[:,:,3]>98).mean())
        print(i,'coverage',round(coverage,3))
        assert .034<coverage<.81
        normal=normals(plate.resize((SIZE,SIZE),Image.Resampling.LANCZOS),pixels[:,:,3],i)
        relief.paste(normal,(i%4*SIZE,i//4*SIZE))
        atlas.paste(Image.fromarray(pixels),(i%4*SIZE,i//4*SIZE))
    atlas.save(OUT/'T_Botany.png',compress_level=4)
    relief.save(OUT/'T_Botany_N.png',compress_level=4)
    print('RIVWAY LEAF ATLAS PASS')
