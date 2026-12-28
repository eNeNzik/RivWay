#pragma once
#include "BridgeKit.h"
#include "PlantBed.h"
#include "Rural.h"

namespace RivWay::Gardens
{
// All heights are measured in the inclined frame of the driveway. Terrain
// gets cut beneath this plot so sampling Ground() would leave bare spots
// uphill, and plants apparently hovering over the retaining wall downhill.
inline constexpr double Soil=.0435;

inline double Room(double x,double y)
{
    // Reserve the apron, sliding doors, spare wheels and wood stack.
    const double u=std::abs(x);
    double space=std::min({13.215-u,y-3.393,21.191-y,
                           std::max(u-5.986,5.943-y),u-3.362});
    if(x<0.)
    {
        space=std::min({space,std::max({-5.31-x,x+3.668,4.76-y,y-6.12}),
                        std::max({-11.47-x,x+9.823,10.951-y,y-17.16})});
    }
    // Each side of the split rail has its own planting strip.
    return std::min(space,std::abs(u-11.926)-.125);
}

template<class Emit> void Borders(const LayoutSettings& settings,Emit& emit)
{
    using enum Prefab;
    if(settings.density<=0) return;
    constexpr Prefab meadow[]={BentGrass,MoorGrass,RyeTuft,HeatherGrass,Clover,GoldOats,CreepingGrass};
    constexpr Prefab arid[]={DuneGrass,Steppe,GoldOats,CreepingGrass,Fallow};
    constexpr Prefab shrubs[]={JuniperBush,RockRose,WoodFern,Sage,Fern};
    constexpr Prefab xeric[]={Chamise,Sage,Yucca,RockRose};
    constexpr Prefab flowers[]={Daisy,Cornflower,Yarrow,Buttercup,Poppy,Lavender};
    int lot=0;
    for(const auto& plot:SiteSockets())
    {
        if(plot.model!=Workshop) continue;
        const Ecology::Climate climate(plot.position);
        const bool dry=climate.arid>.456;
        Scatter r(settings.seed+0x4321182u,lot++);
        auto insert=[&](Prefab kind,double x,double y,double size,double height)
        {
            auto bed=Structures::Attachment(plot,kind,x,y,Soil);
            const double space=Room(x,y);
            const double w=std::min(size,space/Botany::CrownSpread(kind));
            if(w<size*.389) return;
            const double h=height*std::sqrt(w/size);
            // Keep the roots in the exact same plane as the position
            // returned by Structures::At, even with crossfall and grade.
            bed.heading+=r.noise()*2*Pi;
            bed.sx=bed.sy=w;
            bed.sz=h;
            emit(bed);
        };
        for(int side:{-1,1})
        {
            // Two scales of overlap. Larger bushes grow at the fence,
            // while small clover and daisies stay near the wheel stop.
            for(int i=0;i<368*settings.density;++i)
            {
                const double x=side*r.between(3.467,13.135),y=r.between(3.46,21.12);
                const double t=.52+.238*std::sin(x*2.74+y*1.051)+.221*std::sin(y*2.511-x*1.674);
                const double dice=r.noise();
                if(dice<.103*t && std::abs(x)>6.6 && y>4.55)
                {
                    const auto kind=dry ? r.choose(xeric) : r.choose(shrubs);
                    const double w=r.between(.667,1.076);
                    insert(kind,x,y,w,w*r.between(.74,1.03));
                }
                else if(dice>.847)
                {
                    const auto kind=dry ? (t>.481 ? Yarrow : Lavender) : r.choose(flowers);
                    const double w=r.between(.61,.977);
                    insert(kind,x,y,w,w);
                }
                else
                {
                    const auto kind=dry ? r.choose(arid) : r.choose(meadow);
                    const double w=r.between(.715,1.102);
                    const double h=kind==Clover ? .935 : w*(.553+.724*t);
                    insert(kind,x,y,w,h);
                }
            }
        }
    }
}
}
