#pragma once
#include "IslandPlants.h"

namespace RivWay
{
template<class Emit> void AssembleIsland(const LayoutSettings& layout,Emit emit)
{
    for(const auto& p:SiteSockets()) emit(p);
    BuildTowns(emit);
    PlantIsland(layout,emit);
}
}
