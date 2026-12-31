"""Build the original RivWay wheel immobiliser in Blender.

Run blender -b --factory-startup --disable-autoexec -P Tools/parking_boot.py.
Import with Tools/scenery/import_world.py and RIVWAY_TASK=Vehicles ParkingBoot.
The pivot is the hub, +Y is outboard. Mount to the steering carrier without
wheel spin. Scale X/Z by radius / 34 cm, Y by tyre half-width / 12.5 cm.
"""
from math import cos, pi, sin
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent / 'scenery'))
from kit import Y, coat, export_variants


def finish(rgb, rough, metal=0.):
    return coat(rgb, rough, metal, slot='Coach', tile=.26)


yellow = finish(0xffbd0c, .29, .23)
ochre = finish(0xd68604, .36, .32)
steel = finish(0xa4aeb2, .24, .84)
brass = finish(0xc18b37, .28, .76)
case = finish(0x242a31, .37, .32)
rubber = finish(0x161b21, .74)
white = finish(0xf2f4eb, .27, .16)
red = finish(0xdc291c, .28, .24)


def stud(m, x, y, z, radius=.008):
    m.cylinder((x,y,z), radius*1.24, .003, case, 12, Y)
    m.cylinder((x,y+.004,z), radius, .007, steel, 6, Y)
    m.cylinder((x,y+.008,z), radius*.49, .002, rubber, 6, Y)


def jaw(m):
    # Both saddles reach around the tread below the axle, leaving the top
    # of the wheel free to move within the suspension arch. Fold around
    # the tyre shoulder without reaching into the inboard wheel tub.
    fine = not m.lod
    m.box((.297,.144,0), (.108,.022,.075), yellow, .005 if fine else 0)
    m.box((.346,.035,0), (.012,.236,.075), yellow, .004 if fine else 0)
    m.box((.341,-.092,0), (.031,.012,.075), ochre, .002 if fine else 0,yaw=1.17)
    m.box((.290,.130,0), (.071,.006,.068), rubber)
    m.box((.224,.169,0), (.230,.034,.048), yellow, .004 if fine else 0)
    m.box((.126,.169,0), (.151,.046,.060), ochre, .005 if fine else 0)
    m.box((.120,.192,0), (.163,.010,.065), yellow, .003 if fine else 0)
    # Reflective film and locking pins remain visible against the tyre.
    m.box((.281,.187,0), (.096,.003,.032), white)
    for i in (-1,0,1):
        x=.281+i*.029
        m.poly([(x+dx,.1895,z) for dx,z in
                ((-.013,-.016),(-.001,-.016),(.013,.016),(.001,.016))], red, Y)
    if fine:
        for side in (-1,1):
            m.box((.346,.032,side*.037), (.017,.221,.006), ochre, .002)
            m.box((.125,.197,side*.026), (.147,.005,.005), ochre)
        m.box((.335,-.09,0), (.023,.004,.061), rubber,yaw=1.17)
        for x in (.216,.228):
            m.cylinder((x,.187,0), .004, .003, case, 10, Y)
        m.box((.198,.170,0), (.014,.055,.065), case, .002)
        stud(m,.169,.198,0,.011)


def shield(m):
    # Rolled metal cover hides the wheel nuts. The seal is spaced off
    # the face of the rim so it also fits the protruding centre locks.
    origin=(0,0,0)
    if m.lod:
        profile=[(.149,.162),(.158,.162),(.181,.130),(.181,.019)]
        m.lathe(origin,Y,profile,yellow,20,cap=True)
        return
    m.lathe(origin,Y,[(.142,.150),(.142,.160),(.146,.163),(.151,.163),
                     (.151,.150),(.142,.150)], rubber,48)
    profile=[(.148,.157),(.148,.162),(.152,.166),(.157,.166),(.161,.161),
             (.161,.154),(.163,.151),(.176,.136),(.178,.132),(.178,.126),
             (.175,.122),(.175,.118),(.180,.113),(.181,.109),(.181,.022)]
    m.lathe(origin,Y,profile,lambda i,j: ochre if i in (0,9,10) else yellow,
            48,cap=True)
    for a in (0,.68,2.46,pi,1.57):
        stud(m,.144*cos(a),.17,.144*sin(a),.005)


def lock(m):
    fine=not m.lod
    m.box((0,.193,-.015),(.147,.044,.178),yellow,.009 if fine else 0)
    m.box((0,.216,-.016),(.116,.011,.142),case,.004 if fine else 0)
    m.cylinder((0,.229,-.039),.041,.021,ochre,28 if fine else 12,Y,.004 if fine else 0)
    m.cylinder((0,.242,-.039),.032,.008,steel,24 if fine else 10,Y)
    if fine:
        m.cylinder((0,.247,-.039),.024,.006,case,24,Y)
        m.cylinder((0,.249,-.039),.019,.007,brass,22,Y,.002)
        m.box((0,.253,-.039),(.005,.002,.023),rubber)
        m.cylinder((0,.254,-.033),.004,.002,rubber,12,Y)
        for x in (-.047,.047):
            for z in (-.073,.041):
                stud(m,x,.222,z,.005)
        # Recessed warning tab with a padlock pictogram.
        m.box((0,.223,.023),(.054,.004,.043),yellow,.001)
        m.box((0,.226,.018),(.028,.003,.018),case)
        m.tube([(.009*cos(i*pi/8),.227,.026+.010*sin(i*pi/8))
                for i in range(9)],.0026,case,6)
    # Bent carrying handle with a ribbed rubber grip.
    arc=5 if fine else 1
    path=[(-.057,.192,.053)]
    for side in (-1,1):
        for i in range(arc+1):
            a=(1.5-.5*side-i/arc)*pi/2
            path.append((side*.034+.023*cos(a),.192,.115+.023*sin(a)))
    path.append((.057,.192,.053))
    m.tube(path,.008,yellow,10 if fine else 5)
    m.box((0,.192,.138),(.075,.023,.023),rubber,.005 if fine else 0)
    if fine:
        for i in range(-3,4):
            m.box((i*.009,.192,.138),(.003,.025,.025),case)
        for side in (-1,1):
            m.cylinder((.057*side,.192,.08),.012,.017,case)


def boot(m):
    shield(m)
    for side in (-1,1):
        with m.local(scale=(side,1,1)):
            with m.local(pitch=.705):
                jaw(m)
    lock(m)
    assert min(v.z for v in m.vertices)>-.30
    assert max(v.z for v in m.vertices)<.18
    assert all(f[0].slot=='Coach' for f in m.data)


if __name__=='__main__':
    export_variants('Vehicles', {'ParkingBoot': (boot,2)})
