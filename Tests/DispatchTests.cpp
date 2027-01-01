#include "../Source/RivWay/SharedRoad.h"
#include "../Source/RivWay/PursuitCues.h"
#include "../Source/RivWay/Terrain.h"
#include "../Source/RivWay/Pavement.h"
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
    s.ReceiveWave(player,false);
    assert(player.blast.dot(player.Direction())<0. && rival.body.blast.dot(player.Direction())>3.);
    const auto recoil=player.blast;
    s.ReceiveWave(player,false);
    assert((recoil-player.blast).length()==0.);
    s.Activate(1,player);
    assert(s.traps[0].spikes && !s.traps[0].Crossed(player,.016));
    auto trap=s.traps[0];
    trap.remaining=28.;
    for(int i:{0,CivilCount,CivilCount+RivalCount})
    {
        s.bots={};
        s.traps[0]=trap;
        auto& bot=s.bots[i];
        bot.active=true; bot.role=i==0 ? Role::Civilian : i==CivilCount ? Role::Racer : Role::Patrol;
        bot.health=300;
        line.Ahead(-3.35).Place(bot.body,1.);
        bot.body.speed=30.;
        s.Dispatch(.04,player);
        assert(bot.body.flatMask && bot.health<300. && bot.body.speed<30. && s.traps[0].remaining>27.);
        const double hp=bot.health;
        s.Dispatch(.04,player);
        assert(bot.health==hp);
    }
    s.traps[0]=trap;
    player.speed=108.;
    s.CrossTraps(.082,player,s);
    assert(player.flatTime==10 && player.flatMask && player.speed<108.);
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
    for(int i=0;i<65*60;++i) s.Dispatch(1./60.,driver);
    assert(s.heat==3 && !s.traps[2].remaining && !s.traps[3].remaining && !s.traps[6].remaining);
    for(int i=65*60;i<88*60+3;++i)
    {
        s.Dispatch(1./60.,driver);
        if(i==67*60) assert(s.heat==4 && s.traps[2].remaining && s.traps[3].remaining && s.traps[6].spikes);
    }
    assert(s.heat==5 && s.multiplier==5 && s.traps[2].remaining>0 && !s.traps[5].remaining);
    const auto& gate=s.traps[2];
    const auto road=DrivingRoad(gate.pos,gate.main);
    assert(s.traps[3].remaining>0 && s.traps[6].spikes && road.halfWidth>4.5);
    const int guard=s.GuardSlot(s.traps[3]);
    assert(guard>=0 && s.Guarding(s.bots[guard]));
    const auto parked=s.bots[guard].Pos();
    auto strike=s.traps[3].Parked();
    const auto axis=s.traps[3].velocity;
    strike.heading=axis.heading();
    strike.x-=axis.x*2.7; strike.y-=axis.y*2.7; strike.speed=19.;
    const double hp=s.health;
    s.CrossTraps(.02,strike,s);
    const double armour=s.bots[guard].health;
    assert(armour<240. && s.health<hp && s.bots[guard].body.speed==0.);
    assert(s.Guarding(s.bots[guard]) && (s.bots[guard].Pos()-parked).length()<.001);
    s.AdvanceEquipment(1.4,driver,nullptr);
    assert(!s.Guarding(s.bots[guard]) && s.bots[guard].active && s.bots[guard].health==armour);
    assert(s.bots[guard].quarry==CivilCount);
    s.heat=s.multiplier=7;
    // Advance beyond the roadblock so the flight crew can drop a
    // separate strip without closing the gap in the gate.
    b.lane=line.Ahead(170.);
    b.lane.Place(b.body,1.);
    for(int j=0;j<900 && !s.traps[4].remaining;++j)
    {
        s.Dispatch(1./60.,driver);
        const auto& flight=s.traps[5];
        if(flight.remaining>0.)
            assert(Pavement::Height(flight.pos,flight.main)+16.+flight.lift>=Ground(flight.pos)+9.9);
    }
    assert(s.traps[5].remaining>0 && s.traps[4].remaining>0 && s.traps[4].spikes);
    Car crossing;
    const auto strip=s.traps[4];
    crossing.x=strip.pos.x; crossing.y=strip.pos.y; crossing.mainRoad=strip.main;
    crossing.heading=strip.Axis().heading(); crossing.speed=40.;
    s.CrossTraps(.08,crossing,s);
    assert(s.traps[4].remaining>0 && crossing.speed==40.);
    s.traps[4].remaining=13.2;
    s.CrossTraps(.08,crossing,s);
    assert(s.traps[4].remaining && crossing.speed<40. && crossing.flatMask);
    const double ahead=(strip.pos-b.Pos()).dot(line.Dir());
    assert(ahead>70.);
    s.Support(1./60.,driver,nullptr,0,6,true);
    assert(s.traps[5].remaining && s.traps[5].departing);
    s.AdvanceEquipment(.1,driver,nullptr);
    assert(s.traps[5].lift>0 && s.traps[5].remaining);
    for(int i=0;i<300;++i) s.AdvanceEquipment(.1,driver,nullptr);
    assert(!s.traps[5].remaining);
    std::printf("Dispatch PASS: solo intercept, level 4 gate, level 7 flight, %.1f m lead, climb-out\n",ahead);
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
        assert(world.traps[7].spikes && world.traps[7].remaining>0 && !world.traps[8].remaining);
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
static void Equipment()
{
    RoadSession s;
    Car car;
    s.Begin(0,car);
    s.bots={};
    const auto lane=Lane::From(Nearest(MapPosition(360,191)),0);
    auto& strip=s.traps[0];
    strip={lane.Centre(),30.,1,lane.Road().main(),true};
    lane.Place(car,2.42);
    car.speed=65.;
    assert(strip.Extension()==0 && !strip.Armed());
    strip.remaining=29.;
    const int oneSide=strip.Wheels(car,0,.07);
    assert(oneSide && (oneSide==1 || oneSide==2));
    s.CrossTraps(.07,car,s);
    assert(car.flatTime==10. && car.flatMask==oneSide && std::abs(car.yawRate)>.05 && std::abs(car.slip)<.08);
    const auto base=s.profile.Specs().tune;
    assert(car.TyreTune(base).top<base.top && car.TyreTune(base).acceleration<base.acceleration);
    car.RollTyres(.75);
    const auto flat=car.TyreTune(base);
    assert(flat.grip<base.grip && flat.response<base.response && flat.turnFactor<base.turnFactor);
    const double wobble=car.FlatYaw();
    car.RollTyres(.45);
    assert(std::abs(wobble-car.FlatYaw())>.01);
    car.RollTyres(8.79);
    assert(car.flatMask);
    car.RollTyres(.011);
    assert(!car.flatMask && car.TyreTune(base).top==base.top);
    lane.Place(car,0.);
    car.speed=90.;
    s.CrossTraps(.04,car,s);
    assert(car.flatMask && strip.remaining==29.);
    car.Repair();
    assert(!car.flatMask && car.flatTime==0.);
    s.AdvanceEquipment(28.5,car,nullptr);
    assert(strip.remaining==.5 && strip.Extension()<.6 && !strip.Armed());
    s.AdvanceEquipment(.5,car,nullptr);
    assert(!strip.remaining);
    auto& barrier=s.traps[2];
    const auto full=s.health;
    for(double v:{3.,43.})
    {
        lane.Place(car,0.);
        car.speed=v;
        barrier={lane.Centre(),30.,1,car.mainRoad,false};
        s.CrossTraps(.01,car,s);
        assert(barrier.loose && barrier.velocity.length()>1 && barrier.remaining && s.health==full);
        s.AdvanceEquipment(.1,car,nullptr);
        assert((barrier.lift>0)==(v>10));
        for(int j=0;j<260;++j) s.AdvanceEquipment(.02,car,nullptr);
        assert(barrier.loose && barrier.Fallen()==1. && barrier.lift==0.);
        Car next=car;
        next.x=barrier.pos.x; next.y=barrier.pos.y; next.speed=26.; next.stripContact=0;
        s.CrossTraps(.018,next,s);
        assert(barrier.velocity.length()>12. && barrier.rise>0. && s.health==full);
    }
    Car distant=car;
    distant.x+=1600.;
    s.AdvanceEquipment(.1,distant,&car);
    assert(barrier.remaining);
    s.AdvanceEquipment(.1,distant,nullptr);
    assert(!barrier.remaining);
    auto& block=s.traps[3];
    block={lane.Centre(),30.,1,car.mainRoad,false};
    lane.Ahead(-2.7).Place(car,.1);
    car.speed=30.;
    s.CrossTraps(.02,car,s);
    assert(block.armour<240. && s.health<full && !block.loose);
    car={};
    s.traps={};
    auto& unit=s.bots[BotCount-1];
    unit.active=true;
    unit.chasing=true;
    unit.model=FirstCar(true);
    unit.role=Role::Patrol;
    unit.health=300;
    unit.lane=lane.Ahead(24.);
    unit.lane.Place(unit.body,0.);
    unit.body.speed=61.;
    lane.Place(car,0.);
    car.speed=60.;
    s.DispatchTraffic(.01,car,nullptr);
    assert(unit.strips==1 && unit.deviceDelay>0);
    s.DispatchTraffic(.01,car,nullptr);
    assert(unit.strips==1);
    unit.deviceDelay=0;
    unit.lane=lane.Ahead(6.);
    unit.lane.Place(unit.body,0.);
    s.traps[3]={};
    s.impactShake=0;
    s.DispatchTraffic(.01,car,nullptr);
    assert(unit.waves==1 && s.impactShake>0 && car.speed<60.);
    unit.body.speed=144.;
    s.CapTraffic();
    assert(unit.body.speed<=unit.Specs(s.profile).top/3.6);
    auto& wreck=s.bots[0];
    wreck.retired=5.; wreck.health=0;
    lane.Ahead(4.).Place(wreck.body,1.);
    barrier={lane.Ahead(5.).Centre(),30.,1,car.mainRoad,false};
    s.Pressure(lane.Centre(),3,-1,nullptr,car.mainRoad);
    assert(std::abs(wreck.body.speed)>1.);
    s.heat=4; s.remoteHeat=9; s.remotePursuit=true;
    assert(s.DistrictHeat()==9);
    s.apart=true;
    assert(s.DistrictHeat()==4 && s.DistrictHeat(true)==9 && s.Units(9)>s.Units(4));
    DispatchFrame frame;
    Car visitor;
    visitor.flatTime=7.; visitor.flatMask=9;
    frame.Capture(s,car,visitor);
    assert(frame.Valid());
    RoadSession mirror;
    Car host,guest;
    frame.Apply(mirror,host,guest);
    assert(guest.flatMask==9 && guest.flatTime==7. && mirror.traps[2].loose &&
           std::abs(mirror.traps[2].lift-barrier.lift)<.001 && mirror.waveTime>0.);
    frame.tyres[1].mask=16;
    assert(!frame.Valid());
    std::puts("Equipment PASS: wheel-specific deflation, recovery, reusable strips, debris, cruiser, police AI, heat, replication");
}

