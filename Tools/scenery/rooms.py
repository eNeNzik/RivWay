"""Metric interiors for the island's windows, built for the two depth bakes.

Camera sees an opening 4.8 x 3 m in the wall at y=0. Permanent features
live in the shell. Movable furnishings have their own projection at 2.05 m.
The floor, ceiling and returned side walls continue past the window reveals.
"""
from random import Random
from kit import X,Y,Z,V,Kit,coat,channel,shade,sin,cos,pi

WIDTH,HEIGHT,DEPTH,EYE,NEAR = 4.8,3.,5.7,2.55,2.05
TITLES=('Studio','Library','Kitchen','Flat','Accounts','Boardroom','Drafting','Office',
        'Market','Cafe','Parts','Workshop','Dispatch','Lobby','Depot','Hotel')

chalk=coat(0xe8e4d6)
oak=coat(0xae7652)
walnut=coat(0x64402f)
black=coat(0x1a2226)
zinc=coat(0x949692,.31,.64)
brass=coat(0xc6a572,.34,.58)
ivory=coat(0xffedd5)
brick=coat(0x933733)
ocean=coat(0x365360)
sage=coat(0x88986e)
leaf=coat(0x335737)
steel=coat(0x434a4f,.357,.648)
cobalt=coat(0x2a5583)
lemon=coat(0xdab350)
bulb=coat(0xffd499,.5,0,6.)
panel=coat(0xd9f9ff,.5,0,3.)
display=coat(0x418289,.43,.1,.64)
hues=(chalk,oak,brick,ocean,lemon,sage,cobalt,black,ivory,steel)

def table(m,x,y,w,d,h=.79,paint=oak):
    m.box((x,y,h-.045),(w,d,.09),paint,.026)
    for s in (-1,1):
        for t in (-1,1):
            m.box((x+s*(w/2-.092),y+t*(d/2-.073),h/2),(.061,.061,h),steel,.009)
        m.box((x,y+s*(d/2-.092),h-.116),(w-.148,.043,.112),black)

def chair(m,x,y,yaw=0,material=ocean,arm=False):
    with m.local((x,y,0),yaw):
        m.box((0,0,.467),(.47,.46,.114),material,.036)
        m.box((0,.224,.719),(.466,.109,.559),material,.046,roll=-.128)
        for s in (-1,1):
            for t in (-1,1):
                m.beam((s*.229,t*.219,.006),(s*.17,t*.177,.466),.037,.033,steel)
            if arm:
                m.box((s*.24,0,.696),(.062,.484,.061),black,.023)
                m.box((s*.219,-.151,.58),(.041,.038,.249),steel)

def monitor(m,x,y,h=.81,width=.644,reverse=False):
    with m.local((x,y,h),pi if reverse else 0):
        m.box((0,0,.011),(.278,.215,.021),black,.009)
        m.box((0,.042,.144),(.09,.057,.265),steel)
        m.box((0,0,.331),(width,.076,width*.582),black,.017)
        m.box((0,-.042,.331),(width-.026,.01,width*.537),shade(display,1.12))
        m.box((0,-.05,.331),(width*.956,.008,width*.481),ocean)
        for j in range(9):
            l=.08+abs(sin(j*83.7))*.233
            m.box((-width*.422+.5*l,-.056,.418-.024*j),(l,.006,.007),panel if j%3 else display)
        m.box((0,-.241,.017),(width*.718,.164,.036),steel,.013)
        m.ellipse((.287,-.241,.025),(.037,.058,.023),black)
        m.cylinder((width*.431,-.044,.331-width*.277),.004,.008,panel,8,axis=Y)
        m.tube([(0,.072,.246),(.13,.128,.044),(.286,.323,.012),(.32,.456,-.362)],.008,black,5)

def urn(m,x,y,h,rng,paint=ivory):
    with m.local((x,y,0),scale=(h,h,h)):
        m.lathe((0,0,0),Z,[(.002,.085),(.184,.115),(.191,.118),(.218,.118),(.22,.109),(.19,.1)],paint,19)
        m.cylinder((0,0,.19),.103,.005,walnut)
        for i in range(8):
            a=i*2.39996
            tip=V((.216*cos(a),.216*sin(a),rng.uniform(.447,.905)))
            m.tube([(0,0,.194),tip*.68+Z*.104,tip],.009,leaf,6)
            for j in range(4):
                d=V((cos(a+j*2.178),sin(a+j*2.178),0))
                p=V((0,0,.194)).lerp(tip,.39+.18*j)
                t=Z.cross(d)
                L=rng.uniform(.12,.227)
                rows=[]
                for k in range(7):
                    f=k/6
                    pt=p+d*(f*L)+Z*(.119*sin(pi*f)+.024*f)
                    reach=.052*sin(pi*f+.01)
                    rows.append([pt+t*reach,pt+Z*reach*.257,pt-t*reach])
                m.sheet(rows,shade(leaf,rng.uniform(.84,1.776)))

