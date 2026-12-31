#include "../Source/RivWay/ScenarioBot.h"
#include "../Source/RivWay/TrafficPlanner.h"
#include "LegacyFleet.h"
#include <cassert>
#include <cstdio>
#include <set>

using namespace RivWay;
static void Roundtrip(SaveBlob& sample)
{
    auto bytes=sample.Encode();
    SaveBlob reloaded;
    assert(reloaded.Decode(bytes.data(),bytes.size(),sample.account));
    assert(bytes==reloaded.Encode());
    auto packed=sample.ForCloud();
    assert(reloaded.Decode(packed.data(),packed.size(),sample.account) && bytes==reloaded.Encode());
    sample=std::move(reloaded);
}
static void CompleteAll()
{
    SaveBlob file;
    file.token=542; file.number=7;
    file.run.Begin(0,file.car);
    std::set<int> eligible;
    std::set<Objective> goals;
    for(bool cop:{false,true})
    {
        auto& driver=file.run.profile.careers[int(cop)];
        auto& lists=driver.lists;
        assert(!driver.Choose(cop,-1) && !driver.Choose(cop,60) && !driver.Choose(cop,3));
        for(int chapter=0;chapter<20;++chapter)
        {
            assert(lists.Unlocked(cop)==chapter);
            for(int b=0;b<3;++b)
            {
                const int id=3*chapter+b;
                assert(driver.Choose(cop,id));
                const auto task=Speedlist::Get(cop,id);
                assert(task.event>0 && task.event<EventCount && task.event==driver.contract);
                assert(Events[task.event].Police()==cop && Events[task.event].kind!=Event::Cruise);
                assert(driver.Rank(cop)==std::min(20,chapter+1+(b>0)));
                const auto& example=Events[task.event];
                const Event kind=example.kind;
                if(b==0) assert(cop ? kind==Event::Intercept : kind==Event::Race || kind==Event::Duel);
                if(b==1) assert(cop ? kind==Event::Sweep : kind==Event::Escape || kind==Event::Pursuit);
                if(b==2) assert(kind==(cop ? Event::Response : Event::Trial));
                assert(example.tier==(chapter<6 ? 1 : chapter<13 ? 2 : 3));
                int alternate=-1;
                for(int j=1;j<EventCount;++j)
                {
                    const auto& site=Events[j];
                    if(site.kind==kind && site.tier>=example.tier)
                    {
                        assert(task.Accepts(j,task.minimumMedal));
                        if(task.goals[0].kind==Objective::Medal) eligible.insert(j);
                        if(j!=task.event) alternate=j;
                    }
                    else assert(!task.Accepts(j,3));
                }
                assert(alternate>0 && !task.Accepts(alternate,task.minimumMedal-1));
                assert(lists.Report(cop,Objective::Medal,1,alternate,task.minimumMedal-1)==Speedlist::Change::None);
                assert(lists.counts[id][0]==0);
                assert(task.goals[1].kind!=task.goals[2].kind && task.goals[0].kind!=task.goals[1].kind && task.goals[0].kind!=task.goals[2].kind);
                assert(lists.Report(cop,Objective::Medal,3,0)==Speedlist::Change::None);
                for(int g=0;g<3;++g)
                {
                    const auto goal=task.goals[g];
                    goals.insert(goal.kind);
                    if(g==1)
                    {
                        lists.Report(cop,goal.kind,.5*goal.amount);
                        Roundtrip(file);
                        assert(lists.counts[id][g]==.5*goal.amount);
                        if(b==0)
                        {
                            assert(driver.Choose(cop,id+1));
                            assert(driver.Choose(cop,id) && lists.counts[id][g]==.5*goal.amount);
                        }
                    }
                    const bool result=goal.kind==Objective::Medal;
                    if(result) for(int attempt=1;attempt<goal.amount;++attempt)
                    {
                        assert(lists.Report(cop,goal.kind,1,alternate,3)==Speedlist::Change::None);
                        assert(lists.counts[id][g]==attempt);
                    }
                    const auto change=lists.Report(cop,goal.kind,result ? 1 : goal.amount,alternate,task.minimumMedal);
                    assert(change==(g==2 ? Speedlist::Change::List : Speedlist::Change::Goal));
                    if(g==2) driver.contract=0;
                    Roundtrip(file);
                }
                assert(lists.Done(cop,id) && !driver.Choose(cop,id));
                assert(lists.Report(cop,Objective::Medal,1,task.event)==Speedlist::Change::None);
            }
        }
        assert(lists.Completed(cop)==60 && driver.Rank(cop)==20);
        const auto saved=lists;
        lists.active=60; assert(!lists.Valid(cop)); lists=saved;
        lists.counts[4][1]=-2; assert(!lists.Valid(cop)); lists=saved;
    }
    assert(!goals.count(Objective::Use) && !goals.count(Objective::Hit));
    assert(goals.size()==size_t(Objective::HighSpeed)-1);
    assert(eligible.size()==EventCount-GarageCount);
    std::printf("Speedlist PASS: 120 cards, 360 goals, %zu events, switches, locks and saves\n",eligible.size());
}
static void PrepareRace(ScenarioBot& race)
{
    // Buy the ordinary garage upgrades before forming the grid. The
    // scenario still supplies the model, road, opponents and input rate.
    auto& game=race.game;
    game.profile.bank=900000;
    for(int part=0;part<StatCount;++part)
    {
        while(game.profile.Improve(part)) {}
        assert(game.profile.Current().levels[part]==MaxLevel);
    }
    game.SetSeed(unsigned(race.number)*7919u+3433u);
    game.Begin(game.event,race.player);
}
static void DriveRace(ScenarioBot& race)
{
    // Use the same corner preview and surrounding traffic as an expert
    // rival. The scripted driver still uses real steering, pedals, damage
    // and opponents, and has to earn a medal at both alternate starts.
    const auto& game=race.game;
    const auto specs=game.profile.Specs();
    Motorist driver;
    driver.role=Role::Racer;
    driver.competitor=true;
    driver.model=game.profile.selected;
    driver.preferred=driver.goal=2.6;
    while(!race.done)
    {
        if(game.phase==Phase::Running && race.think<=1./race.frequency)
        {
            driver.body=race.player;
            // Use the same signed grade and expert decision interval as
            // Traffic::Think. Braking distances change on downhill turns.
            driver.grade=float(Limit(Gradient(driver.Pos(),driver.body.mainRoad).dot(driver.body.Direction()),-.6,.6));
            driver.progress=game.progress;
            driver.lane=game.route.At(driver.progress);
            driver.lateral=(driver.Pos()-driver.lane.Centre()).dot(driver.lane.Dir().normal());
            Traffic::Preview road(driver,specs,specs.top/3.6+8.,nullptr,0,3,&game.route);
            Traffic::Survey scan(driver,road,specs,road.RacingLine(driver.preferred));
            for(const auto& other:game.bots)
                if(other.active || other.Retained()) scan.Observe(other.body,other.model,&other);
            const auto choice=scan.Choose();
            race.pace=choice.speed;
            driver.goal=race.aimLane=choice.offset;
            race.think=.065;
        }
        race.Drive();
    }
    if(race.error || !game.result.medal)
        std::fprintf(stderr,"Race %d case %d: %s place %d/%d, %d/%d gates, hp %.1f time %.1f\n",
            game.event,race.number,race.error ? race.error : "no medal",game.result.place,game.Entrants(),
            game.cleared,game.Mission().gates,game.health,game.elapsed);
    assert(!race.error && game.result.medal>0);
    assert(game.cleared==game.Mission().gates && !game.result.busted);
    std::printf("Race %d tier %d: place %d of %d, %d gates, medal %d\n",
        game.event,game.Mission().tier,game.result.place,game.grid+1,game.cleared,game.result.medal);
}
static void AlternativeVenues()
{
    // Complete an ordinary race and a harder race at two other start
    // lines. Award on the live result, independent of the suggested pin.
    // Keep both original podium runs. Also drive the same tier-one grid
    // with the Revuelto: the longer race rewards cornering over top speed.
    for(int run=0;run<3;++run)
    {
        const int scenario=run==1 ? ScenarioBot::Cases+25 : 24;
        ScenarioBot race(scenario);
        if(run==2)
        {
            auto& profile=race.game.profile;
            profile.selected=FirstCar(false)+9;
            profile.Current().owned=true;
        }
        PrepareRace(race);
        auto& career=race.game.profile.Driver();
        career.points=900000;
        assert(career.Rank(false)==1 && career.Choose(false,0));
        assert(race.game.event!=career.contract);
        assert(race.game.Mission().tier==(scenario==24 ? 1 : 2));
        DriveRace(race);
        if(run==2) assert(race.game.result.place==1 && race.game.result.medal==3);
        assert(career.lists.counts[0][0]==1);
        assert(career.lists.Done(false,0) && career.Rank(false)==2);
        assert(career.contract==0 && career.Choose(false,3));
    }
    std::puts("Progression PASS: two alternate starts, higher difficulty, no ranks from SP");
}

