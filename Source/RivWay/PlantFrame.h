#pragma once
#include "LandCover.h"

namespace RivWay::Understory
{
// A right-handed plot basis follows the bank on either side of a road.
// The material reads pegs in this local order. Mirroring a plot, or a
// quarter turn, also changes which two vertices own the shared diagonal.
struct PlantFrame
{
    const Plot& tile;
    int turns;
    bool mirror;
    PlantFrame(const Plot& p,int rotation) : tile(p),turns(p.nx==p.ny ? rotation&3 : rotation&2)
    {
        const auto east=p.v[1].p-p.v[0].p;
        const auto south=p.v[p.nx+1].p-p.v[0].p;
        mirror=east.normal().dot(south)<0.;
    }
    int Index(int u,int v) const
    {
        const int x=mirror ? tile.nx-u : u;
        switch(turns)
        {
        case 1: return tile.Id(tile.nx-v,x);
        case 2: return tile.Id(tile.nx-x,tile.ny-v);
        case 3: return tile.Id(v,tile.ny-x);
        default:return tile.Id(x,v);
        }
    }
    double Weight(int u,int v) const
    {
        const int a=Index(u,v);
        const double mask=std::abs(tile.v[a].weight);
        if(u==tile.nx || v==tile.ny) return mask;
        const int d=Index(u+1,v+1),n=tile.nx+1;
        const int corner=tile.Id(std::min(a%n,d%n),std::min(a/n,d/n));
        const bool invert=(tile.v[corner].weight<0.)!=bool((turns&1)^int(mirror));
        return invert ? -mask : mask;
    }
};
}
