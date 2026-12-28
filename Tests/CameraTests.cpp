#include "../Source/RivWay/CameraRig.h"
#include <cassert>
#include <cstdio>

using namespace RivWay;
int main()
{
    CrashShot shot;
    shot.force=65;
    for(bool tracking:{false,true})
    {
        shot.tracking=tracking;
        for(int i=0;i<=180;++i)
        {
            shot.remaining=CrashShot::Duration*(1.-i/180.);
            shot.incoming={65,0};
            shot.side=1;
            const auto lens=CameraRig::Track(shot,0);
            // A spinning chassis cannot drag the lens in a circle.
            const auto turned=CameraRig::Track(shot,Pi);
            assert((turned.offset-lens.offset).length()<1.e-7);
            assert(turned.roll==lens.roll && turned.height==lens.height);
            assert(lens.offset.length()>400 && lens.fov>=60 && lens.fov<=80);
            if(tracking) assert(lens.offset.x<0);
            shot.side=-1;
            const auto opposite=CameraRig::Track(shot,0);
            assert(opposite.offset.x==lens.offset.x && opposite.offset.y==-lens.offset.y);
            assert(opposite.roll==-lens.roll);
            shot.side=1;
            shot.incoming={0,65};
            const auto north=CameraRig::Track(shot,0);
            assert((north.offset-lens.offset.normal()).length()<1.e-7);
        }
    }
    // Projected glyph height must grow monotonically on approach,
    // including where tunnel clearance caps the physical label size.
    for(bool covered:{false,true}) for(bool finish:{false,true})
    {
        double previous=0;
        for(int m=1050;m>=8;--m)
        {
            const double apparent=CameraRig::LegendSize(m,covered,finish)/m;
            assert(apparent>previous);
            previous=apparent;
        }
    }
    std::puts("Camera PASS: impact axis, roll, tracking shot and checkpoint perspective");
}
