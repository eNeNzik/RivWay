#pragma once
#include "IslandPlants.h"
#include "BridgeKit.h"
#include "RoadFurniture.h"
#include "VergeKit.h"
#include "Harbour.h"

namespace RivWay
{
template<class Emit> void AssembleIsland(const LayoutSettings& layout,Emit emit)
{
    for(const auto& p:SiteSockets()) emit(p);
    Structures::Build(emit);
    VergeKit::Build(emit);
    for(const auto& p:Street::Components()) emit(p);
    BuildTowns(emit);
    for(const auto& vessel:Harbour::FleetAtAnchor().models) emit(vessel);
    PlantIsland(layout,emit);
}
}
