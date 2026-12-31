#pragma once

#include "RoadSession.h"

namespace RivWay
{
// Sample the same clock for material, particles, wheel and point light.
// A newly visible wreck can enter at any age, including the cold state.
struct WreckMotion
{
    double age=0.,flame=0.,smoke=0.,charred=0.,sag=0.;
    double release=0.,travel=0.,tilt=0.,bounce=0.;

    static constexpr double EngineEnd(int model)
    {
        return model==2 || (model>=4 && model<=9) || model==14 || model==15 ||
               (model>=17 && model<=19) || model==29 ? -1. : 1.;
    }

    static WreckMotion At(double remaining)
    {
        WreckMotion m;
        const double t=Motorist::FireSeconds-Limit(remaining,0.,Motorist::FireSeconds);
        m.age=t;
        m.flame=Smooth(t/1.82)*Smooth((remaining-.55)/3.1);
        m.smoke=Smooth((t-.22)/2.26)*Smooth(remaining/2.2);
        m.charred=.25*Smooth(t/5.4)+.75*Smooth((t-.8)/(Motorist::FireSeconds-1.1));
        m.sag=.34*Smooth(t/.48)+.57*Smooth((t-.46)/.78)+.09*m.charred;
        m.release=Smooth((t-.22)/.56);
        m.travel=.65*m.release+.35*Smooth((t-.53)/1.14);
        // Short hop off the stub axle, then two diminishing rebounds.
        const auto arc=[t](double start,double duration)
        {
            const double u=Limit((t-start)/duration,0.,1.);
            return 4.*u*(1.-u);
        };
        m.bounce=6.2*arc(.36,.36)+2.1*arc(.72,.21)+.65*arc(.93,.11);
        m.tilt=19.*Smooth(t/.52)+71.*Smooth((t-.49)/.69)
            -12.*arc(1.18,.3)-4.*arc(1.48,.17)-1.3*arc(1.65,.09);
        return m;
    }
};
}
