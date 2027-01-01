#include "../Source/RivWay/RoadSession.h"
#include "../Source/RivWay/VehicleContact.h"
#include <cassert>
#include <cstdio>

using namespace RivWay;

namespace
{
Motorist& Single(RoadSession& s,Car& player,Role role,double lateral,double speed)
{
    s.Begin(0,player);
    for(auto& b:s.bots) { b.active=false; b.retired=200; }
    auto& b=s.bots[role==Role::Civilian ? 0 : role==Role::Racer ? CivilCount : BotCount-1];
    b={};
    b.active=true;
    b.role=role;
    b.model=role==Role::Civilian ? CarCount : 1;
    b.lane=Roadside()[GarageCount].lane;
    b.lateral=b.preferred=b.goal=lateral;
    b.lane.Place(b.body,lateral);
    b.body.speed=b.held=b.cruise=speed;
    b.lane.Ahead(-115).Place(player,1);
    b.decision=20;
    return b;
}

// Compare the actual path to the *visible* nose, including the middle of
// every lane change. A stopped car must stay put even with the wheels turned.
void Advance(RoadSession& s,Car& player,Motorist& b,double dt)
{
    auto prev=b.body;
    s.Tick(dt,player);
    assert(b.active && !s.crash.Active());
    const auto& c=b.body;
    const double yaw=std::remainder(c.heading-prev.heading,2*Pi);
    const double mid=prev.heading+.5*yaw;
    const Point delta{c.x-prev.x,c.y-prev.y};
    const double slide=delta.dot({-std::sin(mid),std::cos(mid)});
    if(std::abs(slide)>1.e-6 || std::abs(yaw)>2*dt)
        std::fprintf(stderr,"role %d v %.2f yaw %.3f side %.6f at %.2f s\n",int(b.role),c.speed,yaw,slide,s.clock);
    assert(std::abs(slide)<1.e-6 && std::abs(yaw)<2*dt);
    assert(std::abs(c.steer-prev.steer)<2*dt);
    const double grade=Gradient({prev.x,prev.y},prev.mainRoad).dot(prev.Direction());
    assert(std::abs(delta.length()*std::hypot(1.,grade)-(prev.speed+c.speed)*.5*dt)<1.e-6);
}

void ChangeLane(Role role,int hz)
{
    RoadSession s;
    Car player;
    auto& b=Single(s,player,role,-2.6,0);
    const Point start=b.Pos();
    b.impact=.9;
    b.goal=3;
    for(int j=0;j<hz;++j) Advance(s,player,b,1./hz);
    assert((b.Pos()-start).length()<1.e-8);
    b.held=b.cruise=role==Role::Civilian ? 15 : 30;
    bool turned=false,countered=false;
    for(int j=0;j<6*hz;++j)
    {
        Advance(s,player,b,1./hz);
        if(b.body.steer>.01) turned=true;
        if(turned && b.body.steer<-.005) countered=true;
    }
    std::printf("role %d @ %d Hz turn %d/%d target %.2f actual %.2f\n",int(role),hz,turned,countered,b.goal,b.lateral);
    assert(turned && countered && std::abs(b.lateral-b.goal)<.22);
}

void TurnAround(int hz,int sign)
{
    RoadSession s;
    Car player;
    auto& b=Single(s,player,Role::Enforcer,sign*3.2,5);
    // Only an approaching vehicle in the mirrors can trigger a U-turn.
    b.lane.Ahead(-43).Place(player,1);
    const auto initial=b.lane.Dir();
    b.decision=0;
    b.chasing=true;
    s.pursuit=true;
    for(int j=0;j<4*hz;++j) Advance(s,player,b,1./hz);
    assert(std::cos(b.body.heading-initial.heading())<-.93);
    assert((Point{player.x,player.y}-b.Pos()).length()<37);
}

void Broadside(Role role,int hz)
{
    // Hold the same speed request, without a brake or a scripted drift.
    // Actual side slip alone must scrub speed for each AI vehicle class.
    for(double side:{-1.,1.})
    {
        RoadSession s;
        Car player;
        auto& b=Single(s,player,role,0.,15.);
        b.body.slip=side*1.45;
        s.Tick(1./hz,player);
        assert(b.active && !b.body.contact);
        assert(b.body.speed<15.-11./hz && b.body.speed>15.-21./hz);
    }
}

// Replay the same off-centre patrol bumper impact on both flanks. Use
// the live bot and an independent driver so neither can hide a spin by
// snapping to the navigation lane. Only the initial shove is scripted.
void SideStability(int hz,double closing)
{
    const auto road=Lane::From(Nearest(MapPosition(1222.020311,628.188828)),-3.119);
    const auto axis=road.Dir(),right=axis.normal();
    const double dt=1./hz;
    double maxDriver=0.,maxBot=0.;
    for(int model=0;model<BodyCount;++model) for(double sign:{-1.,1.})
    {
        RoadSession s;
        Car player;
        const bool civil=model>=CarCount,patrol=!civil && InGarage(true,model);
        auto& b=Single(s,player,civil ? Role::Civilian : patrol ? Role::Patrol : Role::Racer,0.,civil ? 14. : 28.);
        b.model=model;
        b.lane=road;
        road.Place(b.body,0.);
        road.Ahead(-150.).Place(player,2.);
        b.impact=.55;
        b.stun=.18;
        const double start=b.body.heading;
        const auto at=b.Pos();
        const Point offset=at+axis*1.55-right*(3.2*sign);
        const Point normal=right*sign;
        const ContactBody other({offset.x,offset.y,normal.heading(),closing},FirstCar(false),false);
        const ContactBody target(b.body,model,patrol);
        const Contact hit{normal,.02,closing};
        const auto result=hit.Resolve(other,target,Contact::Split(other,target));
        const auto dv=result.second;
        const double spin=result.turnB;
        Car driver=b.body;
        Contact::PushDriver(driver,normal*.0001,dv,spin,{model,patrol});
        Contact::ApplyImpulse(b.body,dv,spin,144.);
        const auto tune=b.Specs(s.profile).tune;
        assert(spin*sign>0. && dv.dot(normal)>.5);
        assert(std::abs(dv.dot(normal)-.5*(1.-Contact::Split(other,target))*hit.Impulse(other,target).dot(normal))<1.e-8);
        for(int i=0;i<hz/2;++i)
        {
            driver.Update(dt,0,0,false,tune,false,1.,{model,patrol});
            s.Tick(dt,player);
            assert(b.active && !driver.spinOut && !b.body.spinOut);
            maxDriver=std::max(maxDriver,std::abs(std::remainder(driver.heading-start,2.*Pi))*180./Pi);
            maxBot=std::max(maxBot,std::abs(std::remainder(b.body.heading-start,2.*Pi))*180./Pi);
        }
        assert((b.Pos()-at).dot(normal)>.02 && (Point{driver.x,driver.y}-at).dot(normal)>.02);
        if(closing<=5.) assert(std::abs(driver.slip)<.09 && std::abs(b.body.slip)<.09);
    }
    std::printf("Side impact %.0f m/s at %d Hz: maximum rotation driver %.2f, bot %.2f degrees\n",closing,hz,maxDriver,maxBot);
    assert(maxDriver<6. && maxBot<6. && std::abs(maxDriver-maxBot)<1.);
    if(closing<=5.) assert(maxDriver<.2 && maxBot<1.);
}

// Replay the standstill from scenario 170. The last nudge leaves the car
// moving nearly sideways at a crawl, with the reverse gear requested.
void ReverseAfterShove()
{
    const auto start=MapPosition(421,191);
    const auto tune=BuildPerformance(0,{}).tune;
    for(double side:{-1.,1.}) for(double along:{-.015,.015})
    {
        Car c{start.x,start.y};
        Contact::ApplyImpulse(c,{along,side*.34},0.);
        assert(c.impactTime>0 && std::abs(c.slip)>1.4);
        c.Scrub(1./120,tune.axle);
        assert(std::abs(c.speed-along)<1.e-8 && !c.slip);
        for(int i=0;i<60;++i) c.Update(1./120,-1,0,false,tune);
        assert(c.speed< -1. && c.x<start.x-.3 && std::abs(c.y-start.y)<.01);
    }
}

// Compare requested maximum throttle on the same road surface. The last
// navigation update took place six metres earlier on a different grade.
void PowerLimits()
{
    const auto road=Lane::From(Nearest(MapPosition(1222.020311,628.188828)),-3.119);
    const double dt=1./120.;
    int samples=0,boosts=0;
    for(int model=0;model<CarCount;++model) for(int level:{0,MaxLevel})
    {
        RoadSession s;
        Car player;
        const bool patrol=InGarage(true,model);
        auto& b=Single(s,player,patrol ? Role::Patrol : Role::Racer,0.,0.);
        s.profile.ChangeCareer(patrol);
        s.profile.selected=model;
        s.profile.Current().levels.fill(level);
        const auto spec=s.profile.Specs();
        for(int j=0;j<24;++j)
        {
            b={};
            b.active=true;
            b.model=model;
            b.role=patrol ? Role::Patrol : Role::Racer;
            b.chasing=patrol;
            b.lane=road.Ahead(3.*j);
            b.lane.Place(b.body,0.);
            b.lane.Ahead(-112.).Place(player,0.);
            b.held=b.cruise=140.;
            b.decision=.05;
            b.nitro=j%2 ? spec.nitro : 0.;
            const auto old=b.lane.Ahead(-6.);
            b.grade=float(Gradient(old.Centre(),old.Road().main()).dot(old.Dir()));
            b.body.speed=j%4<2 ? 24. : spec.top/3.6-.001;
            Car driver=b.body;
            const Point start=b.Pos();
            const double grade=Gradient(start,driver.mainRoad).dot(driver.Direction());
            s.Tick(dt,player);
            auto tune=spec.tune;
            if(b.boosting) { tune.boost=Nitrous::Power()*(patrol ? 2. : 1.); ++boosts; }
            driver.Update(dt,1,0,false,tune,false,1.,{model,patrol});
            assert(!b.body.contact && !driver.contact && b.active);
            assert(b.body.speed<=driver.speed+1.e-8 && b.body.speed<=(spec.top+4.*tune.boost)/3.6+1.e-8);
            assert((b.Pos()-start).length()*std::hypot(1.,grade)<=driver.speed*dt+1.e-8);
            ++samples;
        }
    }
    assert(boosts>0 && boosts<samples);
    std::printf("Power limits PASS: %d samples on slopes, %d boosted, stock and max upgrades\n",samples,boosts);
}
}

