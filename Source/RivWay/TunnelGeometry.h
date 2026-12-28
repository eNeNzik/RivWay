#pragma once
#include "BridgeKit.h"

namespace RivWay::Bores
{
using namespace Structures;
inline constexpr int Slices=50,Steps=18;
struct RingSample
{
    Socket inner,outer;
    Socket face[Steps+1]{};
};

// Mount the cut and the gate on the same tangent plane, including road
// pitch and roll. Only rock outside the coping is allowed to project
// towards the road. Both sides of a join use the same end ring.
inline RingSample SurveyRing(const Segment& s,bool end,bool mouth,int i)
{
    const Point p=end ? s.b : s.a;
    const auto join=end ? s.rightJoin : s.leftJoin;
    const double w=(end ? s.endWidth : s.startWidth)+1.4;
    const double a=Pi*Limit((i-1.)/(Slices-2),0.,1.);
    const double h=i==0 || i==Slices ? -3. : 3.9+5.6*std::sin(a);
    const double u=1.-2.*i/Slices;
    const auto crest=p+join*(u*TunnelRadius(p));
    const double bed=std::min(Ground(crest),Elevation(crest))-8.;
    const double blend=Smooth((1.-std::abs(u))*2.4);
    RingSample r;
    r.outer={crest,bed+(TunnelCrest(crest)-bed)*blend};
    if(!mouth)
    {
        // The road frame is banked. Raising a bare XY sample vertically
        // would bury half of each rib in the high wall on climbing bends.
        const Point along=join.normal()*(-1./join.length());
        const Placement shell{Prefab::TunnelRib,p,Surface(p,s.main()),along.heading(),Gradient(p,s.main())};
        r.inner=At(shell,0.,w*std::cos(a)*join.length(),h);
        return r;
    }
    const auto gate=GateFrame(s,end);
    const double nominal=gate.model==Prefab::TunnelGateWide ? 12.9 : 8.9;
    r.inner=At(gate,0.,nominal*std::cos(a)*(end ? -1. : 1.),h);
    const Point f=s.dir*(end ? -1 : 1);
    const double slope=f.dot(gate.grade),scale=1./std::hypot(1.,slope);
    const double cosUp=1./std::sqrt(1.+gate.grade.dot(gate.grade));
    const Point across=(f.normal()+gate.grade.normal()*slope)*(cosUp*scale);
    for(int k=0;k<=Steps;++k)
    {
        const double t=k/double(Steps);
        const auto b=r.inner.p+(r.outer.p-r.inner.p)*t;
        const double z=r.inner.z+(r.outer.z-r.inner.z)*t;
        const auto d=b-p;
        const double dz=z-gate.height;
        const double depth=(d.dot(f)+slope*dz)*scale;
        const double y=(d.dot(across)+dz*gate.grade.dot(across))/gate.sy;
        const double above=cosUp*(dz-d.dot(gate.grade));
        const double reveal=std::max(std::abs(y)-nominal-6.16,above-15.28);
        const double weather=Smooth((reveal-1.63)/6.83);
        const Point strata{y+above*.218+p.x*.811,above+.134*y+p.y*.918};
        const double ridge=Relief::Noise(strata*.127)*2.84+Relief::Noise(strata*.45)*1.38;
        const double face=(.986+.404*std::cos(above*.824+y*.356)+
                            .33*std::sin(above*1.88+y*.434))*Smooth(t*7.);
        // The cut recedes above the headwall and wraps forward beside
        // the flared approaches. Avoid a vertical tube of rock overhead.
        const double back=std::min(8.64,std::max(0.,above-12.89)*.564);
        const double side=std::min(9.88,std::max(0.,std::abs(y)-nominal-5.44)*.461);
        const double offset=(face-depth+weather*(ridge-side)+back)*scale;
        r.face[k]={b+f*offset,z+slope*offset};
    }
    r.face[0]=r.inner;
    r.outer=r.face[Steps];
    return r;
}
}
