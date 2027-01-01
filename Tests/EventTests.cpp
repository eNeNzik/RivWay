#include "../Source/RivWay/RoadSession.h"
#include "../Source/RivWay/VehicleContact.h"
#include "../Source/RivWay/SaveBlob.h"
#include "../Source/RivWay/SharedRoad.h"
#include <cassert>
#include <cstdio>

using namespace RivWay;

static void Start(RoadSession& game,Car& car,int id,double inset=3.)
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
    car.speed=-5;
    assert(!game.StartEvent(id,car));
    car.speed=RoadSession::StartLimitKmh/3.6+.01;
    assert(game.AtStart(id,car) && !game.StartEvent(id,car) && game.phase==Phase::Drive);
    car.x-=lane.Dir().x*inset;
    car.y-=lane.Dir().y*inset;
    car.speed=11;
    car.heading+=.075;
    // Isolate the choreography checks below from real traffic. An occupied
    // lane deliberately hands a grid car back to its AI before the line.
    game.bots={};
    game.health=124;
    const auto before=car;
    assert(game.StartEvent(id,car));
    assert(car.x==before.x && car.y==before.y && car.heading==before.heading && car.speed==before.speed);
    assert(game.phase==Phase::Intro && game.health==124);
    int arriving=0;
    const Point at{before.x,before.y};
    for(const auto& b:game.bots) if(game.Arriving(b))
    {
        ++arriving;
        assert(game.Concealed(b) && b.body.speed>0);
        assert((b.Pos()-at).dot(lane.Dir())< -18);
    }
    const int helpers=game.RacePolice() && !game.SoloIntercept() ? std::max(2,RoadSession::Units(game.heat)) : 0;
    if(arriving!=game.grid+game.ActivePolice()+helpers)
        std::fprintf(stderr,"Grid mismatch id=%d visible=%d grid=%d active=%d helpers=%d heat=%d\n",id,arriving,game.grid,game.ActivePolice(),helpers,game.heat);
    assert(arriving==game.grid+game.ActivePolice()+helpers);
    for(int tick=0;tick<460 && game.phase==Phase::Intro;++tick)
    {
        const auto bots=game.bots;
        const Point last{car.x,car.y};
        game.Tick(1./60,car);
        const Point now{car.x,car.y};
        assert((now-last).length()>.01 && (now-last).length()<=before.speed/60.+.001);
        for(int i=CivilCount;i<BotCount;++i)
        {
            const auto& b=game.bots[i];
            if(!game.Arriving(b)) continue;
            const auto step=(b.Pos()-bots[i].Pos()).length();
            assert(step>0 && step<1.5);
            assert((b.Pos()-now).length()>3.2);
            const ContactBody body(b.body,b.model,b.Cop());
            assert(!Contact::Sweep(body,ContactBody(car,game.profile.selected,game.profile.police),0));
            assert(RoadsideContact::Find(b.Pos(),b.Pos(),body.axis,{b.model,b.Cop()},b.body.mainRoad).depth<.01);
            for(int j=i+1;j<BotCount;++j)
            {
                const auto& other=game.bots[j];
                if(game.Arriving(other))
                    assert(!Contact::Sweep(body,ContactBody(other.body,other.model,other.Cop()),0));
            }
            if(tick>20) assert(!game.Concealed(b));
        }
    }
    const Point current{car.x,car.y};
    assert(game.phase==Phase::Running && !game.elapsed && car.speed>0. && car.speed<before.speed);
    assert((current-at).dot(lane.Dir())>10. && (current-at).length()<22.);
    for(const auto& b:game.bots)
    {
        if(b.competitor)
        {
            const auto d=b.Pos()-current;
            // The first row reaches the rolling player at handoff. Further
            // rows follow under their own power instead of gaining a head start.
            assert(d.length()<35. && d.dot(lane.Dir())<8. && b.body.speed>=35.);
            if(&b==&game.bots[CivilCount]) assert(d.length()<12.);
        }
        if(b.active && b.Cop() && (game.RacePolice() || b.chasing))
            assert((b.Pos()-current).dot(lane.Dir())< -6 && b.body.speed>0);
    }
}

