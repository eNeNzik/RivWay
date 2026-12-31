#pragma once
#include "WeatherCycle.h"
#include "ServicePlots.h"
#include "Terrain.h"

namespace RivWay::Weather
{
// Survey the surroundings once per frame. The finer tests for individual
// streaks use the local axes of the actual roof or elevated carriageway.
struct Cover
{
    const ServiceBay* bay=nullptr;
    Point span{},across{};
    double halfWidth=0.;
    bool tunnel=false;
    explicit Cover(Point here,bool upper)
    {
        const auto road=DrivingRoad(here,upper);
        if(!road.segment) return;
        tunnel=road.segment->tunnel() && road.distance<road.halfWidth+2.;
        bay=ServiceAt(*road.segment);
        if(!upper && DeckRise(here)>3.8)
        {
            const auto bridge=Nearest(here,-1,false,1);
            if(bridge.segment && bridge.distance<bridge.halfWidth+32.)
            {
                span=bridge.centre;
                halfWidth=bridge.halfWidth;
                across=bridge.dir.normal();
            }
        }
    }
    double Shade(Point at) const
    {
        if(tunnel) return 1.;
        double shadow=0.;
        if(bay)
        {
            const auto delta=at-bay->Pump();
            const double x=std::abs(delta.dot(bay->forward.normal()))-5.09;
            const double y=std::abs(delta.dot(bay->forward))-12.16;
            shadow=1.-Rise(std::max(x,y),-.24,.42);
        }
        if(halfWidth>0.)
            shadow=std::max(shadow,1.-Rise(std::abs((at-span).dot(across)),halfWidth-.5,halfWidth+.51));
        return shadow;
    }
};

// Each landscape contributes gradually in its transition zone. Sand never
// inherits rain. Alpine firs shed needles and petals, not maple foliage.
struct Habitat
{
    double arid,grain,mountain,wood;
    explicit Habitat(Point p)
    {
        const Ecology::Climate c(p);
        arid=c.arid;
        mountain=c.peaks*(1.-arid);
        grain=c.crops*(1.-arid)*(1.-mountain);
        wood=c.timber*(1.-arid)*(1.-grain)*(1.-mountain);
    }
};
}
