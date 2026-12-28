"""Original coastal scenery for RivWay. Water is at Z=0 in local metres.
The jetty extends in +X from the shore. Vessels face +X. Only the four
floating craft and channel marker follow the wind at runtime.
"""
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from kit import export_variants
from shipyard import VESSELS
from tidal import ROCKS
from wharf import WHARF

ASSETS={**ROCKS,**WHARF,**VESSELS}

if __name__=='__main__':
    export_variants('Harbour',ASSETS,sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else ())
