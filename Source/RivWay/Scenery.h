#pragma once
#include "RoadSession.h"
#include "Terrain.h"

namespace RivWay
{
// All layout data is independent of Unreal and uses metres. The same
// generator is run by the editor, the cooked game and the geometry tests.
enum class Prefab
{
#define RIV_PREFAB(Mesh, Group, Range, Shade) Mesh,
#include "PrefabList.inl"
#undef RIV_PREFAB
    Count
};
struct PrefabModel
{
    const char* name;
    const char* group;
    int range;
    bool shadow;
};
inline constexpr PrefabModel Prefabs[]={
#define RIV_PREFAB(Mesh, Group, Range, Shade) {#Mesh,#Group,Range,Shade},
#include "PrefabList.inl"
#undef RIV_PREFAB
};
static_assert(std::size(Prefabs)==int(Prefab::Count));
struct Placement
{
    Prefab model;
    Point position;
    double height,heading;
    Point grade{};
    double sx=1,sy=1,sz=1;
};
struct LayoutSettings
{
    unsigned seed=392;
    double density=1;
};

inline Placement SiteSocket(const RoadStop& site,bool police)
{
    auto p=site.Centre();
    const auto f=site.bay ? site.bay->forward : site.lane.Dir();
    if(!site.bay) p=p+f.normal()*(site.lane.Road().startWidth+.27);
    const auto model=site.bay ? Prefab::Fuel : police ? Prefab::Precinct : Prefab::Workshop;
    return {model,p,Surface(p,site.lane.Road().main())-.025,f.heading(),Gradient(p,site.lane.Road().main())};
}
inline const auto& SiteSockets()
{
    static const auto places=[] {
        std::array<Placement,GarageCount*2+StationCount> list{};
        int i=0;
        for(bool police:{false,true}) for(const auto& stop:Roadside(police))
            if(!stop.bay || !police) list[i++]=SiteSocket(stop,police);
        return list;
    }();
    return places;
}
inline bool WithinSite(Point p,double clearance=0)
{
    for(const auto& plot:SiteSockets())
    {
        const Point d=p-plot.position;
        if(d.dot(d)>(34+clearance)*(34+clearance)) continue;
        const Point along{std::cos(plot.heading),std::sin(plot.heading)};
        const bool pump=plot.model==Prefab::Fuel;
        if(std::abs(d.dot(along))>(pump ? 14. : 17.)+clearance) continue;
        const double y=d.dot(along.normal());
        if(y>=(pump ? -6. : -1.)-clearance && y<=(pump ? 19. : 24.)+clearance) return true;
    }
    return false;
}
template<class Emit> void AssembleIsland(const LayoutSettings&,Emit emit)
{
    for(const auto& p:SiteSockets()) emit(p);
}
}
