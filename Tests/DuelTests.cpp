#include "../Source/RivWay/IslandGuide.h"
#include "LegacyFleet.h"
#include <cassert>
#include <cstdio>
#include <set>
using namespace RivWay;

namespace
{
struct Scene
{
    RoadSession s;
    Car driver;
    int slot=CivilCount;
    Lane origin=StartLine(1);
    Scene(int id=1,unsigned seed=51)
    {
        s.SetSeed(seed);
        s.Begin(0,driver);
        origin=StartLine(id);
        origin.Place(driver,-2.);
        driver.speed=28.;
        for(auto& b:s.bots) { b={}; b.retired=500.; }
        auto& b=s.bots[slot];
        b.role=Role::Racer; b.active=true; b.model=3; b.paint=2;
        b.lane=origin.Ahead(12.);
        b.preferred=b.lateral=b.goal=2.3;
        b.lane.Place(b.body,b.lateral);
        b.held=b.cruise=b.body.speed=31.;
        b.health=119.; b.nitro=1.7;
        b.body.dents=0x003;
    }
};
void Radius()
{
    static_assert(RaceRoute::Radius==28.);
    RaceRoute r;
    r.Build(StartLine(1),1000.,4);
    const auto gate=r.At(r.Gate(1));
    Car c;
    for(double offset:{-28.1,-27.9,-18.,19.,27.9,28.1})
    {
        const auto centre=gate.Centre()+gate.Dir().normal()*offset;
        const auto to=centre+gate.Dir()*4.;
        c.x=to.x; c.y=to.y; c.mainRoad=gate.Road().main();
        assert(r.Crossed(centre-gate.Dir()*4.,c,1)==(std::abs(offset)<28.));
        assert(!r.Crossed(centre-gate.Dir()*64.,c,1));
    }
}
void Routes()
{
    std::set<int> lengths;
    for(int id=0;id<EventCount;++id)
    {
        assert(Events[id].kind!=Event::Duel);
        if(Events[id].kind==Event::Race || Events[id].kind==Event::Pursuit)
        {
            Scene race(id);
            race.s.Begin(id,race.driver);
            assert(race.s.grid>=4 && race.s.Mission().gates>1);
        }
        Scene world(id,1087+id);
        auto& s=world.s;
        auto& car=world.driver;
        auto& rival=s.bots[world.slot];
        const auto before=rival.body;
        const auto p=Point{car.x,car.y};
        assert(s.DuelOpponent(car)==world.slot);
        const bool started=s.StartDuel(car,world.slot);
        if(!started) std::fprintf(stderr,"Duel origin %d, surveyed %d, nearest %d, rival %d\n",
            id,world.origin.edge,Lane::Under(car).edge,rival.lane.edge);
        assert(started);
        assert(s.duel.Active() && s.Kind()==Event::Duel && s.phase==Phase::Running && s.Entrants()==2);
        assert(!s.countdown && !s.cleared && s.route.gates==1 && s.Mission().metres==s.route.length);
        assert(rival.body.x==before.x && rival.body.y==before.y && rival.body.heading==before.heading);
        assert(rival.body.speed==31. && rival.health==119. && rival.nitro==1.7 && rival.body.dents==3);
        assert(car.x==p.x && car.y==p.y && car.speed==28.);
        assert(s.Position()==2 && s.Position(world.slot)==1);
        assert(!s.StartDuel(car,world.slot));
        lengths.insert(int(s.route.length));
        const auto finish=s.route.At(s.route.length);
        assert((finish.Centre()-p).dot(car.Direction())>50.);
        Guidance gps;
        assert(gps.ToFinish(Lane::Under(car),finish) && gps.Active());
        assert((gps.path.back()-finish.Centre()).length()<.001);
        s.Cruise(car);
        assert(s.phase==Phase::Drive && !s.duel.Active() && !rival.competitor && rival.active);
        assert(rival.body.x==before.x && rival.body.speed==before.speed);
    }
    assert(lengths.size()>EventCount/2);
}
void Junctions()
{
    int shortcuts=0;
    for(int sample=0;sample<2;++sample)
    for(int id=0;id<EventCount;++id)
    {
        Scene scene(id,991+id*13+sample*777);
        auto start=scene.origin;
        if(sample) start.Reverse();
        auto& s=scene.s;
        auto& car=scene.driver;
        start.Place(car,-1.7);
        auto& bot=s.bots[scene.slot];
        bot.lane=start.Ahead(13.);
        bot.lane.Place(bot.body,2.);
        assert(s.DuelOpponent(car)==scene.slot && s.StartDuel(car,scene.slot));
        const auto finish=s.route.At(s.route.length);
        const auto first=Lane::Aligned(car);
        Guidance gps;
        assert(gps.ToFinish(first,finish) && gps.Active());
        const auto origin=s.route.At(0.);
        // At the mouth of a junction the shared start can be on the
        // exit arm just ahead of the player's own GPS projection.
        const double gap=(first.Centre()-origin.Centre()).length();
        assert(std::abs(gps.length-s.route.length)<gap+1.01);
        assert((gps.Ahead(22.)-first.Centre()).dot(first.Dir())>0.);
        assert(gps.ToFinish(origin,finish) && std::abs(gps.length-s.route.length)<1.01);
        if(!s.duel.survey) continue;
        ++shortcuts;
        assert(s.duel.survey>s.route.length);
        // The shortcut is reconstructed from its two stations, never
        // from a client-provided list of roads or positions.
        SaveBlob saved,copy;
        saved.car=car; saved.run=s;
        saved.account=321; saved.token=456; saved.number=11; saved.driving=true;
        const auto bytes=shortcuts%2 ? saved.ForCloud() : saved.Encode();
        assert(copy.Decode(bytes.data(),bytes.size(),321));
        const auto& restored=copy.run.route;
        assert(restored.length==s.route.length && restored.spans.size()==s.route.spans.size());
        for(size_t i=0;i<restored.spans.size();++i)
            assert(restored.spans[i].lane.edge==s.route.spans[i].lane.edge);
        saved.run.duel.survey=-1.;
        const auto invalid=saved.Encode();
        assert(!copy.Decode(invalid.data(),invalid.size(),321));
    }
    assert(shortcuts>0);
    std::printf("Forward duels: %d origins, %d shared GPS shortcuts\n",EventCount*2,shortcuts);
}
void Invites()
{
    Scene world;
    auto& s=world.s;
    auto& car=world.driver;
    auto& rival=s.bots[world.slot];
    rival.body.heading+=Pi;
    assert(s.DuelOpponent(car)==-1 && !s.StartDuel(car,world.slot));
    rival.body.heading-=Pi;
    assert(!s.StartDuel(car,0) && !s.StartDuel(car,BotCount+1));
    // Drive side by side long enough to measure the repeat interval.
    int count=0,last=0;
    for(int tick=0;tick<12000;++tick)
    {
        world.origin.Place(car,-2.);
        rival.lane=world.origin.Ahead(12.);
        rival.lane.Place(rival.body,2.3);
        rival.body.speed=28.; rival.held=28.; rival.decision=2.;
        const bool waiting=s.duel.offer>=0;
        s.Tick(.1,car);
        if(!waiting && s.duel.offer>=0)
        {
            assert(s.duel.offer==world.slot && s.duel.seconds==DuelState::Window);
            if(count) assert(tick-last>=1799);
            ++count; last=tick;
        }
    }
    assert(count>=1 && count<8);
}
void ResultAndSave()
{
    for(bool win:{true,false})
    {
        Scene world;
        auto& s=world.s;
        auto& car=world.driver;
        assert(s.StartDuel(car,world.slot));
        SaveBlob saved,copy;
        saved.car=car; saved.run=s;
        saved.account=123; saved.token=1234; saved.number=8; saved.driving=true;
        for(bool packed:{false,true})
        {
            const auto bytes=packed ? saved.ForCloud() : saved.Encode();
            assert(copy.Decode(bytes.data(),bytes.size(),123));
            assert(copy.Encode()==saved.Encode() && copy.run.duel.rival==world.slot);
            assert(copy.run.route.length==s.route.length && copy.run.route.gates==1);
            auto legacy=saved;
            legacy.run.event=5;
            const auto old=SaveHistoryFixture::Original15(legacy,packed);
            assert(copy.Decode(old.data(),old.size(),123));
            assert(copy.run.duel.Active() && copy.run.route.gates==1 && copy.run.grid==1);
        }
        const auto line=s.route.At(s.route.length);
        auto& b=s.bots[world.slot];
        if(win)
        {
            line.Ahead(-6.).Place(car,1.);
            s.Tick(.01,car);
            assert(s.phase==Phase::Running && s.cleared==0);
            line.Ahead(1.).Place(car,1.);
        }
        else
        {
            b.progress=s.route.length-.1;
            b.lane=s.route.At(b.progress);
            b.lane.Place(b.body,1.);
        }
        s.Tick(.016,car);
        assert(s.phase==Phase::Results && s.result.place==(win ? 1 : 2));
        assert(s.result.payout==(win ? 4500 : 0) && s.result.medal==(win ? 3 : 0));
        assert(!s.profile.Driver().bestMs[0] && !s.profile.Driver().stars[0]);
    }
}
}
int main()
{
    Radius();
    Routes();
    Junctions();
    Invites();
    ResultAndSave();
    std::puts("Duel PASS: field sizes, 28 m gates, invitations, forward routes, finish GPS, results and migration");
}
