#pragma once
#include "IslandShore.h"
#include "CivicGrid.h"
#include "OuterSlope.h"
#include "Wayside.h"

namespace RivWay
{
namespace Botany
{
using Species=Prefab;
struct Footprint { double leaves,wood,height; };
inline constexpr Footprint Radius(Species tree)
{
    switch(tree)
    {
#define RIV_TREE(Name,Leaves,Wood,Height) case Prefab::Name: return {Leaves*.001,Wood*.001,Height*.001};
#include "CrownFootprints.inl"
#undef RIV_TREE
        default: return {};
    }
}

struct Habitat
{
    double canopy,meadow,rock;
    Species trees[6],grasses[5],shrubs[4],flowers[3],stones[4],litter[5];
};

inline const Habitat& Zone(Point p,bool maritime=false)
{
    using enum Prefab;
    static constexpr Habitat highland{
        .61,.74,.34,{Fir,Spruce,Spruce,Larch,Pine,Fir},
        {BlueFescue,MoorGrass,HeatherGrass,BentGrass,GoldOats},{JuniperBush,RockRose,Sage,Fern},
        {Lupine,Yarrow,Fireweed},{Granite,Basalt,Shale,Quartz},{Talus,Gravel,Needles,Pinecones,Cairn}};
    static constexpr Habitat wildwood{
        .93,1.,.19,{Redwood,Fir,Cedar,Spruce,Pine,Larch},
        {Sedge,HeatherGrass,Bracken,Clover,DitchGrass},{WoodFern,Fern,Hazel,Bramble},
        {Fireweed,Buttercup,Lupine},{MossStone,Shale,Granite,Basalt},{Needles,BranchPile,Pinecones,MossPatch,DryLeaves}};
    static constexpr Habitat badlands{
        .056,.28,.52,{Juniper,Juniper,Pine,Palm,Juniper,Pine},
        {DuneGrass,Steppe,Steppe,GoldOats,MoorGrass},{Manzanita,Chamise,Yucca,Sage},
        {Poppy,Yarrow,Lavender},{RedRock,Sandstone,RedRock,Limestone},{Gravel,Talus,Cairn,Shingle,Gravel}};
    static constexpr Habitat paddock{
        .30,1.11,.061,{Oak,Beech,Cypress,Birch,Aspen,Maple},
        {Fallow,GoldOats,RyeTuft,Clover,CreepingGrass},{Hawthorn,Briar,Spirea,Bramble},
        {Sunflower,Poppy,Cornflower},{Limestone,MossStone,Quartz,Shale},{DryLeaves,Gravel,BranchPile,Shingle,DryLeaves}};
    static constexpr Habitat park{
        .41,.73,.03,{Maple,Cypress,Oak,Palm,Cypress,Aspen},
        {BentGrass,BentGrass,CreepingGrass,BlueFescue,RyeTuft},{Boxwood,Spirea,Hawthorn,Briar},
        {Daisy,Cosmos,Lavender},{Quartz,Limestone,Basalt,Granite},{Gravel,DryLeaves,MossPatch,Shingle,DryLeaves}};
    static constexpr Habitat seaboard{
        .39,.69,.19,{Alder,Palm,Pine,Cypress,Juniper,Pine},
        {DuneGrass,SeaGrass,SeaGrass,BlueFescue,DitchGrass},{Manzanita,RockRose,Chamise,JuniperBush},
        {Lavender,Yarrow,Daisy},{Shale,Basalt,Sandstone,Granite},{Shingle,Gravel,BranchPile,Shingle,Driftwood}};
    static constexpr Habitat waterline{
        .68,1.12,.20,{Willow,Birch,Alder,Aspen,Beech,Willow},
        {Sedge,Reed,DitchGrass,Reed,Bracken},{Briar,Hazel,WoodFern,Fern},
        {Buttercup,Cosmos,Daisy},{MossStone,Shale,Granite,Limestone},{MossPatch,DryLeaves,Driftwood,Shingle,BranchPile}};
    static constexpr Habitat copse{
        .65,.94,.09,{Oak,Beech,Maple,Pine,Aspen,Birch},
        {BentGrass,Clover,RyeTuft,CreepingGrass,HeatherGrass},{Hawthorn,Spirea,Bramble,Hazel},
        {Daisy,Cornflower,Cosmos},{MossStone,Basalt,Quartz,Shale},{DryLeaves,Gravel,BranchPile,MossPatch,Needles}};
    const auto [x,y]=Plan(p);
    if(LakeDistance(p)<LakeRadius+172 || RiverDistance(p)<144) return waterline;
    if((TownPlan::BridgeQuarter && (p-CityHub).length()<693) || (x>699 && x<859 && y>664 && y<726)) return park;
    if(x<510+21*std::cos(y/60) && y<482+18*std::sin(x/65)) return highland;
    if(y<416-31*std::cos(x/94) && x>488) return badlands;
    if(maritime) return seaboard;
    if(x>981+32*std::cos(y/38) && y<783) return paddock;
    return x<689+38*std::cos(y/50) ? wildwood : copse;
}

inline bool DryLand(Point p)
{
    if((LakeDistance(p)<LakeRadius+145 && Relief::Shoulder(p)<12) || RiverDistance(p)<117) return false;
    const auto rim=Nearest(p,-1,true);
    return (p-rim.centre).dot(rim.dir.normal())<-4;
}
}
}