def stock(m,rng,x,y,z,w,bottles=False):
    pos=x-w*.5
    while pos<x+w*.5-.116:
        a=min(rng.uniform(.044,.113),x+w*.5-pos)
        h=rng.uniform(.19,.306)
        mat=rng.choice(hues)
        cx=pos+.5*a
        if bottles and a>.083:
            m.lathe((cx,y-.057,z),Z,[(0,a*.409),(h*.628,a*.452),(h*.8,a*.219),(h,a*.182)],mat,9,True)
            m.cylinder((cx,y-.057,z+h*.396),a*.468,h*.347,rng.choice(hues),9)
            m.cylinder((cx,y-.057,z+h),a*.189,.024,ivory,9)
        else:
            m.box((cx,y,z+h*.5),(a*.95,.178,h),mat,.003)
            m.box((cx,y-.09,z+h*.738),(a*.831,.009,.019),chalk if mat!=chalk else brick)
            if rng.random()<.6:
                m.box((cx,y-.09,z+h*.291),(a*.679,.009,.067),shade(mat,1.27))
        pos+=a+.005

def case(m,rng,x,y,w,h,food=False):
    mat=steel if food else walnut
    m.box((x,y+.162,h*.5),(w,.064,h),shade(mat,.76))
    for s in (-1,1):
        m.box((x+s*(w/2-.02),y,h*.5),(.046,.36,h),mat)
    n=int(h/.357)
    for j in range(n+1):
        z=.082+(h-.082)*j/n
        m.box((x,y,z),(w,.36,.054),mat)
        if j==n: continue
        if food: m.box((x,y-.182,z),(w,.023,.037),lemon)
        if food or rng.random()<.775:
            stock(m,rng,x,y,z+.027,w-.083,food)
        else:
            for i in range(3):
                m.box((x+rng.uniform(-.149,.149),y,z+.066+.067*i),(.377,.321,.066),rng.choice(hues))

def art(m,x,y,z,w,h,rng):
    with m.local((x,y,z)):
        m.box((0,0,0),(w,.089,h),walnut,.015)
        m.box((0,-.047,0),(w-.048,.023,h-.048),ivory)
        m.box((0,-.061,0),(w*.811,.014,h*.796),rng.choice((sage,ocean,cobalt,brick)))
        r=min(w,h)*.18
        m.cylinder((.144*w,-.071,.181*h),r,.012,lemon,32,Y)
        for j in range(4):
            m.poly([(-.405*w,-.09-j*.012,-.397*h),(-.405*w,-.09-j*.012,rng.uniform(-.34,.24)*h),
                    (.404*w,-.09-j*.012,rng.uniform(-.38,.218)*h),(.404*w,-.09-j*.012,-.397*h)],
                   shade(rng.choice((ocean,brick,sage,walnut)),1.34-.163*j),-Y)

def curtain(m,colour,amount=.545):
    for s in (-1,1):
        with m.local((s*(WIDTH*.5-.026),.355,0),scale=(s,1,1)):
            rows=[]
            for j in range(9):
                row=[]
                for k in range(43):
                    t=j/8
                    u=k/42
                    width=amount*(1-.36*sin(t*pi)**2)
                    row.append(V((-u*width+.026*sin(t*9.16+u),.072*sin(43*u+.731*t),.052+2.854*t+.022*sin(u*13.6))))
                rows.append(row)
            m.sheet(rows,colour,-Y)
    m.cylinder((0,.338,2.907),.028,4.8,brass,15,X)

def hanging(m,x,y,base=2.172):
    m.cylinder((x,y,(3+base)*.5),.009,3-base,black,7)
    m.lathe((x,y,base),Z,[(0,.264),(.04,.257),(.17,.079),(.26,.048)],brass,19)
    m.cylinder((x,y,base+.015),.241,.022,bulb,19)

