#pragma once
#include "RoadMap.h"

namespace RivWay
{
// A separate lens keeps inspection gestures away from the event selection,
// route, free cursor and garage departure point. Sizes are in 1280 x 720 UI
// units. Centre the visible coastline, leaving the dark apron at the bottom.
struct IslandPhoto
{
    static constexpr Point Home{768.,468.};
    static constexpr double Fit=.69,Maximum=3.7;
    bool active=false;
    double reveal=0,age=0,zoom=Fit,desired=Fit;
    Point centre=Home,target=Home;

    void Toggle()
    {
        active=!active;
        if(active && reveal==0)
        {
            centre=target=Home;
            zoom=desired=Fit;
        }
        age=0;
    }

    void Constrain()
    {
        // At fit size don't allow the island to drift off screen. At close
        // range leave room to examine the outermost beaches on all sides.
        const double dx=std::max(0.,Home.x-612./desired);
        const double dy=std::max(0.,Home.y-332./desired);
        target.x=Limit(target.x,Home.x-dx,Home.x+dx);
        target.y=Limit(target.y,Home.y-dy,Home.y+dy);
    }
    void Pan(Point delta)
    {
        target=target+delta*(1./desired);
        Constrain();
    }
    void Magnify(double factor,Point cursor={})
    {
        const double next=Limit(desired*factor,Fit,Maximum);
        target=target+cursor*(1./desired-1./next);
        desired=next;
        Constrain();
    }
    void Update(double dt)
    {
        age+=dt;
        reveal=Limit(reveal+(active ? 5.5 : -7.)*dt,0.,1.);
        // Interpolate the extents with the centre, keeping the inspected
        // ground point under the mouse through every frame of a zoom.
        const double a=1.-std::exp(-dt*16.);
        centre=centre+(target-centre)*a;
        zoom=1./((1.-a)/zoom+a/desired);
    }
};
}