static void PreviousEdition()
{
    SaveBlob data;
    data.token=771; data.number=993;
    data.run.Begin(0,data.car);
    auto& c=data.run.profile.careers[1];
    auto& b=c.lists;
    b.accepted[0]=b.accepted[2]=1;
    assert(c.Choose(true,0));
    const auto initial=b.Card(true,0);
    for(const auto goal:initial.goals) b.Report(true,goal.kind,goal.amount,initial.event,3);
    assert(b.Done(true,0));
    assert(c.Choose(true,2));
    b.Report(true,Objective::HighSpeed,1);
    assert(b.counts[2][1]==1 && !b.Done(true,2));
    for(bool compact:{true,false})
    {
        auto bytes=Fixtures::LegacyFleet(data);
        // v6 used fixed-width Cloud fields followed by three restore
        // masks. Leave the vehicle data intact and recover completed card 0.
        bytes.resize(9231);
        if(compact)
        {
            std::memcpy(bytes.data(),&SaveBlob::CompactMagic,4);
            bytes.resize(bytes.size()+20);
            bytes[9231+12]=1;
        }
        bytes.resize(bytes.size()+4);
        bytes[4]=6;
        const auto check=Archive::Check(bytes.data(),bytes.size()-4);
        std::memcpy(bytes.data()+bytes.size()-4,&check,4);
        SaveBlob prior;
        assert(prior.Decode(bytes.data(),bytes.size(),0));
        const auto& list=prior.run.profile.careers[1].lists;
        assert(list.Done(true,0) && list.Unlocked(true)==1 && list.active==2);
        assert(list.Card(true,2).goals[1].kind==Objective::HighSpeed && list.counts[2][1]==1);
        assert(list.Card(true,1).goals[1].kind==Objective::Ram);
        Roundtrip(prior);
    }
    std::puts("Legacy PASS: completed and partial assignments survive cloud and disk migration");
}
static void ExistingRoute()
{
    SaveBlob data;
    data.token=114; data.number=41;
    data.run.Begin(0,data.car);
    auto& c=data.run.profile.careers[0];
    c.lists.accepted[0]=c.lists.accepted[8]=2;
    assert(c.Choose(false,0));
    const auto first=c.lists.Card(false,0);
    for(auto goal:first.goals) c.lists.Report(false,goal.kind,goal.amount,first.event,3);
    c.lists.accepted[3]=2;
    assert(c.Choose(false,3));
    const auto second=c.lists.Card(false,3);
    for(auto goal:second.goals) c.lists.Report(false,goal.kind,goal.amount,second.event,3);
    // A v7 branch whose event changed carries its old route forward.
    assert(c.Choose(false,8));
    c.lists.Report(false,Objective::Slide,15.375);
    const int old=c.lists.Card(false,8).event;
    auto bytes=Fixtures::LegacyFleet(data);
    bytes.resize(9363);
    bytes[4]=7;
    const auto check=Archive::Check(bytes.data(),bytes.size()-4);
    std::memcpy(bytes.data()+bytes.size()-4,&check,4);
    SaveBlob reloaded;
    assert(reloaded.Decode(bytes.data(),bytes.size(),0));
    Roundtrip(reloaded);
    const auto& lists=reloaded.run.profile.careers[0].lists;
    assert(lists.Card(false,8).event==old && lists.accepted[8]==2 && lists.Done(false,0));
    assert(lists.counts[8][1]==15.375);
    assert(lists.Card(false,8).event!=Speedlist::Get(false,8).event);
}
static void CleanDrive()
{
    RoadSession s;
    Car car;
    s.profile.ChangeCareer(true);
    s.Begin(0,car);
    for(auto& b:s.bots) { b.retired=100; b.active=false; }
    auto& career=s.profile.Driver();
    assert(career.Choose(true,2));
    car.speed=30;
    for(int i=0;i<120;++i) s.Tick(1./60,car);
    const auto mark=career.lists.counts[2][1];
    assert(mark>59 && mark<61);
    car.contact=true;
    s.Tick(1./60,car);
    assert(s.cleanMetres==0);
    car.contact=false;
    for(int i=0;i<100;++i) s.Tick(1./60,car);
    assert(career.lists.counts[2][1]==mark);
    for(int i=0;i<490;++i) s.Tick(1./60,car);
    assert(career.lists.counts[2][1]==275);
    std::puts("Clean relay PASS: a collision breaks the streak but leaves the best distance");
}
int main()
{
    PreviousEdition();
    ExistingRoute();
    CleanDrive();
    CompleteAll();
    AlternativeVenues();
    // The live simulator, not the goal API, must trigger and pay the bonus.
    ScenarioBot bot(1);
    PrepareRace(bot);
    auto& p=bot.game.profile;
    assert(p.Driver().Choose(false,0));
    const int before=p.bank;
    DriveRace(bot);
    auto& lists=p.Driver().lists;
    assert(lists.Done(false,0) && lists.active==-1 && lists.Unlocked(false)==1);
    assert(p.bank==before && !p.Driver().Choose(false,0));
    const int haul=bot.game.unbanked;
    assert(haul>=2500+bot.game.result.payout);
    assert(p.careers[1].lists.Completed(true)==0);
    for(int i=0;i<100;++i) bot.game.Tick(.1,bot.player);
    assert(p.bank==before && bot.game.unbanked==haul);
    bot.game.Bank(); bot.game.Bank();
    assert(p.bank==before+haul);
    std::puts("Speedlist PASS: one real race, peak speed, nitro, one bonus banked at shelter");
}
