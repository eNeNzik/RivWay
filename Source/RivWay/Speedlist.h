#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace RivWay
{
// Each chapter offers three routes. The two unselected cards stay available
// with their own counters, even after the next chapter opens.
enum class Objective { Medal, Peak, Travel, Slide, Overtake, Boost, Use, Hit, Escape, Arrest, Chase, Gates, Ram, SideSlam, NitroHit, Clean, HighSpeed };
struct Target
{
    Objective kind;
    int amount;
};
struct Assignment
{
    int event;
    std::array<Target,3> goals;
    int reward;
};
struct Speedlist
{
    static constexpr int Chapters=20, Choices=3, Count=Choices*Chapters;
    using Row=std::array<float,3>;
    std::array<Row,Count> counts{};
    // Freeze the route and the goal definitions of an accepted list. New
    // content must not reinterpret old progress or re-issue a reward.
    static constexpr uint8_t Edition=2;
    std::array<uint8_t,Count> accepted{};
    // -1 means the driver has completed the active list or has a legacy
    // contract. Completion is derived entirely from saved goal counters.
    int active=-1;
    Assignment Card(bool cop,int id) const
    {
        return Get(cop,id,accepted[id] ? accepted[id] : Edition);
    }
    static Assignment Get(bool cop,int id,int edition=Edition)
    {
        constexpr int routes[2][Chapters][Choices]={
            {{1,2,3},{19,28,25},{5,22,1},{3,4,19},{1,28,8},
             {20,23,26},{5,2,25},{19,4,8},{20,22,26},{3,23,20},
             {7,9,27},{20,2,26},{21,24,8},{5,29,27},{7,23,26},
             {21,24,27},{7,9,8},{21,29,27},{7,24,26},{6,6,6}},
            {{13,14,33},{30,36,13},{33,14,30},{13,36,33},{30,18,15},
             {31,37,15},{15,18,31},{13,37,34},{31,18,15},{34,37,31},
             {16,38,17},{34,39,16},{32,37,17},{16,38,34},{17,39,32},
             {32,38,17},{16,39,35},{32,38,17},{17,39,16},{35,35,35}}
        };
        using enum Objective;
        const int stage=id/Choices,branch=id%Choices;
        const int mission=routes[int(cop)][stage][branch];
        const Target medal{Medal,1};
        const Target peak{Peak,140+stage*7};
        const Target distance{Travel,1500+stage*500};
        const Target drift{Slide,50+stage*15};
        const Target nitro{Boost,2+stage/2};
        const Target pass{Overtake,1+stage/5};
        const Target gates{Gates,4+stage};
        const Target devices{Use,1+stage/4};
        const Target hits{Hit,1+stage/5};
        const Target evasion{Escape,1+stage/8};
        const Target bust{Arrest,1+stage/7};
        const Target pursued{Chase,12+stage*3};
        const Target race2[]={peak,nitro,gates,distance};
        const Target race3[]={nitro,drift,pass,peak};
        const Target pursuit2[]={devices,pursued,hits,evasion};
        const Target pursuit3[]={evasion,nitro,pursued,hits};
        const Target drive2[]={drift,distance,peak,pass};
        const Target drive3[]={distance,pass,drift,nitro};
        const Target patrol2[]={bust,devices,gates,hits};
        const Target patrol3[]={nitro,distance,bust,peak};
        const Target enforcer2[]={hits,bust,devices,pass};
        const Target enforcer3[]={bust,hits,peak,drift};
        const int i=stage%4;
        Assignment task{mission,{medal,race2[i],race3[i]},2500+stage*500};
        if(!cop && branch==1) task.goals={medal,pursuit2[i],pursuit3[i]};
        if(!cop && branch==2) task.goals={medal,drive2[i],drive3[i]};
        if(cop && branch==0) task.goals={medal,patrol2[i],patrol3[i]};
        if(cop && branch==2) task.goals={medal,enforcer2[i],enforcer3[i]};
        if(edition>=2)
        {
            const Target ram{Ram,1+stage/6},side{SideSlam,1+stage/9},power{NitroHit,1+stage/12};
            const Target clean{Clean,220+stage*45},fast{HighSpeed,3+stage};
            struct Theme { Target a,b; };
            const Theme racing[]={{peak,nitro},{gates,peak},{fast,nitro},{distance,fast},{gates,nitro}};
            const Theme pursuits[]={{devices,evasion},{ram,pursued},{hits,pursued},{pursued,evasion},{side,power}};
            const Theme driving[]={{drift,distance},{pass,clean},{drift,peak},{distance,pass},{clean,drift}};
            const Theme patrol[]={{bust,pursued},{devices,bust},{pursued,distance},{hits,bust},{bust,peak}};
            const Theme undercover[]={{clean,peak},{gates,clean},{fast,nitro},{distance,clean},{drift,clean}};
            const Theme enforcer[]={{ram,bust},{side,hits},{power,bust},{ram,devices},{side,power}};
            const auto& theme=(cop ? (branch==0 ? patrol : branch==1 ? undercover : enforcer) :
                                (branch==0 ? racing : branch==1 ? pursuits : driving))[stage%5];
            task.goals={medal,theme.a,theme.b};
        }
        if(stage==Chapters-1) task.reward+=13000;
        return task;
    }
    bool Done(bool cop,int id) const
    {
        if(id<0 || id>=Count) return false;
        const auto task=Card(cop,id);
        for(int i=0;i<3;++i) if(counts[id][i]<task.goals[i].amount) return false;
        return true;
    }
    int Completed(bool cop) const
    {
        int n=0;
        for(int i=0;i<Count;++i) n+=Done(cop,i);
        return n;
    }
    int Unlocked(bool cop) const
    {
        for(int n=0;n<Chapters-1;++n)
            if(!Done(cop,n*3) && !Done(cop,n*3+1) && !Done(cop,n*3+2)) return n;
        return Chapters-1;
    }
    bool Choose(bool cop,int id)
    {
        if(id<0 || id>=Count || id/Choices>Unlocked(cop) || Done(cop,id)) return false;
        if(!accepted[id]) accepted[id]=Edition;
        active=id;
        return true;
    }
    enum class Change { None, Goal, List };
    Change Report(bool cop,Objective kind,double value,int event=0)
    {
        if(active<0 || active>=Count || value<=0 || !std::isfinite(value)) return Change::None;
        const auto task=Card(cop,active);
        if(kind==Objective::Medal && event!=task.event) return Change::None;
        for(int i=0;i<3;++i)
        {
            const auto goal=task.goals[i];
            if(goal.kind!=kind) continue;
            auto& score=counts[active][i];
            if(score>=goal.amount) return Change::None;
            const double total=kind==Objective::Peak || kind==Objective::Clean ? std::max<double>(value,score) : score+value;
            score=float(std::min<double>(goal.amount,total));
            if(score<goal.amount) return Change::None;
            if(!Done(cop,active)) return Change::Goal;
            active=-1;
            return Change::List;
        }
        return Change::None;
    }
    bool Valid(bool cop) const
    {
        const int unlocked=Unlocked(cop);
        if(active< -1 || active>=Count || active/3>unlocked || Done(cop,active)) return false;
        for(int n=0;n<Count;++n)
        {
            if(accepted[n]>Edition || (n/3>unlocked && accepted[n])) return false;
            const auto task=Card(cop,n);
            for(int i=0;i<3;++i)
            {
                const auto v=counts[n][i];
                if(!std::isfinite(v) || v<0 || v>task.goals[i].amount || (n/3>unlocked && v>0)) return false;
            }
        }
        return true;
    }
};
}
