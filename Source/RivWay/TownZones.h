#pragma once
#include "RoadMap.h"

namespace RivWay::TownPlan
{
// This island uses a dry valley at the high interchange. Keep the modular
// lower town available to map authors without reserving any land for it.
inline constexpr bool BridgeQuarter=false;

enum class Kind { City,Port,Town,Peak,Vineyard,Valley,Desert,Fields };
struct Area
{
    Kind kind;
    Point centre;
    double width,depth;
    double proportion;
};

// Centres and radii are expressed in the same plan grid as IslandRoutes.h.
// Reorder overlapping areas to change which frontage takes precedence.
inline constexpr Area Districts[]={
    {Kind::City,{1088,196},76,66,.89},
    {Kind::Port,{1386,735},43,66,.74},
    {Kind::Port,{722,777},47,34,.65},
    {Kind::Port,{171,775},57,47,.71},
    {Kind::Port,{1426,172},43,42,.57},
    {Kind::Town,{770,725},86,39,.91},
    {Kind::Town,{828,656},48,24,.64},
    {Kind::Town,{1101,718},53,29,.84},
    {Kind::Town,{288,729},31,35,.57},
    {Kind::Town,{279,529},24,24,.73},
    {Kind::Town,{1104,421},38,34,.62},
    {Kind::Peak,{324,191},57,37,.57},
    {Kind::Peak,{424,286},57,44,.33},
    {Kind::Peak,{221,270},55,36,.42},
    {Kind::Peak,{320,461},63,34,.28},
    {Kind::Vineyard,{631,672},68,73,.32},
    {Kind::Vineyard,{1340,622},85,96,.45},
    {Kind::Vineyard,{1182,531},69,64,.43},
    {Kind::Valley,{412,693},114,132,.128},
    {Kind::Valley,{119,564},109,131,.171},
    {Kind::Valley,{614,551},136,115,.116},
    {Kind::Desert,{798,243},282,195,.122},
    {Kind::Desert,{1307,252},226,221,.208},
    {Kind::Fields,{1207,665},319,209,.21}
};

inline const Area* Neighbourhood(Point point)
{
    const auto p=Plan(point);
    for(const auto& area:Districts)
    {
        const auto d=p-area.centre;
        if(d.x*d.x/(area.width*area.width)+d.y*d.y/(area.depth*area.depth)<1.)
            return !BridgeQuarter && area.kind==Kind::City ? nullptr : &area;
    }
    return nullptr;
}

inline bool BuiltUp(Point p)
{
    const auto* area=Neighbourhood(p);
    using enum Kind;
    return area && (area->kind==Town || area->kind==City || area->kind==Port);
}
}
