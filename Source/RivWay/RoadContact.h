#pragma once
#include "RoadSolids.h"
#include <cstdint>

namespace RivWay::RoadsideContact
{
// The simulation runs without Unreal as well. Index the same fitted
// primitives in 8 m squares once, for player, network and AI drivers.
// Inflating only the lookup bounds keeps all the narrow gaps physical.
struct Grid
{
    struct Ref { uint32_t key; int item,previous; };
    std::vector<Solid> blocks;
    std::vector<Ref> refs;
    std::vector<int> heads;
    static int Cell(double x) { return int(std::floor(x*.125)); }
    static uint32_t Key(int x,int y) { return (uint32_t(y)<<16)|(uint32_t(x)&65535u); }
    static uint32_t Bucket(uint32_t key) { return (key*2654435761u)>>13; }
    Grid():heads(1<<19,-1) {}
    void Add(const Solid& s)
    {
        const int index=int(blocks.size());
        blocks.push_back(s);
        const double x=s.Radius({1,0})+4.43,y=s.Radius({0,1})+4.43;
        for(int j=Cell(s.middle.y-y);j<=Cell(s.middle.y+y);++j)
        for(int i=Cell(s.middle.x-x);i<=Cell(s.middle.x+x);++i)
        {
            const auto key=Key(i,j);
            int& head=heads[Bucket(key)];
            refs.push_back({key,index,head});
            head=int(refs.size())-1;
        }
    }
    template<class Emit>
    void Visit(Point a,Point b,Emit emit) const
    {
        // Including old and new pose covers a large correction after
        // a ram. Normal integration visits exactly one cell per substep.
        const auto step=b-a;
        const int count=step.dot(step)<9. ? 1 : int(std::ceil(step.length()/3.));
        uint32_t last=0;
        for(int j=0;j<count;++j)
        {
            const auto p=a+step*((j+.5)/count);
            const auto key=Key(Cell(p.x),Cell(p.y));
            if(j && key==last) continue;
            last=key;
            for(int i=heads[Bucket(key)];i>=0;i=refs[i].previous)
                if(refs[i].key==key) emit(blocks[refs[i].item]);
        }
    }
};

inline const Grid& World()
{
    static const auto map=[] {
        Grid g;
        g.blocks.reserve(174000);
        g.refs.reserve(972000);
        Survey([&](const Solid& s) { g.Add(s); });
        return g;
    }();
    return map;
}

struct Touch
{
    Point normal{};
    double depth=0,time=1.;
    const Solid* surface=nullptr;
    explicit operator bool() const { return depth>1.e-7; }

    // Local centre of the patch where the fitted shell touched this
    // obstacle. A post can strike either end of a long door; a flush
    // rail instead covers the full width of its supporting face.
    Point ContactPoint(Point centre,Point forward,Chassis chassis) const
    {
        if(!surface) return {};
        const Point n{forward.dot(normal),forward.normal().dot(normal)},t=n.normal();
        const auto& hull=Body::Outline(chassis,surface->height);
        const double reach=hull.Ahead(n);
        double low=1.e6,high=-1.e6;
        for(const auto& node:hull.outline) for(double side:{-1.,1.})
        {
            const Point p{node.x,node.y*side};
            if(p.dot(n)<reach-.012) continue;
            low=std::min(low,p.dot(t));
            high=std::max(high,p.dot(t));
        }
        const Point tangent=normal.normal();
        const double span=surface->Radius(tangent);
        const double at=(surface->middle-centre).dot(tangent);
        return n*reach+t*(.5*(Limit(at-span,low,high)+Limit(at+span,low,high)));
    }

