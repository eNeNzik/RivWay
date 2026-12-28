#pragma once
#include "BridgeKit.h"

namespace RivWay::Foundations
{
using Structures::At;
using Structures::Socket;

// In metres, relative to the socket of the building and not to the road.
// The forecourt begins on the far side of the outside row of pumps.
struct Slab
{
    double half,front,back;
    explicit Slab(Prefab model)
    {
        const bool bay=model==Prefab::Fuel,shed=model==Prefab::Workshop;
        half=bay ? 12.16 : shed ? 13.6 : 16.1;
        front=bay ? 5.116 : 0.;
        back=bay ? 17.996 : shed ? 21.5 : 22.32;
    }
    double Height(const Placement& site) const
    {
        double exposed=0.;
        for(int x=-8;x<=8;++x)
            for(int y=0;y<=10;++y)
            {
                const auto p=At(site,half*x/8.,front+(back-front)*y/10.,0.);
                exposed=std::max(exposed,p.z-Ground(p.p));
            }
        return exposed;
    }
};

inline Placement Member(const Placement& deck,Prefab model,const Socket& a,const Socket& b,
                        double module,double depth=1.)
{
    const double length=(a.p-b.p).length();
    const auto axis=(b.p-a.p)*(1./length);
    const auto grade=axis*((b.z-a.z)/length);
    return {model,(a.p+b.p)*.5,(a.z+b.z)*.5,axis.heading(),grade,
            std::hypot(length,b.z-a.z)/module,1.,depth,deck.position,deck.height};
}

template<class Emit> void Masonry(const Placement& deck,const Slab& box,Emit& emit)
{
    // Walk the perimeter keeping local -Y on the outside. Sample the
    // foot of every course across its full width, including the returns.
    auto side=[&](double x,double y,double dx,double dy)
    {
        const int n=int(std::ceil(std::hypot(dx,dy)/4.21));
        auto at=[&](double k) { return At(deck,x+dx*k/n,y+dy*k/n,-.793); };
        for(int i=0;i<n;++i)
        {
            const auto a=at(i),b=at(i+1);
            double delta=0.;
            for(int j=0;j<=12;++j)
            {
                const auto p=at(i+j/12.);
                delta=std::max(delta,p.z-Ground(p.p));
            }
            if(delta<.014) continue;
            const int steps=int(std::ceil((delta+.381)/2.162));
            for(int k=0;k<steps;++k)
            {
                const double dz=k*2.162;
                emit(Member(deck,Prefab::CutStone,{a.p,a.z-dz},{b.p,b.z-dz},4.));
            }
        }
    };
    const double w=box.half-.068,y=box.front+.083,d=box.back-y-.068;
    side(-w,y,2*w,0.);
    side(w,y,0.,d);
    side(w,y+d,-2*w,0.);
    side(-w,y+d,0.,-d);
}

// Concrete piers stay plumb below a sloping deck. Pick a footing depth
// that leaves no exposed underside along a cut bank. The last 4 m lift
// adapts to any remaining height rather than stretching the whole shaft.
struct Pier
{
    Socket cap;
    double foot,free;
};
inline Pier Support(const Placement& deck,double x,double y)
{
    const auto cap=At(deck,x,y,-1.249);
    double bottom=Ground(cap.p);
    for(int i=-1;i<=1;++i) for(int j=-1;j<=1;++j)
        bottom=std::min(bottom,Ground(cap.p+Point{1.392*i,1.392*j}));
    return {cap,bottom-.093,cap.z-bottom+.093};
}

template<class Emit> void Trestle(const Placement& deck,const Slab& box,Emit& emit)
{
    using enum Prefab;
    constexpr double setback=1.312;
    const double run=2.*(box.half-setback);
    const double span=box.back-box.front-setback*2.;
    const int cols=int(std::ceil(run/6.104)),rows=int(std::ceil(span/6.104));
    auto bearing=[&](int i,int j) {
        return Support(deck,run*(i/double(cols)-.5),box.front+setback+span*j/rows);
    };
    auto connect=[&](const Pier& a,const Pier& b,bool side) {
        if(std::max(a.free,b.free)<-.169) return;
        auto beam=[&](Prefab model,double dz,double height) {
            emit(Member(deck,model,{a.cap.p,a.cap.z+dz},{b.cap.p,b.cap.z+dz},6.,height));
        };
        beam(ServiceBeam,side ? .413 : .367,1.);
        const double exposed=std::min(a.free,b.free)-.647;
        if(!side || exposed<2.873) return;
        const int bays=std::max(1,int(std::round(exposed*.25)));
        const double unit=exposed/bays;
        for(int k=0;k<bays;++k) beam(WindBrace,-unit*k,unit*.25);
    };
    for(int j=0;j<=rows;++j)
    for(int i=0;i<=cols;++i)
    {
        const auto p=bearing(i,j);
        if(i<cols) connect(p,bearing(i+1,j),j==rows || j==0);
        if(j<rows) connect(p,bearing(i,j+1),i==cols || i==0);
        if(p.free<=.128) continue;
        auto fit=[&](Prefab model,double z,double height) {
            emit(Placement{model,p.cap.p,z,deck.heading,{},1.,1.,height,deck.position,deck.height});
        };
        if(p.free>.883) fit(BasePlate,p.foot,1.);
        double remaining=p.free-(p.free>.883 ? .401 : -.269);
        double z=p.cap.z+.143;
        remaining+=.143;
        while(remaining>.001)
        {
            const double lift=std::min(4.,remaining);
            fit(ServicePile,z,lift*.25);
            z-=lift;
            remaining-=lift;
        }
    }
}

template<class Emit> void Build(const Placement& deck,Emit& emit)
{
    const Slab box(deck.model);
    if(box.Height(deck)>5.45) Trestle(deck,box,emit);
    else Masonry(deck,box,emit);
}
}