def sofa(m,paint,w=2.4):
    m.box((0,0,.25),(w,.869,.289),paint,.104)
    for j in range(3):
        x=(j-1)*(w-.338)/3
        m.box((x,-.106,.428),((w-.382)/3,.739,.21),shade(paint,1.09),.064)
        m.box((x,.355,.759),((w-.382)/3,.232,.829),paint,.082,roll=-.133)
    for s in (-1,1):
        m.box((s*(w*.5-.077),0,.52),(.166,.912,.718),paint,.07)
        m.box((s*(w*.5-.44),.069,.768),(.479,.19,.48),ochre if s<0 else ivory,.088,
              yaw=.201*s,roll=-.34,pitch=.255*s)
        for t in (-1,1):
            m.cylinder((s*(w/2-.189),t*.314,.11),.046,.22,walnut,9)

ochre=coat(0xd38637)

def home(m,f,rng,i):
    if i==2:
        # Tiled splashback, paired cupboards and extractor.
        for j in range(8):
            x=(j-3.5)*.596
            col=shade(sage,.94+.048*(j%3))
            for z,h in ((.508,.812),(2.23,1.067)):
                m.box((x,5.33,z),(.589,.654,h),col,.024)
                m.box((x,4.997,z),(.49,.02,h-.089),shade(col,.891))
                m.box((x+.221,4.961,z+.14),(.022,.047,.24),brass,.007)
        m.box((0,5.368,.952),(4.8,.836,.09),chalk,.022)
        m.box((.48,5.234,1.781),(.89,.81,.149),steel,.029)
        m.box((.48,4.829,1.741),(.841,.017,.024),bulb)
        table(f,0,2.048,2.52,1.046,.919,oak)
        f.box((0,2.058,.412),(2.354,.937,.813),ocean)
        for s in (-1,1):
            chair(f,.813*s,1.303,pi+.224*s,walnut)
            hanging(m,.814*s,2.277)
        f.lathe((0,2,.929),Z,[(0,.095),(.136,.247),(.145,.226),(.06,.091)],chalk,22)
        for j in range(8):
            f.ellipse((.13*cos(j),2+.128*sin(j),1.075+.042*sin(4*j)),(.067,.062,.075),rng.choice((lemon,brick,sage)))
        return
    if i==1:
        for j in range(3):
            case(m,rng,(j-1)*1.48,5.474,1.461,2.729)
        table(f,0,2.138,2.22,.887)
        chair(f,.154,2.823,.317,brick,True)
        monitor(f,-.337,2.096,.79,reverse=True)
    else:
        art(m,0,5.636,1.851,1.89,1.14,rng)
        with m.local((.063,4.74,0)):
            sofa(m,ocean if not i else brick,2.77)
        with f.local((-1.057 if i==3 else -.68,1.923,0),yaw=.36 if i else -.24):
            table(f,0,0,1.364,.755,.512,walnut)
            for j in range(3):
                f.box((.126+j*.058,0,.539+j*.053),(.435,.319,.052),rng.choice(hues),yaw=j*.23)
            f.cylinder((-.433,0,.586),.064,.149,ivory)
    urn(f,1.697,2.06,1.81,rng,oak)
    m.cylinder((-1.981,4.66,.878),.023,1.675,steel)
    m.lathe((-1.981,4.66,1.33),Z,[(0,.367),(.43,.202)],shade(bulb,.692),19)
    curtain(m,ivory if i!=1 else ocean,.689 if i==0 else .366)

def desks(m,f,rng,i):
    if i==5:
        m.box((0,5.589,1.682),(2.14,.188,1.266),black)
        m.box((0,5.479,1.68),(2.044,.037,1.147),display)
        for j in range(9):
            h=.334+.231*cos(j*3.99)
            m.box(((j-4)*.186,5.452,1.372+h*.5),(.152,.026,h),chalk)
        table(f,0,2.286,3.345,1.276,.832,oak)
        for j in range(-1,2):
            chair(f,j*.968,1.432,pi,ocean,True)
            chair(m,j*.968,3.3,0,ocean,True)
        return
    if i in (4,12):
        for j in (-1,0,1):
            for t in range(2):
                m.box((j*1.346,5.626,1.37+t*.753),(1.314,.126,.732),black)
                m.box((j*1.346,5.553,1.37+t*.753),(1.279,.028,.687),shade(display,rng.uniform(.62,1.1)))
                for l in range(29):
                    a=rng.uniform(-.301,.286)
                    b=rng.uniform(-.622,.619)
                    m.box((j*1.346+b,5.532,1.37+t*.753+a),(.064,.021,.018),panel)
    else:
        case(m,rng,1.594,5.49,1.485,2.622)
        art(m,-.913,5.631,1.822,1.573,1.18,rng)
    for row in (0,1):
        work=m if row else f
        k=4.412 if row else 2.053
        table(work,.115,k,3.765,.934,.807,chalk if i!=12 else walnut)
        for s in (-1,1):
            for j in range(2 if i==12 or i==4 else 1):
                monitor(work,.95*s+(j-.5)*.685,k,.808,.665,reverse=bool(row))
            chair(work,.981*s,k+(.683 if row else -.637),(.092 if row else pi+.214)*s,black,True)
            work.cylinder((1.641*s,k,.886),.069,.15,ivory)
    if i==6:
        urn(f,-1.921,1.561,1.687,rng)