static void PursuitAudio()
{
    RoadSession s;
    Car driver;
    s.Begin(1,driver);
    s.bots={};
    FX::Cues cues;
    auto tick=[&](){return cues.Sample(s,driver,nullptr,1./60.);};
    tick();
    s.countdown=2.9;
    assert(tick().shots[FX::Countdown].gain && !tick().shots[FX::Countdown].gain);
    s.countdown=0.; s.phase=Phase::Running;
    assert(tick().shots[FX::Launch].gain && !tick().shots[FX::Launch].gain);
    const auto start=Point{driver.x,driver.y};
    s.traps[5]={start+driver.Direction().normal()*60.,1.,0,false,false};
    auto sound=tick();
    assert(sound.rotor.pan>.8 && sound.rotor.gain>.4);
    s.traps[5].pos=start+driver.Direction()*420.;
    assert(tick().rotor.gain<sound.rotor.gain*.1);
    s.traps[0]={start,30.,1,false,true};
    assert(tick().shots[FX::Strip].gain && !tick().shots[FX::Strip].gain);
    driver.flatMask=1; driver.flatTime=10.; driver.speed=19.;
    sound=tick();
    assert(sound.shots[FX::Puncture].gain==1. && sound.flat.pan<0 && sound.wheelHz>8.);
    driver.flatMask=5;
    assert(!tick().shots[FX::Puncture].gain);
    driver.Repair();
    assert(!tick().flat.gain);
    s.waveTime=.65; s.waveOrigin=start;
    assert(tick().shots[FX::Pressure].gain && !tick().shots[FX::Pressure].gain);
    auto& civilian=s.bots[0];
    civilian.active=true; civilian.model=CarCount; civilian.role=Role::Civilian;
    civilian.body=driver; civilian.body.flatTime=10; civilian.body.flatMask=2;
    assert(tick().shots[FX::Puncture].gain>0.);
    cues.Suspend();
    assert(!tick().shots[FX::Pressure].gain && !tick().shots[FX::Puncture].gain);
    std::puts("Pursuit audio PASS: countdown, GO, rotor pan/range, strip, both axles, civilian and waveform edges");
}

