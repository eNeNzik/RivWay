#pragma once
#include "Pavement.h"
#include "RaceRoute.h"

// Survey for M_Road. The four pairs below live on the original road
// vertices, so paint never changes wheel collision or casts a shadow.
namespace RivWay::RoadPaint
{
enum class Lines { None,Local,Express,OneWay,Shared,Circle };
enum class Detail { None,Station,Lot,Stop,Yield,Walk,Joint,ShortLeft,ShortRight };
enum Flags : unsigned { BuiltUp=1,Bore=2,Span=4,NoCentre=8,NoPassing=16,LeftBay=32 };
struct Ink
{
    Point uv,widths,shoulders,local;
    Lines pattern=Lines::None;
    Detail detail=Detail::None;
    unsigned flags=0;
};

struct Window
{
    double start=0.,end=0.;
    bool Inside() const { return start>0. && end<1. && end>start; }
    double Distance(double t,double length) const
    {
        if(end<=start) return -9.;
        if(start<=0. && end>=1.) return 9.;
        return (start>0. ? t-start : end-t)*length;
    }
};

inline Window Visible(const Segment& s,int side)
{
    // Interpolate longitudinal distances from the *cut* edge. Using a
    // centre-point query alone used to paint across both ends of a T.
    const Point first=MarginEdge(s,side,false),axis=MarginEdge(s,side,true)-first;
    Window result;
    RoadEdges(s,side,[&](Point a,Point b) {
        const double n=axis.dot(axis);
        if(n<1.e-9) return;
        double lo=Limit((a-first).dot(axis)/n,0,1),hi=Limit((b-first).dot(axis)/n,0,1);
        if(lo<.00001) lo=0.;
        if(hi>.99999) hi=1.;
        if(hi-lo>result.end-result.start) result={lo,hi};
    });
    return result;
}

inline Detail RightOfWay(Lane lane)
{
    const auto& road=lane.Road();
    if(lane.Options().size()<2 || road.main() || road.kind==RoadKind::Circle) return Detail::None;
    bool through=false,priority=false;
    for(int branch:lane.Options())
    {
        const auto& other=Lane{branch}.Road();
        through|=other.route==road.route;
        priority|=other.main() || other.kind==RoadKind::Circle;
    }
    return priority ? Detail::Yield : !through ? Detail::Stop : Detail::None;
}

struct Mark
{
    double chain=0.,rate=1.;
    Window left,right;
    Lines pattern=Lines::None;
    Detail detail=Detail::None;
    unsigned flags=0;
    Point origin,axis;
    double span=0.;

