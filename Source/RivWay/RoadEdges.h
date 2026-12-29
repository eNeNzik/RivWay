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
// Use quadratic fillets only along complete runs, never across a cut
// for another road, a gate, a bridge parapet or a service lane.
inline bool CurvingBeam(int i,int side)
{
    const auto& roads=Roads();
    if(i<1 || i+1>=int(roads.size())) return false;
    const auto& s=roads[i];
    const auto& edge=EdgeOf(s,side);
    if(edge.kind!=Margin::Kind::Steel || edge.Run(.5)<.25 || s.length<6. ||
       !BeamContinues(i,-1,side) || !BeamContinues(i,1,side)) return false;
    const auto& pieces=Intersection::Layout().rows[i].lines[side>0];
    return pieces.size()==1 && (pieces[0].a-MarginEdge(s,side,false)).length()<.001 &&
           (pieces[0].b-MarginEdge(s,side,true)).length()<.001;
}
// The travelling surface is a ruled mesh. Querying the centreline height
// afresh at every post on the outside of a hairpin exaggerates changes of
// grade where the nearest centreline crosses a joint.
inline double BorderHeight(const Segment& s,int side,Point p)
{
    if(!CurvingBeam(int(&s-Roads().data()),side)) return Surface(p,s.main());
    const auto a=MarginEdge(s,side,false),b=MarginEdge(s,side,true);
    const Point axis=b-a;
    const double t=Limit((p-a).dot(axis)/axis.dot(axis),0.,1.);
    if(t<.015) return Surface(a,s.main());
    if(t>.985) return Surface(b,s.main());
    return Surface(a,s.main())*(1.-t)+Surface(b,s.main())*t;
}

// Each adjacent pair shares its cut distance and the centre of the
// fillet. Surface models and the map's solid spans use identical points.
template<class Emit,class Curb>
void BorderEdges(const Segment& s,int side,Emit emit,Curb curb)
{
    const int i=int(&s-Roads().data());
    if(const auto* gate=TownPlan::Settlements().Access(s,side))
    {
        const auto first=side>0 ? gate->Left() : gate->Right();
        const auto last=side>0 ? gate->Right() : gate->Left();
        // A common cut for geometry and contact surfaces. Never bridge
        // over a clipped junction, even if the street layout changes.
        SiteEdges(s,side,[&](Point a,Point b) {
            const auto f=gate->axis*side;
            if((first-a).dot(f)<0. || (b-last).dot(f)<0.) { emit(a,b); return; }
            emit(a,first);
            emit(first,last);
            emit(last,b);
        },curb);
        return;
    }
    if(!CurvingBeam(i,side)) { SiteEdges(s,side,emit,curb); return; }
    const Point a=MarginEdge(s,side,false),b=MarginEdge(s,side,true);
    const double length=(b-a).length();
    const auto f=(b-a)*(1./length);
    auto corner=[&](int step,Point joint,Point& half,Point& quarter,Point& join) {
        half=quarter=join=joint;
        if(!CurvingBeam(i+step,side)) return;
        const Point v=MarginEdge(Roads()[i+step],side,step>0)-joint;
        const double d=v.length();
        const auto u=v*(1./d);
        const auto dir=f*(-step);
        const double angle=(u+dir).length();
        if(angle<.021) return;
        const double r=std::min({4.56,.403*std::min(d,length),.91/angle});
        half=joint+(u+dir)*(.25*r);
        quarter=joint+(u+dir*9.)*(.0625*r);
        join=joint+dir*r;
    };
    Point start,entry,l,stop,exit,r;
    corner(-1,a,start,entry,l);
    corner(1,b,stop,exit,r);
    if((l-a).length()>.01) { emit(start,entry); emit(entry,l); }
    emit(l,r);
    if((r-b).length()>.01) { emit(r,exit); emit(exit,stop); }
}
template<class Emit> void BarrierEdges(const Segment& s,int side,Emit emit)
{
    BorderEdges(s,side,emit,[](Point,Point){});
}

// Rounded terminals belong only at exposed beam ends, never at an
// imaginary continuation across a side road.
template<class Emit>
void RailEnds(const Segment& s,int side,Point a,Point b,Emit emit)
{
    const double span=(b-a).length();
    const auto* gate=TownPlan::Settlements().Access(s,side);
    if(gate && gate->Split(a,b)) return;
    if(span<1.694 || EdgeOf(s,side).kind!=Margin::Kind::Steel ||
       CurvingBeam(int(&s-Roads().data()),side)) return;
    for(int direction:{-1,1})
    {
        const auto end=direction>0 ? b : a;
        const auto delta=end-MarginEdge(s,side,direction>0);
        if(delta.dot(delta)<.0001)
        {
            if(BeamContinues(int(&s-Roads().data()),direction,side)) continue;
            // A continuous rail can change route at a shared miter.
            // Check the actual exposed span, including cuts at junctions.
            const auto* next=Nearest(end,s.route,false,DeckRise(end)>4. ? int(s.main()) : -1).segment;
            if(next && EdgeOf(*next,side).kind==Margin::Kind::Steel && s.dir.dot(next->dir)>.8)
            {
                bool joined=false;
                RoadEdges(*next,side,[&](Point p,Point q) {
                    if(((direction>0 ? p : q)-end).length()<.001) joined=true;
                });
                if(joined) continue;
            }
        }
        const auto away=(b-a)*(-direction/span);
        emit(end+away*.506,away);
    }
}
}
