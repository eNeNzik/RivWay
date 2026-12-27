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
    mirror.profile.selected=(n+3)%CarCount;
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
    assert(std::hypot(car.x-host.player.x,car.y-host.player.y)>5);
    assert(std::hypot(car.x-host.player.x,car.y-host.player.y)<60);
    assert(mirror.route.spans.size()==s.route.spans.size());
    assert(Snapshot(host)==before);
    auto bad=owner.SendWorld(s,host.player,false);
    bad.traffic[1].x=std::numeric_limits<float>::quiet_NaN();
    assert(!peer.ReadWorld(bad));
    bad=owner.SendWorld(s,host.player,false);
    bad.event=EventCount; assert(!peer.ReadWorld(bad));
    auto invalid=peer.SendKeys(mirror,car,{});
    invalid.style.model=CarCount; assert(!owner.ReadKeys(invalid));
    invalid=peer.SendKeys(mirror,car,{});
    invalid.link.lobby=751; assert(!owner.ReadKeys(invalid));
    const double dt=1./host.frequency;
    bool actionAvailable=true;
    for(int i=0;i<host.frequency*14 && !host.done;++i)
    {
        host.Drive();
        Input keys{1,(i/75)%3-1,false,i==100};
        keys.nitro=i<80; keys.second=i==51;
        peer.GuestStep(mirror,car,keys,dt);
        // Lose one input packet and every 11th pose. One-shot actions use
        // counters, so dropping a datagram must not lose the button press.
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
            assert(false);
        }
        peer.GuestStep(mirror,car,{},0);
        assert(mirror.elapsed==float(s.elapsed) && mirror.cleared==s.cleared && mirror.phase==s.phase);
        assert(mirror.grid==s.grid && mirror.ActivePolice()==s.ActivePolice());
        for(int j=0;j<BotCount;++j)
            assert(mirror.bots[j].active==s.bots[j].active && mirror.bots[j].model==s.bots[j].model);
        if(i>=50 && i<=56 && (s.crash.Active() || owner.support.crash.Active())) actionAvailable=false;
        if(i==56 && s.phase!=Phase::Results && actionAvailable) assert(mirror.turbo>0);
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
    for(bool heavy:{false,true})
    {
        RoadSession s,t;
        Car a,b;
        s.Begin(0,a);
        for(auto& bot:s.bots) bot.active=false;
        const Point pad=MapPosition(421,191);
        a={pad.x,pad.y,0,heavy ? 72. : 39.};
        b={pad.x+4.,pad.y,heavy ? Pi : 0.,18.};
        Convoy owner(55,true),peer(55,false);
        assert(owner.ReadKeys(peer.SendKeys(t,b,{})));
        owner.HostStep(s,a,0,true);
        owner.pair.other=b;
        const double hp=s.health,hp2=owner.support.health;
        owner.HostStep(s,a,.005,false);
        assert(s.health<hp && owner.support.health<hp2 && !s.unbanked);
        assert(s.crash.Active()==heavy && owner.support.crash.Active()==heavy);
        auto packet=owner.SendWorld(s,a,false);
        assert(peer.ReadWorld(packet));
        peer.GuestStep(t,b,{},.005);
        assert(t.crash.Active()==heavy && t.health<hp2);
        assert(!Contact::Sweep(BodyBox(a,0),BodyBox(owner.pair.other,0),0));
    }
    std::puts("Peer contact PASS: health, crash camera state and no friendly SP");
}
int main()
{
    PeerCollision();
    Interpolation();
    Car fast; fast.speed=122.5;
    assert(Pose::Pack(fast).Valid());
    for(int i=0;i<ScenarioBot::Cases;++i) Stream(i);
    std::printf("Convoy PASS: %d mid-drive joins, drops, equipment, traffic, host continuity, %zu-byte frames\n",ScenarioBot::Cases,sizeof(SharedFrame));
}
