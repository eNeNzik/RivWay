#include "../Source/RivWay/SharedRoad.h"
#include "../Source/RivWay/SaveBlob.h"
#include "../Source/RivWay/ScenarioBot.h"
#include <cstdio>
#include <cassert>
#include <limits>

using namespace RivWay;
static Archive::Bytes Snapshot(const ScenarioBot& ai)
{
    SaveBlob value;
    value.run=ai.game; value.car=ai.player;
    value.driving=true; value.number=1; value.token=42;
    return value.Encode();
}
static void Stream(int n)
{
    ScenarioBot host(n);
    auto& s=host.game;
    for(int i=0;i<host.frequency*7 && !host.done;++i) host.Drive();
    const auto before=Snapshot(host);
    Convoy owner(750,true),peer(750,false);
    RoadSession mirror;
    Car car;
    mirror.profile.ChangeCareer(s.profile.police);
    mirror.profile.selected=FirstCar(s.profile.police)+(n+3)%ModelsPerCareer;
    mirror.profile.Current().owned=true;
    auto& setup=mirror.profile.Current();
    setup.levels[2]=4; setup.rims=3; setup.paint=6;
    const auto packet=peer.SendKeys(mirror,car,{});
    assert(owner.ReadKeys(packet) && !owner.ReadKeys(packet));
    owner.HostStep(s,host.player,.016,true);
    assert(Snapshot(host)==before);
    assert(owner.friendStyle.model==mirror.profile.selected && owner.friendStyle.Look().levels[2]==4);
    assert(owner.friendStyle.Look().rims==3 && owner.friendStyle.paint==6);
    const auto initial=owner.SendWorld(s,host.player,true);
    if(!initial.Valid() || !initial.driver.link.host.Valid() || !initial.driver.link.guest.Valid())
    {
        std::fprintf(stderr,"Invalid initial packet %d\n",n);
        assert(false);
    }
    assert(peer.ReadWorld(initial) && peer.waiting && !peer.ReadWorld(initial));
    peer.GuestStep(mirror,car,{},.016);
    assert(mirror.event==s.event && mirror.phase==s.phase && mirror.cleared==s.cleared);
    for(int i=0;i<BotCount;++i) assert(mirror.bots[i].upgradeFloor==s.bots[i].upgradeFloor);
    assert(std::hypot(car.x-host.player.x,car.y-host.player.y)>5);
    assert(std::hypot(car.x-host.player.x,car.y-host.player.y)<60);
    assert(mirror.route.spans.size()==s.route.spans.size());
    assert(Snapshot(host)==before);
    auto bad=owner.SendWorld(s,host.player,false);
    bad.upgrades[CivilCount]=MaxLevel+1;
    assert(!peer.ReadWorld(bad));
    bad=owner.SendWorld(s,host.player,false);
    bad.traffic[1].x=std::numeric_limits<float>::quiet_NaN();
    assert(!peer.ReadWorld(bad));
    bad=owner.SendWorld(s,host.player,false);
    bad.event=EventCount; assert(!peer.ReadWorld(bad));
    auto invalid=peer.SendKeys(mirror,car,{});
    invalid.style.model=CarCount; assert(!owner.ReadKeys(invalid));
    invalid=peer.SendKeys(mirror,car,{});
    invalid.link.lobby=751; assert(!owner.ReadKeys(invalid));
    const double dt=1./host.frequency;
    for(int i=0;i<host.frequency*14 && !host.done;++i)
    {
        host.Drive();
        Input keys{1,(i/75)%3-1,false,i==100};
        keys.nitro=i<80; keys.second=i==51;
        peer.GuestStep(mirror,car,keys,dt);
        // Lose one input packet and every 11th pose.
        auto command=peer.SendKeys(mirror,car,keys);
        if(i!=51 && i%9!=6) assert(owner.ReadKeys(command));
        const auto pose=Pose::Pack(host.player);
        owner.HostStep(s,host.player,dt,false);
        // Only physical contact with the visitor may move the host here.
        if(std::hypot(pose.x-owner.pair.other.x,pose.y-owner.pair.other.y)>12)
            assert(pose.x==float(host.player.x) && pose.y==float(host.player.y) && pose.speed==float(host.player.speed));
        if(i%11==2) continue;
        const auto update=owner.SendWorld(s,host.player,false);
        if(!peer.ReadWorld(update))
        {
            std::fprintf(stderr,"Invalid pose: %d, frame %d, AI %d host %d guest %d\n",n,i,
                int(update.Valid()),int(update.driver.link.host.Valid()),int(update.driver.link.guest.Valid()));
            std::fprintf(stderr,"lift %.2f roll %.2f time %.3f\n",update.lift,update.roll,update.crashTime);
            for(int j=0;j<BotCount;++j) if(!update.traffic[j].Valid(j))
                std::fprintf(stderr,"Invalid traffic %d: speed %.2f progress %.2f hp %.1f\n",
                    j,update.traffic[j].speed,update.traffic[j].progress,update.traffic[j].hp);
            assert(false);
        }
        peer.GuestStep(mirror,car,{},0);
        assert(mirror.elapsed==float(s.elapsed) && mirror.cleared==s.cleared && mirror.phase==s.phase);
        assert(mirror.grid==s.grid && mirror.ActivePolice()==s.ActivePolice());
        for(int j=0;j<BotCount;++j)
            assert(mirror.bots[j].active==s.bots[j].active && mirror.bots[j].model==s.bots[j].model);
        if(i==56) assert(!mirror.turbo);
    }
    assert(!host.error);
}
static void Interpolation()
{
    MotionBuffer buffer;
    SharedFrame packet;
    RoadSession scene;
    Car a,b;
    double prev=0,peak=0;
    // 120 Hz rendering, 30 Hz host, alternating 0–16 ms network jitter.
    for(int i=0;i<1200;++i)
    {
        if(i%4==(i/4)%3)
        {
            packet.time=(i/4)/30.;
            packet.driver.link.host.x=float(packet.time*60);
            packet.driver.link.host.heading=(i/4)%2 ? -3.12f : 3.12f;
            packet.driver.link.guest.x=packet.driver.link.host.x-10;
            packet.traffic[0].x=packet.driver.link.host.x+20;
            packet.traffic[0].flags=1;
            buffer.Push(packet);
        }
        buffer.Sample(1./120,a,b,scene);
        if(i>40)
        {
            assert(a.x>=prev && std::abs(a.heading)>3 && std::abs((a.x-b.x)-10)<.001);
            assert(std::abs(scene.bots[0].body.x-a.x-20)<.001);
            assert(i/120.*60-a.x<5);
            peak=std::max(peak,a.x-prev);
        }
        prev=a.x;
    }
    assert(peak<.57);
    std::printf("Interpolation PASS: max move %.3f m/frame at 216 km/h, 120 fps\n",peak);
}
static void PeerCollision()
{
    // A mild tap, a ram hard enough to spin the guest and a head-on
    // crash. Only the target of the ram should lose armour or control.
    for(int scenario:{0,1,2,3})
    {
        // At 70% ram damage a 21 m/s rear closing speed falls below
        // the 20% armour threshold. A 26 m/s ram still triggers it.
        const bool heavy=scenario==2,guestCrash=scenario==1 || heavy;
        RoadSession s,t;
        Car a,b;
        s.Begin(0,a);
        for(auto& bot:s.bots) bot.active=false;
        const Point pad=MapPosition(421,191);
        a={pad.x,pad.y,0,heavy ? 72. : guestCrash ? 44. : scenario==3 ? 39. : 31.};
        b={pad.x+4.,pad.y,heavy ? Pi : 0.,18.};
        Convoy owner(55,true),peer(55,false);
        assert(owner.ReadKeys(peer.SendKeys(t,b,{})));
        owner.HostStep(s,a,0,true);
        owner.pair.other=b;
        const double hp=s.health,hp2=owner.support.health;
        owner.HostStep(s,a,.005,false);
        assert((s.health<hp)==heavy && owner.support.health<hp2 && !s.unbanked);
        assert(s.crash.Active()==heavy && owner.support.crash.Active()==guestCrash);
        auto packet=owner.SendWorld(s,a,false);
        assert(peer.ReadWorld(packet));
        peer.GuestStep(t,b,{},.005);
        assert(t.crash.Active()==guestCrash && t.health<hp2);
        assert(!Contact::Sweep(ContactBody(a,0),ContactBody(owner.pair.other,0),0));
        if(!guestCrash)
        {
            t.Offscreen(b);
            const auto time=t.clock;
            peer.GuestStep(t,b,{},.1);
            assert(t.crash.tracking && t.crash.Active() && t.crash.remaining<CrashShot::Duration && t.clock>time);
            peer.GuestStep(t,b,{},3.);
            assert(!t.crash.Active() && t.crash.immunity>0);
        }
    }
    std::puts("Peer contact PASS: health, crash camera state and no friendly SP");
}
static void GuestWreck()
{
    RoadSession host,local;
    Car a,b;
    host.Begin(0,a);
    host.unbanked=4321;
    Convoy owner(75,true),peer(75,false);
    assert(owner.ReadKeys(peer.SendKeys(local,b,{})));
    owner.HostStep(host,a,0,true);
    owner.support.health=0;
    owner.support.crash.remaining=2;
    owner.pair.other.speed=0;
    const auto wreck=owner.pair.other;
    auto step=[&](bool reset)
    {
        Input keys;
        keys.gas=1; keys.pedal=1; keys.first=true; keys.reset=reset;
        peer.GuestStep(local,b,keys,1./60);
        assert(owner.ReadKeys(peer.SendKeys(local,b,keys)));
        owner.HostStep(host,a,1./60,false);
        assert(peer.ReadWorld(owner.SendWorld(host,a,false)));
    };
    step(true);
    assert(!owner.support.crash.Active() && !owner.support.health);
    for(int n=0;n<200;++n) step(false);
    assert(!local.crash.Active() && local.health==0 && owner.support.health==0);
    assert(owner.pair.other.x==wreck.x && owner.pair.other.y==wreck.y && !owner.pair.other.speed);
    assert(host.unbanked==4321 && host.phase==Phase::Drive);
    step(true);
    step(false);
    assert(local.health==0 && owner.support.health==0 && host.unbanked==4321);

    // The guest sees the wheels turn through a heading wrap, without
    // interpreting the wrap as a 360-degree steering input.
    Motorist bot;
    bot.active=true; bot.model=1; bot.role=Role::Racer; bot.boosting=true;
    bot.body.heading=Pi-.003;
    TrafficPose frame=TrafficPose::Pack(bot);
    bot.boosting=false;
    assert(frame.Valid(CivilCount));
    frame.speed=14;
    frame.heading=float(-Pi+.003);
    frame.Apply(bot,.02,true);
    assert(bot.boosting && bot.body.steer>0 && bot.body.steer<.05);
    frame.x=600;
    frame.Apply(bot,.02,true);
    assert(bot.body.steer==0);
    frame.speed=-2;
    frame.heading+=.002f;
    assert(frame.Valid(CivilCount));
    frame.Apply(bot,.02,true);
    assert(bot.body.steer<0 && bot.body.speed==-2);
    frame.speed=-3;
    assert(!frame.Valid(CivilCount));
    bot.active=false; bot.health=0.; bot.retired=10.;
    bot.body.speed=-5.;
    frame=TrafficPose::Pack(bot);
    assert(frame.Valid(CivilCount));
    for(float sign:{-1.f,1.f})
    {
        frame.speed=sign*float(Motorist::WreckSpeed);
        assert(frame.Valid(CivilCount));
        const auto lock=bot.body.steer,wheel=bot.body.wheelAngle;
        frame.heading+=.05f;
        frame.Apply(bot,.02,true);
        assert(bot.Wreck() && bot.body.speed==frame.speed && bot.body.steer==lock && bot.body.wheelAngle==wheel);
        frame.speed+=sign;
        assert(!frame.Valid(CivilCount));
    }
    frame.flags|=64; // An impounded vehicle still cannot slide this fast.
    frame.speed=-9.;
    assert(!frame.Valid(CivilCount));
    std::puts("Guest PASS: wreck lock, reset ignored, host SP preserved and interpolated steering");
}