static void RidgeFlights()
{
    int flights=0,diversions=0;
    double clearance=1.e6;
    for(int i=0;i<int(Roads().size());i+=47)
    {
        if(Roads()[i].kind!=RoadKind::Pass || Roads()[i].tunnel()) continue;
        RoadSession s;
        Car driver;
        s.Begin(0,driver);
        s.bots={};
        Lane lane{i*2};
        lane.Place(driver,0.);
        driver.speed=30.;
        s.pursuit=true;
        const double dt=1./30.;
        bool diverted=false;
        const auto& flight=s.traps[5];
        for(int n=0;n<360;++n)
        {
            s.AdvanceEquipment(dt,driver,nullptr);
            s.Support(dt,driver,nullptr,0,7,true);
            assert(flight.remaining>0.);
            const auto height=Pavement::Height(flight.pos,flight.main)+16.+flight.lift;
            clearance=std::min(clearance,height-Ground(flight.pos));
            if(std::abs(flight.flightTurn)>.1) diverted=true;
        }
        ++flights;
        if(diverted) ++diversions;
        s.Support(dt,driver,nullptr,0,1,false);
        for(int frame=0;flight.remaining && frame<700;++frame)
        {
            s.AdvanceEquipment(dt,driver,nullptr);
            if(flight.remaining)
                clearance=std::min(clearance,Pavement::Height(flight.pos,flight.main)+16.+flight.lift-Ground(flight.pos));
        }
        assert(!flight.remaining);
    }
    std::printf("Air patrols: %d mountain flights, %d diversions, %.2f m min terrain clearance\n",flights,diversions,clearance);
    assert(flights>5 && diversions>0 && clearance>=9.99);
}