def retail(m,f,rng,i):
    food=i==8
    for j in (-1,0,1):
        if food or j==1:
            case(m,rng,j*1.564,5.42,1.53,2.347,True)
        else:
            for k in range(3):
                z=.484+.737*k
                m.box((j*1.56,5.36,z),(1.537,.589,.079),steel)
                for s in (-1,1):
                    x=j*1.56+s*.368
                    m.torus((x,5.36,z+.363),Y,.249,.089,black,28,12)
                    m.cylinder((x,5.36,z+.363),.176,.175,zinc,16,Y)
                    m.cylinder((x,5.26,z+.363),.119,.038,steel,16,Y)
        m.box((j*1.566,5.205,2.615),(1.565,.153,.24),ocean if j else brick)
        m.box((j*1.566,5.118,2.512),(1.565,.011,.024),panel)
    table(f,.654,2.119,2.996,1.01,1.119,black)
    f.box((.657,2.112,.517),(2.861,.907,1.043),ocean)
    for j in range(12):
        f.box((-.621+.233*j,1.65,.556),(.019,.036,.813),zinc)
    monitor(f,.835,2.1,1.119,reverse=True)
    case(f,rng,-1.599,1.873,1.305,1.662,True)
    for j in range(3):
        f.box((-.606+.329*j,2,1.213),(.312,.378,.191),rng.choice(hues),.007)

def coffee(m,f,rng):
    table(m,0,4.627,4.73,1.24,1.118,oak)
    m.box((0,4.623,.487),(4.625,1.146,.989),walnut)
    for j in range(-1,2):
        x=j*1.414
        m.box((x,5.534,2.224),(1.366,.121,1.013),oak)
        m.box((x,5.465,2.224),(1.299,.036,.967),black)
        for l in range(7):
            w=rng.uniform(.399,.921)
            m.box((x-.542+.5*w,5.439,2.567-.103*l),(w,.025,.023),ivory)
            m.box((x+.499,5.439,2.567-.103*l),(.083,.026,.025),chalk)
        hanging(m,x,3.988,2.093)
    m.box((.473,4.623,1.443),(1.223,.794,.646),brick,.088)
    for j in range(6):
        m.cylinder((-.756+j*.257,4.548,1.857),.067,.188,ivory)
    for s in (-1,1):
        x=s*1.138
        f.cylinder((x,1.952,.817),.527,.095,oak,27)
        f.cylinder((x,1.952,.401),.043,.802,black)
        f.cylinder((x,1.952,.041),.297,.077,black)
        chair(f,x-.574,2.19,1.232,brick)
        chair(f,x+.574,1.93,-1.497,brick)
        f.cylinder((x,1.944,.914),.061,.099,ivory)
        f.torus((x+.065,1.94,.925),Y,.031,.009,ivory,15,6)
        f.cylinder((x,1.945,.871),.094,.013,ivory,21)

def plant_room(m,f,rng,i):
    for j in range(4):
        x=1.461-j*.975
        m.box((x,5.63,1.246),(.943,.136,2.476),steel)
        for k in range(8):
            m.box((x,5.528,.147+k*.302),(.839,.118,.269),brick if i==11 else shade(oak,rng.uniform(.59,1.372)))
            m.box((x,5.462,.184+k*.302),(.324,.03,.041),zinc)
    if i==11:
        table(f,0,2.046,3.611,.956,1.054,steel)
        f.box((.863,1.976,.464),(1.386,.739,.927),black)
        for j in range(5):
            f.box((.863,1.59,.118+.181*j),(1.311,.095,.162),brick)
            f.box((.863,1.52,.171+.181*j),(.734,.045,.036),zinc)
        for k in range(4):
            f.torus((-.981,2.037,1.181+.239*k),Z,.306,.126,black,36,11)
        f.box((.395,2.343,1.562),(1.461,.095,.979),black)
        for k in range(12):
            x=-.189+k*.111
            h=rng.uniform(.251,.587)
            f.torus((x,2.28,1.871),Y,.038,.013,zinc,12,5)
            f.cylinder((x,2.28,1.825-h/2),.015,h,zinc)
    else:
        for j in range(3):
            for k in range(2+j%2):
                f.box(((j-1)*1.229,2.078,.313+.622*k),(1.19,.962,.606),shade(oak,rng.uniform(.85,1.43)))
                f.box(((j-1)*1.229+.203,1.59,.314+.622*k),(.316,.024,.197),chalk)

