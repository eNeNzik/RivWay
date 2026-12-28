#pragma once
#include "RoadJunction.h"

namespace RivWay
{
// Narrow remainders of a clipped parapet are plain cast infill. They
// have no pilasters, drainage grilles or fixings squeezed into the join.
inline constexpr double FullPanelSpan=5.46;

// Clip both shoulders at side roads, including the angled mouths of T turns.
template<class Emit> void JunctionEdges(const Segment& s,int side,Emit emit)
{
    const auto& row=Intersection::Layout().rows[&s-Roads().data()];
    for(const auto& segment:row.lines[side>0]) emit(segment.a,segment.b);
}
// Trim existing road furniture at a building, and put the visible
// contact edge on the far side of the apron. A pump plinth is its own curb.
template<class Emit,class Curb> void SiteEdges(const Segment& s,int side,Emit edge,Curb curb)
{
    const auto* drive=DrivewayAt(s);
    const auto* bay=ServiceAt(s);
    if(drive && drive->side!=side) drive=nullptr;
    if(bay && bay->side!=side) bay=nullptr;
    if(!drive && !bay) { JunctionEdges(s,side,edge); return; }
    const auto axis=drive ? drive->forward : bay->forward;
    const auto origin=drive ? drive->origin : bay->origin;
    const double half=drive ? Driveway::Mouth : ServiceBay::PumpHalf;
    JunctionEdges(s,side,[&](Point a,Point b) {
        const double x=(a-origin).dot(axis),v=(b-a).dot(axis);
        if(std::abs(v)<.0001) { if(std::abs(x)>half) edge(a,b); return; }
        const double t0=Limit((-half-x)/v,0,1),t1=Limit((half-x)/v,0,1);
        const double lo=std::min(t0,t1),hi=std::max(t0,t1);
        if(lo>1.e-5) edge(a,a+(b-a)*lo);
        if(hi<1.-1.e-5) edge(a+(b-a)*hi,b);
        if(!drive || hi-lo<1.e-5) return;
        auto at=[&](double t) {
            const auto p=a+(b-a)*t;
            return p+axis.normal()*drive->Extra(drive->Along(p));
        };
        const int steps=int(std::ceil((hi-lo)*(b-a).length()/.56));
        auto prev=at(lo);
        for(int i=1;i<=steps;++i)
        {
            const auto next=at(lo+(hi-lo)*i/steps);
            curb(prev,next);
            prev=next;
        }
    });
}
template<class Emit> void RoadEdges(const Segment& s,int side,Emit emit)
{
    SiteEdges(s,side,emit,[](Point,Point){});
}

inline bool BeamContinues(int index,int direction,int side)
{
    const auto& roads=Roads();
    const int j=index+direction;
    if(j<0 || j>=int(roads.size()) || roads[index].route!=roads[j].route) return false;
    return EdgeOf(roads[j],side).kind==Margin::Kind::Steel;
}
// Rounded terminals belong only at exposed beam ends, never at an
// imaginary continuation across a side road.
template<class Emit>
void RailEnds(const Segment& s,int side,Point a,Point b,Emit emit)
{
    const double span=(b-a).length();
    if(span<1.694 || EdgeOf(s,side).kind!=Margin::Kind::Steel) return;
    for(int direction:{-1,1})
    {
        const auto end=direction>0 ? b : a;
        const auto delta=end-MarginEdge(s,side,direction>0);
        if(delta.dot(delta)<.0001 && BeamContinues(int(&s-Roads().data()),direction,side)) continue;
        const auto away=(b-a)*(-direction/span);
        emit(end+away*.506,away);
    }
}
}
