#include "../Source/RivWay/VehicleContact.h"
#include "../Source/RivWay/SaveBlob.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;

static const Point pad=MapPosition(421,191);
static void Empty(RoadSession& s)
{
    for(auto& b:s.bots) { b.active=false; b.retired=200; }
}
static void Place(RoadSession& s,int id,Car c)
{
    auto& b=s.bots[id];
    b={}; b.role=Role::Civilian; b.active=true; b.model=10;
    b.body=c; b.lane=Lane::Under(c);
    b.lateral=(b.Pos()-b.lane.Centre()).dot(b.lane.Dir().normal());
    b.cruise=b.held=c.speed;
    b.goal=b.preferred=b.lateral; b.decision=1;
}
static void Boxes()
{
    // Cross both centres within a single 50 ms step.
    Car a{pad.x+1,pad.y,0,120},b{pad.x-1,pad.y,Pi,115};
    assert(Contact::PairImpact(a,9,b,8,.05));
    assert(a.x<b.x && b.x-a.x>4.79 && a.speed<5 && b.speed<5);
    a={pad.x,pad.y,0,57}; b={pad.x,pad.y+1.7,0,56};
    assert(Contact::PairImpact(a,9,b,4,1./60));
    assert(b.y-a.y>2 && a.speed>54 && b.speed>54);
    a={CityHub.x,CityHub.y,0,42}; b=a; b.mainRoad=!a.mainRoad;
    assert(!Contact::PairImpact(a,1,b,9,.016));
    // Sweep all pairs, including trucks and hatchbacks, in both directions.
    for(int i=0;i<13;++i) for(int j=0;j<13;++j) for(int n=0;n<16;++n)
    {
        const double angle=n*Pi/8;
        a={pad.x,pad.y,angle,92};
        b=a; b.speed=60; b.heading=angle+Pi;
        const auto d=a.Direction();
        b.x+=1.85*d.x; b.y+=1.85*d.y;
        const auto hit=Contact::Sweep(BodyBox(a,i),BodyBox(b,j),1./30.);
        assert(hit && hit.normal.dot(d)>.99 && hit.closing>151);
        assert(Contact::PairImpact(a,i,b,j,1./30.));
        assert(!Contact::Sweep(BodyBox(a,i),BodyBox(b,j),0));
    }
    std::puts("Body contact PASS: 2704 oriented impacts, low FPS sweep, scrape and bridge separation");
}
static void Scene(int id)
{
    RoadSession s;
    Car car;
    s.Begin(id,car);
    while(s.phase==Phase::Intro) s.Tick(.1,car);
    Empty(s);
    const auto bank=s.profile.bank;
    const int gates=s.cleared;
    if(!id)
    {
        car={pad.x,pad.y,0,86};
        Place(s,0,{pad.x+5.5,pad.y,Pi,16});
    }
    else car.x=26000;
    s.Drive(car,1./60,1,0,false,false,s.profile.Specs().tune);
    assert(s.crash.Active() && car.speed==0);
    if(!id) assert(car.x<s.bots[0].body.x);
    const auto ammo=s.ammo;
    const auto fuel=s.nitro;
    const auto point=Point{car.x,car.y};
    for(int i=0;i<150;++i)
    {
        s.Activate(0,car); s.Recover(car);
        s.Drive(car,1./60,1,1,false,true,s.profile.Specs().tune);
        assert(!s.boosting && s.crash.Active() && s.ammo==ammo && s.nitro==fuel &&
            car.speed==0 && (Point{car.x,car.y}-point).length()<.001);
    }
    SaveBlob save;
    save.token=1234; save.number=4; save.run=s; save.car=car; save.driving=true;
    const auto bytes=save.Encode();
    SaveBlob again;
    assert(again.Decode(bytes.data(),bytes.size(),0) && again.run.crash.remaining==s.crash.remaining);
    s.Tick(s.crash.remaining,car);
    assert(!s.crash.Active() && s.cleared==gates && s.profile.bank==bank && s.crash.immunity>1);
    assert(id ? car.speed>=16 && car.speed<=26 : car.speed==0);
    assert(DrivingRoad({car.x,car.y},car.mainRoad).distance<4);
    std::printf("Crash PASS: %s, %.2f s control lock, %.1f km/h recovery\n",id ? "race" : "cruise",
        CrashShot::Duration,car.speed*3.6);
}
static void Traffic()
{
    RoadSession s;
    Car car;
    s.Begin(0,car); Empty(s);
    Place(s,0,{pad.x-5,pad.y,0,19});
    Place(s,1,{pad.x+5,pad.y,Pi,19});
    for(int i=0;i<60;++i)
    {
        s.Tick(1./60,car);
        auto& a=s.bots[0]; auto& b=s.bots[1];
        assert(a.active && b.active && a.body.speed<=CivilMax && b.body.speed<=CivilMax);
        assert(Contact::Sweep(BodyBox(a.body,10),BodyBox(b.body,10),0).depth<.01);
    }
    s.health=.5;
    car.contact=true; car.railSpeed=55;
    s.Tick(1./60,car);
    assert(s.crash.Active() && s.health==0);
    s.Tick(s.crash.remaining,car);
    assert(s.health>0 && car.speed==0 && s.phase==Phase::Drive);
    std::puts("Traffic contact PASS: two AI cars, heavy damage, recovery after a rail impact");
}
int main() { Boxes(); Scene(0); Scene(2); Traffic(); }
