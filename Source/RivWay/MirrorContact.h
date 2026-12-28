#pragma once
#include "VehicleHull.h"

namespace RivWay::Body
{
// Every housing has a different height. Slices are measured on the other
// vehicle's triangles, between the top and bottom of that housing. A low
// bonnet can therefore pass under a taller vehicle's side mirror.
struct WindowLayer
{
    int low,high;
    int housing[16];
    Limits slice[std::size(Shapes)];
};

constexpr WindowLayer MirrorCuts[]={
#include "MirrorContour.inl"
};
static_assert(std::size(MirrorCuts)==std::size(Shapes));

struct Pods
{
    Hull window[std::size(Shapes)];
    Point corner[16];

    void Fit(const WindowLayer& item)
    {
        for(size_t j=0;j<std::size(Shapes);++j)
            window[j].Fit(item.slice[j],{},false);
        for(int i=0;i<16;++i)
        {
            // The pod is offset from the origin. The inboard distances
            // can be negative. Each opposed pair of axes is independent.
            const int j=(i+1)%16;
            auto normal=[](int k){ return k<=8 ? Plane[k] : Plane[k-8]*(-1.); };
            const auto a=normal(i),b=normal(j);
            corner[i]=(a.normal()*item.housing[j]-b.normal()*item.housing[i])*(.001/a.normal().dot(b));
        }
    }

    double Reach(Point local,int which) const
    {
        if(which>=0) return window[which].Ahead(local);
        if(which==-1) local.y=-local.y;
        const int k=Hull::Corner(local);
        return corner[local.y<0 ? 15-k : k].dot(local);
    }
};

inline const Pods& Trim(int id)
{
    static const auto all=[] {
        std::array<Pods,std::size(Shapes)> items;
        for(size_t i=0;i<items.size();++i) items[i].Fit(MirrorCuts[i]);
        return items;
    }();
    return all[id];
}
}
