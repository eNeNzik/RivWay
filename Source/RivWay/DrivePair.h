#pragma once
#include "DriveModel.h"
#include <cstdint>

// The host integrates both cars. A reported pose is only used to check prediction.
namespace RivWay
{
struct Input
{
    int gas=0, turn=0;
    bool brake=false, reset=false;
    Tuning tune{};
    bool nitro=false, first=false, second=false;
    double axis=0;
    double Steering() const { return turn ? double(turn) : axis; }
    double pedal=1;
    bool handbrake=false;
    void Pedals(double throttle,double reverse,bool hand)
    {
        auto curve=[](double raw)
        {
            const double u=Limit((raw-.055)/.92,0.,1.);
            return u*(.68+.32*u);
        };
        const double rt=curve(throttle),lt=curve(reverse);
        const bool locked=rt>.18 && lt>.18;
        handbrake=hand;
        brake=handbrake || locked;
        gas=locked ? 1 : lt>0 ? -1 : int(rt>0);
        pedal=gas<0 ? lt : rt;
    }
};
struct Pose
{
    float x,y,heading,speed,steer,angle,slip,yaw,slide,rear;
    uint32_t edge;
    static Pose Pack(const Car& c)
    {
        return {float(c.x),float(c.y),float(c.heading),float(c.speed),float(c.steer),float(c.wheelAngle),
            float(c.slip),float(c.yawRate),float(c.driftSide),float(c.rearOffset),
            unsigned(c.contact) | (unsigned(c.mainRoad)<<1) | (unsigned(c.Burnout())<<2) |
            (unsigned(c.dents)<<4)};
    }
    bool Valid() const
    {
        // A host-simulated crash can carry the chassis well past a fence.
        // Ordinary positions still have to lie in the driving corridor.
        const double reach=(edge&8) ? 480. : RecoveryDistance;
        return std::abs(x)<=9500 && std::abs(y)<=17000 && Nearest({x,y}).distance<=reach && std::abs(heading)<=3.15f &&
            speed>=-17 && speed<=145 && std::abs(steer)<=1.f && std::abs(angle)<=3.15f &&
            std::abs(slip)<=3.15f && std::abs(yaw)<30 && std::abs(slide)<=1 && std::abs(rear)<=3.15f && edge<=65535;
    }
    Car Unpack() const
    {
        Car car{x,y,heading,speed,steer,angle,(edge&1)!=0};
        car.slip=slip;
        car.driftSide=slide;
        car.yawRate=yaw;
        car.mainRoad=(edge&2)!=0;
        car.burnout=(edge&4)!=0;
        car.rearOffset=rear;
        car.dents=uint16_t(edge>>4);
        return car;
    }
};
struct Packet
{
    uint64_t lobby;
    uint32_t signature, sequence, role, resets;
    int32_t gas, turn;
    uint32_t brake;
    Pose host, guest;
    float axis;
};
static_assert(sizeof(Packet)==128);
struct Pair
{
    static constexpr uint32_t version=0x52570011;
    uint64_t lobby;
    bool host;
    Car other, localTarget, otherTarget;
    Input remote;
    uint32_t sent=0, received=0, resets=0;
    double silence=0;
    Pair(uint64_t id=0,bool owner=false):lobby(id),host(owner) {}
    static Car Start(bool owner) { Car c; c.y=owner ? -1.65 : 1.65; return c; }
    Packet Send(const Car& local,Input keys)
    {
        Packet p{};
        p.lobby=lobby; p.signature=version; p.sequence=++sent; p.role=host;
        if (host) { p.host=Pose::Pack(local); p.guest=Pose::Pack(other); }
        else
        {
            p.gas=keys.gas; p.turn=keys.turn;
            p.brake=keys.handbrake ? 2u : unsigned(keys.brake);
            p.resets=resets; p.axis=float(keys.axis);
        }
        return p;
    }
    bool Read(const Packet& p,bool resetImmediately=true)
    {
        if (!lobby || p.lobby!=lobby || p.signature!=version || p.sequence<=received || p.role!=unsigned(!host)) return false;
        if (host)
        {
            if (p.gas < -1 || p.gas>1 || p.turn < -1 || p.turn>1 || p.brake>2 || !(std::abs(p.axis)<=1)) return false;
            // The production convoy never accepts a remote teleport.
            const bool reset=resetImmediately && resets!=p.resets;
            remote={p.gas,p.turn,bool(p.brake),reset};
            remote.handbrake=p.brake==2;
            remote.axis=p.axis;
            if (reset && resetImmediately) other.ResetToRoad();
            resets=p.resets;
        }
        else
        {
            if (!p.host.Valid() || !p.guest.Valid()) return false;
            localTarget=p.guest.Unpack(); otherTarget=p.host.Unpack();
        }
        received=p.sequence; silence=0;
        return true;
    }
    static void Follow(Car& c,const Car& goal,double dt)
    {
        const double a=1-std::exp(-24*dt);
        if (std::hypot(c.x-goal.x,c.y-goal.y)>12) { c=goal; return; }
        c.x+=a*(goal.x-c.x); c.y+=a*(goal.y-c.y);
        c.heading=std::remainder(c.heading+a*std::remainder(goal.heading-c.heading,2*Pi),2*Pi);
        c.wheelAngle+=a*std::remainder(goal.wheelAngle-c.wheelAngle,2*Pi);
        c.rearOffset=std::remainder(c.rearOffset+a*std::remainder(goal.rearOffset-c.rearOffset,2*Pi),2*Pi);
        c.burnout=goal.burnout;
        c.dents=goal.dents;
        c.speed=goal.speed; c.steer=goal.steer; c.contact=goal.contact; c.mainRoad=goal.mainRoad;
        c.slip=goal.slip; c.yawRate=goal.yawRate; c.driftSide=goal.driftSide;
    }
    void Step(Car& local,Input keys,double dt)
    {
        silence+=dt;
        if (host)
        {
            if (keys.reset) local.ResetToRoad();
            else local.Update(dt,keys.gas,keys.turn,keys.brake,keys.tune,keys.handbrake,keys.pedal);
            if (silence>0.35) remote={0,0,true,false};
            if(remote.reset) remote.reset=false;
            else other.Update(dt,remote.gas,remote.turn,remote.brake,keys.tune,remote.handbrake,remote.pedal);
        }
        else
        {
            if (keys.reset) ++resets;
            if (received) { Follow(local,localTarget,dt); Follow(other,otherTarget,dt); }
        }
    }
};
inline bool TestPair()
{
    Pair a(7,true), b(7,false);
    Car h=Pair::Start(true),g=Pair::Start(false);
    a.other=g; b.other=h;
    for (int i=0;i<120;++i)
    {
        const auto p=b.Send(g,{1,i<30 ? 1 : 0});
        if (!a.Read(p) || a.Read(p)) return false;
        a.Step(h,{},1./60);
        if (!b.Read(a.Send(h,{}))) return false;
        b.Step(g,{},1./60);
    }
    if (h.x!=-34 || g.x<-32 || g.y<2 || std::abs(g.x-a.other.x)>1 || b.other.y>=0) return false;
    auto bad=b.Send(g,{}); bad.gas=2;
    if (a.Read(bad)) return false;
    bad.gas=0; bad.lobby=9;
    if (a.Read(bad)) return false;
    for (int i=0;i<120;++i) a.Step(h,{},1./60);
    if (a.other.speed!=0) return false;
    a.other=Car{380,0};
    const auto destination=Nearest({a.other.x,a.other.y});
    b.Step(g,{0,0,false,true},1./60);
    return a.Read(b.Send(g,{})) && a.other.x==destination.centre.x && a.other.y==destination.centre.y;
}
}
