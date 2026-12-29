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
    // The map pin is a suggestion. Results anywhere in this discipline
    // count, including higher difficulties and better medals.
    int minimumMedal=1;
    bool Accepts(int course,int medal) const;
};
struct Speedlist
{
    static constexpr int Chapters=20, Choices=3, Count=Choices*Chapters;
    using Row=std::array<float,3>;
    std::array<Row,Count> counts{};
    // Freeze the route and the goal definitions of an accepted list. New
    // content must not reinterpret old progress or re-issue a reward.
    static constexpr uint8_t Edition=5;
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
        // Branches favour sprint / pursuit / technique and patrol /
        // response / sweep. Every course is featured in at least one list.
        constexpr int island[2][Chapters][Choices]={
            {{1,2,3},{19,28,25},{5,22,66},{52,73,67},{79,59,52},
             {53,74,25},{80,60,8},{20,4,26},{54,23,68},{81,61,69},
             {55,75,70},{82,62,76},{56,29,27},{7,9,71},{83,24,53},
             {21,77,72},{84,63,78},{57,64,27},{58,65,71},{6,6,6}},
            {{13,14,33},{30,36,106},{85,96,107},{86,97,108},{87,98,33},
             {13,14,106},{31,18,15},{88,37,34},{89,99,109},{90,100,110},
             {91,101,111},{31,102,112},{32,38,17},{16,39,113},{92,103,114},
             {93,104,115},{94,105,17},{95,39,113},{16,105,115},{35,35,35}}
        };
        using enum Objective;
        const int stage=id/Choices,branch=id%Choices;
        const int mission=(edition>=3 ? island : routes)[int(cop)][stage][branch];
        const Target medal{Medal,1};
        const Target peak{Peak,140+stage*7};
        const Target distance{Travel,1500+stage*500};
        const Target drift{Slide,50+stage*15};
        const Target nitro{Boost,2+stage/2};
        const Target pass{Overtake,1+stage/5};
        const Target gates{Gates,4+stage};
        const Target passes{Overtake,1+stage/4};
        const Target hits{HighSpeed,1+stage/5};
        const Target evasion{Escape,1+stage/8};
        const Target bust{Arrest,1+stage/7};
        const Target pursued{Chase,12+stage*3};
        const Target race2[]={peak,nitro,gates,distance};
        const Target race3[]={nitro,drift,pass,peak};
        const Target pursuit2[]={passes,pursued,hits,evasion};
        const Target pursuit3[]={evasion,nitro,pursued,hits};
        const Target drive2[]={drift,distance,peak,pass};
        const Target drive3[]={distance,pass,drift,nitro};
        const Target patrol2[]={bust,passes,gates,hits};
        const Target patrol3[]={nitro,distance,bust,peak};
        const Target enforcer2[]={hits,bust,passes,pass};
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
            const Theme pursuits[]={{passes,evasion},{ram,pursued},{hits,pursued},{pursued,evasion},{side,power}};
            const Theme driving[]={{drift,distance},{pass,clean},{drift,peak},{distance,pass},{clean,drift}};
            const Theme patrol[]={{bust,pursued},{passes,bust},{pursued,distance},{hits,bust},{bust,peak}};
            const Theme undercover[]={{clean,peak},{gates,clean},{fast,nitro},{distance,clean},{drift,clean}};
            const Theme enforcer[]={{ram,bust},{side,hits},{power,bust},{ram,passes},{side,power}};
            const auto& theme=(cop ? (branch==0 ? patrol : branch==1 ? undercover : enforcer) :
                                (branch==0 ? racing : branch==1 ? pursuits : driving))[stage%5];
            task.goals={medal,theme.a,theme.b};
        }
        if(edition>=4)
        {
            // Rank 1–6: easy, 7–13: medium, 14–20: hard. Keep the route
            // ID out of the score so replays and other sites count equally.
            constexpr int suggestions[2][Chapters][Choices]={
                {{1,22,3},{79,28,25},{19,59,66},{52,73,67},{5,60,3},{53,74,25},
                 {20,2,8},{81,4,26},{54,23,68},{55,75,69},{82,61,70},{56,76,8},{20,62,26},
                 {7,24,27},{83,9,71},{57,63,72},{21,77,27},{84,64,71},{58,78,72},{21,65,27}},
                {{13,33,14},{30,106,36},{85,107,96},{86,108,97},{87,33,98},{30,106,14},
                 {31,15,18},{88,34,37},{89,109,99},{90,110,100},{91,111,101},{31,112,102},{88,34,18},
                 {16,17,38},{32,35,39},{92,113,103},{93,114,104},{94,115,105},{95,17,38},{32,35,39}}
            };
            task.event=suggestions[int(cop)][stage][branch];
            constexpr int medals[Chapters]={1,1,1,2,2,3, 1,1,1,2,2,2,3, 1,2,2,2,3,3,3};
            constexpr int repeats[Chapters]={1,1,2,1,2,1, 1,2,3,1,2,3,1, 2,1,2,3,1,2,3};
            task.minimumMedal=medals[stage];
            const Target results{Medal,repeats[stage]};
            const Target ram{Ram,1+stage/6},side{SideSlam,1+stage/9},power{NitroHit,1+stage/12};
            const Target clean{Clean,220+stage*45},fast{HighSpeed,3+stage};
            struct Pair { Target a,b; };
            const Pair race[]={{peak,nitro},{distance,peak},{fast,gates},{clean,fast},{gates,nitro}};
            const Pair patrol[]={{bust,pursued},{passes,bust},{pursued,distance},{fast,bust},{bust,peak}};
            const Pair chase[]={{pursued,nitro},{ram,pursued},{fast,evasion},{pursued,evasion},{side,power}};
            const Pair support[]={{ram,bust},{side,fast},{power,bust},{ram,passes},{side,power}};
            const Pair solo[]={{clean,peak},{drift,distance},{fast,drift},{distance,clean},{drift,nitro}};
            const auto pair=(branch==0 ? (cop ? patrol : race) : branch==1 ? (cop ? support : chase) : solo)[stage%5];
            task.goals={results,pair.a,pair.b};
            if(branch==2 && stage%3==0)
                task.goals={drift,clean,stage%2 ? pass : distance};
        }
        if(edition>=5 && branch==2)
        {
            for(auto& goal:task.goals)
            {
                if(goal.kind==Medal) continue;
                if(goal.kind==Peak) goal.amount+=10;
                else goal.amount+=(goal.amount+3)/4;
            }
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
    Change Report(bool cop,Objective kind,double value,int event=0,int medal=0)
    {
        if(active<0 || active>=Count || value<=0 || !std::isfinite(value)) return Change::None;
        const auto task=Card(cop,active);
        if(kind==Objective::Medal && !task.Accepts(event,medal)) return Change::None;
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
