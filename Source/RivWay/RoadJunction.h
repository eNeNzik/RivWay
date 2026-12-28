#pragma once
#include "ServiceRoad.h"
#include <map>
#include <utility>

// Intersect the actual edges of the pavement. A centreline distance test
// adds an unpaved semicircle to each branch endpoint. At a T that can
// remove ten metres of the guard on the *closed* side of the main road.
namespace RivWay::Intersection
{
struct Line { Point a,b; };
struct Seam { Point a,b,hub; bool main,bridge; };
using Polygon=std::vector<Point>;
struct Patch
{
    Polygon ring;
    bool upper;
    int route; // -1 for a corner fan
};
inline double Turn(Point a,Point b,Point p) { return (b-a).normal().dot(p-a); }

inline Polygon Hull(Polygon p)
{
    std::sort(p.begin(),p.end(),[](Point a,Point b) { return a.x==b.x ? a.y<b.y : a.x<b.x; });
    Polygon h;
    for(int k:{0,1})
    {
        const auto base=h.size()+1;
        for(auto q:p)
        {
            while(h.size()>base && Turn(h[h.size()-2],h.back(),q)<=.00001) h.pop_back();
            h.push_back(q);
        }
        if(!h.empty()) h.pop_back();
        if(!k) std::reverse(p.begin(),p.end());
    }
    return h;
}

struct Cut { double start=0.,end=1.; };
inline bool Clip(const Polygon& polygon,Point p,Point delta,Cut& interval)
{
    Point a=polygon.back();
    for(const auto b:polygon)
    {
        const auto inward=(b-a).normal();
        const double distance=inward.dot(p-a),slope=inward.dot(delta);
        if(std::abs(slope)<1.e-10)
        {
            if(distance<0) return false;
        }
        else
        {
            if(slope>0) interval.start=std::max(interval.start,-distance/slope);
            else interval.end=std::min(interval.end,-distance/slope);
            if(interval.start>=interval.end) return false;
        }
        a=b;
    }
    return true;
}

struct Joints
{
    using Pair=std::pair<int,int>;
    std::vector<Patch> patches;
    std::map<Pair,std::vector<int>> cells;
    static Pair Cell(Point p) { return {int(std::floor(p.x/44)),int(std::floor(p.y/44))}; }
    void Add(Polygon region,bool upper,int route)
    {
        const int id=int(patches.size());
        Point lo=region[0],hi=lo;
        for(const auto p:region)
        {
            lo={std::min(lo.x,p.x),std::min(lo.y,p.y)};
            hi={std::max(hi.x,p.x),std::max(hi.y,p.y)};
        }
        // Lookup by midpoint of a side strip or one uncovered fan edge.
        const auto first=Cell(lo-Point{24.,24.}),last=Cell(hi+Point{24.,24.});
        for(int i=first.first;i<=last.first;++i)
            for(int j=first.second;j<=last.second;++j) cells[{i,j}].push_back(id);
        patches.push_back({std::move(region),upper,route});
    }
    template<class Emit> void Exposed(Point a,Point b,int side,bool upper,int skip,int current,Emit emit) const
    {
        const auto mid=(a+b)*.5;
        const auto found=cells.find(Cell(mid));
        if(found==cells.end()) { emit(a,b); return; }
        const auto line=b-a;
        const double run=line.length();
        if(run<.001) return;
        // A tiny probe outside the edge distinguishes a shared boundary
        // from an outer edge that merely touches an adjoining corner.
        const auto start=a+line.normal()*(side*.00025/run);
        const bool split=DeckRise(mid)>4.;
        std::vector<Cut> hidden;
        for(int i:found->second)
        {
            const auto& patch=patches[i];
            if(i==current || (skip>=0 && skip==patch.route) || (split && upper!=patch.upper)) continue;
            Cut range;
            if(Clip(patch.ring,start,line,range)) hidden.push_back(range);
        }
        std::sort(hidden.begin(),hidden.end(),[](Cut p,Cut q) { return p.start<q.start; });
        double prev=0.;
        auto span=[&](double to)
        {
            if((to-prev)*run>=.009) emit(a+line*prev,a+line*to);
        };
        for(const auto& cut:hidden)
        {
            span(cut.start);
            prev=std::max(prev,cut.end);
        }
        span(1.);
    }
};

struct Survey
{
    struct Ends { std::vector<Line> lines[2]; };
    std::vector<Ends> rows;
    std::vector<Seam> links;

