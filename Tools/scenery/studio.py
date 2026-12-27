"""The service bay is a separate kit mounted at the studio floor socket.
Coordinates and window stations match M_Workshop. All props and signage
share one finish atlas, so the complete room has one mesh section.
"""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import X,Y,Z,V,pi,cos,sin,TAU,export_variants,coat,shade

def paint(tint,rough=.5,metal=.14,glow=0.):
    return coat(tint,rough,metal,glow,slot='Studio')

oxide=paint(0x734233,.56,.47)
beam=paint(0x48545c,.49,.58)
shadow=paint(0x161e25,.69,.37)
dark=paint(0x242826)
zinc=paint(0x99a5a7,.29,.71)
steel=paint(0x7b8896,.42,.56)
tin=paint(0x506169,.36,.57)
alum=paint(0xccd2d2,.18,.8)
teal=paint(0x205064,.41,.49)
motor=paint(0x1a4961,.28,.59)
rubber=paint(0x101314,.83,.03)
sidewall=paint(0x343435,.54,.04)
pine=paint(0x9d6e3d,.56,.21)
safety=paint(0xe78c15,.42,.46,.035)
red=paint(0xb72916,.33,.37)
cream=paint(0xe3dbc2,.56,.12)
ice=paint(0xd3f3ff,.18,.26,1.83)
blue=paint(0x5999b2,.21,.25,.46)
led=paint(0xff9335,.3,.44,1.62)
canvas=paint(0xbbb5aa,.94,.035)

def rafters(m):
    for side in (-1,1):
        with m.local(scale=(1,side,1)):
            for x in (-10.5,-6.3,-2.1,2.1,6.3,10.5):
                # H columns on bolted shoes with separate cap plates.
                m.box((x,11.61,4.36),(.099,.49,8.65),beam)
                for y in (11.355,11.868):
                    m.box((x,y,4.32),(.35,.057,8.61),tin)
                m.box((x,11.61,.068),(.57,.76,.136),oxide,.024)
                m.box((x,11.61,7.69),(.46,.713,.106),beam)
                m.box((x,11.32,1.34),(.35,.026,.148),safety)
                for a in (-1,1):
                    for y in (11.36,11.85):
                        m.cylinder((x+a*.216,y,.152),.046,.054,zinc,6)
                m.beam((x,11.612,6.07),(x,9.3,8.4),.216,.198,beam)
                m.box((x,6,8.514),(.141,12,.35),beam)
                for h in (8.73,8.32):
                    m.box((x,6,h),(.355,12,.071),tin)
                for ox in (-.09,.09):
                    m.tube([(x+ox,11.31,5.44),(x+ox,11.14,5.62),
                       (x+ox,11.14,8.01),(x+ox,10.79,8.15),(x+ox,0,8.15)],.022,zinc)
            for z in (1.76,4.97,5.11,5.68,7.48):
                m.cylinder((0,11.12,z),.087 if z>5 else .053,27.69,oxide if z==5.11 else tin,10,X)
                for i in range(-5,6):
                    m.box((2.44*i,11.25,z),(.113,.46,.207),shadow)
            for y in (2.9,6.6,9.32):
                for x in (-10.5,-6.3,-2.1,2.1,6.3,10.5):
                    for xx in (x-1.38,x+1.38):
                        m.cylinder((xx,y,7.71),.009,1.57,shadow,6)
                    m.box((x,y,6.93),(3.184,.492,.119),tin,.049)
                    for d in (-.129,.129):
                        m.cylinder((x,y+d,6.854),.043,2.939,ice if y<5 else cream,8,X)
            for s in (-1,1):
                with m.local((0,0,0),yaw=s*pi/2):
                    m.tube([(11.62,13.46,1.74),(11.48,13.72,1.74),(3.7,13.72,1.74),
                            (3.51,13.72,1.56),(3.51,13.72,.05)],.051,oxide,10)

def wheels(m):
    # Two racks with hollow tyres, retaining lips and moulded trim.
    for x in (-1.65,1.65):
        for y in (-.386,.372):
            m.box((x,y,1.003),(.063,.065,2.006),oxide,.009)
            m.box((x,y,.038),(.153,.139,.076),zinc)
    for i in range(2):
        for y in (-.268,.268):
            m.box((0,y,.142+i*.921),(3.322,.097,.096),zinc)
        for j in range(9-i*2):
            x=-1.408+.333*j
            z=.413+.921*i
            profile=[(-.138,.234),(-.151,.282),(-.132,.343),(-.104,.359),
                     (.104,.359),(.132,.343),(.151,.282),(.138,.234),(-.138,.234)]
            m.lathe((x,0,z),X,profile,rubber,24)
            for d in (-.068,.068):
                m.cylinder((x+d,0,z),.36,.009,sidewall,24,X)
            if j%4==0:
                m.box((x,-.36,z),(.159,.014,.129),cream)
                m.box((x,-.37,z+.012),(.129,.007,.032),safety)
    m.box((0,.36,1.69),(3.34,.06,.19),oxide)

