#include "../Source/RivWay/SaveBlob.h"
#include "../Source/RivWay/ScenarioBot.h"
#include "../Source/RivWay/VehicleContact.h"
#include "../Source/RivWay/SharedRoad.h"
#include "../Source/RivWay/TrafficPlanner.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;

namespace
{
// A straight, two-way local road followed by a gentle bend, away from
// branch points. Use real lane geometry, collision boxes and driving inputs.
struct Scene
{
    Lane road;
    RoadSession sim;
    Car player;
    int hz;
    explicit Scene(int rate):hz(rate)
    {
        road=Lane::From(Nearest(MapPosition(1222.020311,628.188828)),-3.119);
        sim.Begin(0,player);
        for(auto& car:sim.bots) { car={}; car.retired=300; }
        Park(-80,-3.);
    }
    void Park(double s,double y)
    {
        player={};
        road.Ahead(s).Place(player,y);
    }
    Motorist& Bot(int index,double metres,double side,double speed,double desired,bool reverse=false)
    {
        auto& b=sim.bots[index];
        b={};
        b.active=true;
        b.role=index<CivilCount ? Role::Civilian : index<CivilCount+RivalCount ? Role::Racer : Role::Interceptor;
        b.model=index<CivilCount ? CarCount : b.Cop() ? FirstCar(true)+6 : FirstCar(false);
        b.lane=road.Ahead(metres);
        if(reverse) b.lane.Reverse();
        b.preferred=b.lateral=b.goal=side;
        b.lane.Place(b.body,side);
        b.body.speed=speed;
        b.cruise=b.held=desired;
        b.health=b.Specs(sim.profile).armour;
        b.nitro=b.Specs(sim.profile).nitro;
        return b;
    }
    double Along(const Motorist& b) const { return (b.Pos()-road.Centre()).dot(road.Dir()); }
    void Tick() { sim.Tick(1./hz,player); }
};

static bool ok=true;
void Check(bool value,const char* why)
{
    if(!value) { std::printf("FAIL %s\n",why); ok=false; }
}

void InterruptedReverse()
{
    Scene s(60);
    auto& b=s.Bot(0,0,2.4,-.31,12.);
    b.held=-TrafficReverse;
    b.impact=.6;
    b.waiting=.29f;
    const auto spec=b.Specs(s.sim.profile);
    const Traffic::Preview lane(b,spec,b.cruise,nullptr,1);
    Traffic::Survey blocked(b,lane,spec,b.lateral);
    blocked.frontRoom=3.;
    blocked.backRoom=6.;
    Check(blocked.Choose().speed==0.,"cancel stale reverse after impact");
    b.waiting=2.;
    Check(blocked.Choose().speed==-TrafficReverse,"resume reverse with rear clearance");
    blocked.backRoom=.5;
    Check(blocked.Choose().speed==0.,"stop reversing when boxed in");
}

// The car is already sliding along a straight rail after a side impact.
// Its nose points into the metal, but the tyres are moving parallel to it.
void LeaveRail(int hz,int index,double sign)
{
    Scene s(hz);
    s.road=Lane::From(Nearest({-1894.,-7150.}),2.1);
    s.Park(-100,3.);
    // Civil traffic is capped at CivilMax, even on the first physics step.
    auto& b=s.Bot(index,0,sign*6.5,index<CivilCount ? CivilMax : 32.,index<CivilCount ? CivilMax : 52.);
    b.preferred=sign*2.4;
    auto& car=b.body;
    car.heading+=sign*.39;
    car.slip=-sign*.39;
    car.Confine(1./hz,{b.model,b.Cop()});
    b.lateral=(b.Pos()-b.lane.Centre()).dot(b.lane.Dir().normal());
    const double start=std::abs(b.lateral);
    const bool touching=car.contact;
    double contact=0;
    for(int t=0;t<2*hz;++t)
    {
        s.Tick();
        if(car.contact) contact+=1./hz;
    }
    std::printf("Rail %d Hz index %d side %.0f initial %.2f touching %d cost %.2f final %.2f along %.2f\n",
                hz,index,sign,start,touching,contact,b.lateral,s.Along(b));
    // The corner of a yawed car sticks out past its straight-line width.
    // Measure the half metre from the actual hull after it straightens.
    const Point nose{std::cos(car.heading),std::sin(car.heading)};
    const auto outward=b.lane.Dir().normal()*(sign*.5);
    const auto blocked=RoadsideContact::Find(b.Pos(),b.Pos()+outward,nose,{b.model,b.Cop()},car.mainRoad);
    Check(touching && contact<.35 && !blocked && std::abs(b.lateral)<start && s.Along(b)>22.,
          "countersteer off the guardrail and rejoin under power");
}

void Blocked(int hz,bool oncoming)
{
    Scene scene(hz);
    scene.Park(63,3.25);
    auto& a=scene.Bot(0,0,3.25,16,16);
    if(oncoming) scene.Bot(1,235,3.25,18,18,true);
    const auto hp=scene.sim.health;
    double stopped=0,when=-1,near=1e6,pass=1e6;
    bool early=false;
    for(int tick=0;tick<19*hz;++tick)
    {
        scene.Tick();
        double pos=scene.Along(a);
        near=std::min(near,(a.Pos()-Point{scene.player.x,scene.player.y}).length());
        if(a.body.speed<.5 && pos<63) stopped+=1./hz;
        if(a.lateral<1.45 && pos<63)
        {
            if(when<0) when=scene.sim.clock;
            if(oncoming && scene.Along(scene.sim.bots[1])>pos-5) early=true;
        }
        if(std::abs(pos-63)<2) pass=std::min(pass,std::abs(a.lateral-3.25));
        if(pos>125) break;
    }
    std::printf("Civil %d Hz opposing=%d wait=%.2f pull-out=%.2f gap=%.2f pass=%.2f s=%.1f line=%.2f early=%d\n",
        hz,oncoming,stopped,when,near,pass,scene.Along(a),a.lateral,early);
    Check((!oncoming || stopped>1.15) && !early,"wait for opposing traffic, allow clear passes");
    Check(scene.Along(a)>105 && a.lateral>2.5 && pass>2.38 && pass<12,"pass and merge");
    Check(scene.sim.health==hp && a.health==a.Specs(scene.sim.profile).armour,"no civilian impact");
}

void Queue(int hz)
{
    Scene s(hz);
    s.Park(108,3.25);
    for(int i=0;i<4;++i) s.Bot(i,58-i*18,3.25,13,13);
    double clearance=1e6;
    const double hp=s.sim.health;
    for(int t=0;t<37*hz;++t)
    {
        s.Tick();
        for(int i=0;i<4;++i) for(int j=i+1;j<4;++j)
        {
            const auto& a=s.sim.bots[i]; const auto& b=s.sim.bots[j];
            clearance=std::min(clearance,(a.Pos()-b.Pos()).length());
        }
        // A clear lane can let a following car pass its yielding neighbour.
        // End the check when every car has cleared, regardless of order.
        bool clear=true;
        for(int i=0;i<4;++i) clear&=s.Along(s.sim.bots[i])>160;
        if(clear) break;
    }
    std::printf("Queue %d Hz closest %.2f front %.1f last %.1f HP %.1f\n",hz,clearance,s.Along(s.sim.bots[0]),s.Along(s.sim.bots[3]),s.sim.health);
    for(int i=0;i<4;++i)
    {
        const auto& b=s.sim.bots[i];
        Check(s.Along(b)>145 && b.health==b.Specs(s.sim.profile).armour,"queue must drain without collision");
    }
    Check(s.sim.health==hp,"queue avoids parked car");
}

void Overtake(int hz,bool law)
{
    Scene s(hz);
    auto& fast=s.Bot(law ? BotCount-1 : CivilCount,0,3.25,45,67);
    auto& slow=s.Bot(0,101,3.25,13,13);
    auto& inside=s.Bot(1,101,.35,13,13);
    inside.decision=30;
    double minSide=10,maxSpeed=0,clearance=1e6;
    for(int n=0;n<hz*8;++n)
    {
        s.Tick();
        const double at=s.Along(fast);
        minSide=std::min(minSide,fast.lateral);
        maxSpeed=std::max(maxSpeed,fast.body.speed);
        for(auto* bot:{&slow,&inside})
            if(std::abs(s.Along(*bot)-at)<4.7) clearance=std::min(clearance,std::abs(fast.lateral-bot->lateral));
        if(at>350) break;
    }
    std::printf("Pass %d Hz law=%d %.1f km/h left %.2f minGap %.2f pos %.1f line %.2f\n",
                hz,law,maxSpeed*3.6,minSide,clearance,s.Along(fast),fast.lateral);
    Check(minSide< -1.7 && clearance>2.25 && clearance<12 && s.Along(fast)>270,"fast safe pass via opposing lane");
    Check(fast.lateral>1.8 && fast.health==fast.Specs(s.sim.profile).armour && maxSpeed>50,"merge back at speed");
}

void Yield(int hz)
{
    Scene s(hz);
    // An approaching player does not need to change lanes to pass.
    auto& a=s.Bot(0,86,2.7,15,15);
    s.Park(0,2.7);
    const double hp=a.health;
    double room=1.e5;
    for(int k=0;k<hz*6;++k)
    {
        s.Park(42.*k/hz,2.7);
        s.player.speed=42;
        s.Tick();
        if(std::abs(s.Along(a)-42.*k/hz)<5)
            room=std::min(room,std::abs(a.lateral-2.7));
    }
    std::printf("Yield %d Hz gap %.2f hp %.1f\n",hz,room,a.health);
    Check(room>2.3 && room<3.5 && a.health==hp,"yield to faster vehicle behind");
}

void Closed(int hz)
{
    Scene s(hz);
    s.Park(68,3.25);
    auto& a=s.Bot(0,0,3.25,15,15);
    // With an occupied oncoming lane a gap beside the lead car is not
    // permission to overtake. Once the last vehicle passes the lane opens.
    for(int j=1;j<=5;++j)
    {
        auto& b=s.Bot(j,158+j*39,3.2,18.,18.,true);
        b.decision=28;
    }
    bool crossed=false;
    int clearAt=-1;
    for(int t=0;t<30*hz;++t)
    {
        s.Tick();
        if(s.Along(s.sim.bots[5])>s.Along(a)-4.5) crossed|=a.lateral<1.5;
        else if(clearAt<0) clearAt=t;
        if(clearAt>=0 && t>=clearAt+8*hz) break;
    }
    std::printf("Traffic stream %d Hz crossed %d pos %.2f HP %.2f\n",hz,crossed,s.Along(a),s.sim.health);
    Check(clearAt>0 && !crossed && s.Along(a)>99 && s.sim.health==s.sim.profile.Specs().armour,"wait for the entire stream");
}

void GuestLane(int hz)
{
    Scene s(hz);
    auto& a=s.Bot(0,0,3.25,16,16);
    Car guest;
    s.road.Ahead(55).Place(guest,3.25);
    double minimum=1.e5;
    for(int k=0;k<hz*17;++k)
    {
        s.sim.Tick(1./hz,s.player,&guest,1);
        if(std::abs(s.Along(a)-55)<4.8) minimum=std::min(minimum,std::abs(a.lateral-3.25));
    }
    Check(minimum>2.35 && minimum<10 && s.Along(a)>95,"visitor must occupy space in the planner");
}

void AvoidDebris(int hz,bool highway)
{
    Scene s(hz);
    // One expressway and a local bridge both have a double solid median.
    s.road=Lane::From(Nearest(highway ? MapPosition(765,725) : MapPosition(360,191)),0);
    s.Park(-80,3.25);
    const double line=highway ? 7.45 : 3.25;
    auto& b=s.Bot(0,0,line,15,16);
    auto& wreck=s.Bot(1,57,line,0,0);
    wreck.active=false; wreck.health=0; wreck.retired=30;
    double nearest=1.e6,left=10;
    for(int t=0;t<hz*22;++t)
    {
        s.Tick();
        nearest=std::min(nearest,(b.Pos()-wreck.Pos()).length());
        left=std::min(left,b.lateral-.01*HalfWidthCm[b.model]);
        if(s.Along(b)>116) break;
    }
    std::printf("Debris %d Hz highway=%d nearest %.2f left %.2f pos %.1f\n",hz,highway,nearest,left,s.Along(b));
    Check(nearest>2.35 && left>.25 && s.Along(b)>95 && b.health==b.Specs(s.sim.profile).armour,
          "civilian must pass wreck without crossing double solid lines");
}

void Ram(int hz,bool civil)
{
    Scene s(hz);
    auto& striker=s.Bot(BotCount-1,0,3.25,27,27);
    auto& struck=s.Bot(civil ? 0 : CivilCount,7,3.25,0,0);
    striker.decision=struck.decision=5;
    const auto front=striker.health,rear=struck.health;
    for(int k=0;k<hz/2;++k) s.Tick();
    Check(struck.health<rear && (civil ? striker.health<front : striker.health==front),
          "AI ram only protects the striker when both are non-civilian");
}

void StandOff(int hz,double start,bool rear)
{
    Scene s(hz);
    s.Park(-90,-3.);
    auto& a=s.Bot(0,0,3.25,0,15);
    auto& b=s.Bot(1,start,-3.25,0,15,true);
    if(rear) s.Bot(2,-12,3.25,0.,13);
    double gap=1000.,reverse=0;
    const double hp=a.health;
    for(int t=0;t<23*hz;++t)
    {
        s.Tick();
        gap=std::min(gap,(a.Pos()-b.Pos()).length());
        reverse=std::min({reverse,a.body.speed,b.body.speed});
        if(s.Along(a)>35 && s.Along(b)<-32) break;
    }
    std::printf("Stand-off %d Hz start %.1f rear %d, gap %.2f, reverse %.2f, pos %.1f/%.1f HP %.1f/%.1f\n",
                hz,start,rear,gap,reverse,s.Along(a),s.Along(b),a.health,b.health);
    Check(s.Along(a)>26 && s.Along(b)<-25 && a.health==hp && b.health==hp,"head-on standstill must clear under power");
    if(start<6.) Check(reverse<-.6 && reverse>=-TrafficReverse-.001,"limited reverse");
}

void RearClear(int hz)
{
    Scene s(hz);
    s.Park(5.4,3.25);
    auto& a=s.Bot(0,0,3.25,0,15);
    auto& rear=s.Bot(1,-5.7,3.25,0,0);
    rear.decision=20;
    const double hp=a.health;
    double retreat=0;
    for(int t=0;t<24*hz;++t)
    {
        if(t==4*hz) { rear.active=false; rear.retired=50; }
        s.Tick();
        if(t<4*hz) Check(a.body.speed==0 && s.Along(a)>-.03,"no backing into occupied space");
        else retreat=std::min(retreat,s.Along(a));
        if(s.Along(a)>45) break;
    }
    std::printf("Rear check %d Hz retreat %.2f pos %.1f HP %.1f\n",hz,retreat,s.Along(a),a.health);
    Check(retreat< -3 && s.Along(a)>40 && a.health==hp && rear.health==hp,"wait until clear before backing out");
}

void BlockedOpponent(int hz)
{
    Scene s(hz);
    auto& racer=s.Bot(CivilCount,0.,3.25,0.,35.);
    auto& facing=s.Bot(0,5.6,-3.25,0.,0.,true);
    auto& tail=s.Bot(1,11.2,-3.25,0.,0.,true);
    // Neither oncoming car can make room. The driver with room behind
    // must break the stalemate even when already on the correct side.
    facing.decision=tail.decision=20.;
    const double hp=racer.health;
    double back=0.;
    for(int t=0;t<10*hz;++t)
    {
        s.Tick();
        back=std::min(back,s.Along(racer));
    }
    Check(back< -3. && racer.health==hp,"make room for a boxed-in oncoming car");
}

// A side impact at the flyover's west-facing split sends a racer away
// from its gate. It must turn around on the ramp and merge again without
// receiving any credit for distance covered on the wrong road.
void MissedExit(int hz)
{
    ScenarioBot run(4907);
    auto& s=run.game;
    s.phase=Phase::Running;
    for(auto& other:s.bots) { other.active=false; other.retired=60; }
    auto& b=s.bots[CivilCount+1];
    b.retired=0; b.active=true;
    b.progress=5721.;
    b.lane=s.route.At(b.progress);
    b.lane.Place(b.body,0);
    b.body.x=3441.; b.body.y=-6130.;
    b.body.heading=-2.73; b.body.speed=26.8; b.body.slip=.27; b.body.steer=-.04;
    b.lateral=29.; b.goal=6.8; b.held=100.;
    s.route.At(5700).Place(run.player,-4.);
    int detached=0;
    double anchor=0,step=0;
    bool frozen=true;
    for(int tick=0;tick<hz*20;++tick)
    {
        const auto before=b.Pos();
        s.Tick(1./hz,run.player);
        step=std::max(step,(b.Pos()-before).length());
        if(b.lane.edge!=s.route.At(b.progress).edge)
        {
            if(detached==0) anchor=b.progress;
            frozen&=b.progress==anchor;
            ++detached;
        }
        if(tick==3*hz)
        {
            SaveBlob save,loaded;
            save.number=98; save.token=15; save.stamp=60; save.account=123;
            save.run=s; save.car=run.player; save.driving=true;
            const auto bytes=save.Encode();
            Check(loaded.Decode(bytes.data(),bytes.size(),123) && loaded.Encode()==bytes,
                  "save and restore a diverging course and steering lane");
        }
    }
    std::printf("Ramp %d Hz, rejoining %.2f s, step %.2f m, reached %.1f m\n",hz,double(detached)/hz,step,b.progress);
    Check(detached>3*hz && frozen && step<.16+100./hz && b.active && b.progress>5850 &&
          (b.Pos()-s.route.At(b.progress).Centre()).length()<9.,"rejoin after a collision at the split");
}

void ReturnFromSideRoad(int hz)
{
    // A spinning car leaves the racing line where two paved roads cross
    // between survey nodes. A target behind the junction would send it in
    // circles along the perpendicular road.
    RoadSession s;
    Car player;
    s.profile.selected=6;
    s.profile.Current().levels.fill(3);
    s.SetSeed(4451+56);
    s.Begin(56,player);
    s.phase=Phase::Running;
    s.grace=90.;
    for(auto& other:s.bots) { other.active=false; other.retired=200.; }
    auto& b=s.bots[CivilCount+3];
    b.retired=0.; b.active=true; b.competitor=true;
    b.progress=5509.6;
    b.lane=s.route.At(b.progress);
    b.body={};
    b.body.mainRoad=b.lane.Road().main();
    b.body.x=-1919.8; b.body.y=-938.1;
    b.body.heading=.9; b.body.speed=8.9;
    b.lateral=(b.Pos()-b.lane.Centre()).dot(b.lane.Dir().normal());
    b.goal=0.; b.held=18.; b.decision=0.; b.impact=0.;
    s.route.At(5390.).Place(player,2.7);
    double anchor=0.,step=0.;
    int detached=0;
    bool frozen=true;
    for(int tick=0;tick<hz*20;++tick)
    {
        const auto before=b.Pos();
        s.Tick(1./hz,player);
        step=std::max(step,(b.Pos()-before).length());
        if(b.lane.edge==s.route.At(b.progress).edge) continue;
        if(!detached) anchor=b.progress;
        frozen&=b.progress==anchor;
        ++detached;
    }
    std::printf("Crossing %d Hz, rejoining %.2f s, step %.2f m, reached %.1f m\n",
                hz,double(detached)/hz,step,b.progress);
    Check(detached>0 && detached<10*hz && frozen && step<.16+100./hz && b.active &&
          b.progress>5900. && (b.Pos()-s.route.At(b.progress).Centre()).length()<9.,
          "return from a perpendicular road under power without skipping course distance");
}

void OpposingTraffic(int hz)
{
    // Both moving and stationary approaches. Asymmetric offsets leave
    // room for a bumper but not for a whole body rotating through the gap.
    for(bool close:{false,true}) for(bool racers:{false,true})
        for(double lateral:{-2.38,-3.74,-4.42,-5.10})
    {
        Scene s(hz);
        const double distance=close ? 5.75 : 164.;
        auto& a=s.Bot(CivilCount,0.,lateral,close ? 0. : 72.,88.);
        a.model=6;
        a.health=a.Specs(s.sim.profile).armour;
        auto& b=s.Bot(racers ? CivilCount+1 : 0,distance,2.,close ? 0. : racers ? 28. : 15.,
                      racers ? 28. : 15.,true);
        if(close) { a.body.heading+=.18; a.impact=.16; }
        const double hp=a.health+b.health;
        for(int tick=0;tick<15*hz && s.Along(a)<distance+12.;++tick) s.Tick();
        if(s.Along(a)<distance+12. || a.health+b.health<hp)
            std::printf("Oncoming %d Hz close %d rivals %d lateral %.2f, progress %.1f, loss %.1f\n",
                        hz,close,racers,lateral,s.Along(a),hp-a.health-b.health);
        Check(s.Along(a)>=distance+12. && a.health+b.health==hp,
              "oncoming drivers need a clear path through a pass or a stand-off");
    }
}

void Reaction(int hz)
{
    Scene s(hz);
    auto& fast=s.Bot(CivilCount,0,3.25,45.,67.);
    s.Bot(0,101.,3.25,13.,13.);
    s.Tick();
    const double wait=-fast.decision;
    Check(wait>=.13 && wait<=.17 && fast.goal==3.25,"racer perceives an obstruction before reacting");
    int ticks=0;
    while(ticks<hz && fast.goal==3.25) { s.Tick(); ++ticks; }
    Check(ticks>=wait*hz && ticks<=wait*hz+1. && std::abs(fast.goal-3.25)>2.5,
          "racer acts on the next physics step after reaction time");
}

void RollingPack()
{
    for(int id:{1,2,6,13,15,17})
    {
        RoadSession sim;
        Car player;
        sim.profile.ChangeCareer(Events[id].Police());
        sim.Begin(id,player);
        auto& lead=sim.bots[CivilCount];
        const auto line=StartLine(id);
        double speed=lead.body.speed;
        Check(speed>15.,"leader enters the intro at speed");
        for(int t=0;t<500 && sim.phase==Phase::Intro;++t)
        {
            sim.Tick(1./60,player);
            Check(lead.body.speed>=speed,"lead racer accelerates through the roll-in");
            speed=lead.body.speed;
            if(t==269)
            {
                const double gap=(line.Centre()-lead.Pos()).length();
                Check(gap>40. && gap<120.,"rear pan catches a moving pack");
            }
        }
        Check(sim.phase==Phase::Running && speed>=36.,"leader crosses the line at speed");
        Check(std::abs((lead.Pos()-Point{player.x,player.y}).dot(line.Dir()))<3.,
              "control resumes alongside the lead car without an extra countdown");
        const auto before=sim.bots;
        for(int n=0;n<7;++n) sim.Tick(1./60,player);
        for(int k=CivilCount;k<BotCount;++k)
        {
            const auto& b=before[k];
            if(!b.active || (!b.competitor && !b.chasing && b.quarry<0)) continue;
            Check(b.body.speed>=35. && sim.bots[k].body.speed>=b.body.speed-.01,
                  "rolling squad keeps accelerating at hand-off");
        }
    }
}

void HardGrid()
{
    for(int selected=0;selected<CarCount;++selected)
    {
        RoadSession sim;
        Car player;
        const bool police=InGarage(true,selected);
        sim.profile.ChangeCareer(police);
        sim.profile.selected=selected;
        sim.profile.Current().owned=true;
        sim.profile.Current().levels.fill(selected%(MaxLevel+1));
        sim.Begin(police ? 17 : 6,player);
        Check(sim.grid==(police ? 4 : RivalCount),"hard pursuit grid size");
        auto upgrades=sim.profile.Current();
        for(auto& level:upgrades.levels) level=std::max(level,3);
        bool used[CarCount]{};
        used[selected]=true;
        for(int i=CivilCount;i<CivilCount+sim.grid;++i)
        {
            const auto& b=sim.bots[i];
            Check(b.competitor && b.role==Role::Racer && InGarage(false,b.model) &&
                  b.model>=ModelsPerCareer-RivalCount-1 && !used[b.model],"hard grid class and variety");
            used[b.model]=true;
            const auto spec=BuildPerformance(b.model,upgrades);
            Check(b.health==spec.armour && b.nitro==spec.nitro && b.cruise==spec.top/3.6,
                  "hard rivals start with garage limits");
        }
        int patrols=0;
        for(int i=CivilCount+RivalCount;i<BotCount;++i)
        {
            const auto& b=sim.bots[i];
            if(!b.active) continue;
            ++patrols;
            Check(b.Cop() && InGarage(true,b.model) && TrafficPose::Pack(b).Valid(i),"police fleet and packet");
            Check(b.model>=CarCount-UnitCount && b.health==BuildPerformance(b.model,upgrades).armour,
                  "hard patrols use upgraded police cars");
        }
        Check(patrols>0,"pursuit includes patrols");
        if(police)
        {
            sim.Begin(16,player);
            const auto& target=sim.bots[CivilCount];
            Check(sim.grid==1 && target.competitor && target.model==ModelsPerCareer-1 &&
                  target.cruise==target.Specs(sim.profile).top/3.6,"hard intercept uses top racer");
        }
    }
}

// Previously the first two cars swung across the road and hit the rail at
// 8.5 and 15.6 km. Exercise the whole pack, including actual lane changes.
void FastPack()
{
    RoadSession sim;
    Car player;
    sim.profile.selected=6;
    sim.profile.Current().levels.fill(2);
    sim.SetSeed(12391);
    sim.Begin(6,player);
    for(int n=0;n<60*15 && sim.phase==Phase::Intro;++n) sim.Tick(1./60,player);
    for(auto& b:sim.bots) if(!b.competitor) { b={}; b.retired=300.; }
    sim.pursuit=false;
    sim.grace=300.;
    StartLine(6).Ahead(-300.).Place(player,3.);
    for(int n=0;n<60*220;++n) sim.Tick(1./60,player);
    for(int i=CivilCount;i<CivilCount+RivalCount;++i)
    {
        const auto& b=sim.bots[i];
        Check(b.active && b.health>0 && b.progress>16000.,"hard pack clears fast bends without wrecking");
    }
}

// Test the bends where a late pass used to switch sides, clip the wreck
// and launch the driver into a guardrail. Wrecks are fixed bodies, not
// navigation hints, and the racer still has to reach the far end.
void WindingOvertakes()
{
    for(int id:{8,31,93})
    {
        RoadSession s;
        Car player;
        s.profile.selected=6;
        s.profile.Current().levels.fill(3);
        s.SetSeed(12391);
        s.Begin(6,player);
        const auto start=StartLine(id);
        s.route.Build(start,5700.,1);
        s.phase=Phase::Running;
        s.countdown=0;
        s.pursuit=false;
        s.grace=400.;
        start.Ahead(-300.).Place(player,3.);
        auto& b=s.bots[CivilCount];
        for(auto& other:s.bots)
            if(&other!=&b) { other={}; other.retired=500.; }
        b.body={}; b.progress=0; b.lane=start; b.lateral=b.goal=b.preferred=-2.4;
        b.lane.Place(b.body,b.lateral); b.body.speed=20.;
        const double hp=b.health;
        for(int j=0;j<16;++j)
        {
            auto& wreck=s.bots[j];
            wreck.model=CarCount+j%3;
            wreck.health=0;
            wreck.lane=s.route.At(290.+330.*j+(j%2 ? -80. : 70.));
            constexpr double offset[]={.1,-2.15,2.2,-.5};
            wreck.lateral=offset[j%4];
            wreck.lane.Place(wreck.body,wreck.lateral);
        }
        double path=0;
        for(int n=0;n<120*30 && !b.finished && b.active;++n)
        {
            const auto before=b.Pos();
            s.Tick(1./30,player);
            path+=(b.Pos()-before).length();
            Check(!b.body.contact,"clean path beside wrecks on a bend");
        }
        Check(b.finished && b.health==hp && path>5500.,"overtake alternating obstacles without damage");
        std::printf("Bends %d: %.1f m driven on 5700 m course, %.1f s\n",id,path,s.elapsed);
    }
}

// Run both difficulty settings on the same winding sector. Keep the model,
// upgrades, initial pose and traffic identical so the driver decides the time.
double TimedDuel(int event,int hz)
{
    RoadSession sim;
    Car player;
    sim.profile.selected=6;
    sim.profile.Current().levels.fill(3);
    sim.SetSeed(12391);
    sim.Begin(event,player);
    const auto start=StartLine(83);
    // Compare a fixed winding sector independently of career route length.
    sim.route.Build(start,3630.,1);
    sim.phase=Phase::Running;
    sim.countdown=0;
    start.Ahead(-300.).Place(player,3.);
    auto& b=sim.bots[CivilCount];
    for(auto& other:sim.bots) if(&other!=&b) { other={}; other.retired=300.; }
    Check(b.model==7,"same duel car at both difficulties");
    b.body={};
    b.progress=0.;
    b.lane=sim.route.At(b.progress);
    b.lateral=b.goal=b.preferred=-2.4;
    b.lane.Place(b.body,b.lateral);
    b.body.speed=20.;
    const auto spec=BuildPerformance(b.model,sim.profile.Current());
    const double dt=1./hz;
    double boost=0.,slide=0.,recovered=0.;
    for(int n=0;n<110*hz && b.active && !b.finished;++n)
    {
        const double fuel=b.nitro;
        sim.Tick(dt,player);
        Check(b.nitro>=0 && b.nitro<=spec.nitro && b.body.speed<=(spec.top+4*Nitrous::Power())/3.6+.01,
              "duel respects fuel and engine limits");
        if(b.boosting)
        {
            boost+=dt;
            Check(b.nitro<fuel && !b.body.Drifting(),"boost spends fuel outside the slide");
        }
        if(b.body.Drifting())
        {
            slide+=dt;
            recovered+=std::max(0.,b.nitro-fuel);
        }
    }
    Check(b.finished && b.health==spec.armour,"duel finishes without striking the barrier");
    Check(boost>1.,"uses nitrous on the winding route");
    if(Events[event].tier==3) Check(slide>1. && recovered>.2,"holds a drift and earns nitrous");
    std::printf("Duel tier %d at %d Hz: %.2f s, %.2f s boost, %.2f s drift\n",
                Events[event].tier,hz,sim.elapsed,boost,slide);
    return sim.elapsed;
}

void CivilRoster()
{
    std::array<int,CivilModels> seen{};
    int total=0;
    for(int seed=1;seed<=64;++seed)
    {
        RoadSession run;
        run.SetSeed(seed*9779u);
        Car driver;
        run.Begin(0,driver);
        for(int slot=0;slot<CivilCount;++slot)
        {
            auto& bot=run.bots[slot];
            if(!bot.active) continue;
            const int id=bot.model-CarCount;
            Check(id>=0 && id<CivilModels && bot.role==Role::Civilian,"traffic model range");
            if(id<0 || id>=CivilModels) continue;
            ++seen[id];
            ++total;
            Check(bot.cruise<=CivilMax && bot.paint>=0 && bot.paint<PaintCount,"traffic appearance and speed");
            auto pose=TrafficPose::Pack(bot);
            Check(pose.Valid(slot),"traffic packet");
            Motorist remote;
            pose.Apply(remote,1./60,false);
            Check(remote.model==bot.model && remote.paint==bot.paint && remote.active,"traffic identity");
            pose.model=BodyCount;
            Check(!pose.Valid(slot),"traffic upper bound");
        }
    }
    std::printf("Civil fleet %d spawns:",total);
    for(int count:seen)
    {
        std::printf(" %d",count);
        Check(count>0 && count*CivilModels*3>=total,"civil model underrepresented");
    }
    std::puts("");
}

void WheelTravel()
{
    constexpr double dt=1./120;
    for(int model=0;model<BodyCount;++model)
    {
        const double radius=RollingRadius(model);
        Scene s(120);
        auto& b=s.Bot(model<CarCount ? CivilCount : 0,0,3.,8.,8.);
        b.model=model;
        s.Tick();
        Check(b.body.speed>0 && std::abs(b.body.wheelAngle*radius-b.body.speed*dt)<1.e-9,
              "traffic wheels roll with the model radius");
        if(model>=CarCount) continue;

        const bool police=InGarage(true,model);
        s.sim.profile.ChangeCareer(police);
        s.sim.profile.selected=model;
        s.sim.Begin(police ? 14 : 1,s.player);
        s.player.speed=7.;
        s.Tick();
        const double travel=(7.+s.player.speed)*dt*.5;
        Check(s.sim.phase==Phase::Intro && std::abs(s.player.wheelAngle*radius-travel)<1.e-9,
              "rolling start uses player tyres");

        for(double speed:{-6.,0.,12.})
        {
            Car car;
            car.speed=speed;
            const double start=car.x;
            CrashShot shot;
            shot.remaining=CrashShot::Duration;
            shot.Advance(car,{model,police},dt);
            Check(std::abs(car.wheelAngle*radius-(car.x-start))<1.e-9 &&
                  (speed==0 ? car.wheelAngle==0 : car.wheelAngle*speed>0),
                  "crash wheel rotation tracks signed travel");
        }
    }
}

void Parity()
{
    for(int model=0;model<CarCount;++model)
    {
        Scene s(60);
        auto& p=s.sim.profile;
        p.ChangeCareer(InGarage(true,model));
        p.selected=model;
        p.Current().levels.fill(model%2 ? 4 : 0);
        const auto stats=p.Specs();
        // A patrol uses the police boost curve only when its driver is
        // actually a police unit. Keep the throttle request fixed for
        // both roles so route selection cannot skew the comparison.
        auto& racer=s.Bot(p.police ? CivilCount+RivalCount : CivilCount,0,3.,0,stats.top/3.6);
        racer.chasing=p.police;
        racer.decision=10.;
        racer.model=model;
        racer.health=racer.Specs(p).armour;
        for(int id=0;id<BodyCount;++id)
        {
            Motorist b;
            b.model=id;
            const auto result=b.Specs(p);
            Check(result.tune.axle==AxleSpacing(id) && RollingRadius(id)>.25,"model axle and rolling radius");
            const auto reference=id<CarCount ? BuildPerformance(id,p.Current()) : stats;
            for(int part=0;part<StatCount;++part) Check(result.Stat(part)==reference.Stat(part),"six stats parity");
        }
        // Compare the same powertrain without nitrous first.
        racer.nitro=0;
        racer.recharge=12;
        Car driver=racer.body;
        for(int j=0;j<6*60 && driver.speed<100/3.6;++j)
        {
            s.Tick();
            driver.Update(1./60,1,0,false,stats.tune);
        }
        std::printf("0-100 %s AI %.2f player %.2f HP %.0f\n",Fleet[model].mesh,racer.body.speed*3.6,driver.speed*3.6,racer.health);
        Check(std::abs(racer.body.speed-driver.speed)<.35 && racer.health==stats.armour,"acceleration and health match");
        racer.nitro=stats.nitro;
        racer.recharge=0;
        driver=racer.body;
        s.sim.nitro=stats.nitro;
        const double previous=balance.boost;
        balance.boost=.60;
        for(int j=0;j<15;++j)
        {
            s.Tick();
            driver.Update(1./60,1,0,false,s.sim.Controls(1./60,true,1,stats.tune));
        }
        balance.boost=previous;
        Check(racer.boosting && racer.nitro<stats.nitro,"racer uses available nitro on a clear straight");
        Check(std::abs(driver.speed-racer.body.speed)<.35 && std::abs(s.sim.nitro-racer.nitro)<.001,
              "boost acceleration and fuel match the player under non-default tuning");
    }
}
}
int main()
{
    InterruptedReverse();
    std::setvbuf(stdout,nullptr,_IONBF,0);
    for(int hz:{30,60,120})
    {
        MissedExit(hz);
        ReturnFromSideRoad(hz);
        OpposingTraffic(hz);
        Reaction(hz);
        BlockedOpponent(hz);
        for(int index:{0,CivilCount,BotCount-1})
            for(double sign:{-1.,1.}) LeaveRail(hz,index,sign);
        Blocked(hz,false);
        Blocked(hz,true);
        Queue(hz);
        Yield(hz);
        Closed(hz);
        GuestLane(hz);
        StandOff(hz,5.,false);
        StandOff(hz,5.,true);
        StandOff(hz,9.,false);
        RearClear(hz);
        Overtake(hz,false);
        Overtake(hz,true);
        AvoidDebris(hz,false);
        AvoidDebris(hz,true);
        Ram(hz,false);
        Ram(hz,true);
    }
    CivilRoster();
    WheelTravel();
    Parity();
    HardGrid();
    RollingPack();
    FastPack();
    WindingOvertakes();
    for(int hz:{30,60,120})
    {
        const double easy=TimedDuel(79,hz),hard=TimedDuel(83,hz);
        Check(hard<.95*easy,"hard duel takes a faster line on identical equipment");
    }
    // Pile-ups recorded on the full island. Replay the actual test driver,
    // including continuous contacts at a barrier and two retreating cars.
    for(int id:{1,2,16,103,130,187,195,233,443,1305,1717,2923,3421,4269,4466,4617,4907,5503,5775,5851,5976})
    {
        ScenarioBot bot(id);
        while(!bot.done) bot.Drive();
        if(bot.error) std::printf("FAIL traffic replay %d %s\n",id,bot.error);
        Check(!bot.error,"traffic replay");
    }
    if(!ok) return 1;
    std::puts("Traffic flow PASS: yielding, queue recovery, opposing traffic, free lanes, six stats and all production accelerations");
    return 0;
}
