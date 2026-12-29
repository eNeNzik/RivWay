#include "../Source/RivWay/RoadSession.h"
#include <cassert>
#include <cstdio>

using namespace RivWay;

static void Start(RoadSession& game,Car& car,int id)
{
    game.profile.ChangeCareer(Events[id].Police());
    const auto lane=StartLine(id);
    game.Depart(0,lane,car);
    assert(game.phase==Phase::Drive && game.AtStart(id,car));
    car.heading+=Pi;
    assert(!game.StartEvent(id,car));
    lane.Ahead(80).Place(car,2.1);
    assert(!game.StartEvent(id,car));
    lane.Place(car,2.1);
    car.x-=lane.Dir().x*3;
    car.y-=lane.Dir().y*3;
    car.speed=11;
    game.health=124;
    const auto before=car;
    assert(game.StartEvent(id,car));
    assert(game.phase==Phase::Intro && game.health==124);
    game.Tick(4,car);
    assert(game.phase==Phase::Running && !game.elapsed && car.speed==before.speed);
    assert(before.x==car.x && before.y==car.y && before.heading==car.heading);
}

int main()
{
    RoadSession s;
    Car c;
    for(int id=0;id<EventCount;++id)
    {
        const auto& e=Events[id];
        if(e.kind==Event::Cruise) continue;
        Start(s,c,id);
        assert(s.Kind()==e.kind);
        if(e.kind==Event::Trial || e.kind==Event::Response) assert(!s.grid);
        if(e.kind==Event::Escape) assert(s.pursuit && s.ActivePolice()==e.tier);
        if(e.kind==Event::Pursuit) assert(s.pursuit && s.ActivePolice()>=2 && s.grid==5);
        if(s.RacePolice())
            for(auto& b:s.bots) if(b.competitor) assert(b.progress>40);
        if(e.gold)
        {
            s.elapsed=e.TimeLimit();
            s.Tick(.01,c);
            assert(s.phase==Phase::Results && !s.result.medal && !s.result.payout);
        }
    }
    Start(s,c,4);
    const int patrols=s.ActivePolice();
    assert(s.pursuit && patrols>0);
    s.arrest=.7; s.heat=7;
    s.Cruise(c);
    assert(s.pursuit && s.ActivePolice()==patrols && s.arrest==.7 && s.heat==7);
    assert(!s.grace && s.phase==Phase::Drive && s.Kind()==Event::Cruise);
    for(int count=0;count<=3;++count)
    {
        Start(s,c,15);
        s.busts=count;
        for(auto& b:s.bots) if(b.competitor) b.finished=true;
        s.Tick(.01,c);
        assert(!s.cleared && s.phase==Phase::Results && s.result.medal==count);
    }
    for(int place=1;place<=6;++place)
    {
        Start(s,c,1);
        s.cleared=s.Mission().gates-1;
        for(int i=0;i<RivalCount;++i)
        {
            auto& b=s.bots[CivilCount+i];
            b.finished=i<place-1;
            b.active=false;
        }
        const auto goal=s.route.At(s.route.length);
        goal.Place(c,1);
        c.x-=goal.Dir().x*2; c.y-=goal.Dir().y*2;
        c.x-=goal.Dir().x*4; c.y-=goal.Dir().y*4;
        s.Tick(.01,c);
        c.x+=goal.Dir().x*4; c.y+=goal.Dir().y*4;
        s.Tick(.01,c);
        assert(s.phase==Phase::Running);
        c.x+=goal.Dir().x*4; c.y+=goal.Dir().y*4;
        s.Tick(.01,c);
        assert(s.result.place==place && s.result.medal==std::max(0,4-place));
        assert((place<=3)==(s.result.payout>0));
    }
    Start(s,c,13);
    const double easy=s.bots[CivilCount].cruise;
    Start(s,c,16);
    assert(s.bots[CivilCount].cruise>easy);
    assert(Events[14].ImpactPenalty()<Events[38].ImpactPenalty());
    std::puts("PASS: 100 start zones, direction, in-place starts, grids, deadlines and medal tables");
}
