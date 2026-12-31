"""Generate the RivWay fleet, including component rigs and four body LODs.
Run Blender in the background. Pass -- Challenger WheelChallenger for a single car / rim.
All intermediate files are kept beneath Saved/Scenery/Vehicles.
"""
from functools import partial
from pathlib import Path
import sys
toolkit=Path(__file__).resolve().parent
sys.path[:0]=[str(toolkit/'scenery'),str(toolkit/'autoshop')]
from kit import export_variants
from coach import Coach,FRAMES,DESIGNS
from loft import fit_ends
from shell import hull,canopy
from occupants import torso,full_face,town_head,arm,glove
from aero import aero
from commuter import finish_body
from vents import vents
from fascia import fascia
from lamps import lighting
from cabin import interior,steering,pointer
from rims import wheel,brake,police_light,police_guard
from resurface import wrap

def body(m,name,enhanced=False):
    if enhanced and name=='F8':
        from f8_tributo import Tributo
        c=Tributo(m,name)
    else:
        c=Coach(m,name)
    hull(c)
    canopy(c)
    interior(c)
    if enhanced:
        import cabin_upgrade
        cabin_upgrade.enhance(c)
    if c.civil:
        finish_body(c)
        if enhanced:
            import civil_upgrade
            civil_upgrade.enhance(c,wrapped=False)
        wrap(c)
        return
    if enhanced and name=='F8':
        c.fittings()
    else:
        lighting(c)
        fascia(c)
        vents(c)
    aero(c)
    if name in DESIGNS and name!='GT3':
        DESIGNS[name].detail(c)
    if enhanced and name!='F8':
        import trim_upgrade
        trim_upgrade.enhance(c)
    fit_ends(c)
    wrap(c)

def wheel_id(name):
    return 'Wheel'+name

def models():
    sys.path.insert(0,str(toolkit))
    from parking_boot import boot
    recipes={n:(partial(body,name=n),4) for n in FRAMES}
    recipes.update({wheel_id(n):(partial(wheel,name=n),4) for n in FRAMES})
    recipes.update({'Caliper':(brake,2),'Yoke':(partial(steering,race=True),2),
                    'Steering':(partial(steering,race=False),2),'Pointer':(pointer,2),
                    'Patrol':(police_light,2),'NudgeBar':(police_guard,2),'ParkingBoot':(boot,2)})
    recipes.update({'Pilot':(partial(torso,race=True),2),'Commuter':(partial(torso,race=False),2),
                    'RaceLid':(full_face,2),'Cap':(town_head,2),'Glove':(glove,2),
                    'UpperArm':(partial(arm,lower=False),2),'Forearm':(partial(arm,lower=True),2)})
    return recipes

if __name__=='__main__':
    picks=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ()
    recipes=models()
    assert set(picks)<=set(recipes),set(picks)-set(recipes)
    export_variants('Vehicles',recipes,picks)
