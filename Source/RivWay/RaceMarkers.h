#pragma once
#include "RoadSession.h"
#include "CameraRig.h"

namespace RivWay
{
// Projected labels share one layout. Start with the nearest driver and
// move only the labels of more distant cars that would cover that driver.
struct RaceTags
{
    struct Box { double x,top,bottom,half; };
    // Both fading gates have fixed positions. Leave space for every driver too.
    std::array<Box,RivalCount+3> cars{};
    int used=0;
    void Reserve(double x,double y,double width,double height)
    {
        if(used<int(cars.size())) cars[used++]={x,y-height*.5,y+height*.5,width*.5};
    }
    double Lift(double x,double bottom,double width,double height) const
    {
        // A car farther up a hill can project below an earlier tag. A
        // lift may then intersect a box already checked on this pass.
        // Each collision moves strictly above that box, so this terminates.
        for(int i=0;i<used;)
        {
            const auto& near=cars[i++];
            if(std::abs(near.x-x)<near.half+width*.5+2. &&
               bottom>near.top-3. && bottom-height<near.bottom+3.)
            {
                bottom=near.top-3.;
                i=0;
            }
        }
        return bottom;
    }
    double Place(double x,double bottom,double width,double height)
    {
        bottom=Lift(x,bottom,width,height);
        Reserve(x,bottom-height*.5,width,height);
        return bottom;
    }
};

// Keep the departing gate alive after the course itself has been released.
// Both the projected type and the depth-tested pillar read this same pair.
struct GateMarker
{
    Lane lane;
    int event=-1,number=0;
    bool last=false;
    double opacity=0.;
    bool Visible() const { return number>0 && opacity>.001; }
    bool Covered() const { return lane.Road().tunnel() || (!lane.Road().main() && DeckRise(lane.Centre())>4.); }
    double Height() const { return Covered() ? 3.5 : 6.7; }
    double TextHeight(double range) const { return Height()+.59*CameraRig::LegendSize(range,Covered(),last); }
    double Strength(double range) const { return opacity*Smooth((1050.-range)/115.); }
    bool Same(const GateMarker& other) const
    {
        return event==other.event && number==other.number && last==other.last &&
               lane.edge==other.lane.edge && std::abs(lane.offset-other.lane.offset)<.01;
    }
};
struct RaceMarkers
{
    static constexpr double In=.20,Out=.16;
    GateMarker current{},departing{};
    double rise=0.,fall=0.,previousOpacity=0.;
    void Update(const RoadSession& s,double dt,bool road,bool visitor)
    {
        if(!road || s.crash.Active() || s.RacePolice() || s.duel.Spectating(visitor) || s.result.busted)
        {
            *this={};
            return;
        }
        GateMarker next;
        if(s.phase==Phase::Running && s.cleared<s.Mission().gates && !s.route.spans.empty())
        {
            const int n=s.cleared+1;
            next={s.route.At(s.route.Gate(n)),s.event,n,n==s.Mission().gates};
        }
        if(!next.Same(current))
        {
            if(current.Visible())
            {
                departing=current;
                previousOpacity=departing.opacity;
                fall=0.;
            }
            current=next;
            rise=0.;
        }
        rise=std::min(1.,rise+dt/In);
        fall=std::min(1.,fall+dt/Out);
        current.opacity=current.number ? Smooth(rise) : 0.;
        departing.opacity=previousOpacity*(1.-Smooth(fall));
        if(fall>=1.) departing={};
    }
};
}
