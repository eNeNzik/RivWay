#pragma once
#include "Terrain.h"

// All poses use metres and a horizontal field of view. Share the exact
// flight grid with the atlas bake, including the clearance over tunnel roofs.
namespace RivWay::IslandSurvey
{
constexpr int Columns=36,Rows=64;
constexpr double Clearance=731.,Inset=3.,Lens=79.;
struct Sector
{
    int x,y;
    double top;

    int Column() const { return (x+640)/Columns; }
    int Row() const { return (y+640)/Rows; }
    Point Centre() const { return {(x+Columns*.5)*Grid,(y+Rows*.5)*Grid}; }
};

inline const std::vector<Sector>& Views()
{
    static const auto sectors=[] {
        std::vector<Sector> out;
        for(int x=-640;x<640;x+=Columns) for(int y=-640;y<256;y+=Rows)
        {
            double high=SeaLevel-20.;
            for(int j=y;j<=y+Rows;++j) for(int i=x;i<=std::min(x+Columns,640);++i)
                high=std::max(high,TerrainSample(i,j));
            if(high<=SeaLevel-.5) continue;
            for(const auto& hill:TunnelHills())
            {
                const auto p=(hill.entrance+hill.exit)*.5;
                if(p.x<x*Grid-422. || p.x>(x+Columns)*Grid+422. ||
                   p.y<y*Grid-422. || p.y>(y+Rows)*Grid+422.) continue;
                high=std::max(high,TunnelCrest(p)+36.);
            }
            out.push_back({x,y,high});
        }
        return out;
    }();
    return sectors;
}
}
