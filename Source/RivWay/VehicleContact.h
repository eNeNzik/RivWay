#pragma once
#include "Garage.h"

namespace RivWay
{
static_assert(std::size(Body::Shapes)==CarCount+3);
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
    // The normal points from the initiator to the other car. Only grant
    // points for the driver's own closing motion, never for being hit.
    enum class Strike { None, Ram, Side };
    Strike Classify(const BodyBox& driver,const BodyBox& target) const
    {
        const double approach=driver.velocity.dot(normal);
        if(!*this || driver.velocity.dot(driver.axis)<11 || closing<3.2 ||
           approach<std::max(2.25,closing*.48) || driver.axis.dot(target.axis)<-.42)
            return Strike::None;
        if(std::abs(target.side.dot(normal))>.68) return Strike::Side;
        if(normal.dot(target.axis)>.64 && normal.dot(driver.axis)>.53 && closing>=5.)
            return Strike::Ram;
        return Strike::None;
    }

    // Approximate the centre of pressure by the midpoint of the common
    // contact patch. The travel impulse and rotation are independent. A
    // central blow has no moment, the same blow on opposite corners spins
    // the car in opposite directions. Inertia is for a uniform rectangle.
    double Rotation(const BodyBox& car,const BodyBox& other,Point deltaV) const
    {
        const Point tangent=normal.normal();
        const double offset=(other.centre-car.centre).dot(tangent);
        const double a=car.Project(tangent),b=other.Project(tangent);
        const double low=std::max(-a,offset-b),high=std::min(a,offset+b);
        if(high<=low || closing<1.) return 0;
        const double lever=(high+low)*.5;
        const double inertia=(car.halfLength*car.halfLength+car.halfWidth*car.halfWidth)/3.;
        return Limit(-lever*deltaV.dot(normal)*.36/inertia,-1.65,1.65);
    }
    // Retain tangential velocity on a scrape. Bound kickback and yaw so a
    // side impact remains steerable instead of reversing the car instantly.
    static void PushDriver(Car& c,Point delta,Point impulse,double rotation=0,Chassis chassis={})
    {
        c.x+=delta.x; c.y+=delta.y;
        const Point f=c.Direction();
        const double change=f.dot(impulse),lever=f.normal().dot(impulse);
        const double v=c.speed;
        c.speed=Limit(v+change,v<0 ? -15. : 0.,std::max(8.,v+8.));
        const double kick=Limit(lever/std::max(14.,std::abs(v)),-.24,.24);
        c.slip=Limit(c.slip+kick,-1.,1.);
        c.yawRate=Limit(c.yawRate+rotation-kick*.7,-2,2);
        if(change< -1) c.longitudinalG=std::max(-1.8,change*.14);
        c.Confine(.001,chassis,delta,false);
    }
    static double Restitution(double closing)
    {
        return .06+.13*(1-Smooth(closing/32));
    }
    static bool PairImpact(Car& a,int first,Car& b,int second,double dt,Contact* impact=nullptr,
                           bool patrolA=false,bool patrolB=false)
    {
        if(std::abs(a.x-b.x)>6+dt*260 || std::abs(a.y-b.y)>6+dt*260) return false;
        const BodyBox one(a,first),two(b,second);
        const auto hit=Sweep(one,two,dt);
        if(!hit) return false;
        const double split=two.mass/(one.mass+two.mass);
        const auto push=hit.normal*(hit.depth+.003);
        const auto impulse=hit.normal*(hit.closing*(1+Restitution(hit.closing)));
        if(impact) *impact=hit;
        PushDriver(a,push*(-split),impulse*(-split),hit.Rotation(one,two,impulse*(-split)),{first,patrolA});
        PushDriver(b,push*(1-split),impulse*(1-split),hit.Rotation(two,one,impulse*(1-split)),{second,patrolB});
        for(int i=0;i<3;++i)
        {
            const auto rest=Sweep(BodyBox(a,first),BodyBox(b,second),0);
            if(!rest || rest.depth<.001) break;
            if(i%2) PushDriver(b,rest.normal*(rest.depth+.003),{},0.,{second,patrolB});
            else PushDriver(a,rest.normal*(-rest.depth-.003),{},0.,{first,patrolA});
        }
        return true;
    }
};
}
