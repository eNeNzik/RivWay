#include "../Source/RivWay/SharedRoad.h"
#include "../Source/RivWay/IslandGuide.h"
#include <cassert>
#include <cstdio>
#include <limits>

using namespace RivWay;

namespace
{
struct Session
{
    RoadSession s,t;
    Convoy server{927,true},client{927,false};
    Car a,b;
    Lane start=StartLine(1);
    Session()
    {
        s.Begin(0,a);
        for(auto& driver:s.bots) { driver={}; driver.retired=999; }
        start.Place(a,2.);
        a.speed=20.;
        Keys();
        server.HostStep(s,a,0.,false);
        start.Ahead(12.).Place(server.pair.other,-2.);
        server.pair.other.speed=20.;
        Send();
    }
    void Keys()
    {
        const auto p=client.SendKeys(t,b,{});
        assert(server.ReadKeys(p));
        assert(!server.ReadKeys(p));
    }
    void Send()
    {
        const auto wire=server.SendWorld(s,a,false);
        const auto objects=server.SendObjects(s,a);
        assert(client.ReadObjects(objects));
        assert(client.ReadWorld(wire));
        assert(!client.ReadWorld(wire) && !client.ReadObjects(objects));
        client.GuestStep(t,b,{},.016);
    }
    void Start(bool owner)
    {
        if(owner)
        {
            assert(server.Challenge(s,a));
            assert(!server.Challenge(s,a));
            Send();
            assert(!client.Sent() && client.remaining>0);
            assert(client.Challenge(t,b));
            client.SendKeys(t,b,{}); // first acceptance packet dropped
            Keys();
        }
        else
        {
            assert(client.Challenge(t,b));
            Keys();
            server.HostStep(s,a,.01,false);
            assert(!server.Sent() && server.remaining>0 && !s.duel.Active());
            assert(server.Challenge(s,a));
        }
        server.HostStep(s,a,.01,false);
        Send();
        assert(s.duel.Human() && t.duel.Human() && s.phase==Phase::Running && t.phase==s.phase);
        assert(!s.countdown && !t.countdown && s.route.gates==1 && t.route.gates==1);
        assert(t.route.length==s.route.length && s.Entrants()==2 && t.Entrants()==2);
        assert(s.Position()==2 && t.Position()==1 && t.Position(RoadSession::Friend)==2);
        const auto line=t.route.At(t.route.length);
        assert((s.route.At(s.route.length).Centre()-line.Centre()).length()<.003);
        Guidance first,second;
        assert(first.ToFinish(Lane::Under(a),s.route.At(s.route.length)));
        assert(second.ToFinish(Lane::Under(b),line));
        assert((first.path.back()-second.path.back()).length()<.003);
    }
};
void FinishBoth()
{
    for(bool owner:{false,true})
    {
        Session scene;
        scene.Start(owner);
        auto& s=scene.s;
        auto& c=scene.server;
        const auto finish=s.route.At(s.route.length);
        auto& a=scene.a;
        auto& b=c.pair.other;
        finish.Ahead(owner ? -.10 : -.28).Place(a,2.);
        finish.Ahead(owner ? -.28 : -.10).Place(b,-2.);
        a.speed=b.speed=29.;
        c.HostStep(s,a,0.,false); // record the approach on both sides
        assert(s.phase==Phase::Running);
        s.Drive(a,.016,0,0,false,false,s.profile.Specs().tune,false,1.,&b,0);
        assert(s.phase==Phase::Running);
        c.HostStep(s,a,.016,false);
        assert(s.phase==Phase::Results && s.result.place==(owner ? 1 : 2));
        s.Cruise(a); // no Results frame was received by the other player
        scene.Send();
        Reward reward;
        assert(scene.client.TakeResult(reward) && reward.place==(owner ? 2 : 1));
        assert(reward.medal==(owner ? 0 : 3) && !reward.payout);
        scene.Keys();
        c.HostStep(s,a,.016,false);
        scene.Send();
        assert(!scene.client.TakeResult(reward) && !scene.t.duel.Active() && !c.inviting);
    }
}
void Isolation()
{
    Session scene;
    auto& s=scene.s;
    auto& host=scene.server;
    assert(host.Challenge(s,scene.a));
    scene.Send();
    assert(scene.client.Challenge(scene.t,scene.b));
    for(int i=0;i<82;++i)
    {
        auto idle=scene.client.SendKeys(scene.t,scene.b,{});
        idle.request={};
        assert(host.ReadKeys(idle));
        host.HostStep(s,scene.a,.1,false);
    }
    assert(!host.inviting);
    scene.Keys();
    host.HostStep(s,scene.a,.01,false);
    assert(!s.duel.Active() && !host.inviting);
    auto bad=scene.client.SendKeys(scene.t,scene.b,{});
    bad.request.target=10;
    assert(!host.ReadKeys(bad));
    bad.request.target=DuelState::Peer;
    bad.request.accept=2;
    assert(!host.ReadKeys(bad));
    Session run;
    run.Start(false);
    auto invalid=run.server.SendWorld(run.s,run.a,false);
    invalid.match.distance=std::numeric_limits<float>::quiet_NaN();
    assert(!run.client.ReadWorld(invalid));
    invalid.match.distance=16001.f;
    assert(!run.client.ReadWorld(invalid));
    run.s.Tick(.01,run.a);
    assert(!run.s.duel.Active() && run.s.phase==Phase::Drive);
}
void Objects()
{
    Session scene;
    auto& s=scene.s;
    auto& host=scene.server;
    auto& client=scene.client;
    scene.a.dents=0x301;
    assert(host.SceneTime(738.625)==738.625);
    host.objects.wind.flock[2]={19,68,111,1.7f,4.f,1.1f,3.f,10.f,0.f,2};
    host.objects.wind.scale=1.21f;
    host.objects.wind.x=93.f;
    host.objects.wind.sample=738.62;
    host.pair.other.dents=0x077;
    s.crash.remaining=1.;
    s.crash.pitch=.53; s.crash.roll=1.73; s.crash.lift=6.;
    host.lights=true; host.support.crash.remaining=1.; host.support.crash.pitch=-.32;
    auto& police=s.bots.back();
    police.role=Role::Patrol;
    police.active=true; police.body.dents=0x002; police.body.steer=.33;
    police.body.slip=.43; police.body.wheelAngle=-1.7; police.body.driftSide=.7;
    police.quarry=CivilCount+2; police.nitro=1.;
    s.traps[5]={{-52,76},17.2,2,true,true};
    const auto dropped=host.SendWorld(s,scene.a,false);
    const auto stale=host.SendObjects(s,scene.a);
    scene.Send();
    assert(!client.ReadWorld(dropped) && !client.ReadObjects(stale));
    const auto& mirror=scene.t.bots.back();
    assert(mirror.body.dents==2 && mirror.quarry==police.quarry && mirror.nitro==1.);
    assert(std::abs(mirror.body.steer-.33)<.005 && std::abs(mirror.body.wheelAngle+1.7)<.001);
    assert(mirror.body.Drifting()==police.body.Drifting());
    assert(scene.b.dents==0x077 && client.pair.other.dents==0x301 && client.peerLights);
    assert(std::abs(scene.t.crash.pitch+.32)<.001 && client.FriendBody().lift==6.);
    assert(scene.t.traps.back().pos.x==-52 && scene.t.traps.back().spikes);
    assert(std::abs(client.SceneTime(.04)-738.625)<.16);
    assert(client.objects.wind.flock[2].life==10 && client.objects.wind.x==93.f);
    auto corrupt=host.SendObjects(s,scene.a);
    corrupt.sequence+=1;
    corrupt.cars[0].dents=65535;
    assert(!client.ReadObjects(corrupt));
    corrupt.cars[0].dents=0;
    corrupt.traps[1].life=std::numeric_limits<float>::infinity();
    assert(!client.ReadObjects(corrupt));
    corrupt.traps[1].life=0;
    corrupt.wind.flock[2].species=4;
    assert(!client.ReadObjects(corrupt));
    s.traps={}; police.body.dents=0;
    const auto update=host.SendWorld(s,scene.a,false);
    assert(client.ReadWorld(update) && client.ReadObjects(host.SendObjects(s,scene.a)));
    client.GuestStep(scene.t,scene.b,{},.016);
    assert(!mirror.body.dents && !scene.t.traps.back().remaining);
}
void Garage()
{
    Session scene;
    scene.Start(false);
    auto& s=scene.s;
    auto& host=scene.server;
    scene.client.wantGarage=true;
    scene.Keys(); host.HostStep(s,scene.a,.01,false);
    assert(!host.parked && s.duel.Human());
    StartLine(10).Place(host.pair.other,2.);
    for(double sign:{1.,-1.})
    {
        host.pair.other.speed=sign*20.01/3.6;
        host.HostStep(s,scene.a,.016,false);
        assert(!host.parked && s.duel.Human());
    }
    host.pair.other.speed=20./3.6;
    host.HostStep(s,scene.a,.016,false);
    scene.Send();
    assert(!s.duel.Active() && s.phase==Phase::Drive && host.parked && scene.client.parked);
    assert(!host.Ready() && !s.partner.active);
    scene.client.wantGarage=false;
    scene.Keys();
    host.HostStep(s,scene.a,.016,false);
    scene.Send();
    assert(!host.parked && !scene.client.parked && NearbyGarage(scene.b)==10);
}
void SharedPanels()
{
    Session scene;
    auto& host=scene.server;
    auto& guest=host.pair.other;
    auto& traffic=scene.s.bots[0];
    traffic.active=true; traffic.model=CarCount; traffic.role=Role::Civilian;
    scene.start.Ahead(20.).Place(traffic.body,2.);
    auto hit=[](Car& car,double sign) {
        const auto normal=car.Direction().normal()*sign;
        for(int i=0;i<12;++i)
            car.Dent(normal,.23,Car::ContactPatch({-1.6+i*.29,.91*sign},.56,.4,-.45));
    };
    hit(scene.a,1.);
    hit(guest,-1.);
    hit(traffic.body,1.);
    for(int frame=0;frame<4;++frame)
    {
        host.time+=.033;
        scene.Send();
    }
    const auto check=[](const Car& src,const Car& dst) {
        assert(src.wearRevision==12 && src.wearRevision==dst.wearRevision && src.dents==dst.dents);
        for(int i=0;i<12;++i)
        {
            const auto& a=src.impressions[i];
            const auto& b=dst.impressions[i];
            assert(std::abs(a.x-b.x)<.016 && std::abs(a.y-b.y)<.008 && std::abs(a.depth-b.depth)<.022);
            assert(std::abs(a.angle-b.angle)<.013 && a.shape==b.shape);
        }
    };
    const auto& mirrored=scene.t.bots[0].body;
    check(scene.a,scene.client.pair.other);
    check(guest,scene.b);
    check(traffic.body,mirrored);
    auto packet=host.SendObjects(scene.s,scene.a);
    assert(packet.Valid());
    packet.visitor.loads[0].depth=255;
    assert(!packet.Valid());
    scene.a.Repair(); guest.Repair(); traffic.body.Repair();
    for(int i=0;i<6;++i){host.time+=.033; scene.Send();}
    assert(!mirrored.wearRevision && !scene.b.wearRevision && !scene.client.pair.other.wearRevision);
    assert(!mirrored.impressions[11].depth && !scene.b.impressions[1].depth);
}
void LateObjects()
{
    Session scene;
    auto& server=scene.server;
    auto& client=scene.client;
    auto& racer=scene.s.bots[CivilCount];
    racer.role=Role::Racer; racer.active=true; racer.model=2;
    scene.start.Ahead(25.).Place(racer.body,2.);
    racer.body.dents=0x73;
    server.time=1.;
    scene.Send();
    const auto& mirror=scene.t.bots[CivilCount];
    assert(mirror.body.dents==0x73);
    server.time+=.033;
    racer.body.dents=0x39f;
    assert(client.ReadWorld(server.SendWorld(scene.s,scene.a,false)));
    const auto delayed=server.SendObjects(scene.s,scene.a);
    // The slot is now a fresh instance of the very same car model.
    server.time+=.033;
    racer.body.dents=0;
    scene.start.Ahead(710.).Place(racer.body,-1.8);
    assert(client.ReadWorld(server.SendWorld(scene.s,scene.a,false)));
    assert(client.ReadObjects(delayed));
    client.GuestStep(scene.t,scene.b,{},.016);
    assert(!mirror.body.dents && (racer.Pos()-mirror.Pos()).length()<.01);
    // A matching packet still applies even if the next one was lost.
    racer.body.dents=0x22;
    const auto update=server.SendObjects(scene.s,scene.a);
    server.time+=.033;
    assert(client.ReadWorld(server.SendWorld(scene.s,scene.a,false)));
    assert(client.ReadObjects(update));
    client.GuestStep(scene.t,scene.b,{},.016);
    assert(mirror.body.dents==0x22);
}
void SeparateRoads()
{
    Session scene;
    auto& s=scene.s;
    auto& peer=scene.server.pair.other;
    const auto remote=StartLine(3);
    remote.Place(peer,2.);
    const Point first{scene.a.x,scene.a.y},second{peer.x,peer.y};
    assert((first-second).length()>2500.);
    for(auto& car:s.bots) car.retired=0.;
    // An existing wreck near the guest cannot expire just because the
    // lobby owner went to the other end of the island.
    auto& wreck=s.bots[0];
    wreck.role=Role::Civilian; wreck.health=0.; wreck.retired=.01; wreck.model=CarCount;
    wreck.lane=remote.Ahead(60.);
    wreck.lane.Place(wreck.body,-2.);
    s.Tick(.02,scene.a,&peer);
    scene.Send();
    assert(wreck.Wreck() && scene.t.bots[0].Wreck());
    {
        Motorist seized,copy;
        seized.role=Role::Racer;
        seized.arrested=true; seized.health=86.; seized.retired=1.;
        const auto pose=TrafficPose::Pack(seized);
        assert(pose.Valid(CivilCount) && pose.Valid(0) && !pose.Valid(CivilCount+RivalCount));
        Motorist entrant=seized;
        entrant.active=entrant.competitor=true;
        const auto racing=TrafficPose::Pack(entrant);
        assert(racing.Valid(CivilCount) && !racing.Valid(0));
        pose.Apply(copy,.016,true);
        assert(copy.Impounded() && !copy.Wreck() && !copy.FireLeft() && copy.health==86.);
        assert(!copy.boosting && !copy.active);
        seized.arrested=false; seized.health=0.; seized.retired=1.+Motorist::FireSeconds;
        const auto burnt=TrafficPose::Pack(seized);
        burnt.Apply(copy,.016,true);
        assert(copy.Wreck() && copy.FireLeft()==Motorist::FireSeconds);
        burnt.Apply(copy,.5,true);
        assert(copy.FireLeft()==Motorist::FireSeconds-.5);
        WheelPose::Pack(seized).Apply(copy);
        assert(copy.FireLeft()==Motorist::FireSeconds-.5); // a late packet cannot rewind the fire
        seized.retired=1.;
        WheelPose::Pack(seized).Apply(copy);
        burnt.Apply(copy,.1,true);
        assert(copy.Wreck() && !copy.FireLeft());
    }
    int local=0,away=0,racers=0;
    for(int i=1;i<BotCount;++i)
    {
        const auto& b=s.bots[i];
        if(!b.active) continue;
        const auto& copy=scene.t.bots[i];
        assert(copy.active && copy.model==b.model && (copy.Pos()-b.Pos()).length()<.01);
        const double a=(b.Pos()-first).length(),d=(b.Pos()-second).length();
        assert(a>300. && d>300.);
        if(i<CivilCount) { local+=a<1000.; away+=d<1000.; }
        else if(!b.Cop() && d<1000.) ++racers;
    }
    assert(local>=4 && away>=4 && racers>0);
    auto& car=s.bots[1];
    car.active=true;
    car.lane=remote.Ahead(105.);
    car.lane.Place(car.body,2.);
    const auto start=car.Pos();
    for(int n=0;n<42;++n) s.Tick(1./60,scene.a,&peer);
    assert(car.active && (car.Pos()-start).length()<22. && wreck.Wreck());
}
void GuestChallenge()
{
    Session scene;
    auto& s=scene.s;
    auto& c=scene.server;
    Lane start=StartLine(82);
    start.Reverse();
    start.Ahead(-370.).Place(scene.a,2.);
    auto& visitor=c.pair.other;
    start.Place(visitor,-1.7);
    visitor.speed=20.;
    auto& rival=s.bots[CivilCount];
    rival.role=Role::Racer; rival.active=true; rival.model=2;
    rival.lane=start.Ahead(13.);
    rival.lateral=rival.preferred=rival.goal=2.;
    rival.lane.Place(rival.body,2.);
    rival.health=118.; rival.body.speed=22.;
    scene.Send();
    assert(scene.client.Challenge(scene.t,scene.b));
    assert(scene.client.key.target==CivilCount);
    scene.Keys();
    c.HostStep(s,scene.a,.01,false);
    scene.Send();
    assert(s.duel.guestDriver && scene.t.duel.guestDriver && s.duel.rival==CivilCount);
    assert(s.duel.Spectating(false) && !scene.t.duel.Spectating(true));
    const auto finish=s.route.At(s.route.length);
    assert((scene.t.route.At(scene.t.route.length).Centre()-finish.Centre()).length()<.001);
    Guidance guide;
    assert(guide.ToFinish(Lane::Aligned(scene.b),finish));
    assert(std::abs(guide.length-s.route.length)<1.1);
    const int points=s.unbanked;
    finish.Ahead(-.15).Place(visitor,2.);
    c.HostStep(s,scene.a,0.,false);
    c.HostStep(s,scene.a,.02,false);
    scene.Send();
    Reward result;
    assert(scene.client.TakeResult(result) && result.place==1 && result.medal==3 && s.unbanked==points);
}
void SharedShortcut()
{
    Session scene;
    auto& s=scene.s;
    auto& c=scene.server;
    Lane start=StartLine(82);
    start.Reverse();
    start.Place(scene.a,-1.7);
    start.Ahead(13.).Place(c.pair.other,2.);
    for(unsigned seed=1;seed<=160 && !s.duel.survey;++seed)
    {
        if(s.duel.Active()) s.Cruise(scene.a);
        s.SetSeed(seed);
        assert(s.StartDuel(scene.a,DuelState::Peer,&c.pair.other));
    }
    assert(s.duel.survey>s.route.length);
    auto bad=c.SendWorld(s,scene.a,false);
    bad.match.survey+=30.;
    assert(!scene.client.ReadWorld(bad));
    scene.Send();
    const auto& mirror=scene.t.route;
    assert(mirror.length==s.route.length && mirror.spans.size()==s.route.spans.size());
    for(size_t j=0;j<mirror.spans.size();++j) assert(mirror.spans[j].lane.edge==s.route.spans[j].lane.edge);
    scene.Send();
    assert(mirror.length==s.route.length);
}
void SharedArrival()
{
    // The normal join offset on a crossroads used to face the wrong way.
    // Cover a visit there, a patrol braking behind two cars, and a racer
    // whose passing lane is blocked before the start.
    struct Case { int id; double behind; };
    for(auto test:{Case{4,0.},Case{32,0.},Case{1,24.},Case{56,69.},Case{56,90.}})
    {
        const int id=test.id;
        RoadSession run,mirror;
        const bool police=Events[id].Police();
        run.profile.ChangeCareer(police);
        mirror.profile.ChangeCareer(police);
        Convoy owner{471,true},client{471,false};
        Car leader,guest;
        run.SetSeed(34791+id*93);
        run.Begin(id,leader);
        assert(owner.ReadKeys(client.SendKeys(mirror,guest,{})));
        owner.HostStep(run,leader,0.,false);
        const auto start=StartLine(id);
        auto& other=owner.pair.other;
        assert(other.Direction().dot(leader.Direction())>.8);
        if(id==1) start.Ahead(-test.behind).Place(other,-5.);
        if(id==56)
        {
            start.Ahead(-test.behind).Place(other,0.);
            other.speed=7.;
        }
        const double first=run.health,second=owner.support.health;
        bool detour=false;
        for(int n=0;n<480 && run.phase==Phase::Intro;++n)
        {
            const auto before=run.bots;
            const double dt=1./60;
            if(n%2==0) assert(owner.ReadKeys(client.SendKeys(mirror,guest,{})));
            run.Drive(leader,dt,0,0,false,false,run.profile.Specs().tune,false,1.,&other,owner.friendStyle.model);
            owner.HostStep(run,leader,dt,false);
            if(n%2==0)
            {
                assert(client.ReadWorld(owner.SendWorld(run,leader,false)));
                assert(client.ReadObjects(owner.SendObjects(run,leader)));
                client.GuestStep(mirror,guest,{},2*dt);
                assert(mirror.phase==run.phase);
            }
            for(int i=CivilCount;i<BotCount;++i)
            {
                const auto& b=run.bots[i];
                if(!before[i].active || !b.active) continue;
                assert((b.Pos()-before[i].Pos()).length()<1.15);
                detour|=b.competitor && b.intervening;
            }
        }
        assert(run.phase==Phase::Running && !run.countdown && !run.elapsed);
        assert(run.health==first && owner.support.health==second);
        if(id==1) assert(detour);
        if(run.grid)
        {
            bool close=false;
            for(const auto& b:run.bots)
                if(b.competitor && b.body.speed>25. && (b.Pos()-Point{leader.x,leader.y}).length()<12.) close=true;
            assert(close);
        }
    }
}
void GuestRacer()
{
    Session scene;
    auto& s=scene.s;
    auto& c=scene.server;
    s.Begin(1,scene.a,true);
    auto& other=c.pair.other;
    s.route.At(46.).Place(other,-2.);
    other.speed=22.;
    s.Tick(.01,scene.a,&other);
    scene.Send();
    assert(s.partner.active && scene.t.partner.active && scene.t.Entrants()==s.grid+2);
    assert(scene.t.Position()==s.Position(RoadSession::Friend));
    assert(scene.t.Position(RoadSession::Friend)==s.Position());
    s.partner.cleared=s.route.gates-1;
    const auto goal=s.route.At(s.route.length);
    goal.Ahead(-1.).Place(other,-2.);
    s.partner.previous={other.x,other.y};
    goal.Ahead(1.).Place(other,-2.);
    s.Tick(.01,scene.a,&other);
    c.HostStep(s,scene.a,.01,false);
    scene.Send();
    assert(s.partner.finished && scene.t.cleared==s.route.gates && s.phase==Phase::Running);
    Reward r;
    assert(scene.client.TakeResult(r) && r.place==1 && r.medal==3);
    auto& later=s.bots[CivilCount];
    later.progress=s.FinishProgress();
    later.finished=true;
    scene.Send();
    assert(s.Position(RoadSession::Friend)==1 && s.Position(CivilCount)==2);
    assert(scene.t.Position()==1 && scene.t.Position(CivilCount)==2);
}
}
int main()
{
    FinishBoth();
    Isolation();
    Objects();
    Garage();
    LateObjects();
    SharedPanels();
    SeparateRoads();
    GuestChallenge();
    SharedShortcut();
    GuestRacer();
    SharedArrival();
    std::printf("Shared races PASS: two-way invites, same-tick finishes, GPS, dropped packets, repairs, traps and garage (%zu + %zu bytes)\n",
        sizeof(SharedFrame),sizeof(RoadObjects));
}
