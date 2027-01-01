#include "../Source/RivWay/DriverPrediction.h"
#include <cassert>
#include <cstdio>
#include <memory>

using namespace RivWay;

static void Invitations()
{
    Group::Invite offer;
    offer.event=1; offer.serial=5; offer.sender=1; offer.until=60.;
    Group::Message request;
    request.kind=Group::Kind::Accept; request.event=1; request.serial=5; request.room=101;
    assert(request.Valid(101) && !request.Valid(99));
    for(int id=2;id<=100;++id)
    {
        request.author=id;
        assert(offer.Respond(request,20.));
        assert(!offer.Respond(request,20.));
    }
    assert(offer.count==99);
    request.author=101;
    assert(!offer.Respond(request,20.));
    request.author=10; request.kind=Group::Kind::Decline;
    assert(offer.Respond(request,20.) && !offer.Has(10));
    request.kind=Group::Kind::Accept;
    assert(!offer.Respond(request,61.));
    request.serial=3;
    assert(!offer.Respond(request,20.));
    offer.Remove(1);
    assert(!offer.count && !offer.event);
    Group::Batch b;
    b.room=101; b.count=12;
    assert(b.Valid(101,b.Bytes()) && !b.Valid(101,b.Bytes()-1));
    for(int size=1;size<=12;++size)
    {
        b.count=uint8_t(size);
        assert(b.Bytes()!=sizeof(SharedFrame) && b.Bytes()!=sizeof(RoadObjects) &&
               b.Bytes()!=sizeof(DispatchFrame) && b.Bytes()!=sizeof(Group::Message));
    }
    b.count=13;
    assert(!b.Valid(101,b.Bytes()));
}

static void CheckGrid(int count)
{
    auto host=std::make_unique<RoadSession>();
    Car player;
    host->Begin(0,player);
    const auto lane=StartLine(1);
    lane.Place(player,1.);
    const auto start=player;
    assert(Group::CanEnter(*host,1,player));
    assert(host->StartEvent(1,player,count));
    assert(player.x==start.x && player.y==start.y && host->phase==Phase::Intro);
    assert(host->grid==std::max(0,6-count) && host->Entrants()==std::max(count,6));
    auto peer=std::make_unique<Convoy>(99,false);
    auto session=std::make_unique<RoadSession>();
    Car guest; lane.Place(guest,-2.);
    for(int i=1;i<count;++i)
    {
        auto connection=std::make_unique<Convoy>(99,true);
        connection->pair.other=guest;
        connection->first=false;
        connection->inGroup=true;
        assert(connection->ReadKeys(peer->SendKeys(*session,guest,{})));
        connection->HostStep(*host,player,.016,false);
        auto frame=connection->SendWorld(*host,player,false);
        frame.groupAhead=uint8_t(i);
        assert(frame.Valid());
        auto client=std::make_unique<Convoy>(99,false);
        assert(client->ReadWorld(frame));
        client->GuestStep(*session,guest,{},.016);
        assert(session->phase==Phase::Intro && session->countdown==frame.countdown &&
            session->Entrants()==host->Entrants() && session->groupAhead==i);
    }
    while(host->phase==Phase::Intro) host->Tick(.1,player);
    assert(host->phase==Phase::Running);
    host->Cruise(player);
    assert(!host->groupSize && !host->groupAhead);
}

static void Hover()
{
    RoadSession run;
    Car target;
    run.Begin(0,target); run.bots={};
    const auto line=Lane::From(Nearest(MapPosition(360,191)),0);
    line.Place(target,0.);
    auto& air=run.traps[5];
    for(int i=0;i<1200;++i)
    {
        target.speed=(i/15)%2 ? -3. : 3.;
        target.heading=std::remainder(i*.1,2.*Pi);
        target.x=line.Centre().x+2.*std::sin(i*.04);
        const auto yaw=air.yaw;
        run.Support(1./60.,target,nullptr,0,7,true);
        assert(air.remaining>0.);
        if(i>0) assert(std::abs(std::remainder(air.yaw-yaw,2.*Pi))<=1.61/60.);
    }
    assert((air.pos-line.Centre()).length()<7.);
    assert(air.airSpeed.length()<1.);
}

static void Tiers()
{
    Tuning t;
    double prevTop=t.top,prevPower=t.acceleration,previous=0;
    for(int tier=1;tier<=3;++tier)
    {
        RoadSession s;
        Car car;
        s.Begin(0,car); s.bots={};
        const auto lane=Lane::From(Nearest(MapPosition(360,191)),0);
        lane.Place(car,1.);
        car.speed=40;
        s.traps[0]={lane.Centre(),29.,tier,car.mainRoad,true};
        s.CrossTraps(.08,car,s);
        assert(car.flatLevel==tier && car.flatTime==10.);
        const auto actual=car.TyreTune(t);
        assert(actual.top<prevTop && actual.acceleration<prevPower);
        prevTop=actual.top; prevPower=actual.acceleration;
        const auto before=s.health;
        s.Pressure({car.x,car.y},tier,CivilCount,&car,car.mainRoad);
        assert(before-s.health>previous);
        previous=before-s.health;
    }
}

