#pragma once
#include "IslandPlants.h"
#include "BridgeKit.h"
#include "RoadFurniture.h"
#include "VergeKit.h"
#include "Harbour.h"

namespace RivWay
{
// These placements are independent of the foliage seed and density.
template<class Emit> void BuildFixedIsland(Emit& emit)
{
    for(const auto& p:SiteSockets()) emit(p);
    Structures::Build(emit);
    VergeKit::Build(emit);
    for(const auto& p:Street::Components()) emit(p);
    BuildTowns(emit);
    for(const auto& vessel:Harbour::FleetAtAnchor().models) emit(vessel);
}

template<class Emit> void AssembleIsland(const LayoutSettings& layout,Emit emit)
{
    BuildFixedIsland(emit);
    PlantIsland(layout,emit);
}
}
