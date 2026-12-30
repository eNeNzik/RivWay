#pragma once
#include "DriveModel.h"

namespace RivWay
{
// Coordinates in centimetres along a tailpipe's local axis. Parcels are
// sampled by absolute age so a hitch never leaves gaps in a hot exhaust.
struct BoostPlume
{
    static constexpr int Parcels=11, Sparks=3;
    struct Sample
    {
        double axial,lateral,rise,radius,opacity;
    };
    double intensity=0;
    void Update(bool active,double dt)
    {
        intensity+=((active ? 1. : 0.)-intensity)*(1.-std::exp(-(active ? 56. : 27.)*dt));
        if(!active && intensity<.006) intensity=0.;
    }
    static double Pulse(double time,double phase)
    {
        return .91+.08*std::sin(31.*time+phase)+.065*std::sin(64.*time+phase*.7);
    }
    Sample Gas(double time,double phase,double speed,double slip,int index,bool spark=false) const
    {
        const double stream=phase+index*2.39996;
        const double travel=time*(spark ? 6.8+.37*index : 11.4)+phase*.37+
            index/double(spark ? Sparks : Parcels);
        const double u=travel-std::floor(travel);
        const double wind=Limit(speed/95.,0.,1.);
        const double burn=Pulse(time-.086*u,phase)*intensity;
        const double length=(spark ? 84.+56.*wind : 46.+36.*wind)*(.54+.46*burn);
        const double tail=1.-u;
        const double scatter=(spark ? 13. : 3.8)*u*u;
        const double frequency=stream+time*10.+5.*u;
        const double cross=-length*std::sin(slip)*u*u*.48;
        // The incandescent core flares at the lip, then narrows and
        // breaks up. The airflow flattens the rising plume at speed.
        const double core=(3.4+2.1*std::sin(Pi*std::min(1.,u*1.85)))*(1.-.58*u*u);
        return {1.2+length*u*(1.13-.13*u),cross+scatter*std::sin(frequency),
                (4.4-2.7*wind)*u*u+scatter*.6*std::cos(frequency*1.14),
                (spark ? .52+.61*tail : core)*(.6+.4*intensity),
                Limit(burn*tail*(spark ? .83 : .57+.28*tail),0.,1.)};
    }
};
}