    Ink At(const Segment& s,int side,bool end) const
    {
        const double t=end ? 1. : 0.;
        const auto p=s.edge(side,end);
        const auto join=end ? s.rightJoin : s.leftJoin;
        const auto base=end ? s.b : s.a;
        double west=(base-s.edge(-1,end)).dot(join)/join.dot(join);
        double east=(s.edge(1,end)-base).dot(join)/join.dot(join);
        double d=side<0 ? -west : east;
        if(pattern==Lines::Shared)
        {
            d=p.y-CityHub.y;
            west=east=SharedDeckHalf;
        }
        const double y=t*s.length;
        Point clip{left.Distance(t,s.length),right.Distance(t,s.length)};
        Point local{(p-origin).dot(axis.normal()),(p-origin).dot(axis)};
        if(detail==Detail::Joint) local={0.,span+y};
        if(detail==Detail::ShortLeft) local={(left.end-t)*s.length,0.};
        if(detail==Detail::ShortRight) local={(right.end-t)*s.length,0.};
        return {{d,chain+y*rate},{west,east},clip,local,pattern,detail,flags};
    }
};

// The UV origin can wrap by any multiple of 96 m between triangles. Both
// the 32 m patch field and the 12 m dashed line are periodic over that span.
// Bounded coordinates retain centimetre detail with half precision UVs.
inline const std::vector<Mark>& Survey()
{
    static const auto survey=[] {
        const auto& roads=Roads();
        std::vector<Mark> marks(roads.size());
        for(size_t first=0;first<roads.size();)
        {
            size_t limit=first;
            double total=0.;
            while(limit<roads.size() && roads[limit].route==roads[first].route)
                total+=roads[limit++].length;
            const bool loop=(roads[first].a-roads[limit-1].b).length()<.01;
            const double rate=loop && total>960. ? 96.*std::round(total/96.)/total : 1.;
            double distance=0.,bridge=0.;
            for(size_t i=first;i<limit;++i)
            {
                const auto& s=roads[i];
                auto& m=marks[i];
                const Point p=(s.a+s.b)*.5;
                m.chain=std::remainder(distance*rate,96.);
                m.rate=rate;
                distance+=s.length;
                m.left=Visible(s,-1);
                m.right=Visible(s,1);
                const bool shared=s.sharedDeck();
                m.pattern=shared ? Lines::Shared :
                    s.carriageway() || s.kind==RoadKind::Ramp ? Lines::OneWay :
                    s.main() ? Lines::Express : s.kind==RoadKind::Circle ? Lines::Circle : Lines::Local;
                const int layer=DeckRise(p)>4 ? int(s.main()) : -1;
                const auto other=Nearest(p,s.route,false,layer);
                if(!shared && other.distance<other.halfWidth+3.) m.flags|=NoCentre;
                if(TownPlan::BuiltUp(p)) m.flags|=BuiltUp;
                if(s.tunnel()) m.flags|=Bore;
                if(s.tunnel() || s.bridge() || (s.rightJoin-s.leftJoin).length()>.073) m.flags|=NoPassing;
                if(s.bridge())
                {
                    m.flags|=Span;
                    m.detail=Detail::Joint;
                    m.span=std::remainder(bridge,48.);
                    bridge+=s.length;
                }
                else bridge=0.;
                if(m.left.Inside()) m.detail=Detail::ShortLeft;
                if(m.right.Inside()) m.detail=Detail::ShortRight;
                if(const auto* bay=ServiceAt(s))
                {
                    m.detail=Detail::Station;
                    m.origin=bay->Pump();
                    m.axis=bay->forward;
                    if(bay->side<0) m.flags|=LeftBay;
                }
                else if(const auto* lot=DrivewayAt(s))
                {
                    m.detail=Detail::Lot;
                    m.origin=lot->front;
                    m.axis=lot->forward;
                    if(lot->side<0) m.flags|=LeftBay;
                }
            }
            first=limit;
        }
        // Anchor the stop bar and yield teeth to the incoming street.
        // Extend each frame over the neighbouring triangles on bends.
        for(int edge=0;edge<int(roads.size())*2;++edge)
        {
            const Lane incoming{edge};
            const auto& s=incoming.Road();
            if(incoming.Options().size()<2 || s.bridge() || s.tunnel() ||
               s.kind==RoadKind::Circle || s.carriageway() || s.kind==RoadKind::Ramp) continue;
            const bool urban=TownPlan::BuiltUp(incoming.Centre());
            auto rule=RightOfWay(incoming);
            if(rule==Detail::None && (!urban || s.main())) continue;
            if(rule==Detail::None) rule=Detail::Walk;
            const auto anchor=incoming.Ahead(s.length-21.);
            if(anchor.Road().route!=s.route) continue;
            for(double shift=-12;shift<=9.;shift+=2.)
            {
                const auto l=anchor.Ahead(shift);
                if(l.Road().route!=s.route) continue;
                auto& m=marks[l.edge/2];
                if(m.detail!=Detail::None && (m.detail!=rule || (m.origin-anchor.Centre()).length()>.1)) continue;
                m.detail=rule;
                m.origin=anchor.Centre();
                m.axis=anchor.Dir();
                if(urban) m.flags|=BuiltUp;
            }
        }
        // Mid-block pedestrian crossings need a pavement on each side.
        // Keep them well clear of ramps, fuel lanes and mountain roads.
        double since=0.;
        for(size_t i=0;i<roads.size();++i)
        {
            const auto& s=roads[i];
            auto& m=marks[i];
            since+=s.length;
            if(m.detail!=Detail::None || s.main() || s.kind!=RoadKind::Local ||
               s.length<7.7 || !(m.flags&BuiltUp) || (m.flags&(NoCentre|Bore|Span)) || since<178.) continue;
            if(EdgeOf(s,-1).kind!=Margin::Kind::Walk || EdgeOf(s,1).kind!=Margin::Kind::Walk) continue;
            const auto mid=(s.a+s.b)*.5;
            if(Nearest(mid,s.route).distance<36.) continue;
            m.detail=Detail::Walk;
            m.origin=mid;
            m.axis=s.dir;
            since=0.;
        }
        return marks;
    }();
    return survey;
}

inline Ink Apron(const ServiceBay& bay,Point p)
{
    const Point coords{(p-bay.Pump()).dot(bay.forward.normal()),bay.Along(p)};
    return {coords,{0.,0.},{-9.,-9.},coords,Lines::None,Detail::Station,0};
}

inline Ink Entrance(const Driveway& lot,Point p)
{
    const Point coords{(p-lot.front).dot(lot.forward.normal()),lot.Along(p)};
    return {coords,{0.,0.},{-9.,-9.},coords,Lines::None,Detail::Lot,0};
}
}