    // At a joint the swept separating axis can be a bevel of the car
    // instead of the running face of the rail. When the flank only just
    // overlaps, resolve against the face so that a post or a panel seam
    // cannot turn longitudinal speed into a false frontal impact.
    bool SlideAlong(Point centre,Point forward,Point travel,Chassis chassis)
    {
        if(!surface) return false;
        const auto& hull=Body::Outline(chassis,surface->height);
        // Sweeping across a post can put the end pose far beyond the
        // entry bevel, even if only millimetres of the flank overlap.
        // Test the full projected width of both shapes across the path.
        // This also covers the exposed ends of curbs and short bank spans.
        if(normal.dot(travel)>.15)
        {
            auto flank=travel.normal();
            const double offset=(surface->middle-centre).dot(flank);
            if(offset<0.) flank=flank*(-1.);
            const double brush=hull.Ahead({forward.dot(flank),forward.normal().dot(flank)})+
                               surface->Radius(flank)-std::abs(offset);
            if(brush>0. && brush<.045)
            {
                normal=flank;
                depth=brush;
                return true;
            }
        }
        if(surface->kind!=PartKind::Rail && surface->kind!=PartKind::Wall &&
           surface->kind!=PartKind::Divider && surface->kind!=PartKind::Bank &&
           surface->kind!=PartKind::Curb) return false;
        auto side=surface->axis.normal();
        const double across=(surface->middle-centre).dot(side);
        if(across<0) side=side*(-1.);
        if(normal.dot(side)<.6 || normal.dot(side)>.999999 ||
            std::abs(travel.dot(side))>.21) return false;
        const double sideDepth=hull.Ahead({forward.dot(side),forward.normal().dot(side)})+
                               surface->width-std::abs(across);
        if(sideDepth<=0 || sideDepth>.2) return false;
        normal=side;
        depth=sideDepth;
        return false;
    }
};

// Intersect the time intervals of all separating axes. Normals always
// point from the car to the solid. A high-speed corner brush can start
// and end clear, yet enter and leave two different faces during one step.
inline Touch Against(const Solid& wall,const Body::Hull& car,Point end,Point delta,Point forward)
{
    const auto side=forward.normal();
    const auto offset=end-wall.middle;
    double first=-1,last=1,minimum=1.e6,penetration=0.;
    Point entry{},nearest{};
    auto interval=[&](Point n,double lower,double upper)
    {
        const double d=offset.dot(n),move=delta.dot(n);
        const double a=d-lower,b=upper-d;
        if(a<minimum) { minimum=a; nearest=n; }
        if(b<minimum) { minimum=b; nearest=n*(-1); }
        if(std::abs(move)<1.e-10) return a>0. && b>0.;
        const bool positive=move>0.;
        const double depth=positive ? a : b;
        const double in=1.-depth/std::abs(move);
        const double out=1.+(positive ? b : a)/std::abs(move);
        if(in>first)
        {
            first=in;
            entry=positive ? n : n*(-1);
            penetration=depth;
        }
        last=std::min(last,out);
        return last>=0 && first<last && first<=1.;
    };
    // Most broad-phase hits are several metres off one face.
    auto face=[&](Point n,double r) {
        const auto v=Point{forward.dot(n),side.dot(n)};
        return interval(n,-r-car.Ahead(v),r+car.Ahead(v*(-1)));
    };
    if(!wall.Round() && (!face(wall.axis.normal(),wall.width) || !face(wall.axis,wall.length))) return {};
    for(int i=0;i<8;++i)
    {
        const Point n=forward*Body::Plane[i].x+side*Body::Plane[i].y;
        const double r=wall.Radius(n);
        if(!interval(n,-r-car.reach[i],r+car.reach[8-i])) return {};
    }
    // Round post vs polygon vertex. For circular objects the tangent
    // normal at a corner supplements the straight sides of the car.
    if(wall.Round() && minimum>0.)
    {
        const Point v{-offset.dot(forward),-offset.dot(side)};
        for(const auto& node:car.outline)
        {
            const Point ray=v-Point{node.x,std::copysign(node.y,v.y)};
            const double d=ray.dot(ray);
            if(d>.58 || d<1.e-9) continue;
            if(!face((forward*ray.x+side*ray.y)*(1./std::sqrt(d)),wall.width)) return {};
        }
    }
    if(first>=-1.e-8 && penetration>1.e-7)
        return {entry,penetration,std::max(0.,first),&wall};
    if(minimum>1.e-7) return {nearest,minimum,0.,&wall};
    return {};
}

inline Touch Find(Point start,Point end,Point forward,Chassis chassis,bool upper,const Grid& grid=World(),
                  double clearance=0.)
{
    Touch best;
    const auto move=end-start;
    int layer=-2;
    grid.Visit(start,end,[&](const Solid& s) {
        const auto d=end-s.middle;
        const auto n=s.axis.normal();
        if(std::abs(d.dot(n))>s.width+2.89+std::abs(move.dot(n)) ||
           std::abs(d.dot(s.axis))>s.length+2.89+std::abs(move.dot(s.axis))) return;
        if(s.upper!=upper)
        {
            if(layer==-2) layer=DeckRise(end)>3.1 ? int(upper) : -1;
            if(layer!=-1) return;
        }
        // A chassis in flight can clear a guardrail but still strike a post
        // or tunnel wall. Measure from the closest point on a sloping span.
        double height=s.height;
        if(clearance>0.)
        {
            const auto foot=s.middle+s.axis*Limit(d.dot(s.axis),-s.length,s.length);
            height+=Surface(foot,s.upper)-Surface(end,upper)-clearance;
            if(height<=0.) return;
        }
        const auto hit=Against(s,Body::Outline(chassis,height),end,move,forward);
        if(!hit) return;
        if(!best || hit.time<best.time-1.e-6 ||
           (hit.time<=best.time+1.e-6 && hit.depth>best.depth)) best=hit;
    });
    return best;
}
}
