#pragma once
#include "IslandPlants.h"
#include "BridgeKit.h"

namespace RivWay
{
template<class Emit> void AssembleIsland(const LayoutSettings& layout,Emit emit)
{
    for(const auto& p:SiteSockets()) emit(p);
    Structures::Build(emit);
    BuildTowns(emit);
    PlantIsland(layout,emit);
}
}
