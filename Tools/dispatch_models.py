"""Blender background export for airborne patrol and deployable equipment.
Metres. Body points along X. Rotor hubs are local component origins.
"""
from pathlib import Path
from math import sin,cos,pi
import sys
tools=Path(__file__).resolve().parent
sys.path[:0]=[str(tools/'scenery'),str(tools/'autoshop')]
from kit import export_variants,X,Y,Z
from coach import finish,rubber,piano,chrome,metal,steel,trim,smoke

white=finish(0xdce3e7,.32,.33)
navy=finish(0x162239,.36,.45)
blue=finish(0x1558a4,.33,.32)
gold=finish(0xffca38,.32,.14)
lamp=finish(0xffad20,.27,.2,3)
red=finish(0xff3218,.26,.21,2)
led=finish(0x228cff,.22,.21,3)
glass=finish(0x173044,.14,.71)

def patrol(m):
    # Glazed nose, cockpit shell, belly and a tapered raised boom.
    m.lathe((0,0,0),X,[(-2.66,.31),(-2.12,.62),(-1.55,.89),(-.88,1.03),
        (.52,1.03),(1.23,.94),(1.95,.64),(2.23,.31),(2.31,.08)],white,40,True,.94)
    m.lathe((0,0,.14),X,[(.53,.94),(.9,1.),(1.31,.91),(1.78,.751),
        (2.07,.56),(2.3,.28),(2.35,.055)],glass,40,True,.81)
    m.lathe((0,0,-.49),X,[(-1.94,.27),(-1.18,.82),(.66,.91),(1.69,.71),(2.19,.24)],
            navy,36,True,.64)
    m.tube([(2.32,0,-.19),(2.38,0,.21),(2.09,0,.57),(1.45,0,.86),(.68,0,.98)],.041,white)
    m.lathe((0,0,.33),X,[(-7.46,.12),(-6.8,.17),(-2.05,.383),(-1.42,.49)],navy,24,True)
    m.box((-6.91,0,.92),(.73,.117,2.17),white,.05,pitch=-.29)
    m.box((-7.13,0,1.76),(.74,.139,.26),blue,.02,pitch=-.29)
    m.box((-6.04,0,.33),(.6,2.68,.091),navy,.036)
    m.cylinder((-7.18,0,2.02),.089,.112,red)
    for s in (-1,1):
        m.tube([(.6,s*.41,.93),(.87,s*.898,.48),(1.11,s*.989,-.14)],.044,white)
        for x in (-.66,.223):
            m.box((x,s*.972,.33),(.79,.082,.672),rubber,.037,roll=-s*.295)
            m.box((x,s*.994,.33),(.719,.09,.589),glass,.038,roll=-s*.295)
            m.box((x+.24,s*1.05,-.055),(.188,.04,.044),steel,.014)
        m.box((-.15,s*1.002,-.193),(1.97,.064,.142),blue,.018)
        for j in range(6):
            m.box((-.79+j*.16,s*1.04,-.201),(.148,.017,.135),gold if j%2 else navy)
        m.lathe((0,s*.387,.87),X,[(-1.87,.23),(-1.3,.348),(.22,.304),(.57,.155)],navy,27,True)
        m.cylinder((-1.89,s*.387,.87),.192,.04,piano,22,X)
        for j in range(9):
            m.box((-1.23+j*.083,s*.708,.896),(.034,.046,.214),steel,.011,pitch=.2)
        m.tube([(-2,s*1.13,-1.42),(1.54,s*1.13,-1.42),(1.88,s*1.13,-1.32),
                (2.07,s*1.13,-1.16)],.067,trim,14)
        for x in (-1.17,.92):
            m.tube([(x,s*.44,-.58),(x,s*1.017,-.91),(x,s*1.13,-1.4)],.061,steel,14)
        m.cylinder((-6.04,s*1.33,.34),.089,.139,red if s<0 else led)
        m.box((-.95,s*.851,.735),(.465,.111,.12),led,.022)
    m.cylinder((0,0,1.296),.124,.645,metal,20)
    for z in (1.26,1.447): m.cylinder((0,0,z),.302,.068,steel,24)
    m.cylinder((1.52,0,-.903),.239,.35,trim,22,bevel=.04)
    m.cylinder((1.743,0,-.967),.119,.136,chrome,23,X)
    m.cylinder((-6.95,0,1.06),.082,.65,steel,16,Y)

def rotor(m):
    m.cylinder((0,0,0),.309,.219,steel,24,bevel=.036)
    for j in range(4):
        a=j*pi/2.
        m.tube([(0,0,0),(.92*cos(a),.92*sin(a),0)],.071,metal,14)
        for distance,length,mat in [(3.01,4.84,trim),(5.48,.1,white),(5.68,.3,gold)]:
            m.box((distance*cos(a),distance*sin(a),0),(length,.294,.041),mat,.013,yaw=a,roll=.086)

def tail(m):
    m.cylinder((0,0,0),.152,.18,metal,16,Y)
    for j in range(5):
        a=j*2*pi/5
        for d,mat,length in [(.47,trim,.842),(.954,red,.13)]:
            m.box((d*cos(a),0,-d*sin(a)),(length,.035,.128),mat,.012,pitch=a)

def spikes(m):
    for j in range(24):
        y=(j-11.5)*.164
        m.box((0,y,.036),(.407,.158,.06),rubber,.013)
        m.box((0,y,.067),(.394,.068,.021),gold if j%2 else steel,yaw=(-1)**j*.424)
        for x in (-.126,.126):
            m.lathe((x,y,0),Z,[(.066,.041),(.194,.012),(.225,.002)],chrome,9,True)

def gate(m):
    m.box((0,0,.638),(.145,3.7,.424),white,.032)
    for x in (-.078,.078):
        for j in range(10):
            m.box((x,(j-4.5)*.36,.638),(.021,.165,.436),red,roll=.398)
    for s in (-1,1):
        m.box((0,s*1.45,.064),(.749,.405,.12),rubber,.038)
        m.box((0,s*1.45,.539),(.139,.157,.918),steel,.019)
        m.cylinder((0,s*1.45,1.04),.117,.159,lamp,16,bevel=.022)

export_variants('Vehicles',dict(Sparrow=(patrol,1),Rotor=(rotor,1),TailFan=(tail,1),
                                 SpikeMat=(spikes,1),RoadGate=(gate,1)))
