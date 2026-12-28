#pragma once
#include "SceneryKit.h"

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

template<class Emit> void Build(Emit emit)
{
    using enum Prefab;
    for(auto p:Pylons)
    {
        const auto road=Nearest(p);
        if(road.segment->kind==RoadKind::LakeBridge && road.distance<.5)
            emit(Placement{LunaPylon,road.centre,Surface(road.centre,false),road.dir.heading()});
    }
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
        auto span=Span(Girder,s,0.);
        // Tilt the fascia with the pavement's crossfall. A horizontal
        // girder could stick through the downhill side by a quarter metre.
        const auto cross=s.dir.normal();
        const auto a0=Surface(s.edge(-1,false),s.main()),a1=Surface(s.edge(1,false),s.main());
        const auto b0=Surface(s.edge(-1,true),s.main()),b1=Surface(s.edge(1,true),s.main());
        const double grade=.25*((a1-a0)/s.startWidth+(b1-b0)/s.endWidth);
        span.grade=span.grade+cross*grade;
        emit(span);
        const auto p=span.position;
        const bool lake=s.kind==RoadKind::LakeBridge;
        const double pitch=lake ? 74. : s.kind==RoadKind::RiverBridge ? 57. : 44.;
        if(last!=s.route)
        {
            last=s.route;
            piles=pitch*.58;
        }
        piles+=s.length;
        if(lake && std::abs(p.x-(Pylons[0].x+Pylons[1].x)*.5)<307.) continue;
        if(piles<pitch || Nearest(p,s.route).distance<24) continue;
        const double bed=Ground(p);
        if(span.height-bed<6.95) continue;
        emit(Placement{PierCap,p,span.height,span.heading,{},1.,span.sy,1.});
        const double foot=std::min({bed,Ground(p+s.dir.normal()*4.*span.sy),
                                   Ground(p-s.dir.normal()*4.*span.sy)})-3.73;
        const double top=span.height-4.84;
        emit(Placement{PierLegs,p,top,span.heading,{},1.,span.sy,(top-foot)/20.});
        piles=0.;
    }
}
}