static void RollingStart()
{
    Convoy host(19,true),client(19,false);
    RoadSession session,mirror;
    Car player,guest;
    session.profile.ChangeCareer(true);
    session.Begin(15,player);
    assert(host.ReadKeys(client.SendKeys(mirror,guest,{})));
    for(int k=0;k<230;++k)
    {
        session.Tick(1./30,player);
        host.HostStep(session,player,1./30,false);
        assert(client.ReadWorld(host.SendWorld(session,player,false)));
        client.GuestStep(mirror,guest,{},1./30);
        const auto& racer=mirror.bots[CivilCount];
        const auto& police=mirror.bots[CivilCount+RivalCount];
        assert(mirror.phase==session.phase && racer.body.speed>0 && police.body.speed>0);
        if(k==0) assert(mirror.Concealed(racer) && mirror.Concealed(police));
        if(k==40) assert(mirror.Arriving(racer) && !mirror.Concealed(racer) && mirror.Arriving(police));
        assert((racer.Pos()-session.bots[CivilCount].Pos()).length()<5.);
    }
    assert(mirror.phase==Phase::Running);
}
static void AnalogDrive()
{
    const auto start=MapPosition(421,191);
    const auto tune=BuildPerformance(0,{}).tune;
    Input keys;
    keys.Pedals(.04,.04,false);
    assert(keys.gas==0 && !keys.brake);
    keys.Pedals(1,1,false);
    assert(keys.gas==1 && keys.brake && !keys.handbrake);
    Car hold{start.x,start.y};
    hold.Update(.1,keys.gas,1,keys.brake,tune,keys.handbrake,keys.pedal);
    assert(hold.Burnout() && !hold.speed && hold.x==start.x && hold.y==start.y && !hold.heading);
    assert(hold.WheelAngle(0)==0 && hold.WheelAngle(1)==0 && std::abs(hold.WheelAngle(2))>1.);
    const auto pose=Pose::Pack(hold);
    assert(pose.Valid() && pose.Unpack().Burnout());
    assert(std::abs(pose.Unpack().WheelAngle(3)-hold.WheelAngle(3))<1e-5);
    keys.Pedals(1,0,true);
    assert(keys.gas==1 && keys.pedal==1 && keys.brake && keys.handbrake);
    hold.Update(.1,keys.gas,0,keys.brake,tune,keys.handbrake,keys.pedal);
    assert(!hold.Burnout() && hold.speed==0);
    Convoy server(632,true),client(632,false);
    RoadSession session;
    Car player;
    session.Begin(0,player);
    for(bool hand:{false,true})
    {
        keys.Pedals(1,hand ? 0. : 1.,hand);
        assert(server.ReadKeys(client.SendKeys(session,player,keys)));
        const auto& remote=server.pair.remote;
        assert(remote.gas==1 && remote.brake && remote.handbrake==hand);
    }
    for(int hz:{30,60,120})
    {
        double lastSpeed=0,lastStop=100;
        for(double fraction:{.15,.25,.5,.75,1.})
        {
            Car go{start.x,start.y,0,0},slow{start.x,start.y,0,38};
            for(bool braking:{false,true})
            {
                keys.Pedals(braking ? 0. : fraction,braking ? fraction : 0.,false);
                keys.axis=-.535;
                assert(server.ReadKeys(client.SendKeys(session,player,keys)));
                const auto& received=server.pair.remote;
                assert(received.gas==keys.gas && std::abs(received.pedal-keys.pedal)<.002);
                assert(std::abs(received.Steering()-keys.Steering())<1.e-6);
                auto& c=braking ? slow : go;
                Car guest=c;
                for(int frame=0;frame<hz;++frame)
                {
                    c.Update(1./hz,keys.gas,0,false,tune,false,keys.pedal);
                    guest.Update(1./hz,received.gas,0,false,tune,false,received.pedal);
                }
                assert(std::abs(c.speed-guest.speed)<.03);
            }
            assert(go.speed>lastSpeed && slow.speed<lastStop);
            lastSpeed=go.speed; lastStop=slow.speed;
            if(fraction==1)
            {
                Car full{start.x,start.y,0,0};
                for(int frame=0;frame<hz;++frame) full.Update(1./hz,1,0,false,tune);
                assert(full.speed==go.speed);
            }
        }
        for(double pressure:{.12,.5})
        {
            Car c{start.x,start.y,0,43};
            for(int j=0;j<hz/2;++j)
            {
                c.x=start.x; c.y=start.y;
                c.Update(1./hz,-1,1,false,tune,false,pressure);
            }
            assert(c.Drifting()==(pressure>.18));
        }
    }
    std::puts("Pedals PASS: analog acceleration, braking, drift threshold, deadzone and guest replication");
}
static void ChangeGarage()
{
    RoadSession host,local;
    Car leader,visitor;
    host.Begin(0,leader);
    Convoy owner(761,true),peer(761,false);
    auto& guest=local.profile;
    guest.bank=1000000;
    assert(guest.Select(5) && guest.Improve(0));
    assert(owner.ReadKeys(peer.SendKeys(local,visitor,{})));
    owner.HostStep(host,leader,.01,true);
    assert(owner.friendStyle.model==5);
    host.profile.ChangeCareer(true);
    owner.HostStep(host,leader,.01,true);
    assert(owner.friendStyle.model==FirstCar(true) && owner.friendStyle.Look().levels[0]==0);
    // A late packet from the previous garage cannot steal the new selection.
    assert(owner.ReadKeys(peer.SendKeys(local,visitor,{})));
    assert(owner.friendStyle.model==FirstCar(true));
    assert(peer.ReadWorld(owner.SendWorld(host,leader,true)));
    peer.GuestStep(local,visitor,{},.01);
    assert(guest.police && guest.selected==FirstCar(true) && !guest.cars[15].owned);
    assert(guest.Select(14));
    assert(owner.ReadKeys(peer.SendKeys(local,visitor,{})));
    assert(owner.friendStyle.model==14 && owner.friendStyle.Look().levels[0]==0);
    assert(guest.Select(11) && owner.ReadKeys(peer.SendKeys(local,visitor,{})));
    assert(owner.friendStyle.model==14);
    host.profile.ChangeCareer(false);
    owner.HostStep(host,leader,.01,true);
    assert(peer.ReadWorld(owner.SendWorld(host,leader,true)));
    peer.GuestStep(local,visitor,{},.01);
    assert(!guest.police && guest.selected==5 && guest.Current().levels[0]==1);
    assert(owner.ReadKeys(peer.SendKeys(local,visitor,{})));
    assert(owner.friendStyle.model==5 && owner.friendStyle.Look().levels[0]==1);
}
int main()
{
    ChangeGarage();
    AnalogDrive();
    PeerCollision();
    RollingStart();
    GuestWreck();
    Interpolation();
    Car fast; fast.speed=122.5;
    assert(Pose::Pack(fast).Valid());
    for(int i=0;i<ScenarioBot::Cases;++i) Stream(i);
    std::printf("Convoy PASS: %d mid-drive joins, drops, equipment, traffic, host continuity, %zu-byte frames\n",ScenarioBot::Cases,sizeof(SharedFrame));
}
