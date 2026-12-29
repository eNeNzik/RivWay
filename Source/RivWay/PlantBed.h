#pragma once
#include "OuterSlope.h"
#include "SceneryKit.h"

namespace RivWay::Botany
{
// Maximum root radius of each clump, including the jitter within each
// crown in undergrowth.py. Shrub branches are much wider than their feet.
inline double RootSpread(Prefab plant)
{
    using enum Prefab;
    constexpr double grasses[]={.76,.57,.74,.9,.72,.8,.96,.91,.55,.67,.85,.9,.99,.74,.85,.86};
    static_assert(std::size(grasses)==int(Fallow)-int(BentGrass)+1);
    if(plant>=BentGrass && plant<=Fallow) return grasses[int(plant)-int(BentGrass)];
    if(plant>=Poppy && plant<=Fireweed) return .604;
    if(plant==Yucca) return .141;
    if(plant==Fern || plant==WoodFern) return .187;
    // The gravel scatter and the long axis of driftwood also need a
    // supporting plane where a beach crosses several terrain triangles.
    if(plant==Shingle) return .887;
    if(plant==Driftwood) return 1.235;
    return .377;
}

inline double CrownSpread(Prefab plant)
{
    using enum Prefab;
    // Horizontal envelope of the full source, with room for the breeze.
    constexpr double spread[]={.91,.77,1.02,1.53,1.,1.11,1.53,1.41,.91,.81,1.21,1.18,
        1.07,.78,1.33,1.43,1.16,1.89,2.31,1.75,2.01,1.25,1.06,.96,1.07,1.68,1.56,1.61,1.56,1.11};
    static_assert(std::size(spread)==int(Yucca)-int(BentGrass)+1);
    return plant>=BentGrass && plant<=Yucca ? spread[int(plant)-int(BentGrass)] :
           plant==Sunflower ? 1.09 : .925;
}

// Intersect the same two triangles as OuterSlope::Sample, using an
// absolute position. Coordinates outside the strip fall on the hillside.
inline double FillBed(const OuterSlope& fill,Point p)
{
    double bed=Ground(p);
    for(int i=0;i<OuterSlope::Rows-1;++i)
    {
        const auto& a=fill.left.v[i];
        const auto& b=fill.right.v[i+1];
        const auto diagonal=b.p-a.p,d=p-a.p;
        for(auto* corner:{&fill.left.v[i+1],&fill.right.v[i]})
        {
            const auto side=corner->p-a.p;
            const double det=diagonal.normal().dot(side);
            if(std::abs(det)<1.e-7) continue;
            const double u=d.normal().dot(side)/det,v=diagonal.normal().dot(d)/det;
            if(u<-.00001 || v<-.00001 || u+v>1.00001) continue;
            bed=std::max(bed,a.z+u*(b.z-a.z)+v*(corner->z-a.z));
        }
    }
    return bed;
}

inline constexpr Point Rim[]={{1.,0.},{.92387953,.38268343},{.70710678,.70710678},{.38268343,.92387953},
                               {0.,1.},{-.38268343,.92387953},{-.70710678,.70710678},{-.92387953,.38268343}};

// A single rigid clump can cross several triangles. Fit a secant plane
// through opposing samples. Shorten the clump before burying its uphill
// half. The fine blades on high settings have independent anchors.
template<class Height> bool Fit(Placement& plant,Height&& height,double limit=100.)
{
    using enum Prefab;
    const double radius=RootSpread(plant.model);
    const double span=std::max(plant.sx,plant.sy);
    double ratio=std::min(1.,limit/(CrownSpread(plant.model)*span));
    if(ratio<.365) return false;
    const bool bush=plant.model>=Boxwood && plant.model<=Yucca;
    const double z=height(plant.position);
    const double sink=plant.model==Yucca ? .121 : bush ? .046 : .023;
    for(int pass=0;pass<3;++pass)
    {
        const double reach=radius*span*ratio;
        double samples[16];
        Point grade{};
        for(int k=0;k<8;++k)
        {
            const Point offset=Rim[k]*reach;
            samples[k]=height(plant.position+offset)-z;
            samples[k+8]=height(plant.position-offset)-z;
            grade=grade+Rim[k]*((samples[k]-samples[k+8])/(8.*reach));
        }
        const double steep=grade.length();
        const double angle=bush ? .659 : 1.113;
        if(steep>angle) grade=grade*(angle/steep);
        double down=0.,up=0.;
        for(int k=0;k<8;++k)
        {
            const double rise=Rim[k].dot(grade)*reach;
            down=std::max({down,rise-samples[k],-rise-samples[k+8]});
            up=std::max({up,samples[k]-rise,samples[k+8]+rise});
        }
        const double threshold=bush ? .136 : .068;
        if(down+up>threshold && pass<2 && ratio>.49) { ratio*=.69; continue; }
        if(down+up>threshold*1.83) return false;
        plant.sx*=ratio;
        plant.sy*=ratio;
        plant.sz*=.731+.269*ratio;
        plant.height=z-sink*plant.sz-down;
        plant.base=plant.height;
        plant.grade=grade;
        return true;
    }
    return false;
}
}
