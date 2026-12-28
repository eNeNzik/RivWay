#pragma once
#include "RoadSession.h"

namespace RivWay::CameraRig
{
// Centimetres relative to the simulated centre of mass. The viewing
// direction stays in the incoming velocity frame as the body spins.
struct Shot
{
    Point offset;
    double height,roll,fov;
};
inline Shot Track(const CrashShot& crash,double heading)
{
    const double seconds=Limit(crash.Time(),0.,CrashShot::Duration);
    const double speed=Limit(crash.force/90.,.23,1.);
    const double axis=crash.incoming.length()>1 ? crash.incoming.heading() : heading;
    const Point forward{std::cos(axis),std::sin(axis)};
    // Open low over the rear quarter, cut to a lateral tracking shot.
    const bool side=seconds>1.78 && !crash.tracking;
    const double slide=seconds-1.78;
    const double pull=1.-std::exp(-seconds*1.4);
    const double along=side ? 145.-slide*247. : -397.-88.*pull-121.*speed;
    const double across=side ? 481.+slide*64. : 226.+178.*pull;
    const double shake=crash.tracking ? 0. : std::sin(seconds*43)*2.7*std::exp(-4*seconds);
    return {forward*along-forward.normal()*(across*crash.side),
            side ? 132.-slide*76. : -40.+117.*pull,
            crash.side*((side ? -2. : 6.*(1.-pull))+shake),
            side ? 63. : 68.+11.*pull};
}

// The 1/r projection dominates this small allowance for distant legibility.
inline double LegendSize(double range,bool covered,bool finish)
{
    return std::min(covered ? 1.6 : 9.,(.86+.018*range)*(finish ? 1.25 : 1.));
}
}