def vestibule(m,f,rng):
    m.box((0,5.612,1.59),(4.794,.122,2.831),oak)
    for j in range(31):
        m.box(((j-15)*.154,5.511,1.514),(.058,.292,2.985),walnut)
    with m.local((0,5.285,1.895),scale=(-1,1,1)):
        m.sign((0,0,0),'RIVWAY',.452,bulb,3.28,bold=True)
    table(f,.538,2.193,3.296,1.116,1.094,zinc)
    f.box((.538,2.193,.506),(3.165,1.047,1.026),ocean)
    for k in range(21):
        f.box((-.972+.147*k,1.668,.518),(.064,.044,.997),brass)
    monitor(f,.61,2.172,1.096,reverse=True)
    urn(f,-1.736,2.149,1.766,rng)

def suite(m,f,rng):
    art(m,0,5.642,1.934,1.871,.907,rng)
    m.box((0,5.359,.716),(3.763,.399,1.462),walnut,.135)
    m.box((0,4.247,.254),(2.315,2.16,.487),black,.073)
    m.box((0,4.247,.556),(2.32,2.16,.299),chalk,.089)
    m.box((0,3.891,.696),(2.39,1.571,.299),ivory,.091)
    for s in (-1,1):
        m.box((s*.566,4.852,.911),(1.051,.358,.559),ivory,.117,roll=-.501)
        hanging(m,1.58*s,4.853,1.628)
    with f.local((-.284,2.139,0)):
        sofa(f,sage,2.334)
    curtain(m,brick,.737)

def room(index):
    rng=Random(90214+index)
    m,f=Kit(),Kit()
    business=4<=index<9 or index in (10,11,12,14)
    wall=(chalk,ivory,ocean,shade(sage,1.196))[index%4] if not business else shade(chalk,.874)
    m.box((0,DEPTH+.05,1.5),(5.,.1,3.12),wall)
    m.box((0,2.8,3.066),(5.,5.89,.132),chalk)
    m.box((0,2.8,-.081),(5.,5.89,.154),walnut if not business else black)
    for s in (-1,1):
        m.box((s*2.46,2.85,1.5),(.12,5.91,3.1),shade(wall,.923))
        m.box((s*2.377,2.85,.068),(.041,5.74,.132),chalk)
        m.box((s*2.363,2.863,2.909),(.073,5.736,.168),chalk if not business else steel)
        if index not in (2,8,10,11,14):
            with m.local((s*2.392,2.866,1.831),yaw=-s*pi/2):
                art(m,0,0,0,1.477,1.082,rng)
    if business:
        for x in range(8):
            for y in range(10):
                m.box((x*.6-2.1,y*.6+.288,-.008),(.592,.592,.016),shade(zinc,rng.uniform(.71,.896)))
        for j in range(2):
            for s in (-1,1):
                m.box((s*1.199,1.28+2.987*j,2.967),(.579,1.411,.077),steel)
                m.box((s*1.199,1.28+2.987*j,2.92),(.52,1.344,.029),panel)
    else:
        for j in range(32):
            m.box((0,.1788*j+.076,-.02),(4.838,.176,.04),shade(oak,rng.uniform(.74,1.06)))
        if index<4:
            hanging(m,0 if index!=2 else -.169,3.2,2.17)
    if index<4: home(m,f,rng,index)
    elif index in (4,5,6,7,12): desks(m,f,rng,index)
    elif index in (8,10): retail(m,f,rng,index)
    elif index==9: coffee(m,f,rng)
    elif index in (11,14): plant_room(m,f,rng,index)
    elif index==13: vestibule(m,f,rng)
    elif index==15: suite(m,f,rng)
    else: raise ValueError(index)
    return m,f,business