    Survey()
    {
        const auto& roads=Roads();
        rows.resize(roads.size());
        Joints surface;
        struct Socket
        {
            Point hub;
            Polygon ends;
            bool upper=false,bridge=false;
            int route=-1;
        };
        std::map<std::pair<int,int>,Socket> sockets;
        for(const auto& s:roads)
        {
            surface.Add({BayEdge(s,-1,false),BayEdge(s,-1,true),BayEdge(s,1,true),BayEdge(s,1,false)},
                        s.main(),s.route);
            // Only a junction between different route strips can leave
            // an open end. Contiguous pieces have identical miter joins.
            for(bool end:{false,true})
            {
                const auto p=end ? s.b : s.a;
                const int level=int(s.main() && DeckRise(p)>4.);
                auto& joint=sockets[{2*int(std::round(p.x*100))+level,int(std::round(p.y*100))}];
                if(joint.route==-1) joint.route=s.route;
                else if(joint.route!=s.route) joint.route=-2;
                joint.hub=p;
                joint.upper=s.main();
                joint.bridge|=s.bridge();
                joint.ends.push_back(s.edge(end ? -1 : 1,end));
                joint.ends.push_back(s.edge(end ? 1 : -1,end));
            }
        }
        struct Node { int ref; Point hub; bool bridge; };
        std::vector<Node> nodes;
        for(auto& item:sockets)
        {
            auto& joint=item.second;
            if(joint.ends.size()==2)
            {
                const auto a=joint.ends[1],b=joint.ends[0];
                surface.Exposed(a,b,1,joint.upper,joint.route,-1,[&](Point p,Point q) {
                    links.push_back({p,q,joint.hub,joint.upper,joint.bridge});
                });
                continue;
            }
            if(joint.route!=-2) continue;
            auto hull=Hull(std::move(joint.ends));
            if(hull.size()<3) continue;
            nodes.push_back({int(surface.patches.size()),joint.hub,joint.bridge});
            surface.Add(std::move(hull),joint.upper,-1);
        }
        // Retain only the exposed portion of each real shoulder.
        // The temporary polygon index is released before driving begins.
        for(size_t i=0;i<roads.size();++i)
        {
            const auto& s=roads[i];
            for(int side:{-1,1})
            {
                if(s.sharedDeck() && s.insideEdge(side)) continue;
                const auto a=MarginEdge(s,side,false),b=MarginEdge(s,side,true);
                auto& spans=rows[i].lines[side>0];
                surface.Exposed(a,b,side,s.main(),s.route,-1,[&](Point p,Point q){ spans.push_back({p,q}); });
            }
        }
        for(const auto& node:nodes)
        {
            const auto& patch=surface.patches[node.ref];
            // Reverse a CCW edge: +Y points from the lane to the outside
            // of a guard prefab. Fill the exposed wedge with pavement.
            Point prev=patch.ring.back();
            for(const auto p:patch.ring)
            {
                surface.Exposed(p,prev,1,patch.upper,-1,node.ref,[&](Point a,Point b) {
                    links.push_back({a,b,node.hub,patch.upper,node.bridge});
                });
                prev=p;
            }
        }
    }
};
inline const Survey& Layout()
{
    static const Survey table;
    return table;
}

// Verify support on the actual polygon at junctions where the wider
// lane may be farther away than the centre of the narrower branch.
inline bool Paved(const RoadHit& hit,Point p)
{
    auto onArm=[&](const RoadHit& road) {
        const auto& s=*road.segment;
        const Point a=BayEdge(s,-1,false),b=BayEdge(s,-1,true);
        const Point c=BayEdge(s,1,true),d=BayEdge(s,1,false);
        return Turn(a,b,p)>=-.0001 && Turn(b,c,p)>=-.0001 && Turn(c,d,p)>=-.0001 && Turn(d,a,p)>=-.0001;
    };
    if(onArm(hit)) return true;
    const bool split=DeckRise(p)>4;
    const auto other=Nearest(p,hit.segment->route,false,split ? int(hit.main()) : -1);
    if(other.segment && onArm(other)) return true;
    for(const auto& seam:Layout().links)
    {
        if(split && seam.main!=hit.main()) continue;
        const auto v=seam.hub-p;
        if(v.dot(v)>29.*29.) continue;
        if(Turn(seam.a,seam.b,p)<=0. && Turn(seam.b,seam.hub,p)<=0. && Turn(seam.hub,seam.a,p)<=0.) return true;
    }
    return false;
}
}
