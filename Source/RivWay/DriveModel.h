#pragma once
#include "RoadMap.h"

// Metres, radians. X forward at spawn, Y right, Z up.
namespace RivWay
{
constexpr double Wheelbase = 2.36, WheelRadius = 0.335;
inline double Approach(double v, double target, double delta)
{
    return v + Limit(target - v, -delta, delta);
}

struct Tuning
{
    double top=144, reverse=25, acceleration=8, brake=16, coast=3;
    double lock=32, response=150, fade=7, drift=30, grip=7;
};
struct Setting
{
    const char* label;
    double Tuning::*value;
    double min,max,step;
};
constexpr Setting Settings[]={
    {"Top speed   km/h",&Tuning::top,30,320,5},
    {"Reverse   km/h",&Tuning::reverse,5,60,5},
    {"Acceleration   m/s2",&Tuning::acceleration,2,24,1},
    {"Braking   m/s2",&Tuning::brake,4,40,1},
    {"Coasting   m/s2",&Tuning::coast,0,10,1},
    {"Steering lock   deg",&Tuning::lock,10,55,1},
    {"Steering rate   deg/s",&Tuning::response,30,360,10},
    {"Speed sensitivity",&Tuning::fade,0,20,1},
    {"Drift   %",&Tuning::drift,0,100,5},
    {"Grip recovery   /s",&Tuning::grip,1,16,1}
};
constexpr int SettingCount=sizeof(Settings)/sizeof(Setting);

struct Car
{
    double x = -34, y = 0, heading = 0, speed = 0, steer = 0, wheelAngle = 0;
    bool contact = false;
    double slip=0;

    void Recover(const RoadHit& hit)
    {
        const double headingBeforeRecovery=heading;
        *this=Car{};
        x=hit.centre.x; y=hit.centre.y; heading=hit.facing(headingBeforeRecovery);
    }
    void Confine()
    {
        bool impacted=false;
        const Point axis{std::cos(heading),std::sin(heading)};
        // Two end discs and the centre follow the union of all road strips.
        for(double offset:{-1.1,0.,1.1})
        {
            const Point p=Point{x,y}+axis*offset;
            const auto hit=Nearest(p);
            constexpr double radius=RoadHalf-1.24;
            if(hit.distance<=radius) continue;
            const Point normal=(p-hit.centre)*(1/hit.distance);
            const Point correction=normal*(hit.distance-radius);
            x-=correction.x; y-=correction.y;
            if(!impacted)
            {
                const double impact=std::abs(axis.dot(normal));
                speed*=1-impact;
                slip=0;
                if(impact<.85) heading=hit.facing(heading);
                else speed=0;
            }
            impacted=contact=true;
        }
    }
    void Update(double dt, int gas, int turn, bool brake, const Tuning& tune={})
    {
        if (dt <= 0) return;
        const auto road=Nearest({x,y});
        if(road.distance>RoadHalf+4) { Recover(road); return; }
        dt = Limit(dt, 0, 0.25);
        const int steps = static_cast<int>(std::ceil(dt * 120));
        const double h = dt / steps;
        contact = false;
        for (int i = 0; i < steps; ++i)
        {
            const double target = brake ? 0 : (gas > 0 ? tune.top/3.6 : (gas < 0 ? -tune.reverse/3.6 : 0));
            const double accel = brake ? tune.brake : (!gas ? tune.coast : (speed * gas < 0 ? tune.brake*.75 : tune.acceleration));
            speed = Approach(speed, target, accel * h);
            const double maxSteer=tune.lock*Pi/180/(1+.01*tune.fade*std::abs(speed));
            steer = Approach(steer, turn*maxSteer, tune.response*Pi/180*h);
            const double ds = speed * h;
            const double yaw = ds * std::tan(steer) / Wheelbase;
            // Velocity lags the body in a turn. Grip pulls it back into line.
            slip=Limit(slip*std::exp(-tune.grip*h)-yaw*tune.drift*.025,-1.1,1.1);
            x+=std::cos(heading+yaw*.5+slip)*ds;
            y+=std::sin(heading+yaw*.5+slip)*ds;
            heading = std::remainder(heading + yaw, 2 * Pi);
            Confine();
            wheelAngle = std::remainder(wheelAngle + ds / WheelRadius, 2 * Pi);
        }
    }
};
}
