#pragma once
#include "IslandTowns.h"
#include "ServiceRoad.h"

namespace RivWay::Shore
{
enum class Water { Sea, Reservoir, Stream };

inline double Level(Water body,Point p)
{
    if(body==Water::Sea) return SeaLevel;
    if(body==Water::Reservoir) return LakeLevel;
    return RiverLevel(p);
}

// Locate the waterline on the actual, triangulated bed instead of assuming
// that either side follows a circle, spline or constant river width.
inline bool Edge(Water body,Point wet,Point dry,Point& edge)
{
    if(Ground(wet)>=Level(body,wet) || Ground(dry)<=Level(body,dry)) return false;
    for(int i=0;i<11;++i)
    {
        const Point q=(wet+dry)*.5;
        if(Ground(q)<Level(body,q)) wet=q;
        else dry=q;
    }
    edge=(wet+dry)*.5;
    return true;
}

inline bool Available(Point p,double size)
{
    const auto h=Nearest(p);
    return h.distance>h.halfWidth+size+5 && !WithinSite(p,size+3) &&
           !TownPlan::Settlements().Occupied(p,size+2);
}
}