static void CoastingStart()
{
    for(int hz:{30,60,120}) for(int id:{1,13}) for(double speed:{0.,.7,RoadSession::StartLimitKmh/3.6})
    {
        RoadSession s;
        Car car;
        s.profile.ChangeCareer(Events[id].Police());
        s.Depart(0,StartLine(id),car);
        car.speed=speed;
        const Point entry{car.x,car.y};
        assert(s.StartEvent(id,car));
        const auto tune=s.profile.Specs().tune;
        // Held throttle must not launch a stationary car during the pan.
        for(int frame=0;frame<hz*8 && s.phase==Phase::Intro;++frame)
            s.Drive(car,1./hz,1,0,false,true,tune);
        assert(s.phase==Phase::Running && !s.elapsed && !s.cleared);
        const double distance=(Point{car.x,car.y}-entry).length();
        if(speed==0.) assert(distance==0. && !car.speed);
        else
        {
            assert(car.speed>0 && car.speed<=speed && distance>4. && distance<23.);
            const double handoff=car.speed;
            s.Drive(car,1./hz,1,0,false,false,tune);
            assert(car.speed>handoff && s.elapsed>0.);
        }
    }
}

static void TurningStart()
{
    for(int hz:{30,60,120}) for(int sign:{-1,1})
    {
        RoadSession s;
        Car car;
        s.Depart(0,StartLine(1),car);
        car.steer=.39*sign; car.yawRate=.56*sign; car.slip=-.11*sign; car.speed=12.;
        const auto from=car;
        assert(s.StartEvent(1,car));
        assert(car.heading==from.heading && car.steer==from.steer && car.slip==from.slip);
        for(int i=0;i<hz*8 && s.phase==Phase::Intro;++i)
        {
            const auto previous=car;
            s.Drive(car,1./hz,1,sign,false,false,s.profile.Specs().tune);
            assert(std::abs(std::remainder(car.heading-previous.heading,2*Pi))<.65/hz);
            assert((Point{car.x,car.y}-Point{previous.x,previous.y}).length()<=12.01/hz);
            assert(std::abs(car.yawRate)<=std::abs(previous.yawRate)+1.e-7);
        }
        assert(s.phase==Phase::Running && std::abs(car.yawRate)<.001 && std::abs(car.slip)<.001);
    }
    std::puts("Turning start PASS: both locks at 30/60/120 Hz, continuous pose and yaw");
}

static void ContestedStart()
{
    for(bool collision:{false,true})
    {
        RoadSession session;
        Car car;
        const auto lane=StartLine(1);
        session.Depart(0,lane,car);
        session.pursuit=true; session.heat=6;
        session.arrest=collision ? 0 : balance.arrestTime-.06;
        auto& unit=session.bots[CivilCount+RivalCount];
        unit.active=unit.chasing=true;
        unit.role=Role::Patrol;
        unit.lane=lane.Ahead(collision ? -10. : -6.);
        unit.lateral=unit.goal=2.1;
        unit.lane.Place(unit.body,2.1);
        unit.body.speed=collision ? 29. : 0.;
        const auto position=unit.Pos();
        const auto hp=session.health;
        assert(session.StartEvent(1,car));
        assert(session.pursuit && session.heat==6 && (unit.Pos()-position).length()==0 && !session.Arriving(unit));
        for(int j=0;j<45 && session.phase==Phase::Intro;++j) session.Tick(1./60,car);
        if(collision) assert(session.phase==Phase::Intro && session.health<hp);
        else assert(session.phase==Phase::Results && session.result.busted);
    }
}

