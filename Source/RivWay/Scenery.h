#pragma once
#include "IslandPlants.h"
#include "CivicMotion.h"
#include "BridgeKit.h"
#include "RoadFurniture.h"
#include "VergeKit.h"
#include "Harbour.h"
#include "SiteGardens.h"
#include "FrontGardens.h"
#include "SiteFoundations.h"

namespace RivWay
{
// These placements are independent of the foliage seed and density.
template<class Emit> void BuildFixedIsland(Emit& emit)
{
    for(const auto& p:SiteSockets())
    {
        emit(p);
        Foundations::Build(p,emit);
        if(p.model==Prefab::Precinct)
        {
            auto glass=p;
            glass.model=Prefab::CommandGlass;
            emit(glass);
        }
    }
    Structures::Build(emit);
    VergeKit::Build(emit);
    for(const auto& p:Street::Components()) emit(p);
    for(const auto& p:Wayside::Layout().parts)
    {
        emit(p);
        if(p.model==Prefab::MobileCrane)
        {
            // Keep translucent panes off the opaque Nanite body. Reuse
            // its placement including the terrain grade and clearing key.
            auto glazing=p;
            glazing.model=Prefab::CraneGlass;
            emit(glazing);
        }
    }
    for(const auto& p:Rural::Layout().parts) emit(p);
    // Register both sizes of lantern with their actual parents. A clearing
    // can move or hide a complete structure, including its rotating lens.
    auto waterSide=[&](const Placement& p) {
        emit(p);
        if(p.model!=Prefab::LightHouse && p.model!=Prefab::Daymark) return;
        const bool onLand=p.model==Prefab::LightHouse;
        auto optic=Structures::Attachment(p,Prefab::BeaconLens,0.,0.,onLand ? 31.102 : 12.834);
        const double scale=onLand ? 2.166 : 1.;
        optic.sx=p.sx*scale;
        optic.sy=p.sy*scale;
        optic.sz=p.sz*scale;
        emit(optic);
    };
    BuildTowns(waterSide,Gardens::PathLevel);
    const auto& circulation=Civic::LocalTraffic();
    for(const auto& p:Civic::District().parts)
    {
        // Local loops have priority junctions. Lights serve the other
        // crossings, where no vehicle will drive through a red signal.
        if(p.model!=Prefab::CivicLight || !circulation.CrossingInUse(p.anchor)) emit(p);
    }
    for(const auto& car:circulation.cars) emit(car.At(0));
    for(const auto& vessel:Harbour::FleetAtAnchor().models) waterSide(vessel);
}

template<class Emit> void AssembleIsland(const LayoutSettings& layout,Emit emit)
{
    BuildFixedIsland(emit);
    PlantIsland(layout,emit);
    Gardens::Borders(layout,emit);
    Gardens::Fronts(layout,emit);
}
}
