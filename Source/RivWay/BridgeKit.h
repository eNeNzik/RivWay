#pragma once
#include "SceneryKit.h"
#include "RoadEdges.h"

namespace RivWay::Structures
{
inline constexpr Point Pylons[]={MapPosition(407,191),MapPosition(435,191)};

// The anchor is on the running surface. Rotate structural spans along the
// grade, while piles and piers are always plumb, even on an approach ramp.
inline Placement Span(Prefab model,const Segment& s,double half)
{
    const double a=Surface(s.a,s.main()),b=Surface(s.b,s.main());
    const double slope=(b-a)/s.length;
    const Point mid=(s.a+s.b)*.5;
    return {model,mid,.5*(a+b),s.dir.heading(),s.dir*slope,std::hypot(s.length,b-a)/12.,
            (.5*(s.startWidth+s.endWidth)+half)/(RoadHalf+half),1.};
}

// Same X/Z orthonormal frame as the static mesh in Unreal. A support
// belongs under the actual bearing socket, not the plan view of a sloped
// carriageway. Both grade and crossfall contribute to its XY displacement.
struct Socket { Point p; double z; };
inline Socket At(const Placement& deck,double x,double y,double z)
{
    const Point f{std::cos(deck.heading),std::sin(deck.heading)};
    const Point g=deck.grade;
    const double slope=f.dot(g),along=1./std::hypot(1.,slope);
    const double vertical=1./std::sqrt(1.+g.dot(g));
    const Point run=f*(along*deck.sx);
    const Point cross=(f.normal()+g.normal()*slope)*(along*vertical*deck.sy);
    const Point offset=run*x+cross*y;
    return {deck.position+offset-g*(vertical*z*deck.sz),deck.height+g.dot(offset)+vertical*z*deck.sz};
}

struct FanCable
{
    double x,y,z,headX,headY,headZ,sag;
};
inline constexpr FanCable Fan[]={
#define RIV_STAY(...) {__VA_ARGS__},
#define RIV_ARCH(...)
#include "LandmarkProfiles.inl"
#undef RIV_STAY
#undef RIV_ARCH
};
struct ArchFrame { double support,centre,rib,rise; };
#define RIV_STAY(...)
#define RIV_ARCH(...) inline constexpr ArchFrame Arch{__VA_ARGS__};
#include "LandmarkProfiles.inl"
#undef RIV_STAY
#undef RIV_ARCH

template<class Emit> void Landmarks(Emit& emit)
{
    for(auto p:Pylons)
    {
        const auto road=Nearest(p);
        if(road.segment->kind!=RoadKind::LakeBridge || road.distance>=.5) continue;
        const Placement tower{Prefab::LunaPylon,road.centre,Surface(road.centre,false),road.dir.heading()};
        emit(tower);
        for(double along:{-1.,1.}) for(double side:{-1.,1.}) for(const auto& cable:Fan)
        {
            const auto toe=At(tower,cable.x*along,cable.y*side,cable.z);
            const auto head=At(tower,cable.headX*along,cable.headY*side,cable.headZ);
            const double run=(head.p-toe.p).length();
            const auto direction=(head.p-toe.p)*(1./run);
            // Tangent of the sagging cable, evaluated at its bottom socket.
            const auto grade=direction*((head.z-toe.z-cable.sag)/run);
            emit(Placement{Prefab::StayDamper,toe.p,toe.z,direction.heading(),grade,
                           1.,1.,1.,tower.position,tower.height});
        }
    }
    // Moving or removing the upper crossing in the road editor must not
    // leave a freestanding arch. Require all four seats and a level deck.
    const double z=Surface(CityHub,true);
    for(double x:{-Arch.support,Arch.support}) for(double y:{-Arch.centre,Arch.centre})
    {
        const auto p=CityHub+Point{x,y};
        const auto road=Nearest(p,-1,false,1);
        if(!(road.segment && road.segment->sharedDeck()) ||
           ((road.segment->a+road.segment->b)*.5-p).length()>.001 ||
           std::abs(Surface(p,true)-z)>.001) return;
    }
    emit(Placement{Prefab::SkyArch,CityHub,z,0.});
}

inline Placement Survey(const Segment& s)
{
    auto span=Span(Prefab::Girder,s,0.);
    const auto cross=s.dir.normal();
    auto rise=[&](bool end) {
        const auto a=s.edge(-1,end),b=s.edge(1,end);
        return (Surface(b,s.main())-Surface(a,s.main()))/(b-a).dot(cross);
    };
    span.grade=span.grade+cross*(.5*(rise(false)+rise(true)));
    return span;
}

inline constexpr double Lift=4.20,SeatY=4.106,SeatZ=-4.782;
inline bool PierClear(const Segment& s,Point p)
{
    auto alt=Nearest(p,s.route);
    if(alt.distance>=24) return true;
    if(!s.carriageway() || !alt.segment->bridge() ||
        std::abs(Surface(p,s.main())-Surface(alt.centre,alt.main()))>1.53) return false;
    // A merging ramp on the same level can share a support. A lower
    // deck or a separate ground-level road still needs full clearance.
    const auto other=Nearest(p,s.route,false,int(!s.main()));
    return other.distance>=24 ||
        (other.segment->bridge() && std::abs(Surface(p,s.main())-Surface(other.centre,other.main()))<1.53);
}

template<class Emit> void Pier(const Placement& span,Emit& emit)
{
    using enum Prefab;
    auto head=span;
    head.model=PierCap;
    head.sx=1.;
    emit(head);
    for(int side:{-1,1})
    {
        const auto socket=At(head,0,side*SeatY,SeatZ);
        const auto p=socket.p;
        const double angle=head.heading+(side>0 ? 0. : Pi);
        const Point f{std::cos(angle),std::sin(angle)};
        const auto out=f.normal();
        const double bed=std::min({Ground(p),Ground(p+out),Ground(p-out),
            Ground(p+f*1.2),Ground(p-f*1.2)});
        const double depth=std::max(3.18,socket.z-bed+1.21);
        const double toe=socket.z-depth;
        const int lifts=std::max(1,int(std::round(depth/Lift)));
        const double step=depth/lifts,ratio=step/Lift;
        // The shaft is assembled from repeated concrete lifts with plumb
        // joints. Its width, top seat and footing never scale with height.
        auto fixed=[&](Prefab model,Point centre,double z,double scale=1.) {
            emit(Placement{model,centre,z,angle,{},1.,1.,scale,head.position,head.height});
        };
        fixed(PierHead,p,socket.z);
        fixed(PierFoot,p,toe);
        double water=-1.e6;
        if(LakeDistance(p)<LakeRadius+87.) water=LakeLevel;
        else if(RiverDistance(p)<158.) water=Surface(p,false)-14.;
        const bool wet=water>bed+.36 && water<socket.z-3.62;
        if(wet) fixed(TideMark,p,water);
        for(int j=0;j<lifts;++j)
        {
            const double z=socket.z-j*step;
            fixed(PierLegs,p,z,ratio);
            if(side==1 && j>0 && z-step>std::max(bed,water)+.27)
                fixed(PierSteps,p+out*1.173,z,ratio);
        }
    }
}

template<class Emit> void Facing(const Segment& s,const Placement& span,Emit& emit)
{
    // Each nosing follows the actual mitred edge of the road. There are
    // no internal hanging fascias along a shared deck or a ramp opening.
    for(int side:{-1,1})
    {
        RoadEdges(s,side,[&](Point a,Point b){
            const double run=(b-a).length();
            if(run<1.7) return;
            const auto centre=(a+b)*.5;
            const double za=Surface(a,s.main()),zb=Surface(b,s.main());
            const double z=(za+zb)*.5;
            const auto f=(b-a)*(side/run),grade=f*((zb-za)*side/run);
            const double fit=std::hypot(run,zb-za)*.1;
            emit(Placement{Prefab::DeckEdge,centre,z,f.heading(),grade,fit,1.,1.,span.position,span.height});
            // Short, low approaches sit on retained earth. A free span
            // begins only once both ends are clear of the embankment.
            const auto out=f.normal()*.283;
            if(run>=3.6 && std::max(za-Ground(a+out),zb-Ground(b+out))<5.782)
                emit(Placement{Prefab::SoilWall,centre,z,f.heading(),grade,fit,1.,1.,span.position,span.height});
        });
    }
}

template<class Emit> void EndSeat(const Segment& s,bool end,Emit& emit)
{
    const Point p=end ? s.b : s.a;
    const double z=Surface(p,s.main());
    if(z-Ground(p)>7.22) return; // ramp merge, supported by the through deck
    const double w=end ? s.endWidth : s.startWidth;
    emit(Placement{Prefab::Abutment,p,z,(s.dir*(end ? -1 : 1)).heading(),
                   Gradient(p,s.main()),1.,w/RoadHalf,1.});
}

template<class Emit> void Build(Emit emit)
{
    using enum Prefab;
    Landmarks(emit);
    const auto& roads=Roads();
    int last=-1;
    double piles=0.,vents=0.;
    for(size_t i=0;i<roads.size();++i)
    {
        const auto& s=roads[i];
        if(s.tunnel())
        {
            const int bore=s.tunnel();
            const bool first=i==0 || roads[i-1].tunnel()!=bore;
            const bool end=i+1==roads.size() || roads[i+1].tunnel()!=bore;
            auto gate=[&](Point p,Point f,double w)
            {
                const auto grade=Gradient(p,s.main());
                emit(Placement{TunnelGate,p,Surface(p,s.main()),f.heading(),grade,
                               1.,(w+1.4)/(RoadHalf+1.4),1.});
            };
            if(first)
            {
                gate(s.a,s.dir,s.startWidth);
                vents=0;
            }
            if(end) gate(s.b,s.dir*(-1),s.endWidth);
            auto lining=Span(TunnelRib,s,1.4);
            const auto across=s.dir.normal();
            lining.grade=lining.grade+across*Gradient(lining.position,s.main()).dot(across);
            emit(lining);
            vents+=s.length;
            if(vents>=82 && !end)
            {
                lining.model=TunnelFan;
                lining.sx=lining.sy=1.;
                emit(lining);
                vents=0.;
            }
        }
        if(!s.bridge())
        {
            last=-1;
            continue;
        }
        const auto span=Survey(s);
        const Point p=span.position;
        emit(span);
        Facing(s,span,emit);
        if(s.sharedDeck() && p.y>CityHub.y)
        {
            // Complete the 17 m middle of the shared flyover. The two
            // guide paths on either side do not cover the central web.
            auto middle=span;
            middle.model=MedianGirder;
            middle.position.y=CityHub.y;
            middle.height=Surface(middle.position,true);
            middle.sy=(DeckOffset-DeckHalf)/RoadHalf;
            emit(middle);
        }
        const bool lake=s.kind==RoadKind::LakeBridge;
        const double pitch=lake ? 73. : s.kind==RoadKind::RiverBridge ? 48. : 42.;
        if(last!=s.route)
        {
            last=s.route;
            piles=pitch*.58;
            EndSeat(s,false,emit);
        }
        if(i+1==roads.size() || !roads[i+1].bridge() || roads[i+1].route!=s.route)
            EndSeat(s,true,emit);
        piles+=s.length;
        if(lake && std::abs(p.x-(Pylons[0].x+Pylons[1].x)*.5)<307.) continue;
        bool forced=false;
        if(s.carriageway())
        {
            const double x=s.main() ? std::abs(p.x-CityHub.x) : std::abs(p.y-CityHub.y);
            if(x<96.)
            {
                if(std::abs(x-65.77)>4.4) continue;
                forced=true;
            }
        }
        if((!forced && piles<pitch) || !PierClear(s,p) || span.height-Ground(p)<6.95) continue;
        Pier(span,emit);
        piles=0.;
    }
}
}