static void BlockedArrival()
{
    for(bool driver:{false,true})
    {
        RoadSession s;
        Car car;
        s.Begin(1,car);
        auto& rival=s.bots[CivilCount];
        auto& traffic=s.bots[0];
        for(auto& b:s.bots) if(&b!=&rival) b.active=false;
        s.Tick(5.,car);
        assert(s.Arriving(rival));
        auto& blocker=driver ? car : traffic.body;
        traffic.active=!driver;
        traffic.lane=rival.lane.Ahead(11.);
        traffic.lateral=traffic.goal=rival.lateral;
        traffic.lane.Place(blocker,traffic.lateral);
        blocker.speed=0;
        const auto hp=driver ? s.health : traffic.health;
        for(int i=0;i<45 && !rival.intervening;++i) s.Tick(1./60,car);
        assert(s.phase==Phase::Intro && rival.intervening && !s.Arriving(rival));
        assert((driver ? s.health : traffic.health)<hp);
        const auto at=rival.Pos();
        assert((Point{blocker.x,blocker.y}-at).dot(rival.lane.Dir())>0.);
        s.Tick(1./60,car);
        assert((rival.Pos()-at).length()<1.5);
    }
}
static void TrafficAtStart()
{
    int observed=0;
    for(int id=1;id<EventCount;++id)
    {
        if(Events[id].kind==Event::Cruise) continue;
        RoadSession s;
        Car driver;
        s.profile.ChangeCareer(Events[id].Police());
        s.Depart(0,StartLine(id),driver);
        auto& rival=s.bots[CivilCount];
        rival.body.Dent({1.,0.},.16,{1.9,0.});
        const auto before=s.bots;
        assert(s.StartEvent(id,driver));
        for(const auto& old:before)
        {
            if(!old.active || (old.Pos()-Point{driver.x,driver.y}).length()>300.) continue;
            const auto found=std::find_if(s.bots.begin(),s.bots.end(),[&](const Motorist& b) {
                return b.active && !b.competitor && !s.Concealed(b) && b.role==old.role &&
                    b.model==old.model && b.paint==old.paint && b.health==old.health &&
                    (b.Pos()-old.Pos()).length()<.001 && b.body.speed==old.body.speed &&
                    b.body.impressions[0].depth==old.body.impressions[0].depth;
            });
            assert(found!=s.bots.end());
            ++observed;
        }
        for(int slot=0;slot<BotCount;++slot)
            assert(TrafficPose::Pack(s.bots[slot]).Valid(slot));
        SaveBlob saved,restored;
        saved.number=2; saved.parent=1; saved.token=114; saved.stamp=349577;
        saved.account=123; saved.driving=true; saved.run=s; saved.car=driver;
        const auto bytes=saved.Encode();
        assert(restored.Decode(bytes.data(),bytes.size(),123) && restored.Encode()==bytes);
        for(int j=0;j<12;++j) s.Tick(1./60,driver);
        assert(s.phase==Phase::Intro);
        if(s.Kind()==Event::Pursuit) assert(s.ActivePolice()>=2);
    }
    assert(observed>300);
    std::printf("Street starts PASS: %d nearby motorists retained in place\n",observed);
}
int main()
{
    TrafficAtStart();
    CoastingStart();
    TurningStart();
    ContestedStart();
    BlockedArrival();
    RoadSession s;
    Car c;
    for(int id=0;id<EventCount;++id)
    {
        const auto& e=Events[id];
        if(e.kind==Event::Cruise) continue;
        Start(s,c,id);
        assert(s.Kind()==e.kind);
        if(e.kind==Event::Race || e.kind==Event::Pursuit || e.kind==Event::Sweep) assert(s.grid>=4);
        if(e.kind==Event::Trial || e.kind==Event::Response) assert(!s.grid);
        if(e.kind==Event::Escape) assert(s.pursuit && s.ActivePolice()==e.tier);
        if(e.kind==Event::Pursuit) assert(s.pursuit && s.ActivePolice()>=2 && s.grid==5);
        if(s.RacePolice())
            for(auto& b:s.bots) if(b.competitor) assert(b.progress<25 && b.body.speed>=35.);
        if(e.gold)
        {
            s.elapsed=e.TimeLimit();
            s.Tick(.01,c);
            assert(s.phase==Phase::Results && !s.result.medal && !s.result.payout);
        }
    }
    Start(s,c,20,0); // Exactly on the fork between two diverging arms.
    Start(s,c,4);
    const int patrols=s.ActivePolice();
    assert(s.pursuit && patrols>0);
    s.arrest=.7; s.heat=7;
    s.Cruise(c);
    assert(s.pursuit && s.ActivePolice()==patrols && s.arrest==.7 && s.heat==7);
    assert(!s.grace && s.phase==Phase::Drive && s.Kind()==Event::Cruise);
    for(bool complete:{true,false})
    {
        Start(s,c,1);
        if(complete)
        {
            s.cleared=s.Mission().gates-1;
            auto end=s.route.At(s.route.length);
            end.Ahead(-2).Place(c,2.1);
            s.Tick(.01,c);
            end.Ahead(2).Place(c,2.1);
            s.Tick(.01,c);
            assert(s.phase==Phase::Results);
            const auto before=s.bots[CivilCount].Pos();
            s.CoastAfterEvent(.1,c);
            assert((s.bots[CivilCount].Pos()-before).length()>.1);
        }
        const auto old=s.bots;
        s.Cruise(c);
        assert(!s.grid && s.phase==Phase::Drive);
        for(int i=0;i<BotCount;++i)
        {
            const auto& b=s.bots[i];
            assert(!b.competitor && b.active==old[i].active && b.model==old[i].model);
            assert((b.Pos()-old[i].Pos()).length()==0 && b.body.speed==old[i].body.speed);
        }
    }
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
    std::puts("PASS: 100 start zones, direction, moving grids, continuous traffic, deadlines and medals");
}
