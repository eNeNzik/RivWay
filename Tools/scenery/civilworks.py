"""Structural modules for bridge spans and tunnel portals, in metres.
The bridge deck and the floor at a bore share the origin of the road frame.
X follows traffic, +Y is the right shoulder, Z points up.
"""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import export_variants
from bridgeworks import BEAMS
from landmarks import LANDMARKS
from bores import TUNNELS
from plot_support import UNITS

ASSETS={**BEAMS,**LANDMARKS,**TUNNELS,**UNITS}
if __name__=='__main__':
    export_variants('Structures',ASSETS,sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ())