static void BlockDeparture()
{
    RoadSession s;
    Car driver;
    s.Begin(0,driver);
    s.bots={};
    const auto lane=Lane::From(Nearest(MapPosition(360,191)),0);
    lane.Place(driver,1.);
    driver.speed=32.;
    s.pursuit=true; s.heat=4;
    for(int step=0;step<450 && !s.traps[3].remaining;++step) s.Support(.1,driver,nullptr,0,4,true);
    const auto& parked=s.traps[3];
    const int slot=s.GuardSlot(parked);
    assert(slot>=0);
    const auto origin=parked.pos;
    const auto& patrol=s.bots[slot];
    const int model=patrol.model;
    lane.Ahead(210.).Place(driver,1.);
    for(int i=0;i<360;++i)
    {
        lane.Ahead(210.+i*.25).Place(driver,1.);
        driver.speed=15.;
        s.Tick(1./60.,driver);
        if(i==25) assert(s.Guarding(patrol));
    }
    const double distance=(patrol.Pos()-origin).length();
    std::printf("Block release: active %d, model %d, displacement %.2f m speed %.2f m/s\n",int(patrol.active),patrol.model,distance,patrol.body.speed);
    assert(patrol.active && !s.Guarding(patrol) && patrol.model==model && distance>5.);
}

int main()
{
    RidgeFlights();
    BlockDeparture();
    PursuitAudio();
    Equipment();
    Technology();
    Rewards();
    ConvoyStrip();
    Corners();
    ContactResponse();
    Escalation();
}