static void PursueAcrossVerge()
{
    // Choose an actual wide dirt shoulder with an unobstructed approach.
    int trials=0, caught=0;
    for(int i=0;i<int(Roads().size()) && trials<6;++i)
    {
        const auto& road=Roads()[i];
        if(EdgeOf(road,1).Run(.5)<10.) continue;
        const Lane lane{2*i,.5*road.length};
        auto start=lane.Ahead(-30.);
        Car player;
        RoadSession run;
        run.Begin(0,player);
        for(auto& b:run.bots) { b.active=false; b.retired=120; }
        const auto width=road.startWidth;
        lane.Place(player,width+6.);
        auto& unit=run.bots[CivilCount+RivalCount];
        unit.lane=start;
        start.Place(unit.body,2.5);
        const auto offset=Point{player.x,player.y}-unit.Pos();
        if(RoadsideContact::Find(unit.Pos(),{player.x,player.y},offset*(1./offset.length()),
            {unit.model,true},unit.body.mainRoad)) continue;
        ++trials;
        unit.active=unit.chasing=run.pursuit=true;
        run.grace=0.; run.heat=1;
        unit.decision=0.; unit.body.speed=9.;
        bool direct=false;
        for(int frame=0;frame<300 && unit.active;++frame)
        {
            run.Tick(1./60.,player);
            direct|=unit.freePursuit;
            const auto gap=(unit.Pos()-Point{player.x,player.y}).length();
            if(direct && gap<6. && DrivingRoad(unit.Pos(),unit.body.mainRoad).distance>width)
            { ++caught; break; }
        }
        i+=8;
    }
    std::printf("Off-road intercepts: %d/%d\n",caught,trials);
    std::fflush(stdout);
    assert(trials>=3 && caught>=3);
}

static void Motion()
{
    auto owner=std::make_unique<Convoy>(77,true),peer=std::make_unique<Convoy>(77,false);
    auto sim=std::make_unique<RoadSession>();
    Car player;
    sim->Begin(0,player);
    sim->bots={};
    const auto line=Lane::From(Nearest(MapPosition(360,191)),0);
    line.Place(player,1.);
    Car guest;
    line.Ahead(-26.).Place(guest,-2.);
    owner->first=false; owner->pair.other=guest;
    assert(owner->ReadKeys(peer->SendKeys(*sim,guest,{})));
    owner->HostStep(*sim,player,.016,false);
    assert(peer->ReadWorld(owner->SendWorld(*sim,player,false)));
    auto mirror=std::make_unique<RoadSession>();
    peer->GuestStep(*mirror,guest,{},.016);
    Group::Prediction prediction;
    Input throttle;
    throttle.gas=1; throttle.pedal=1.;
    const double before=guest.speed;
    prediction.Predict(*mirror,*peer,guest,throttle,.016);
    assert(guest.speed>before);
    auto packet=prediction.PacketFor(*peer,*mirror,guest,throttle);
    Group::Audit audit;
    const auto test=[&](Group::Check mode){
        return audit.Plausible(packet,*owner,*sim,player,nullptr,mode,3.);
    };
    assert(test(Group::Check::Normal));
    const auto original=packet;
    packet.input.link.guest.x+=4;
    assert(test(Group::Check::Lenient) && !test(Group::Check::Normal) && !test(Group::Check::Strict));
    packet.input.link.guest.x+=100;
    assert(!test(Group::Check::Normal) && test(Group::Check::Off));
    packet=original; packet.seen=0;
    assert(!test(Group::Check::Normal));
    packet=original;
    packet.impact=120; packet.body=-1;
    assert(!test(Group::Check::Strict));
    packet.impact=std::numeric_limits<float>::infinity();
    assert(!test(Group::Check::Off));
    packet=original; packet.input.link.guest.speed=125;
    assert(!test(Group::Check::Normal));
    assert(owner->pair.other.speed<1.);

    Group::Audit steady;
    unsigned sent=0, lost=0;
    for(int frame=1;frame<=160;++frame)
    {
        const double dt=1./120.;
        const double now=frame*dt;
        peer->GuestStep(*mirror,guest,{},dt);
        prediction.Predict(*mirror,*peer,guest,throttle,dt);
        owner->HostStep(*sim,player,dt,false);
        if(frame%4) continue;
        auto report=prediction.PacketFor(*peer,*mirror,guest,throttle);
        assert(steady.Plausible(report,*owner,*sim,player,nullptr,Group::Check::Strict,now));
        assert(owner->ReadKeys(report.input));
        auto ack=owner->SendWorld(*sim,player,false);
        ++sent;
        if(sent%5==0) { ++lost; continue; }
        assert(peer->ReadWorld(ack));
    }
    assert(lost==8 && steady.corrections==0 && guest.speed>5.);
    prediction.predicted.x+=6.;
    auto ack=owner->SendWorld(*sim,player,false);
    ack.correction=1;
    assert(peer->ReadWorld(ack));
    peer->GuestStep(*mirror,guest,{},.005);
    prediction.Predict(*mirror,*peer,guest,{},.005);
    assert(std::hypot(guest.x-owner->pair.other.x,guest.y-owner->pair.other.y)<.5);
    // A locally predicted hit must not mutate the remote or authoritative cars.
    const auto pad=MapPosition(421,191);
    Car obstacle{pad.x+4.,pad.y,0.,18.};
    prediction.predicted={pad.x,pad.y,0.,31.};
    prediction.ContactWith(obstacle,0,0,.005,-4,99,false,false);
    assert(prediction.report.body==-4 && prediction.report.neighbour==99 && prediction.report.impact>1.);
    assert(obstacle.speed==18.);
    Car initial{pad.x,pad.y,0.,31.};
    RoadSession second;
    second.health=second.profile.Specs().armour;
    const double hp=second.health;
    Convoy::ResolveDrivers(owner->support,initial,second,obstacle,.005);
    assert(second.health<hp && obstacle.speed!=18.);
    std::printf("Prediction PASS: %u snapshots, %u lost, correction, predicted and host contacts\n",sent,lost);
}

