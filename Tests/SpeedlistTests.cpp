#include "../Source/RivWay/ScenarioBot.h"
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
    std::set<int> seen;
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
                seen.insert(task.event);
                assert(task.goals[1].kind!=task.goals[2].kind && task.goals[0].kind==Objective::Medal);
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
                    const auto change=lists.Report(cop,goal.kind,goal.amount,task.event);
                    assert(change==(g==2 ? Speedlist::Change::List : Speedlist::Change::Goal));
                    if(g==2) driver.contract=0;
                    Roundtrip(file);
                }
                assert(lists.Done(cop,id) && !driver.Choose(cop,id));
                assert(lists.Report(cop,Objective::Medal,1,task.event)==Speedlist::Change::None);
            }
        }
        assert(lists.Completed(cop)==60 && driver.Rank(cop)==60);
        const auto saved=lists;
        lists.active=60; assert(!lists.Valid(cop)); lists=saved;
        lists.counts[4][1]=-2; assert(!lists.Valid(cop)); lists=saved;
    }
    assert(!goals.count(Objective::Use) && !goals.count(Objective::Hit));
    assert(goals.size()==size_t(Objective::HighSpeed)-1);
    assert(seen.size()==EventCount-GarageCount);
    std::printf("Speedlist PASS: 120 cards, 360 goals, %zu events, switches, locks and saves\n",seen.size());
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
    for(const auto goal:initial.goals) b.Report(true,goal.kind,goal.amount,initial.event);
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
        assert(list.Card(true,1).goals[1].kind==Objective::Clean);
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
    for(auto goal:first.goals) c.lists.Report(false,goal.kind,goal.amount,first.event);
    c.lists.accepted[3]=2;
    assert(c.Choose(false,3));
    const auto second=c.lists.Card(false,3);
    for(auto goal:second.goals) c.lists.Report(false,goal.kind,goal.amount,second.event);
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
    assert(career.Choose(true,1));
    car.speed=30;
    for(int i=0;i<120;++i) s.Tick(1./60,car);
    const auto mark=career.lists.counts[1][1];
    assert(mark>59 && mark<61);
    car.contact=true;
    s.Tick(1./60,car);
    assert(s.cleanMetres==0);
    car.contact=false;
    for(int i=0;i<100;++i) s.Tick(1./60,car);
    assert(career.lists.counts[1][1]==mark);
    for(int i=0;i<490;++i) s.Tick(1./60,car);
    assert(career.lists.counts[1][1]==220);
    std::puts("Clean relay PASS: a collision breaks the streak but leaves the best distance");
}
int main()
{
    PreviousEdition();
    ExistingRoute();
    CleanDrive();
    CompleteAll();
    // The live simulator, not the goal API, must trigger and pay the bonus.
    ScenarioBot bot(1);
    auto& p=bot.game.profile;
    assert(p.Driver().Choose(false,0));
    const int before=p.bank;
    while(!bot.done) bot.Drive();
    auto& lists=p.Driver().lists;
    assert(!bot.error && bot.game.result.medal>0);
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
