#pragma once
#include "Harbour.h"
#include "BridgeKit.h"

// Each object projects its own local cross-section onto the actual water
// surface. No transparent quads, extra depth layers, or impact surfaces.
namespace RivWay::Breakers
{
struct Profile
{
    int slot;
    Prefab model;
    double span,offset,reach,line,energy,along,across;
};
inline constexpr Profile Atlas[]={
#define RIV_SURF(I,M,...) {I,Prefab::M,__VA_ARGS__},
#include "WashAtlas.inl"
#undef RIV_SURF
};

struct Frame
{
    Point origin,forward;
    double halfX,halfY,u,v;
    int body,slot;
    Point Local(Point p) const
    {
        return {.5+(p-origin).dot(forward)*u,.5+(p-origin).dot(forward.normal())*v};
    }
    bool Affects(Point p,Point extent) const
    {
        const Point d=p-origin;
        // Project the world-aligned rectangle onto both axes of the
        // waterline. The filter is conservative at oblique crossings.
        const double x=std::abs(forward.x),y=std::abs(forward.y);
        return std::abs(d.dot(forward))<=halfX+extent.x*x+extent.y*y &&
               std::abs(d.dot(forward.normal()))<=halfY+extent.x*y+extent.y*x;
    }
};

struct Water
{
    Point p;
    double z,depth;
    int bed=-1;
    Water Half(Water b) const
    {
        return {(p+b.p)*.5,(z+b.z)*.5,(depth+b.depth)*.5};
    }
};
struct Pair
{
    const Frame* a=nullptr;
    const Frame* b=nullptr;
    bool crowded=false;
    int Code() const { return (a ? a->slot : 0)+(b ? b->slot*16 : 0); }
    Point First(Point p) const { return a ? a->Local(p) : Point{}; }
    Point Second(Point p) const { return b ? b->Local(p) : Point{}; }
};

// Within a single flat body, an original bed index uniquely determines
// position, surface normal and signed depth. Each projected foam frame
// has its own UVs, so its corners must remain separate. New midpoints
// and the sloped river carry no bed index and keep their per-face data.
struct SurfaceIndex
{
    std::vector<int> index;
    template<class Write> int Corner(Water q,Pair mask,Write&& write)
    {
        if(q.bed<0 || mask.a || mask.b) return write();
        const auto k=size_t(q.bed);
        if(k>=index.size()) index.resize(k+1,-1);
        int& id=index[k];
        if(id<0) id=write();
        return id;
    }
};

// Each large water tile holds just the list of objects whose footprint
// reaches it. Subdivide only where three different masks meet, maintaining
// the linear depth and slope of the original triangle on each child.
struct Tile
{
    std::vector<const Frame*> close;
    Pair Lookup(int body,Point centre,Point extent) const
    {
        Pair hit;
        for(const auto* f:close)
        {
            if(f->body!=body || !f->Affects(centre,extent)) continue;
            if(!hit.a) hit.a=f;
            else if(!hit.b) hit.b=f;
            else { hit.crowded=true; break; }
        }
        return hit;
    }
    template<class Emit> void Slice(int body,Water a,Water b,Water c,Emit& emit,int step=0) const
    {
        const Point lo{std::min({a.p.x,b.p.x,c.p.x}),std::min({a.p.y,b.p.y,c.p.y})};
        const Point hi{std::max({a.p.x,b.p.x,c.p.x}),std::max({a.p.y,b.p.y,c.p.y})};
        const Pair hit=Lookup(body,(hi+lo)*.5,(hi-lo)*.5);
        if(hit.crowded && step<5)
        {
            const Water ab=a.Half(b),bc=b.Half(c),ca=c.Half(a);
            Slice(body,a,ab,ca,emit,step+1);
            Slice(body,ab,b,bc,emit,step+1);
            Slice(body,ca,bc,c,emit,step+1);
            Slice(body,ab,bc,ca,emit,step+1);
        }
        else emit(a,b,c,hit);
    }
    // At sea only cells with local detail need the 16 m grid. This also
    // keeps UV magnitudes low for large distant, partly empty tiles.
    template<class Emit> void Shelf(Point lo,double span,Emit& emit) const
    {
        const Point half{span*.5,span*.5};
        const Pair mask=Lookup(0,lo+half,half);
        if(mask.a && span>Grid+.01)
        {
            for(int i=0;i<2;++i) for(int j=0;j<2;++j)
                Shelf({lo.x+i*half.x,lo.y+j*half.y},span*.5,emit);
            return;
        }
        const Water a{lo,SeaLevel,20.},b{{lo.x,lo.y+span},SeaLevel,20.};
        const Water c{{lo.x+span,lo.y+span},SeaLevel,20.},d{{lo.x+span,lo.y},SeaLevel,20.};
        if(mask.crowded)
        {
            Slice(0,a,b,c,emit);
            Slice(0,a,c,d,emit);
        }
        else
        {
            emit(a,b,c,mask);
            emit(a,c,d,mask);
        }
    }
};

struct Field
{
    std::vector<Frame> items;
    void Add(const Placement& p)
    {
        for(const auto& profile:Atlas) if(profile.model==p.model)
        {
            if(p.sx<=0. || p.sy<=0.) return;
            const Point dir{std::cos(p.heading),std::sin(p.heading)};
            const auto centre=p.position+dir*(p.sx*profile.offset);
            const bool lake=LakeDistance(centre)<LakeRadius+87.;
            const int body=lake ? 1 : p.model==Prefab::TideMark ? 2 : 0;
            if(std::abs(p.height+profile.line*p.sz-Shore::Level(Shore::Water(body),centre))>.63) return;
            items.push_back({centre,dir,p.sx*(profile.along+profile.reach),p.sy*(profile.across+profile.reach),
                             1./(p.sx*profile.span),1./(p.sy*profile.span),body,profile.slot});
            return;
        }
    }
    template<class Keep> void Populate(Keep keep)
    {
        items.clear();
        for(const auto& a:Harbour::FleetAtAnchor().models) if(keep(a)) Add(a);
        Structures::Build([&](const Placement& p){
            if((p.model==Prefab::TideMark || p.model==Prefab::LunaPylon) && keep(p)) Add(p);
        });
    }
    Tile Query(Point lo,double span) const
    {
        Tile res;
        const Point half{span*.5,span*.5};
        for(const auto& f:items)
            if(f.Affects(lo+half,half)) res.close.push_back(&f);
        return res;
    }
};
}