// Simulate concurrent command streams and the return trip of their
// individual world snapshots. Network transport itself is not involved.
static void Streams(int count)
{
    struct Client
    {
        Convoy owner{321,true},peer{321,false};
        RoadSession mirror;
        Group::Audit audit;
        Group::Prediction prediction;
        Car car;
    };
    RoadSession sim;
    Car driver;
    sim.Begin(0,driver);
    sim.bots={};
    const auto lane=StartLine(1);
    lane.Place(driver,1.);
    auto clients=std::make_unique<Client[]>(count-1);
    const int stride=count>32 ? 4 : 2;
    for(int i=0;i<count-1;++i)
    {
        auto& c=clients[i];
        lane.Ahead(-12.*(i+1)).Place(c.car,1.);
        c.owner.first=false;
        c.owner.pair.other=c.car;
        assert(c.owner.ReadKeys(c.peer.SendKeys(c.mirror,c.car,{})));
    }
    double dt=1./60.;
    int reports=0;
    for(int step=0;step<60;++step)
    {
        for(int index=0;index<count-1;++index)
        {
            auto& c=clients[index];
            c.owner.HostStep(sim,driver,dt,false);
            if(step%stride==0)
            {
                assert(c.peer.ReadWorld(c.owner.SendWorld(sim,driver,false)));
                assert(c.peer.ReadObjects(c.owner.SendObjects(sim,driver)));
                assert(c.peer.ReadEquipment(c.owner.SendEquipment(sim,driver)));
            }
            Input keys;
            keys.gas=1;
            keys.pedal=.55+.4*(index%5)/4.;
            c.peer.GuestStep(c.mirror,c.car,keys,dt);
            c.prediction.Predict(c.mirror,c.peer,c.car,keys,dt);
            if(step%stride==0)
            {
                const auto msg=c.prediction.PacketFor(c.peer,c.mirror,c.car,keys);
                assert(c.audit.Plausible(msg,c.owner,sim,driver,nullptr,Group::Check::Normal,dt*step));
                assert(c.owner.ReadKeys(msg.input));
                assert(!c.owner.ReadKeys(msg.input));
                ++reports;
            }
        }
    }
    for(int i=0;i<count-1;++i)
    {
        auto& c=clients[i];
        assert(c.owner.pair.other.speed>0 && c.car.speed>0);
        assert(std::abs(c.owner.pair.other.speed-c.car.speed)<2.);
    }
    std::printf("Host PASS: %d seats, %d commands with snapshots and duplicate rejection\n",count,reports);
}

int main()
{
    Motion(); Invitations(); Streams(10); Streams(100);
    for(int n:{1,2,4,6,10,100}) CheckGrid(n);
    Hover(); Tiers(); PursueAcrossVerge();
    std::puts("Group PASS: roster limits, invitations, 1/2/4/6/10/100 entrants, cameras, hover and technology");
}
