#pragma once
#include "Waterline.h"

namespace RivWay::Shore
{
// Estimate the water horizon in metres using the same sampled ground as
// the island mesh. A nearby ridge can hide a whole basin. Distant open
// sea always has a chance to clear a low coast at a shallow angle.
struct Sight
{
    Point origin,forward;
    double height,halfAngle;
    template<class Land,class SurfaceAt>
    bool Clear(double reach,Land land,SurfaceAt water,bool horizontal) const
    {
        constexpr int half=9;
        for(int k=0;k<=half*2;++k)
        {
            const int spoke=(k+1)/2*(k%2 ? 1 : -1);
            const double yaw=halfAngle*double(spoke)/half;
            const auto dir=forward*std::cos(yaw)+forward.normal()*std::sin(yaw);
            double horizon=-1.e6;
            for(double d=2.;d<=reach;d+=Limit(.046*d,5.,41.))
            {
                const auto point=origin+dir*d;
                const double bed=land(point);
                // Allow for waves and samples falling between narrow coves.
                const double surface=water(point,bed);
                if(surface>bed-.21 && surface<height+.45 &&
                   surface+.53>=height+d*horizon) return true;
                horizon=std::max(horizon,(bed-height-.68)/d);
                if(horizontal && horizon>.001) break;
            }
        }
        return false;
    }
    bool Visible(Water body) const
    {
        const auto ground=[](Point p) { return Ground(p); };
        if(body==Water::Sea)
            return Clear(3200.,ground,[](Point,double){ return SeaLevel; },true);
        if(body==Water::Reservoir)
            return Clear(775.+LakeRadius*2.+154.,ground,[](Point p,double z) {
                return z<LakeLevel+.21 && LakeDistance(p)<LakeRadius+130. ? LakeLevel : z-1.;
            },true);
        return Clear(881.,ground,[](Point p,double z) {
            if(RiverDistance(p)>173.) return z-1.;
            const double f=RiverLevel(p);
            return f>SeaLevel ? f : z-1.;
        },false);
    }
};
}
