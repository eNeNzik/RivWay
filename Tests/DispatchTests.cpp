#include "../Source/RivWay/SharedRoad.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;

static void Technology()
{
    RoadSession s;
    Car player;
    s.Begin(0,player);
    assert(!s.profile.Research(0));
    s.profile.ChangeCareer(true);
    s.profile.bank=100000;
    for(int id:{0,6})
    {
        assert(!s.profile.Current().tech[id]);
        for(int i=1;i<=3;++i) assert(s.profile.Research(id) && s.profile.Current().tech[id]==i);
        assert(!s.profile.Research(id));
    }
    for(int id=1;id<6;++id) assert(!s.profile.Research(id));
    s.Begin(0,player);
    s.bots={};
    assert(s.ammo[0]==5 && s.ammo[1]==5);
    const auto line=Lane::From(Nearest(MapPosition(360,191)),0);
    line.Place(player,1.);
    player.speed=32.;
    auto& rival=s.bots[CivilCount];
    rival.role=Role::Racer; rival.active=true; rival.health=300.;
    line.Ahead(7.).Place(rival.body,1.);
    rival.body.speed=36.;
    s.Activate(0,player);
    s.Activate(0,player);
    assert(s.pulse>0 && s.ammo[0]==4 && rival.health<300. && rival.body.speed>36.);
    s.Activate(1,player);
    assert(s.traps[0].spikes && !s.traps[0].Crossed(player,.016));
    const auto trap=s.traps[0];
    for(int i:{0,CivilCount,CivilCount+RivalCount})
    {
        s.bots={};
        s.traps[0]=trap;
        auto& bot=s.bots[i];
        bot.active=true; bot.role=i==0 ? Role::Civilian : i==CivilCount ? Role::Racer : Role::Patrol;
        bot.health=300;
        line.Ahead(-6.).Place(bot.body,1.);
        bot.body.speed=30.;
        s.Dispatch(.016,player);
        assert(bot.stun>1. && bot.health<300. && bot.body.speed<20. && !s.traps[0].remaining);
    }
    s.traps[0]=trap;
    player.speed=108.;
    s.CrossTraps(.082,player,s);
    assert(s.disabled>0 && player.speed<65.);
    std::puts("Dispatch PASS: paid tiers, cooldown, pressure, swept spikes, every traffic role");
}

