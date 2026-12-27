#pragma once
#include "Garage.h"

namespace RivWay
{
// Plan-view oriented boxes include the front and rear overhangs. Widths
// exclude mirrors. The same length table is used to attach the licence plate.
constexpr int HalfLengthCm[CarCount+3]={219,230,232,222,227,236,239,232,230,251,238,207,237};
constexpr int HalfWidthCm[CarCount+3]={91,92,97,97,98,98,102,97,98,105,93,90,98};
constexpr double CollisionMass[CarCount+3]={1.35,1.54,1.61,1.60,1.53,1.61,1.67,1.67,1.49,1.52,1.58,1.36,1.95};

struct BodyBox
{
    Point centre,axis,side,velocity;
    double halfLength,halfWidth,mass;
    bool deck;
    BodyBox(const Car& c,int model)
        : centre{c.x,c.y},axis{std::cos(c.heading),std::sin(c.heading)},side(axis.normal()),
          velocity(c.Direction()*c.speed),halfLength(.01*HalfLengthCm[model]),
          halfWidth(.01*HalfWidthCm[model]),mass(CollisionMass[model]),deck(c.mainRoad) {}
    double Project(Point n) const
    {
        return std::abs(axis.dot(n))*halfLength+std::abs(side.dot(n))*halfWidth;
    }
};

struct Contact
{
    Point normal;
    double depth=0,closing=0;
    explicit operator bool() const { return depth>0; }

    // Sweep both oriented boxes on all four separating axes. Resolve the
    // entry face, even when an impact crosses the mid-plane within one step.
    static Contact Sweep(const BodyBox& a,const BodyBox& b,double dt)
    {
        if(a.deck!=b.deck && DeckRise((a.centre+b.centre)*.5)>3.1) return {};
        const Point d=b.centre-a.centre;
        const Point velocity=a.velocity-b.velocity;
        double enter=-1,leave=1,minimum=1e6,depth=0;
        Point nearFace,impactFace;
        for(const Point n:{a.axis,a.side,b.axis,b.side})
        {
            const double bound=a.Project(n)+b.Project(n)+.035;
            const double end=d.dot(n),change=velocity.dot(n)*dt,begin=end+change;
            const double overlap=bound-std::abs(end);
            if(overlap<minimum)
            {
                minimum=overlap;
                nearFace=end<0 ? n*(-1) : n;
            }
            if(std::abs(change)<1e-8)
            {
                if(overlap<=0) return {};
                continue;
            }
            const double sign=change<0 ? -1. : 1.;
            const double first=(begin-sign*bound)/change;
            const double last=(begin+sign*bound)/change;
            if(first>enter)
            {
                enter=first;
                impactFace=n*sign;
                depth=bound-end*sign;
            }
            leave=std::min(leave,last);
            if(enter>leave || leave<0) return {};
        }
        if(enter>=0 && depth>0) return {impactFace,depth,std::max(0.,velocity.dot(impactFace))};
        if(minimum<=0) return {};
        return {nearFace,minimum,std::max(0.,velocity.dot(nearFace))};
    }
    // Retain tangential velocity on a scrape. Bound kickback and yaw so a
    // side impact remains steerable instead of reversing the car instantly.
    static void PushDriver(Car& c,Point delta,Point impulse)
    {
        c.x+=delta.x; c.y+=delta.y;
        const Point f=c.Direction();
        const double change=f.dot(impulse),lever=f.normal().dot(impulse);
        const double v=c.speed;
        c.speed=Limit(v+change,v<0 ? -15. : 0.,std::max(8.,v+8.));
        const double kick=Limit(lever/std::max(14.,std::abs(v)),-.24,.24);
        c.slip=Limit(c.slip+kick,-1.,1.);
        c.yawRate=Limit(c.yawRate-kick*.7,-2,2);
        if(change< -1) c.longitudinalG=std::max(-1.8,change*.14);
        c.Confine(.001);
    }
    static double Restitution(double closing)
    {
        return .06+.13*(1-Smooth(closing/32));
    }
    static bool PairImpact(Car& a,int first,Car& b,int second,double dt)
    {
        if(std::abs(a.x-b.x)>6+dt*260 || std::abs(a.y-b.y)>6+dt*260) return false;
        const BodyBox one(a,first),two(b,second);
        const auto hit=Sweep(one,two,dt);
        if(!hit) return false;
        const double split=two.mass/(one.mass+two.mass);
        const auto push=hit.normal*(hit.depth+.003);
        const auto impulse=hit.normal*(hit.closing*(1+Restitution(hit.closing)));
        PushDriver(a,push*(-split),impulse*(-split));
        PushDriver(b,push*(1-split),impulse*(1-split));
        return true;
    }
};
}