int main()
{
    for(int hz:{30,60,120})
    {
        for(Role role:{Role::Civilian,Role::Racer,Role::Patrol})
        {
            ChangeLane(role,hz);
            Broadside(role,hz);
        }
        for(int side:{-1,1}) TurnAround(hz,side);
        for(double speed:{5.,12.,18.,24.,36.}) SideStability(hz,speed);
        // A sustained paint rub consists of several impulses below 0.45 m/s.
        // Maintain the original lane instead of steering into each nudge.
        for(double sign:{-1.,1.})
        {
            const auto pad=MapPosition(421,191);
            Car driver{pad.x,pad.y,0.,42.};
            const auto tune=Profile{}.Specs().tune;
            for(int frame=0;frame<hz;++frame)
            {
                if(frame<hz/3) Contact::PushDriver(driver,{0.,sign*.0001},{0.,sign*5./hz},sign*.14/hz);
                driver.Update(1./hz,0,0.,false,tune);
            }
            assert(std::abs(driver.heading)<.01 && std::abs(driver.y-pad.y)<.35);
            assert(!driver.impactTime && !driver.spinOut && std::abs(driver.slip)<.001);
        }
    }
    // A spin can carry the chassis backwards above the reverse gear limit.
    // A light tap must not turn that world velocity into invalid reverse RPM.
    const auto pad=MapPosition(421,191);
    Car spun{pad.x,pad.y,0.,30.};
    spun.slip=Pi;
    Contact::PushDriver(spun,{0.,.0001},{0.,.18});
    assert(spun.speed>29. && std::abs(spun.slip)>3.);
    spun.impactTime=.1;
    spun.Scrub(1./120.,2.65);
    assert(spun.speed==-16. && !spun.slip && !spun.impactTime);
    ReverseAfterShove();
    PowerLimits();
    std::puts("Traffic motion PASS: standstill, steering rate, broadside scrub, lane changes and police U-turns at 30/60/120 Hz");
}