static void Escalation()
{
    RoadSession s;
    s.profile.ChangeCareer(true);
    Car driver;
    int event=0;
    for(int i=1;i<EventCount;++i) if(Events[i].kind==Event::Intercept && Events[i].tier==3) event=i;
    assert(event);
    s.Begin(event,driver);
    assert(s.SoloIntercept() && s.grid==1);
    assert(DriverStyle::Pack(s.profile).Valid());
    for(const auto& b:s.bots) assert(!b.active || !b.Cop());
    s.elapsed=18.1;
    assert(!s.SoloIntercept());
    s.Begin(0,driver);
    s.bots={};
    const auto line=Lane::From(Nearest(MapPosition(360,191)),0);
    line.Ahead(-28.).Place(driver,1.);
    auto& b=s.bots[CivilCount];
    b.active=true; b.role=Role::Racer; b.lane=line; b.lane.Place(b.body,1.);
    b.body.speed=43.;
    s.suspects=1;
    for(int i=0;i<88*60+3;++i) s.Dispatch(1./60.,driver);
    assert(s.heat==5 && s.multiplier==5 && s.traps[2].remaining>0 && !s.traps[5].remaining);
    const auto& gate=s.traps[2];
    const auto road=DrivingRoad(gate.pos,gate.main);
    const double span=gate.Radius()*2.*(s.traps[3].remaining>0 ? 2 : 1);
    assert(road.halfWidth*2.-span>=4.5);
    s.heat=s.multiplier=7;
    // Advance beyond the roadblock so the flight crew can drop a
    // separate strip without closing the gap in the gate.
    b.lane=line.Ahead(170.);
    b.lane.Place(b.body,1.);
    for(int j=0;j<480;++j) s.Dispatch(1./60.,driver);
    assert(s.traps[5].remaining>0 && s.traps[4].remaining>0 && s.traps[4].spikes);
    Car crossing;
    const auto strip=s.traps[4];
    crossing.x=strip.pos.x; crossing.y=strip.pos.y; crossing.mainRoad=strip.main;
    crossing.speed=40.;
    s.CrossTraps(.01,crossing,s);
    assert(s.traps[4].remaining>0 && crossing.speed==40.);
    s.traps[4].remaining=13.2;
    s.CrossTraps(.01,crossing,s);
    assert(!s.traps[4].remaining && crossing.speed<30.);
    const double ahead=(strip.pos-b.Pos()).dot(line.Dir());
    assert(ahead>70.);
    std::printf("Dispatch PASS: solo intercept, level 5 gate, level 7 flight, %.1f m lead\n",ahead);
}
static void ConvoyStrip()
{
    Convoy host(782,true),guest(782,false);
    RoadSession world,client;
    Car lead,other;
    world.profile.ChangeCareer(true);
    client.profile.ChangeCareer(true);
    assert(client.profile.Research(int(Gadget::Spikes)));
    world.Begin(0,lead);
    client.Begin(0,other);
    world.bots={};
    Lane::From(Nearest(MapPosition(360,191)),0).Place(lead,1.);
    assert(host.ReadKeys(guest.SendKeys(client,other,{})));
    host.HostStep(world,lead,.01,false);
    assert(host.support.ammo[1]==3 && !world.ammo[1]);
    guest.key.target=ChallengeKey::Device;
    guest.key.accept=1;
    ++guest.key.serial;
    for(int n=0;n<2;++n)
    {
        assert(host.ReadKeys(guest.SendKeys(client,other,{})));
        host.HostStep(world,lead,.01,false);
        assert(!world.ammo[1] && host.support.ammo[1]==2);
        assert(world.traps[0].spikes && world.traps[0].remaining>0 && !world.traps[1].remaining);
    }
    const auto snapshot=host.SendWorld(world,lead,false);
    assert(snapshot.Valid() && snapshot.ammo[1]==2 && snapshot.cooldown[1]>0);
    std::puts("Convoy strip PASS: guest purchase, host deployment, repeated request, separate inventories");
}
static void Rewards()
{
    RoadSession s;
    Car driver;
    s.profile.ChangeCareer(true);
    s.multiplier=4;
    s.Begin(13,driver);
    for(int i=0;i<460 && s.phase==Phase::Intro;++i) s.Tick(1./60.,driver);
    assert(s.Kind()==Event::Intercept && s.phase==Phase::Running && s.heat==4);
    auto& racer=s.bots[CivilCount];
    racer.body.speed=0.;
    racer.stun=4.;
    racer.lane.Ahead(-6.).Place(driver,racer.lateral);
    for(int i=0;i<210 && s.phase==Phase::Running;++i) s.Tick(1./60.,driver);
    assert(s.busts==1 && s.result.medal==3 && s.result.payout==4*s.Mission().reward);
    assert(s.unbanked>=s.result.payout+4*1500 && s.heat==5 && s.multiplier==5);
    const int balanceBefore=s.profile.bank+s.unbanked;
    s.Bank();
    assert(s.profile.bank==balanceBefore && s.heat==1 && s.multiplier==1);
    std::puts("Patrol payout PASS: scaled arrest and medal, level up, bank reset");
}
static void Corners()
{
    int exits=0;
    for(int i=0;i<int(Roads().size())*2;++i)
    {
        Lane lane{i};
        if(lane.Road().kind!=RoadKind::Circle) continue;
        bool exit=false;
        for(auto option:lane.Options())
            if(Lane{option}.Road().kind!=RoadKind::Circle && lane.Dir().dot(Lane{option}.Dir())>-.65) exit=true;
        if(!exit) continue;
        ++exits;
        lane.Advance(lane.Road().length+.001,nullptr,CivilCount+1);
        assert(lane.Road().kind!=RoadKind::Circle);
        RoadSession s;
        Car player;
        s.Begin(0,player);
        for(auto& unit:s.bots) { unit.active=false; unit.retired=200; }
        auto& racer=s.bots[CivilCount];
        racer={}; racer.active=true; racer.role=Role::Racer; racer.model=1;
        racer.lane=Lane{i};
        racer.lateral=racer.preferred=racer.goal=1.;
        racer.lane.Place(racer.body,1.);
        racer.body.speed=11.; racer.cruise=38.;
        lane.Ahead(160.).Place(player,2.);
        for(int tick=0;tick<600 && racer.lane.Road().kind==RoadKind::Circle;++tick)
            s.Tick(1./60.,player);
        assert(racer.active && racer.lane.Road().kind!=RoadKind::Circle);
    }
    assert(exits);
    std::printf("Roundabouts PASS: %d directed exits\n",exits);
}
static void ContactResponse()
{
    const ContactBody police({0,0,.25,28},FirstCar(true),true),rival({2,2.6,0,28},0),
        partner({2,2.6,0,28},FirstCar(true),true),traffic({2,2.6,0,28},CarCount);
    const Contact hit{{0,1},.02,4.};
    assert(hit.Rammer(police,rival)==1 && hit.Force(police,rival,1)==2.);
    assert(hit.Force(police,partner,1)==1. && hit.Force(police,traffic,1)==1. && hit.Force(police,rival,-1)==1.);
    const auto r=hit.Resolve(police,rival,.5);
    const double brace=hit.Brace(police,rival,r,1);
    assert(brace>.6 && hit.Brace(police,rival,r,-1)==0.);
    Car plain{0,0,.25,28},assisted=plain;
    Contact::PushDriver(plain,{0,-.01},r.first,r.turnA);
    Contact::PushDriver(assisted,{0,-.01},r.first,r.turnA,{},brace);
    assert(std::abs(assisted.yawRate)<std::abs(plain.yawRate)*.5);
    assert(std::abs(assisted.slip)<std::abs(plain.slip)*.6);
    std::printf("Ram PASS: yaw %.3f -> %.3f, slip %.3f -> %.3f\n",plain.yawRate,assisted.yawRate,plain.slip,assisted.slip);
    RoadSession session;
    Car driver;
    session.Begin(0,driver);
    const auto baseline=session.Controls(.01,true,1,session.profile.Specs().tune);
    session.profile.ChangeCareer(true);
    session.Begin(0,driver);
    const auto patrol=session.Controls(.01,true,1,session.profile.Specs().tune);
    assert(patrol.boost==2.*baseline.boost);
}
int main()
{
    Technology();
    Rewards();
    ConvoyStrip();
    Corners();
    ContactResponse();
    Escalation();
}
