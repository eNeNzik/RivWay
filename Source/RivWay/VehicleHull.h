#pragma once
#include "RoadMap.h"
#include <array>

// A support value is measured from the exact rig origin to a plane just
// touching a tyre or panel. Consecutive planes bound one bumper corner.
// All 13 bodies have separate low, door and mirror-height silhouettes.
namespace RivWay
{
struct Chassis
{
    int model=0;
    bool police=false;
};

namespace Body
{
using Limits=std::array<int,9>;
struct Measurements { int mirror; Limits sill,doors,full,bar; };
constexpr Measurements Shapes[]={
#include "BodyContour.inl"
};
constexpr Point Plane[]={
    {1,0},{.9238795325112867,.3826834323650898},{.7071067811865476,.7071067811865476},
    {.3826834323650898,.9238795325112867},{0,1},{-.3826834323650898,.9238795325112867},
    {-.7071067811865476,.7071067811865476},{-.9238795325112867,.3826834323650898},{-1,0}
};

struct Hull
{
    double reach[9]{};
    Point outline[8]{};
    static int Corner(Point local)
    {
        // Symmetry across the centre line. The quadrant identifies the
        // neighbouring pair of support planes without a trig function.
        const double x=std::abs(local.x),y=std::abs(local.y);
        const int k=y<x ? (y<x*.414213562373095 ? 0 : 1) : (x<y*.414213562373095 ? 3 : 2);
        return local.x<0 ? 7-k : k;
    }
    double Ahead(Point local) const
    {
        return outline[Corner(local)].dot({local.x,std::abs(local.y)});
    }
    void Fit(const Limits& bounds,const Limits& bar,bool police)
    {
        for(int i=0;i<9;++i) reach[i]=(police ? std::max(bounds[i],bar[i]) : bounds[i])*.001;
        for(int i=0;i<8;++i)
        {
            const auto a=Plane[i],b=Plane[i+1];
            const double determinant=a.normal().dot(b);
            outline[i]=(a.normal()*reach[i+1]-b.normal()*reach[i])*(1./determinant);
        }
    }
};
inline const Hull& Outline(Chassis car,double height)
{
    static const auto profiles=[] {
        std::array<std::array<Hull,6>,std::size(Shapes)> all{};
        for(size_t i=0;i<all.size();++i)
        {
            const auto& s=Shapes[i];
            for(int k:{0,3})
            {
                all[i][k].Fit(s.sill,s.bar,k>0);
                all[i][k+1].Fit(s.doors,s.bar,k>0);
                all[i][k+2].Fit(s.full,s.bar,k>0);
            }
        }
        return all;
    }();
    const unsigned id=unsigned(car.model)<profiles.size() ? unsigned(car.model) : 0;
    const int part=height<.373 ? 0 : height<Shapes[id].mirror*.001 ? 1 : 2;
    return profiles[id][part+(car.police ? 3 : 0)];
}
}
}
