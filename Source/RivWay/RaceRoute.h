#pragma once
#include "DriveModel.h"
#include <map>
#include <utility>

namespace RivWay
{
// An oriented segment and distance from its entry point. Opposite directions
// share the same centreline. Joins exist only at real, same-height junctions.
struct Lane
{
    int edge=0;
    double offset=0;
    const Segment& Road() const { return Roads()[edge/2]; }
    Point Dir() const { return Road().dir*((edge&1) ? -1. : 1.); }
    Point Centre() const { return ((edge&1) ? Road().b : Road().a)+Dir()*offset; }
    Point At(double lateral) const
    {
        const auto& r=Road();
        const double t=(edge&1) ? 1-offset/r.length : offset/r.length;
        const auto normal=r.leftJoin*(1-t)+r.rightJoin*t;
        return Centre()+normal*((edge&1) ? -lateral : lateral);
    }
    void Reverse() { offset=Road().length-offset; edge^=1; }
    static Lane From(const RoadHit& hit,double heading)
    {
        const auto& s=*hit.segment;
        Lane l{int(hit.segment-Roads().data())*2,Limit((hit.centre-s.a).dot(s.dir),0,s.length)};
        if(std::cos(heading-hit.dir.heading())<0) l.Reverse();
        return l;
    }
    static Lane Under(const Car& c) { return From(DrivingRoad({c.x,c.y},c.mainRoad),c.heading); }

    const std::vector<int>& Options() const
    {
        static const auto exits=[] {
            using Key=std::pair<int,int>;
            auto key=[](Point p) { return Key{int(std::round(p.x*100)),int(std::round(p.y*100))}; };
            std::map<Key,std::vector<int>> nodes;
            const int count=int(Roads().size())*2;
            for(int i=0;i<count;++i) nodes[key(Lane{i}.Centre())].push_back(i);
            std::vector<std::vector<int>> links(count);
            for(const auto& node:nodes)
                for(int a:node.second)
                    for(int b:node.second)
                        if(a!=b && (Lane{a}.Road().main()==Lane{b}.Road().main() || DeckRise(Lane{a}.Centre())<2.))
                            links[a^1].push_back(b);
            return links;
        }();
        return exits[edge];
    }

    void Advance(double metres,const Point* target=nullptr,int variant=0)
    {
        if(metres<0) { Reverse(); Advance(-metres,target,variant); Reverse(); return; }
        offset+=metres;
        while(offset>=Road().length)
        {
            offset-=Road().length;
            const auto& out=Options();
            if(out.empty()) { edge^=1; continue; }
            if(out.size()==1) { edge=out[0]; continue; }
            const Point forward=Dir();
            const Point junction=Lane{edge^1}.Centre();
            Point aim{};
            if(target) aim=(*target-junction)*(1/std::max(1.,(*target-junction).length()));
            double high=-1e6;
            int next=edge^1;
            for(const int i:out)
            {
                const Lane l{i};
                const bool same=Road().route==l.Road().route;
                const double straight=forward.dot(l.Dir());
                double weight=straight+(same ? (Road().kind==RoadKind::Circle ? -.55 : .55) : 0);
                if(target) weight=.35*weight+aim.dot(l.Dir())*2;
                else if(variant>0 && !same && (i/2+variant*37)%5==0 && straight>-.12) weight+=1.45;
                if(weight>high) { high=weight; next=i; }
            }
            edge=next;
        }
    }
    Lane Ahead(double metres) const { Lane l=*this; l.Advance(metres); return l; }
    void Place(Car& c,double lateral) const
    {
        const auto p=At(lateral);
        c.x=p.x; c.y=p.y; c.mainRoad=Road().main();
        const auto& r=Road();
        const double t=(edge&1) ? 1-offset/r.length : offset/r.length;
        const auto tangent=(r.leftJoin*(1-t)+r.rightJoin*t).normal();
        c.heading=(tangent*((edge&1) ? 1. : -1.)).heading();
    }
};

// Horizontal segment test in metres. A single simulation step can enter
// and leave the radius. Recovery teleports and the other bridge deck do not
// count as passes, even when the two roads cross at the same point in plan.
inline bool PassedPoint(Point before,const Car& c,const Lane& marker,double radius)
{
    const auto now=Point{c.x,c.y};
    const auto motion=now-before;
    const auto from=before-marker.Centre();
    const double length2=motion.dot(motion);
    if(length2<1.e-10 || length2>40*40) return false;
    if(marker.Road().main()!=c.mainRoad && DeckRise(marker.Centre())>4) return false;
    const auto closest=from+motion*Limit(-from.dot(motion)/length2,0,1);
    return closest.dot(closest)<=radius*radius;
}
struct RaceRoute
{
    static constexpr double Radius=14;
    struct Span { double start; Lane lane; };
    std::vector<Span> spans;
    double length=0;
    int gates=0;
    void Build(Lane l,double metres,int count)
    {
        spans.clear();
        gates=count;
        length=metres;
        double distance=0;
        // Store the exact road joints, including the final run-out.
        while(distance<=metres+250)
        {
            spans.push_back({distance,l});
            const double step=l.Road().length-l.offset+.00001;
            l.Advance(step);
            distance+=step;
        }
    }
    int Index(double s) const
    {
        const auto it=std::upper_bound(spans.begin(),spans.end(),s,
            [](double d,const Span& span){return d<span.start;});
        return std::max(0,int(it-spans.begin())-1);
    }
    Lane At(double s) const
    {
        const auto& part=spans[Index(s)];
        Lane l=part.lane;
        l.Advance(s-part.start);
        return l;
    }
    double Gate(int n) const { return length*n/gates; }
    // A local projection drives ranking only. Crossing the actual gate is
    // required for progress, even at switchbacks or stacked intersections.
    double Progress(const Car& c,int cleared) const
    {
        const Point p{c.x,c.y};
        const double start=std::max(0.,Gate(cleared)-Radius),end=Gate(cleared+1);
        double best=1e12,result=start;
        for(int i=Index(start);i<int(spans.size()) && spans[i].start<end;++i)
        {
            const auto& span=spans[i];
            const auto& lane=span.lane;
            if(lane.Road().main()!=c.mainRoad && DeckRise(p)>4) continue;
            const double along=Limit((p-lane.Centre()).dot(lane.Dir()),0,lane.Road().length-lane.offset);
            const Point d=p-lane.Centre()-lane.Dir()*along;
            if(d.dot(d)<best)
            {
                best=d.dot(d);
                result=Limit(span.start+along,start,end);
            }
        }
        return result;
    }
    bool Crossed(Point before,const Car& c,int n) const
    {
        return n>0 && n<=gates && !spans.empty() && PassedPoint(before,c,At(Gate(n)),Radius);
    }
};
}
