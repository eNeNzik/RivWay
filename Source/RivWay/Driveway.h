#pragma once
#include "RoadMap.h"
#include <array>

namespace RivWay
{
struct DistrictPost { int key; double x,y,heading; };
constexpr DistrictPost PolicePosts[]={
    {0,817.367615,805.033666,0.69563},
    {10,337.719241,129.26825,2.88072},
    {11,1106.489767,229.608836,-0.5947},
    {12,111.830867,733.377406,2.31941},
    {40,1328.899509,802.679777,-0.73126},
    {41,815.926499,140.543373,0.19451},
    {42,210.532406,823.621382,-2.75642},
    {43,1167.935556,491.853863,-0.75621},
    {44,1378.287285,389.196805,1.2939},
    {45,750.170088,464.66008,-0.39412},
    {46,181.024126,256.615758,2.56166},
    {47,1129.517581,840.500477,-3.11783},
    {48,519.892972,496.268659,-2.21149},
    {49,908.608891,383.691181,-2.92441},
    {50,1438.909136,237.547828,1.30956},
    {51,495.508464,833.31798,0.59086},
};
constexpr DistrictPost Hideouts[]={
    {0,767,725,0},
    {10,320.098436,183.686029,.48663},
    {11,1193,177,-.4},
    {12,86.200020,627.704288,-.88379},
    {40,1436.751,775.364,-3.1354},
    {41,794.604,53.84,-3.0087},
    {42,365.225,890.078,-0.5648},
    {43,1076.092,525.728,3.1057},
    {44,1480.6,413.196,0.7967},
    {45,684.592,387.856,2.0023},
    {46,52.051,287.407,0.6577},
    {47,1041.652,889.772,-0.7133},
    {48,358.996,487.212,2.7113},
    {49,947.555,267.947,0.4636},
    {50,1439.063,122.136,1.5653},
    {51,585.223,854.028,-0.906},
};
static_assert(std::size(Hideouts)==std::size(PolicePosts));

// The sloped entries and the wheel stops are used for both rendering and
// contact. The road stays open for turning out in either travel direction.
struct Driveway
{
    Point origin,forward;
    int side;
    double depth;
    // World-space plane of the prefabricated slab. The running apron
    // follows the road, then meets this plane in front of the wheel stop.
    Point front{},grade{};
    double height=0;
    static constexpr double Mouth=10.45,Flat=5.82;
    double Along(Point p) const { return (p-origin).dot(forward); }
    double Extra(double x) const { return depth*Smooth((Mouth-std::abs(x))/(Mouth-Flat)); }
    double Floor(Point p) const { return height+(p-front).dot(grade); }
    double Clearance(Point p,const RoadHit& road,Point& normal) const
    {
        if(road.distance<.001 || (p-road.centre).dot(forward.normal())<0)
            return road.railClearance(p,&normal);
        // Evaluate the width at the actual contact point. At the edge of a
        // bend its projection onto the centreline can be a metre away.
        const double x=Along(p);
        const double t=Limit((Mouth-std::abs(x))/(Mouth-Flat),0,1);
        const double slope=(x<0 ? 1. : -1.)*depth*6*t*(1-t)/(Mouth-Flat);
        const Point gradient=(p-road.centre)*(1/road.distance)-forward*slope;
        const double scale=1/std::max(.001,gradient.length());
        normal=gradient*scale;
        return (road.halfWidth+Extra(x)-road.distance)*scale;
    }
};
inline const auto& DistrictLots()
{
    struct Lots
    {
        std::array<Driveway,std::size(Hideouts)*2> lots{};
        std::vector<const Driveway*> index;
        Lots():index(Roads().size(),nullptr)
        {
            int n=0;
            for(bool patrol:{false,true})
            for(const auto& site:patrol ? PolicePosts : Hideouts)
            {
                const auto road=Nearest(MapPosition(site.x,site.y));
                const auto line=Point{std::cos(site.heading),std::sin(site.heading)};
                const int side=road.dir.dot(line)<0 ? -1 : 1;
                auto& lot=lots[n++];
                lot={road.centre,road.dir*side,side,patrol ? 3.05 : 4.42};
                lot.front=lot.origin+lot.forward.normal()*(road.halfWidth+1.06);
                lot.grade=Gradient(lot.front,road.main());
                lot.height=Surface(lot.front,road.main())-.025;
                for(const auto& s:Roads())
                {
                    if(road.segment->route!=s.route) continue;
                    const Point d=s.project(lot.origin)-lot.origin;
                    if(d.dot(d)<26*26) index[&s-Roads().data()]=&lot;
                }
            }
        }
    };
    static const Lots all;
    return all;
}
inline const Driveway* DrivewayAt(const Segment& segment)
{
    return DistrictLots().index[&segment-Roads().data()];
}
}
