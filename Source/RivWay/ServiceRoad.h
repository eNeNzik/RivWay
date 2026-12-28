#pragma once
#include "Driveway.h"
#include "RoadMargin.h"
#include <array>

namespace RivWay
{
// A bay is oriented so the service road is always on its right. The two
// mouths stay open to either direction of travel. Dimensions are in metres.
struct ServiceBay
{
    Point origin,forward;
    int side;
    double edge;
    static constexpr double Reach=110,Full=43,Width=11,Divider=23;
    static constexpr double PumpHalf=8.38,Drums=1.65,DrumOffset=.839;
    Point At(double along,double across) const { return origin+forward*along+forward.normal()*across; }
    Point Pump() const { return At(0,edge+6); }
    double Along(Point p) const { return (p-origin).dot(forward); }
    double Extra(Point p) const { return Width*Smooth((Reach-std::abs(Along(p)))/(Reach-Full)); }
    Point Fence(double x) const { return At(x,edge+.95); }
    double Clearance(Point p,const RoadHit& road,Point& normal) const
    {
        // Follow the flared shoulder, then resolve against the nearest
        // point of the rounded divider, including its two exposed ends.
        const Point right=forward.normal();
        double x=Along(road.centre);
        double across=(p-road.centre).dot(right);
        if(across<0) return road.railClearance(p,&normal);
        const double t=Limit((Reach-std::abs(x))/(Reach-Full),0.,1.);
        const double slope=(x<0 ? 1. : -1.)*Width*6*t*(1-t)/(Reach-Full);
        const double scale=1/std::sqrt(1+slope*slope);
        const double outer=(road.halfWidth+Width*Smooth(t)-road.distance)*scale;
        normal=(road.dir.normal()*side-forward*slope)*scale;
        const Point to=Fence(Limit(Along(p),-Divider,Divider))-p;
        const double distance=to.length();
        if(distance-.24>=outer) return outer;
        normal=distance>.0001 ? to*(1/distance) : right;
        return distance-.24;
    }
};

// Surveyed on open road sections, away from junctions and elevated decks.
// Indices match the original stations so saved destinations remain valid.
constexpr int StationCount=44;
inline const std::array<ServiceBay,StationCount>& ServiceBays()
{
    static const auto bays=[] {
        constexpr struct { double x,y; int side; } sites[]={
            {442.46711,832.78473,-1}, {766.43883,788.86238,-1}, {1084.47463,849.23495,-1},
            {1375.98855,774.95155,-1}, {1479.41942,532.07750,-1}, {1482.72475,253.44867,-1},
            {1236.89989,40.73001,-1}, {908.16697,96.06007,-1}, {599.31741,114.32073,-1},
            {280.16345,107.40141,-1}, {119.54714,206.17316,-1}, {949.53835,646.23604,1},
            {182.60257,534.59982,1}, {531.31890,164.15264,-1}, {582.59439,357.36221,-1},
            {1435.19594,376.34998,-1}, {1068.76553,629.12399,1}, {1011.90948,394.39044,-1},
            {1322.21636,704.97695,-1}, {516.22390,679.54502,1}, {153.37547,781.94544,-1},
            {1240.83769,451.73256,-1}, {780.26502,335.08932,-1}, {1051.32527,288.74901,-1},
            {311.77470,278.28190,-1}, {754.18459,578.17468,-1}, {63.27169,380.89962,-1},
            {325.22194,754.20056,1}, {1375.36307,87.56775,-1}, {766.35868,145.76255,1},
            {931.98851,823.84072,-1}, {427.78149,44.33288,-1}, {412.46737,476.77443,-1},
            {250.06005,257.17070,1}, {905.45562,238.99634,-1}, {1209.90539,891.83512,-1},
            {622.64546,564.26474,-1}, {621.07429,784.25437,-1}, {1041.87602,91.77221,-1},
            {507.84992,343.52943,1}, {849.70856,449.63340,1}, {74.46143,567.79618,-1},
            {1361.95798,505.75776,1}, {1186.10850,695.65853,1},
        };
        static_assert(sizeof(sites)/sizeof(sites[0])==StationCount);
        std::array<ServiceBay,StationCount> out{};
        int n=0;
        for(const auto& site:sites)
        {
            const auto road=Nearest(MapPosition(site.x,site.y));
            out[n++]={road.centre,road.dir*site.side,site.side,road.halfWidth};
        }
        return out;
    }();
    return bays;
}

inline const ServiceBay* ServiceAt(const Segment& s)
{
    // Indexed by the same segment as DrivingRoad. This runs at every contact
    // sample, so no spatial scan should be needed during a drive.
    static const auto index=[] {
        std::vector<const ServiceBay*> result(Roads().size(),nullptr);
        for(const auto& bay:ServiceBays())
        {
            const int route=Nearest(bay.origin).segment->route;
            for(const auto& road:Roads())
            {
                if(road.route!=route) continue;
                const Point d=(road.a+road.b)*.5-bay.origin;
                if(d.dot(d)<126*126) result[&road-Roads().data()]=&bay;
            }
        }
        return result;
    }();
    return index[&s-Roads().data()];
}
inline Point BayEdge(const Segment& s,int side,bool end)
{
    const auto* bay=ServiceAt(s);
    Point p=s.edge(side,end);
    if(!bay || bay->side!=side) return p;
    return p+(end ? s.rightJoin : s.leftJoin)*(side*bay->Extra(end ? s.b : s.a));
}
inline const Margin::Profile& EdgeOf(const Segment& s,int side)
{
    static const auto all=Margin::Survey([](const Segment& piece) {
        return ServiceAt(piece)!=nullptr || DrivewayAt(piece)!=nullptr;
    });
    return all[&s-Roads().data()][side>0];
}

inline Point MarginEdge(const Segment& s,int side,bool end)
{
    return BayEdge(s,side,end)+(end ? s.rightJoin : s.leftJoin)*(side*EdgeOf(s,side).Run(end ? 1. : 0.));
}
// Intersect the same A0-B1 diagonal as the triangles in IslandMesh. A
// linear height along the centreline can leave grass in the air when a
// high bank tapers down to a flat approach in one road segment.
inline GroundPatch BankSurface(const Segment& s,int side,Point p)
{
    const auto& profile=EdgeOf(s,side);
    const auto a=MarginEdge(s,side,false),b=MarginEdge(s,side,true);
    const auto na=s.leftJoin*side,nb=s.rightJoin*side;
    auto beyond=[&](double d) {
        const auto start=a+na*d;
        return (b+nb*d-start).normal().dot(p-start)*side>0;
    };
    double inner=0,outer=3.5;
    if(profile.Raised())
    {
        if(beyond(1.81)) inner=1.81;
        else if(beyond(.81)) { inner=.81; outer=1.81; }
        else outer=.81;
    }
    const auto start=a+na*inner,finish=b+nb*outer;
    const auto diagonal=finish-start;
    const bool outside=diagonal.normal().dot(p-start)*side>0;
    const auto corner=outside ? a+na*outer : b+nb*inner;
    const auto leg=corner-start;
    const double z0=Surface(start,s.main())+profile.Bed(0,inner);
    const double z1=Surface(finish,s.main())+profile.Bed(1,outer);
    const double z2=Surface(corner,s.main())+profile.Bed(outside ? 0 : 1,outside ? outer : inner);
    const double det=diagonal.normal().dot(leg);
    if(std::abs(det)<.000001) return {z0,{}};
    const auto grade=(diagonal.normal()*(z2-z0)-leg.normal()*(z1-z0))*(1./det);
    return {z0+(p-start).dot(grade),grade};
}

inline double MarginAt(const RoadHit& hit,Point p)
{
    const auto& s=*hit.segment;
    const int side=(p-hit.centre).dot(s.dir.normal())>0 ? 1 : -1;
    return EdgeOf(s,side).Run(Limit((hit.centre-s.a).dot(s.dir)/s.length,0,1));
}

// Amount of tyre contact with gravel or turf, excluding stations, junction
// tapers and bridge decks. Used by the common player and bot tyre model.
inline double ShoulderLoad(const RoadHit& hit,Point p)
{
    const double offset=hit.distance-hit.halfWidth;
    if(offset<-.73 || MarginAt(hit,p)<.16) return 0.;
    return Smooth((offset+.73)/1.92);
}

inline double Clearance(const RoadHit& road,Point p,Point& outward)
{
    if(road.distance>road.halfWidth-2.5)
    {
        if(const auto* bay=ServiceAt(*road.segment)) return bay->Clearance(p,road,outward);
        if(const auto* entry=DrivewayAt(*road.segment)) return entry->Clearance(p,road,outward);
        const auto& s=*road.segment;
        const int side=(p-road.centre).dot(s.dir.normal())>0 ? 1 : -1;
        const auto& rim=EdgeOf(s,side);
        if(rim.Loose())
        {
            const Point a=s.edge(side,false)+s.leftJoin*(side*rim.start);
            const Point b=s.edge(side,true)+s.rightJoin*(side*rim.end);
            const Point wall=b-a;
            outward=wall.normal()*(side/std::max(.001,wall.length()));
            return (a-p).dot(outward);
        }
    }
    return road.railClearance(p,&outward);
}

// Last resort for a bad spawn or external pose beyond a solid boundary.
// A service apron is wider than a regular lane and must remain valid.
inline bool BeyondBoundary(const RoadHit& road,Point p)
{
    if(road.distance>RecoveryDistance) return true;
    if(road.distance<=road.halfWidth+5.8) return false;
    Point n;
    return Clearance(road,p,n)<-5.8;
}
}