def cabinet(m,colour):
    m.box((0,0,.606),(1.58,.726,1.043),colour,.036)
    m.box((0,0,1.17),(1.65,.796,.081),pine,.021)
    m.box((0,-.353,.636),(1.504,.043,.921),shadow)
    for i in range(7):
        z=.239+i*.13
        m.box((0,-.383,z),(1.47,.052,.116),colour,.007)
        m.box((0,-.427,z+.04),(1.39,.036,.024),zinc)
    for x in (-.682,.682):
        for y in (-.27,.27):
            m.cylinder((x,y,.087),.087,.061,rubber,12,Y)
    for i in range(2):
        x=-.556+.178*i
        m.cylinder((x,.031,1.319),.063,.217,cream if i==1 else steel)
        m.cylinder((x,.031,1.457),.064,.063,red)
    m.box((.51,.047,1.293),(.348,.497,.166),teal,.025)
    m.box((.51,.047,1.367),(.351,.501,.034),alum)

def welder(m):
    m.box((0,0,.143),(.763,.676,.138),beam,.021)
    for x in (-.15,.15):
        m.cylinder((x,.17,.954),.123,1.502,red if x<0 else motor,12,bevel=.071)
        m.cylinder((x,.17,1.768),.046,.162,zinc)
        m.cylinder((x,.132,1.81),.081,.067,steel,16,Y)
        m.cylinder((x,.092,1.81),.067,.021,cream,16,Y)
        for z in (.582,1.364):
            m.cylinder((x,.17,z),.125,.079,beam)
        m.cylinder((x*2.15,.07,.151),.15,.083,rubber,12,X)
    for i in range(4):
        m.torus((.087,-.18+i*.052,1.191),Y,.293+.018*i,.022,rubber)
    m.box((0,-.154,.471),(.689,.437,.49),safety,.044)
    for i in range(6):
        m.box((0,-.382,.332+i*.039),(.582,.018,.016),shadow)
    m.cylinder((-.16,-.4,.642),.021,.061,led,8,Y)

def hoist(m):
    for x in (-1.81,1.81):
        m.box((x,0,.064),(.654,.742,.128),oxide,.028)
        m.box((x,0,1.947),(.352,.51,3.82),motor,.042)
        m.box((x,-.279,1.93),(.252,.064,3.817),shadow)
        m.cylinder((x,-.325,1.916),.041,3.705,steel,10)
        m.box((x,-.381,.642),(.411,.154,.861),motor,.024)
        m.box((x,-.445,1.513),(.298,.239,.419),beam,.022)
        for u in (-1,1):
            m.cylinder((x+.066*u,-.58,1.518),.044,.062,led if u==1 else red,8,Y)
            m.beam((x,-.295,.371),(x*.54,u*.991,.367),.143,.115,safety,.016)
            m.cylinder((x*.54,u*.991,.443),.115,.113,rubber)
        m.sign((x-.123,-.348,2.831),'R',.202,cream,.187,bold=True)
    m.box((0,0,3.947),(4.003,.295,.28),motor,.027)
    m.box((0,-.159,3.948),(3.198,.05,.069),ice)

def service_wall(m,span,doors):
    for i in range(-2,3):
        x=4.2*i
        if i in doors:
            # Insulated rolling shutters with recessed rails and pull chain.
            m.box((x,0,2.58),(4.011,.14,5.16),shadow)
            for h in range(24):
                z=.116+h*.206
                m.box((x,-.104,z),(3.882,.081,.182),shade(tin,.79+(.06 if h%3 else 0.)),.009)
                if h==8:
                    for j in range(5):
                        m.box((x+(j-2)*.737,-.156,z),(.654,.047,.121),shadow)
                        m.box((x+(j-2)*.737,-.182,z),(.638,.029,.104),blue)
            m.box((x,-.198,5.008),(4.104,.49,.472),beam,.046)
            for s in (-1,1):
                m.box((x+1.932*s,-.147,2.51),(.148,.133,5.02),zinc)
                m.box((x+1.905*s,-.247,.663),(.127,.101,1.326),safety)
            m.box((x,-.475,5.034),(2.758,.12,.062),ice)
            m.box((x,-.213,3.434),(1.117,.088,.831),shadow)
            m.sign((x,-.267,3.417),f'0{i+3}',.541,cream,.827,bold=True)
            m.tube([(x-1.705,-.307,4.824),(x-1.705,-.307,1.093),
                    (x-1.45,-.307,1.093),(x-1.45,-.307,4.824)],.016,alum)
        else:
            m.box((x,-.087,1.018),(4.155,.119,2.036),beam)
            for z in (.286,.539,1.754,1.953):
                m.box((x,-.161,z),(4.125,.043,.036),steel)
            for side in (-1,1):
                m.box((x+2.023*side,-.085,4.21),(.119,.18,8.42),oxide)
            if i%3==0:
                m.box((x,-.241,1.52),(2.311,.22,.078),shadow)
                m.box((x,-.364,1.495),(2.128,.043,.047),ice)
            for z in (2.011,4.684,5.05):
                m.box((x,-.179,z),(4.2,.185,.089),zinc if z<3 else beam)
        for u in (-1,1):
            m.beam((x,0,8.33),(x+1.974*u,-.073,5.42),.16,.168,beam)
    for s in (-1,1):
        m.box((s*(10.52+span)*.5,-.069,3.82),(span-10.5,.123,7.64),beam)
        for z in (.54,2.1,3.6,5.01):
            m.box((s*(10.52+span)*.5,-.174,z),(span-10.5,.096,.111),shadow)

