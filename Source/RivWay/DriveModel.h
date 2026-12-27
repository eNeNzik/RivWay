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
    double top=240, reverse=30, acceleration=8, brake=14, coast=1.5;
    double lock=32, response=150, fade=7, drift=30, grip=7;
    // The default setup is also used by the original test car and Steam pair.
    double lateral=1, boost=0, axle=Wheelbase;
    bool production=false;

    double Thrust(double v) const
    {
        if(!production) return Limit(acceleration/(1+v*.021)-.00048*v*v,-brake,acceleration);
        // Calibrated launch, then power-limited acceleration against drag.
        // Positive residual thrust models an electronic speed limiter.
        constexpr double hundred=100./3.6;
        const double t=Limit((v-hundred)/std::max(1.,top/3.6-hundred),0,1);
        return acceleration*(1-.88*t)/(1+2*t)+boost;
    }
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
    {"Coasting   m/s2",&Tuning::coast,0,10,.5},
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
    double slip=0, yawRate=0, lateralG=0, longitudinalG=0;

    bool mainRoad=false;

    void Recover(const RoadHit& hit)
    {
        const double facing=hit.facing(heading);
        *this=Car{};
        mainRoad=hit.main();
        x=hit.centre.x; y=hit.centre.y; heading=facing;
    }
    void ResetToRoad() { Recover(DrivingRoad({x,y},mainRoad)); }

    void Confine(double dt)
    {
        // Resolve tyre/body contact locally. Only cancel motion into the rail.
        // A glancing hit retains tangential velocity and never sets the heading.
        const Point axis{std::cos(heading),std::sin(heading)};
        double deepest=0;
        Point normal;
        for(double offset:{-1.1,0.,1.1})
        {
            const Point p=Point{x,y}+axis*offset;
            const auto hit=DrivingRoad(p,mainRoad);
            Point outward;
            const double depth=1.24-hit.railClearance(p,&outward);
            if(depth<=deepest) continue;
            deepest=depth;
            normal=outward;
        }
        if(deepest<=0) return;
        const double push=std::min(deepest,1.0);
        x-=normal.x*push; y-=normal.y*push;
        contact=true;
        const Point velocity=Point{std::cos(heading+slip),std::sin(heading+slip)}*speed;
        const double into=velocity.dot(normal);
        if(into<=0) return;
        const Point tangent=velocity-normal*into;
        const double along=tangent.length();
        if(along<.18 || along<.22*into)
        {
            speed=slip=yawRate=0;
            return;
        }
        const double sign=speed<0 ? -1. : 1.;
        speed=sign*std::max(0.,along*(1-.22*dt)-into*.12);
        slip=std::remainder((tangent*sign).heading()-heading,2*Pi);
        yawRate=Approach(yawRate,Limit(slip*4,-1.6,1.6),9*dt);
    }

    void Update(double dt,int gas,int turn,bool brake,const Tuning& tune={})
    {
        if(dt<=0) return;
        const auto road=DrivingRoad({x,y},mainRoad);
        if(road.distance>RecoveryDistance) { Recover(road); return; }
        mainRoad=road.main();
        dt=std::min(dt,.25);
        const int steps=int(std::ceil(dt*120));
        const double h=dt/steps;
        contact=false;
        for(int i=0;i<steps;i++)
        {
            const Point forward{std::cos(heading),std::sin(heading)};
            const double grade=Gradient({x,y},mainRoad).dot(forward);
            const double incline=1/std::sqrt(1+grade*grade);
            const double gravity=-9.81*grade*incline;
            const double old=speed;
            const double v=std::abs(speed);
            const double vmax=(gas<0 ? tune.reverse : tune.top+4*tune.boost)/3.6;
            const bool stopping=brake || speed*gas<0;
            if(stopping) speed=Approach(speed,0,(tune.brake-std::copysign(1.,speed)*gravity)*h);
            else if(!gas)
            {
                // Engine braking, rolling resistance and aerodynamic drag.
                if(v>.03) speed=Approach(speed+gravity*h,0,(tune.coast+.0012*v*v)*h);
                else speed=0;
            }
            else
            {
                const double drive=tune.Thrust(v);
                const double rate=v>vmax ? tune.coast+.0009*v*v : std::max(.25,drive+gas*gravity);
                speed=Approach(speed,gas*vmax,rate*h);
            }
            const double steering=tune.lock*Pi/180/(1+tune.fade*.01*v);
            steer=Approach(steer,turn*steering,tune.response*Pi/180*h);
            // Bicycle model with a finite lateral grip budget. The body and
            // velocity settle separately, most noticeably when braking in a turn.
            const double demand=speed*std::tan(steer)/tune.axle;
            const double grip=(12.8-.032*tune.drift)*(stopping?.68:1)*tune.lateral;
            const double limit=grip/std::max(v,1.);
            const double target=Limit(demand,-limit,limit);
            yawRate+=(target-yawRate)*(1-std::exp(-h*(8+tune.grip*.7)));
            const double yaw=yawRate*h;
            const double drifting=Limit(v/13,0,1)*tune.drift*.01;
            const double lag=-drifting*Limit(yawRate*(stopping?1.5:.62),-.95,.95);
            slip+=(lag-slip)*(1-std::exp(-tune.grip*h));
            const double ds=speed*h;
            const double angle=heading+yaw*.5+slip;
            x+=std::cos(angle)*ds*incline;
            y+=std::sin(angle)*ds*incline;
            heading=std::remainder(heading+yaw,2*Pi);
            Confine(h);
            lateralG+=(Limit(speed*yawRate/9.81,-1.4,1.4)-lateralG)*(1-std::exp(-9*h));
            longitudinalG+=(Limit((speed-old)/(h*9.81),-1.5,1.)-longitudinalG)*(1-std::exp(-10*h));
            wheelAngle=std::remainder(wheelAngle+ds/WheelRadius,2*Pi);
        }
    }
};
}
