#include "../Source/RivWay/ScenarioBot.h"
#include "../Source/RivWay/SaveBlob.h"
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
    assert(seen.size()==EventCount-4);
    std::printf("Speedlist PASS: 120 cards, 360 goals, %zu events, switches, locks and saves\n",seen.size());
}
int main()
{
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
    assert(p.bank==before+2500 && !p.Driver().Choose(false,0));
    assert(p.careers[1].lists.Completed(true)==0);
    for(int i=0;i<100;++i) bot.game.Tick(.1,bot.player);
    assert(p.bank==before+2500);
    std::puts("Speedlist PASS: one real race, peak speed, nitro, one permanent bonus");
}