def parts(m):
    # Open shelving with an ordered assortment of stock and small spares.
    for z in (.214,.857,1.49,2.123):
        m.box((0,0,z),(3.192,.752,.074),oxide)
    for x in (-1.56,0.,1.56):
        for y in (-.316,.336):
            m.box((x,y,1.106),(.076,.078,2.212),tin)
    for i in range(5):
        for j in range(3):
            if (i+j)%4==1: continue
            x=-1.184+i*.572
            z=.252+.638*j
            if j==1:
                for u in [-.187,0.,.187]:
                    m.cylinder((x+u,0,z+.179),.074,.358,zinc if i%2 else teal)
                    m.cylinder((x+u,0,z+.355),.061,.066,red)
            else:
                m.box((x,0,z+.191),(.494,.543,.378),pine if i%2 else teal,.01)
                m.box((x+.036,-.277,z+.162),(.102,.019,.079),cream)
                m.box((x-.083,-.273,z+.174),(.039,.009,.321),tin)
    m.box((.746,-.394,2.126),(.811,.043,.19),shadow)
    m.sign((.746,-.422,2.126),'FILTERS',.081,cream,.591,bold=True)

def showroom(m):
    rafters(m)
    for p,yaw,n,doors in [((0,11.953,0),0,13.96,(-1,0,1)),
                           ((0,-11.953,0),pi,13.96,(-1,0)),
                           ((13.94,0,0),-pi/2,11.96,(0,1)),
                           ((-13.94,0,0),pi/2,11.96,(-2,2))]:
        with m.local(p,yaw):
            service_wall(m,n,doors)
    for x,y,yaw,task in [
        (-8.34,10.46,-.041,wheels),(8.51,10.31,-.013,parts),
        (12.616,-6.94,-pi/2,wheels),(-12.617,-4.24,pi/2+.043,parts),
        (-11.738,7.078,pi*.384,hoist),(-6.453,-9.806,pi,hoist),
        (-7.58,8.98,.317,welder),(-12.21,1.436,pi*.517,welder),
        (11.972,5.74,-pi/2,welder),(6.544,-10.548,pi,parts)]:
        with m.local((x,y,0),yaw):
            task(m)
    for x,y,yaw,c in [(-12.19,-1.7,pi/2,red),(-12.086,.014,pi/2+.021,teal),
                    (-7.016,8.156,-.14,teal),(6.176,10.15,.28,red),
                    (11.293,-3.64,-1.81,oxide),(-8.291,-10.124,2.726,teal)]:
        with m.local((x,y,0),yaw):
            cabinet(m,c)
    # Removable rubber covers, pressure gauge and looped air hose.
    for side in (-1,1):
        with m.local((8.353*side,10.74*side,0),0 if side>0 else pi):
            m.box((0,0,1.29),(.423,.238,.669),red,.045)
            m.cylinder((0,-.131,1.437),.113,.098,tin,20,Y)
            m.cylinder((0,-.19,1.437),.092,.023,cream,24,Y)
            m.beam((0,-.209,1.437),(.063,-.209,1.478),.013,.012,red)
            m.tube([(.121,-.16,1.06),(.263,-.273,.451),(.552,-.434,.071),
                    (.683,-.932,.036),(.749,-1.617,.036),(.436,-1.882,.036),
                    (-.172,-1.708,.036),(-.53,-1.216,.036)],.031,rubber)
    for j in range(3):
        m.box((0,11.069,6.253+j*.433),(24,.429,.115),shadow)
    m.box((0,10.776,6.631),(7.06,.165,1.68),shadow)
    m.sign((0,10.661,6.637),'RIVWAY',.953,ice,5.712,bold=True)
    m.socket('Stage',(0,0,0))

if __name__=='__main__':
    export_variants('Studio',{'Showroom':(showroom,1)})
