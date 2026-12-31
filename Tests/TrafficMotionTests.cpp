#include "../Source/RivWay/RoadSession.h"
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
    assert(std::abs(delta.length()-(prev.speed+c.speed)*.5*dt)<1.e-6);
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
    }
    std::puts("Traffic motion PASS: standstill, steering rate, broadside scrub, lane changes and police U-turns at 30/60/120 Hz");
}
