#pragma once
#include "ServicePlots.h"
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
// Distance between the lateral mating faces, before overlapping
// weathered edges. Keep in step with FORMATIONS in scenery/quarry.py.
inline constexpr double RockSpan(Prefab rock)
{
    return rock>=Prefab::Schist && rock<=Prefab::LavaRock ? 16.19 : 13.2;
}
struct Placement
{
    Prefab model;
    Point position;
    double height,heading;
    Point grade{};
    double sx=1,sy=1,sz=1;
    // Linked details use their parent's socket for editor clearings.
    Point anchor=position;
    double base=height;
};
struct LayoutSettings
{
    unsigned seed=392;
    double density=1;
};

template<class Stop> inline Placement SiteSocket(const Stop& site,bool police)
{
    auto p=site.Centre();
    const auto f=site.bay ? site.bay->forward : site.lane.Dir();
    const auto model=site.bay ? Prefab::Fuel : police ? Prefab::Precinct : Prefab::Workshop;
    if(!site.bay)
    {
        if(const auto* plot=DrivewayAt(site.lane.Road()))
            return {model,plot->front,plot->height,plot->forward.heading(),plot->grade};
        p=p+f.normal()*(site.lane.Road().startWidth+1.06);
    }
    return {model,p,Surface(p,site.lane.Road().main())-.025,f.heading(),Gradient(p,site.lane.Road().main())};
}
inline const auto& SiteSockets()
{
    static const auto places=[] {
        // Margin selection needs the building footprints before any lanes
        // or traffic exist. Read the same sockets in the same index order.
        std::array<Placement,std::size(Hideouts)+StationCount+std::size(PolicePosts)> list{};
        int i=0;
        int plot=0;
        auto district=[&](Prefab kind) {
            const auto& entry=DistrictLots().lots[plot++];
            list[i++]={kind,entry.front,entry.height,entry.forward.heading(),entry.grade};
        };
        for(size_t n=0;n<std::size(Hideouts);++n) district(Prefab::Workshop);
        for(const auto& bay:ServiceBays())
        {
            const auto p=bay.Pump();
            const bool main=Nearest(bay.origin).main();
            list[i++]={Prefab::Fuel,p,Surface(p,main)-.025,bay.forward.heading(),Gradient(p,main)};
        }
        for(size_t n=0;n<std::size(PolicePosts);++n) district(Prefab::Precinct);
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

// Stable per-location streams keep scenery edits local. Adding a plant to a
// bank won't reshuffle every other grove or change the alignment of a town.
struct Scatter
{
    unsigned state;
    explicit Scatter(unsigned seed,unsigned index=0) :state(seed^(index*0x9e3779b9u))
    {
        state^=state>>16;
        state*=0x7feb352du;
        state^=state>>15;
    }
    double noise()
    {
        state=1664525u*state+1013904223u;
        return (state>>8)/16777216.;
    }
    double between(double lo,double hi) { return lo+(hi-lo)*noise(); }
    template<size_t N> Prefab choose(const Prefab (&list)[N]) { return list[int(N*noise())]; }
};
}
