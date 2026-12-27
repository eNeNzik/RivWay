#pragma once
#include "Garage.h"
#include "RaceRoute.h"

namespace RivWay
{
enum class Event { Cruise, Race, Pursuit, Trial, Escape, Duel, Intercept, Response, Sweep };
struct Destination
{
    Event kind;
    Point start;
    double heading, metres;
    int gates, tier, gold, reward;
    bool ring=false;
    bool Police() const { return kind==Event::Intercept || kind==Event::Response || kind==Event::Sweep; }
    bool Available(bool cop) const { return kind==Event::Cruise || Police()==cop; }
    Lane Line() const
    {
        auto l=Lane::From(Nearest(start,-1,ring),heading);
        // At an exact junction use the arm facing the specified direction,
        // independent of the order in which the road index visits ties.
        if((l.Centre()-start).length()<.1 && (l.offset<.1 || l.Road().length-l.offset<.1))
        {
            Lane incoming=l;
            if(incoming.offset<.1) incoming.Reverse();
            const Point facing{std::cos(heading),std::sin(heading)};
            l=Lane{incoming.edge^1};
            for(int edge:incoming.Options())
            {
                const Lane option{edge};
                if((!ring || option.Road().route==0) && option.Dir().dot(facing)>l.Dir().dot(facing)) l=option;
            }
        }
        return l;
    }
};
constexpr Destination Events[]={
    {Event::Cruise,MapPosition(767,725),0,0,0,0,0,0},
    {Event::Race,MapPosition(887,676),0,2600,9,1,0,8000},
    {Event::Pursuit,MapPosition(105,609),-.45,4600,14,2,0,15000},
    {Event::Trial,MapPosition(340,191),0,1950,7,1,36,8000},
    {Event::Escape,MapPosition(1350,704),Pi,0,0,2,23,11000},
    {Event::Duel,MapPosition(1215,43),2.1,1750,1,1,0,6500,true},
    {Event::Pursuit,MapPosition(410,850),-.45,44500,54,3,0,55000,true},
    {Event::Race,MapPosition(758,54),2.7,6900,18,3,0,19000,true},
    {Event::Trial,MapPosition(502,473),-.5,3300,10,2,82,12000},
    {Event::Escape,MapPosition(249,126),2.8,0,0,3,30,16000,true},
    {Event::Cruise,MapPosition(400,191),0,0,0,0,0,0},
    {Event::Cruise,MapPosition(1193,177),-.4,0,0,0,0,0},
    {Event::Cruise,MapPosition(90,618),-.5,0,0,0,0,0},
    {Event::Intercept,MapPosition(875,678),0,3600,10,1,38,9500},
    {Event::Response,MapPosition(455,718),-.4,2360,8,1,55,8500},
    {Event::Sweep,MapPosition(1353,353),0,4400,14,2,0,16000},
    {Event::Intercept,MapPosition(471,54),Pi,4900,15,3,55,17500,true},
    {Event::Sweep,MapPosition(748,788),0,8200,21,3,0,25000,true},
    {Event::Response,MapPosition(1156,99),Pi,3950,12,2,98,14000,true},
    // Indices 0..18 are permanent save keys, so new routes only append.
    {Event::Race,MapPosition(244,712),.3,2950,10,1,0,8500},
    {Event::Race,MapPosition(1302,829),-1.5,4850,14,2,0,14000},
    {Event::Race,MapPosition(1507,446),-2,10800,26,3,0,26000,true},
    {Event::Pursuit,MapPosition(1101,718),3.1,3200,10,1,0,10500},
    {Event::Pursuit,MapPosition(617,94),2.35,5300,15,2,0,16500,true},
    {Event::Pursuit,MapPosition(1263,892),-1.3,9400,24,3,0,27000,true},
    {Event::Trial,MapPosition(1160,627),3.12,2450,8,1,48,8500},
    {Event::Trial,MapPosition(902,495),-1.61,3700,11,2,78,14000},
    {Event::Trial,MapPosition(340,276),1.9,4650,18,3,132,20500},
    {Event::Escape,MapPosition(184,776),.5,0,0,1,32,9000,true},
    {Event::Escape,MapPosition(1309,361),3.1,0,0,3,22,18000},
    {Event::Intercept,MapPosition(592,664),.2,3300,10,1,43,9000},
    {Event::Intercept,MapPosition(1385,543),-2.0,5100,13,2,46,13500},
    {Event::Intercept,MapPosition(959,726),-1.9,6800,17,3,50,19500},
    {Event::Sweep,MapPosition(861,654),-2.7,3800,12,1,0,11000},
    {Event::Sweep,MapPosition(96,205),2.35,6200,17,2,0,17500,true},
    {Event::Sweep,MapPosition(1481,632),-2,12800,27,3,0,32000,true},
    {Event::Response,MapPosition(998,389),.2,2400,7,1,55,8500},
    {Event::Response,MapPosition(1435,671),3.1,4100,12,2,86,12500},
    {Event::Response,MapPosition(298,95),-.5,6500,17,3,165,20000,true},
    {Event::Response,MapPosition(254,484),-.1,5200,20,3,148,21000}
};
constexpr int EventCount=sizeof(Events)/sizeof(Destination);
static_assert(EventCount<=RecordCount);
struct RoadStop
{
    Lane lane;
    int garage=-1;
    Point Centre() const { return lane.Centre(); }
    bool OnLevel(const Car& c) const { return lane.Road().main()==c.mainRoad || DeckRise(Centre())<=4; }
};
constexpr int GarageCount=4,StationCount=20;
inline const std::array<RoadStop,GarageCount+StationCount>& Roadside()
{
    // Fixed locations shared by race sessions, free roam, host and visitor.
    // Survey each approach once and avoid siting a canopy inside a tunnel,
    // on an interchange or across the exit of a junction.
    static const auto places=[] {
        std::array<RoadStop,GarageCount+StationCount> all;
        int n=0;
        for(int id:{0,10,11,12}) all[n++]={Events[id].Line(),id};
        const std::pair<int,int> sites[]={
            {6,600},{6,4750},{6,9200},{6,13500},{6,17800},{6,21700},
            {6,26300},{6,30900},{6,35100},{6,39500},{6,43300},
            {1,680},{2,1350},{3,2400},{8,980},{15,980},{25,1050},
            {26,1550},{37,1400},{14,950}};
        static_assert(sizeof(sites)/sizeof(sites[0])==StationCount);
        for(const auto& [base,distance]:sites)
        {
            auto l=Events[base].Line().Ahead(distance);
            for(int j=0;j<95;++j)
            {
                bool good=!l.Road().tunnel() && !l.Road().carriageway() &&
                    !l.Ahead(19).Road().tunnel() && !l.Ahead(-19).Road().tunnel() &&
                    Nearest(l.Centre(),l.Road().route).distance>41;
                for(int i=0;i<n;++i)
                    if((l.Centre()-all[i].Centre()).length()<410) good=false;
                if(good) break;
                l.Advance(16);
            }
            all[n++]={l,-1};
        }
        return all;
    }();
    return places;
}
inline int NearbyGarage(const Car& car,double range=42)
{
    int result=-1;
    for(const auto& stop:Roadside())
        if(stop.garage>=0 && stop.OnLevel(car))
        {
            const auto distance=(stop.Centre()-Point{car.x,car.y}).length();
            if(distance<range) { range=distance; result=stop.garage; }
        }
    return result;
}
constexpr int CivilCount=16, RivalCount=5, UnitCount=4, BotCount=CivilCount+RivalCount+UnitCount;
constexpr double CivilMax=72/3.6;
enum class Role { Civilian, Racer, Patrol, Interceptor, Enforcer };
struct Motorist
{
    Role role=Role::Civilian;
    Lane lane;
    Car body;
    int model=0,paint=0;
    // Ambient patrols may pursue an AI racer independently of player heat.
    int quarry=-1;
    bool active=false, competitor=false, chasing=false, finished=false, passed=false;
    double progress=0,lateral=0,preferred=0,goal=0,cruise=0,health=100;
    double impact=0,stun=0,tech=0,lock=0,decision=0,held=0,retired=0;
    bool Cop() const { return role!=Role::Racer && role!=Role::Civilian; }
    bool Responding() const { return chasing || quarry>=0; }
    Point Pos() const { return {body.x,body.y}; }
};
enum class Notice
{
    None, Start, Gate, Legacy, Zone, Repaired, NearMiss, Drift, Speed, Police, Reinforced, Lost,
    Escaped, EmpWarning, EmpHit, TechHit, Pulse, Turbo, Shield, Jammed, Mine, Spikes, Empty, NoTarget,
    Wrecked, Busted, Arrest, Penalty, Reset, TargetLost, Disabled, Denied, Cooldown, Siren,
    Ram, SideSlam, NitroRam, NitroSide
};
enum class Phase { Drive, Intro, Running, Results };
struct Reward
{
    int medal=0, place=0, payout=0, lost=0;
    double seconds=0;
    bool record=false, busted=false;
};
struct Trap
{
    Point pos;
    double remaining=0;
    int level=0;
    bool main=false,spikes=false;
};
struct CrashShot
{
    static constexpr double Duration=3.05;
    double remaining=0,force=0,side=1,immunity=0;
    bool Active() const { return remaining>0; }
    double Time() const { return Duration-remaining; }
};

class RoadSession
{
    friend struct SaveBlob;
    friend struct Convoy;
    unsigned seed=19551;
    unsigned Random() { seed=seed*1664525u+1013904223u; return seed>>8; }
    double unit() { return double(Random()%10000)/10000.; }
    double refillDelay=0,impact=0,spawnDelay=0,drift=0,fast=0,pursuitClock=0;
    double zoneDelay=0,zoneTime=0,zoneDistance=0,serviceDelay=0,empDelay=0;
    int zone=-1;
    bool rail=false;
    Point previous;
    void Spawn(int i,Lane lane,double lateral,double speed,bool rival=false);
    void FillRoad(const Car& player,bool initial);
    void Think(int i,const Car& player);
    void Patrol(int i);
    void MoveTraffic(double dt,const Car& player);
    void Shift(Motorist& bot,Point separation,Point impulse,double rotation=0);
    void SeparateTraffic(double dt);
    void Collision(double dt,Car& player);
    void BeginCrash(Car& player,double energy,double side,bool outside=false);
    void EndCrash(Car& player);
    void Mark(int id);
    void TrackTargets(double dt,Point p,bool main);
    void CopAI(double dt,Car& player);
    void HeatUp();
    void Damage(double amount);
    void Hit(int i,double amount,double seconds);
    void Track(Objective goal,double number=1);
    void Service(const Car& player);
    void Awards(double dt,const Car& player);
    void Finish(bool busted=false,bool failure=false);
    void Refill();
    void Say(Notice what,int value=0,double duration=2);
    void Award(int amount,Notice why);
public:
    Profile profile;
    std::array<Motorist,BotCount> bots{};
    RaceRoute route;
    Phase phase=Phase::Drive;
    Reward result;
    CrashShot crash;
    int suspects=0;
    double lostContact=0;
    int event=0,cleared=0,grid=0,busts=0;
    double clock=0,elapsed=0,countdown=0,penalty=0,progress=0;
    double health=0,nitro=0,hitFlash=0,pulse=0,turbo=0,shield=0,jammer=0,disabled=0;
    int heat=0,multiplier=1,unbanked=0;
    bool boosting=false,pursuit=false,dirty=false;
    double lockOn=0,escape=0,arrest=0,grace=0;
    std::array<int,2> ammo{};
    std::array<double,2> cooldown{};
    std::array<Trap,6> traps{};
    Notice notice=Notice::None;
    int value=0;
    // The real game advances its generator between runs. Test drivers seed it
    // once per scenario so a report can be replayed in isolation.
    void SetSeed(unsigned initial) { seed=initial; }
    double noticeTime=0,awardTime=0;
    int lastAward=0;
    double taskTime=0,cleanMetres=0;
    int listPrize=0;
    double ServiceWait() const { return serviceDelay; }
    double DriftMetres() const { return drift; }
    Notice bonus=Notice::None;
    const Destination& Mission() const { return Events[event]; }
    Event Kind() const { return Mission().kind; }
    bool Racing() const { return Kind()==Event::Race || Kind()==Event::Duel || Kind()==Event::Pursuit; }
    bool RacePolice() const { return Kind()==Event::Intercept || Kind()==Event::Sweep; }
    int Position() const;
    bool Siren(const Car& player);
    bool Suspect(int id) const
    {
        return id>=CivilCount && id<CivilCount+RivalCount && (suspects&(1<<(id-CivilCount)));
    }
    int Suspects() const;
    int ActivePolice() const;
    int NearbyRival(const Car& player,double range) const;
    int NearbyEvent(const Car& player,double range) const;
    void Begin(int id,Car& player,bool rolling=false);
    void Cruise(Car& player);
    void Recover(Car& player);
    void Bank();
    void Activate(int which,const Car& player);
    Tuning Controls(double dt,bool nitrous,int gas,const Tuning& base);
    void Drive(Car& player,double dt,int gas,double steering,bool brake,bool nitrous,const Tuning& base,bool handbrake=false);
    void Tick(double dt,Car& player);
};
}
