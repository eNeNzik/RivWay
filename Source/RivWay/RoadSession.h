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
    // Keep the surveyed checkpoint spacing and extend the run along the
    // same road. A duel has just its finish, and escapes have no route.
    static constexpr int DistanceFactor=3;
    constexpr Destination(Event type,Point origin,double bearing,double length,int count,int level,int target,int payout,bool loop=false)
        : kind(type),start(origin),heading(bearing),metres(length*DistanceFactor),
          gates(count>1 ? count*DistanceFactor : count),tier(level),
          gold(count ? target*DistanceFactor : target),reward(payout),ring(loop) {}
    constexpr bool Police() const { return kind==Event::Intercept || kind==Event::Response || kind==Event::Sweep; }
    bool Available(bool cop) const { return kind==Event::Cruise || Police()==cop; }
    double ImpactPenalty() const { return kind==Event::Response ? .5*tier : 0.; }
    double GoldTime() const { return kind==Event::Response ? gold*(1.2-.1*tier) : gold; }
    double TimeLimit() const { return GoldTime()*1.65; }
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
constexpr Destination District(int index)
{
    const auto& site=Hideouts[index];
    return {Event::Cruise,MapPosition(site.x,site.y),site.heading,0,0,0,0,0};
}
constexpr Destination Events[]={
    District(0),
    {Event::Race,MapPosition(887,676),0,2600,9,1,0,8000},
    {Event::Pursuit,MapPosition(105,609),-.45,4600,14,2,0,15000},
    {Event::Trial,MapPosition(340,191),0,1950,7,1,36,8000},
    {Event::Escape,MapPosition(1350,704),Pi,0,0,2,23,11000},
    {Event::Race,MapPosition(1215,43),2.1,1750,6,1,0,6500,true},
    {Event::Pursuit,MapPosition(410,850),-.45,44500,54,3,0,55000,true},
    {Event::Race,MapPosition(758,54),2.7,6900,18,3,0,19000,true},
    {Event::Trial,MapPosition(502,473),-.5,3300,10,2,82,12000},
    {Event::Escape,MapPosition(249,126),2.8,0,0,3,30,16000,true},
    District(1),
    District(2),
    District(3),
    {Event::Intercept,MapPosition(875,678),0,3600,10,1,38,9500},
    {Event::Response,MapPosition(455,718),-.4,2360,8,1,55,8500},
    {Event::Sweep,MapPosition(1353,353),0,4400,14,2,0,16000},
    {Event::Intercept,MapPosition(471,54),Pi,4900,15,3,55,17500,true},
    {Event::Sweep,MapPosition(748,788),0,8200,21,3,0,25000,true},
    {Event::Response,MapPosition(1156,99),Pi,3950,12,2,98,14000,true},
    // Event indices are permanent save keys, so new routes only append.
    {Event::Race,MapPosition(244,712),.3,2950,10,1,0,8500},
    {Event::Race,MapPosition(1302,829),-1.5,4850,14,2,0,14000},
    {Event::Race,MapPosition(1507,446),-2,10800,26,3,0,26000,true},
    {Event::Pursuit,MapPosition(1101,718),3.1,3200,10,1,0,10500},
    {Event::Pursuit,MapPosition(617,94),2.35,5300,15,2,0,16500,true},
    {Event::Pursuit,MapPosition(1263,892),-1.3,9400,24,3,0,27000,true},
    {Event::Trial,MapPosition(1160,627),3.12,2450,8,1,48,8500},
    {Event::Trial,MapPosition(902,495),-1.61,3700,11,2,84,14000},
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
    {Event::Response,MapPosition(254,484),-.1,5200,20,3,148,21000},

    // 40 — additional hideouts
    District(4),
    District(5),
    District(6),
    District(7),
    District(8),
    District(9),
    District(10),
    District(11),
    District(12),
    District(13),
    District(14),
    District(15),

    // 52 — Race
    {Event::Race,MapPosition(277.804,275.36),0.3625,2850,10,1,0,11000},
    {Event::Race,MapPosition(860.042,303.532),-0.7613,3700,13,1,0,12000},
    {Event::Race,MapPosition(310.039,515.566),-0.5155,4960,16,2,0,16500},
    {Event::Race,MapPosition(1110.856,419.176),-0.1826,5900,18,2,0,18000},
    {Event::Race,MapPosition(588.778,313.226),1.6101,7300,21,2,0,20000},
    {Event::Race,MapPosition(1303.065,53.899),-1.9702,9450,26,3,0,26000},
    {Event::Race,MapPosition(518.196,852.632),0.723,14300,33,3,0,33500},

    // 59 — Pursuit
    {Event::Pursuit,MapPosition(425.977,337.511),-0.015,2720,10,1,0,12000},
    {Event::Pursuit,MapPosition(1288.965,456.404),-2.9512,3650,12,1,0,13500},
    {Event::Pursuit,MapPosition(781.653,637.222),-0.0687,4310,14,2,0,17000},
    {Event::Pursuit,MapPosition(842.091,821.669),0.3408,6050,19,2,0,19500},
    {Event::Pursuit,MapPosition(1422.536,300.338),-0.9383,8070,23,3,0,25500},
    {Event::Pursuit,MapPosition(1039.152,289.412),-0.0171,11100,28,3,0,30000},
    {Event::Pursuit,MapPosition(190.8,117.841),2.928,15500,35,3,0,37000},

    // 66 — Trial
    {Event::Trial,MapPosition(524.021,235.057),-0.789,1870,7,1,38,9000},
    {Event::Trial,MapPosition(1380.81,424.569),-1.4202,2400,8,1,49,10000},
    {Event::Trial,MapPosition(704.688,716.385),-2.8184,3200,11,2,57,13500},
    {Event::Trial,MapPosition(843.742,149.965),0.4707,4400,14,2,67,15500},
    {Event::Trial,MapPosition(1364.224,151.117),-2.6611,5420,17,2,92,17000},
    {Event::Trial,MapPosition(691.117,88.012),-0.8528,6780,20,3,114,21500},
    {Event::Trial,MapPosition(263.724,825.22),-0.202,8920,25,3,141,25000},

    // 73 — Escape
    {Event::Escape,MapPosition(988.834,108.05),-1.355,0,0,1,30,8500},
    {Event::Escape,MapPosition(1291.657,136.003),3.1245,0,0,1,32,8500},
    {Event::Escape,MapPosition(176.908,657.051),1.3995,0,0,2,31,11000},
    {Event::Escape,MapPosition(75.038,348.491),-0.1753,0,0,2,27,11000},
    {Event::Escape,MapPosition(330.137,380.967),-0.3066,0,0,3,26,13500},
    {Event::Escape,MapPosition(1342.427,619.839),2.8665,0,0,3,28,13500},

    // Keep existing career pin numbers. Duels now originate on the road.
    {Event::Race,MapPosition(377.393,106.043),-0.7531,1520,5,1,0,9000},
    {Event::Race,MapPosition(954.493,573.148),-1.6424,2080,7,1,0,10000},
    {Event::Race,MapPosition(1168.866,397.637),-0.4581,2760,9,2,0,13500},
    {Event::Race,MapPosition(667.182,594.617),0.1491,3020,10,2,0,14000},
    {Event::Race,MapPosition(75.388,673.853),-2.7189,3630,12,3,0,17000},
    {Event::Race,MapPosition(1436.688,583.314),3.0038,4980,16,3,0,19500},

    // 85 — Intercept
    {Event::Intercept,MapPosition(909.015,613.113),3.0885,3180,11,1,40,11500},
    {Event::Intercept,MapPosition(193.234,599.251),2.1533,3520,12,1,42,12000},
    {Event::Intercept,MapPosition(671.984,497.031),-0.7303,3870,13,1,44,13000},
    {Event::Intercept,MapPosition(690.741,654.827),2.5809,4320,14,2,43,16000},
    {Event::Intercept,MapPosition(368.582,48.339),-0.9416,4900,16,2,45,17000},
    {Event::Intercept,MapPosition(150.074,262.685),0.238,5360,17,2,47,17500},
    {Event::Intercept,MapPosition(676.937,777.538),-0.184,5800,18,2,43,18000},
    {Event::Intercept,MapPosition(523.254,353.042),0.6081,6550,20,3,48,22000},
    {Event::Intercept,MapPosition(852.227,82.635),0.5029,7140,21,3,50,22500},
    {Event::Intercept,MapPosition(980.804,324.755),-1.5,8280,23,3,46,24500},
    {Event::Intercept,MapPosition(123.171,704.201),-1.7885,9900,26,3,48,27000},

    // 96 — Response
    {Event::Response,MapPosition(937.321,448.193),2.8219,2070,7,1,53,9500},
    {Event::Response,MapPosition(1225.224,371.687),-0.3406,2570,9,1,61,10000},
    {Event::Response,MapPosition(828.869,718.948),2.8349,3050,11,1,67,11000},
    {Event::Response,MapPosition(883.113,191.839),1.1089,3570,12,2,62,14000},
    {Event::Response,MapPosition(314.797,794.802),-1.537,4390,14,2,82,15500},
    {Event::Response,MapPosition(1002.753,619.727),0.3613,4970,16,2,86,16500},
    {Event::Response,MapPosition(1418.906,198.57),-2.1968,5690,18,2,102,17500},
    {Event::Response,MapPosition(602.689,735.981),-2.1752,6330,19,3,117,21000},
    {Event::Response,MapPosition(977.164,871.551),-2.1005,7520,22,3,122,22500},
    {Event::Response,MapPosition(1496.072,319.827),1.0595,10600,28,3,188,27500},

    // 106 — Sweep
    {Event::Sweep,MapPosition(1013.939,546.667),-0.8251,3520,12,1,0,13500},
    {Event::Sweep,MapPosition(1028.853,699.433),0.5515,4290,14,1,0,14500},
    {Event::Sweep,MapPosition(1051.911,412.255),0.3766,4950,16,1,0,15500},
    {Event::Sweep,MapPosition(618.379,399.465),0.0443,5400,17,2,0,19000},
    {Event::Sweep,MapPosition(385.155,397.73),-3.1223,6020,18,2,0,20000},
    {Event::Sweep,MapPosition(1015.539,198.422),-0.3484,7280,21,2,0,21500},
    {Event::Sweep,MapPosition(1180.293,867.067),0.806,7940,23,2,0,23000},
    {Event::Sweep,MapPosition(314.661,857.39),1.3919,9200,25,3,0,27000},
    {Event::Sweep,MapPosition(520.992,105.337),0.8292,11300,29,3,0,30500},
    {Event::Sweep,MapPosition(44.279,474.554),-0.2447,14800,34,3,0,36000}
};
constexpr int EventCount=sizeof(Events)/sizeof(Destination);
static_assert(EventCount==RecordCount);
inline bool Assignment::Accepts(int course,int medal) const
{
    return course>0 && course<EventCount && medal>=minimumMedal &&
        Events[course].kind==Events[event].kind && Events[course].tier>=Events[event].tier;
}
constexpr int EventTotal(bool police)
{
    int count=0;
    for(const auto& e:Events)
        if(e.kind!=Event::Cruise && e.Police()==police) ++count;
    return count;
}
constexpr int RecordsPerPage=8;
constexpr int RecordPages(bool police) { return (EventTotal(police)+RecordsPerPage-1)/RecordsPerPage; }
// A district owns two independent entrances. Keep the original cruise
// key for saves, contracts and GPS while changing the spawn with the role.
inline int Precinct(int key)
{
    for(int n=0;n<int(std::size(PolicePosts));++n) if(PolicePosts[n].key==key) return n+1;
    return 0;
}
inline const Lane& StartLine(int id,bool police=false)
{
    static const auto lanes=[] {
        std::array<Lane,EventCount> out;
        for(int i=0;i<EventCount;++i) out[i]=Events[i].Line();
        return out;
    }();
    if(!police || Events[id].kind!=Event::Cruise) return lanes[id];
    static const auto patrol=[] {
        auto out=lanes;
        for(const auto& post:PolicePosts)
            out[post.key]=Lane::From(Nearest(MapPosition(post.x,post.y)),post.heading);
        return out;
    }();
    return patrol[id];
}
struct RoadStop
{
    Lane lane;
    int garage=-1;
    const ServiceBay* bay=nullptr;
    Point Centre() const { return bay ? bay->Pump() : lane.Centre(); }
    static constexpr double PumpHalfLength=6.5,PumpHalfWidth=3.9;
    bool AtPump(const Car& car) const
    {
        const Point offset=Point{car.x,car.y}-Centre();
        return bay && OnLevel(car) && std::abs(offset.dot(bay->forward))<=PumpHalfLength
            && std::abs(offset.dot(bay->forward.normal()))<=PumpHalfWidth;
    }
    bool Entered(Point before,const Car& car) const
    {
        if(!bay || !OnLevel(car)) return false;
        // Clip the entire travelled segment to the clear space below the
        // canopy. A fast traversal in either direction can span the trigger.
        const Point delta=Point{car.x,car.y}-before;
        const double len2=delta.dot(delta);
        if(len2<1.e-10 || len2>1600) return false;
        double first=0,last=1;
        auto clip=[&](Point axis,double half)
        {
            const double start=(before-Centre()).dot(axis),step=delta.dot(axis);
            if(std::abs(step)<1.e-8) return std::abs(start)<=half;
            const double mid=-start/step,span=half/std::abs(step);
            first=std::max(first,mid-span);
            last=std::min(last,mid+span);
            return first<=last;
        };
        return clip(bay->forward,PumpHalfLength) && clip(bay->forward.normal(),PumpHalfWidth);
    }
    bool OnLevel(const Car& c) const { return lane.Road().main()==c.mainRoad || DeckRise(Centre())<=4; }
};
constexpr int GarageCount=EventCount-EventTotal(false)-EventTotal(true);
static_assert(GarageCount==16 && EventTotal(false)==53 && EventTotal(true)==47);
static_assert(std::size(PolicePosts)==GarageCount);
inline const std::array<RoadStop,GarageCount+StationCount>& Roadside(bool police=false)
{
    // Fixed locations shared by race sessions, free roam, host and visitor.
    // Survey each approach once and avoid siting a canopy inside a tunnel,
    // on an interchange or across the exit of a junction.
    auto build=[](bool patrol) {
        std::array<RoadStop,GarageCount+StationCount> all;
        int n=0;
        for(int id=0;id<EventCount;++id)
            if(Events[id].kind==Event::Cruise) all[n++]={StartLine(id,patrol),id};
        for(const auto& bay:ServiceBays())
            all[n++]={Lane::From(Nearest(bay.origin),bay.forward.heading()),-1,&bay};
        return all;
    };
    static const auto places=build(false),units=build(true);
    return police ? units : places;
}
inline int NearbyGarage(const Car& car,double range=42,bool police=false)
{
    int result=-1;
    for(const auto& stop:Roadside(police))
        if(stop.garage>=0 && stop.OnLevel(car))
        {
            const auto distance=(stop.Centre()-Point{car.x,car.y}).length();
            if(distance<range) { range=distance; result=stop.garage; }
        }
    return result;
}
constexpr int CivilCount=16, RivalCount=5, UnitCount=4, BotCount=CivilCount+RivalCount+UnitCount;
constexpr double CivilMax=72/3.6;
constexpr double TrafficReverse=2.55;
enum class Role { Civilian, Racer, Patrol, Interceptor, Enforcer };
struct Motorist
{
    Role role=Role::Civilian;
    Lane lane;
    Car body;
    int model=0,paint=0;
    // Ambient patrols may pursue an AI racer independently of player heat.
    int quarry=-1;
    // Transient visual memory. Once sight is lost a patrol drives towards
    // this observation, never the target's hidden position.
    Point seen{},seenVelocity{},pursuitAim{};
    bool freePursuit=false;
    double memory=0,caution=0;
    bool arrested=false,intervening=false;
    // One second of reserved time keeps the cold chassis in the traffic pool.
    static constexpr double FireSeconds=15.;
    static constexpr double WreckSpeed=28.; // passive slide only, m/s
    bool Retained() const { return !active && retired>0 && (arrested || health<=0); }
    bool Impounded() const { return Retained() && arrested; }
    bool Wreck() const { return Retained() && !arrested; }
    double FireLeft() const { return Wreck() ? Limit(retired-1.,0.,FireSeconds) : 0.; }
    // Signed escape line in the lane and remaining reverse time.
    double backOut=0,exitLine=0;
    bool active=false, competitor=false, chasing=false, finished=false, passed=false;
    double progress=0,lateral=0,preferred=0,goal=0,cruise=0,health=100;
    double impact=0,stun=0,upgradeFloor=0,lock=0,decision=0,held=0,retired=0;
    // Tactical decisions survive a save/restore mid-overtake, including the
    // reason to stay out until the rear bumper is clear of the obstacle.
    double nitro=0;
    float recharge=0,waiting=0,commit=0,grade=0;
    bool boosting=false,queued=false,emergency=false;
    Performance TunedSpecs(const Setup& baseline) const
    {
        if(upgradeFloor<=0) return BuildPerformance(model,baseline);
        auto setup=baseline;
        for(auto& level:setup.levels) level=std::max(level,int(upgradeFloor));
        return BuildPerformance(model,setup);
    }
    Performance Specs(const Profile& driver) const
    {
        // Civil meshes have no garage entry. Use the driver's performance
        // profile and constrain the driver behaviour in traffic instead.
        if(model<CarCount) return TunedSpecs(driver.Current());
        auto performance=driver.Specs();
        performance.tune.axle=AxleSpacing(model);
        return performance;
    }
    int strips=2,waves=2;
    double deviceDelay=0;
    bool guestTarget=false;
    // Up to four distant civilian slots can bring in the second patrol
    // when two players separate. No in-view car changes its identity.
    static bool Reserve(int i) { return i>=CivilCount-UnitCount && i<CivilCount; }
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
    // Two dispatch areas, each with two manual launchers, a gate, a
    // parked cruiser, an air drop, an aircraft and a blockade strip.
    static constexpr int Area=7, Count=22, ParkedModel=FirstCar(true);
    static bool Aircraft(int i) { return i<2*Area && i%Area==5; }
    static bool Cruiser(int i) { return i<2*Area && i%Area==3; }
    static bool Barrier(int i) { return i<2*Area && i%Area==2; }
    Point velocity{};
    double lift=0,rise=0,yaw=0,spin=0,width=1,armour=240;
    bool loose=false,departing=false,airdrop=false;
    // Host terrain preview retained between flight-planning ticks.
    double probeTime=0,flightFloor=0,flightTurn=0;
    Point flightAim{},hover{},airSpeed{};
    double cruiseBlend=0;
    bool acquired=false;
    double Radius() const { return (spikes ? 2. : 1.85)*width; }
    double Age() const { return 30.-remaining; }
    double Extension() const
    {
        return Smooth(Limit((Age()-(airdrop?.27:.0))/.46,0.,1.))*Smooth(Limit((remaining-.24)/.68,0.,1.));
    }
    bool Armed() const { return remaining>1. && Age()>=(airdrop?.75:.24); }
    static constexpr int Crewed=2;
    Car Parked() const
    {
        Car c;
        c.x=pos.x; c.y=pos.y; c.mainRoad=main; c.heading=std::remainder(Axis().heading()+Pi*.5+yaw,2.*Pi);
        return c;
    }
    int Wheels(const Car& c,int model,double dt) const
    {
        if(!Armed()) return 0;
        const Point delta=Point{c.x,c.y}-pos;
        if(delta.dot(delta)>std::pow(5.+std::abs(c.speed)*dt,2) ||
           (c.mainRoad!=main && DeckRise(pos)>3.1)) return 0;
        const Point axis=Axis(),nose{std::cos(c.heading),std::sin(c.heading)};
        const auto travel=c.Direction()*(dt*c.speed);
        int mask=0;
        for(int w=0;w<4;++w)
        {
            const Point offset=nose*(AxleSpacing(model)*(w<2?.5:-.5))+
                               nose.normal()*((model<CarCount ? Fleet[model].track : CivilFleet[model-CarCount].track)*(w%2?.5:-.5));
            // Clip each swept contact patch to the exposed rectangle, even
            // when the car has travelled completely past it in a single tick.
            double lo=0.,hi=1.;
            auto clip=[&](Point n,double half){
                const double x=(delta+offset).dot(n),v=travel.dot(n);
                if(std::abs(v)<1.e-6) return std::abs(x)<=half;
                const double a=(x-half)/v,b=(x+half)/v;
                lo=std::max(lo,std::min(a,b)); hi=std::min(hi,std::max(a,b));
                return lo<=hi;
            };
            if(clip(axis,.26) && clip(axis.normal(),Radius()*Extension()+.105)) mask|=1<<w;
        }
        return mask;
    }
    Point Axis() const
    {
        const auto d=DrivingRoad(pos,main).dir;
        return spikes && loose ? d*std::cos(yaw)+d.normal()*std::sin(yaw) : d;
    }
    // A loose gate uses the last second of its replicated life as a
    // fall timer. It remains collidable after it has landed.
    double Fallen() const { return loose ? Smooth((30.-remaining)/.36) : 0.; }
    Point PanelAxis() const
    {
        const auto d=Axis();
        return d*std::cos(yaw)+d.normal()*std::sin(yaw);
    }
    bool PanelHit(const Car& car,double dt) const
    {
        const auto forward=car.Direction(),axis=PanelAxis();
        const Point delta=Point{car.x,car.y}-pos;
        const Point sweep=(forward*car.speed-velocity)*dt;
        double low=0.,high=1.;
        for(auto n:{forward,forward.normal(),axis,axis.normal()})
        {
            const double extent=2.18*std::abs(n.dot(forward))+.94*std::abs(n.dot(forward.normal()))+
                (.19+.38*Fallen())*std::abs(n.dot(axis))+Radius()*std::abs(n.dot(axis.normal()));
            const double d=delta.dot(n),v=sweep.dot(n);
            if(std::abs(v)<1.e-6) { if(std::abs(d)>extent) return false; continue; }
            const double u=(d-extent)/v,w=(d+extent)/v;
            low=std::max(low,std::min(u,w)); high=std::min(high,std::max(u,w));
            if(low>high) return false;
        }
        return true;
    }
    bool Crossed(const Car& car,double dt) const
    {
        if(remaining<=0 || (car.mainRoad!=main && DeckRise(pos)>3.1)) return false;
        const Point to=pos-Point{car.x,car.y};
        if(to.dot(to)>std::pow(5.+std::abs(car.speed)*dt,2)) return false;
        const auto axis=Axis(),step=car.Direction()*(car.speed*dt);
        const double travel=step.dot(axis);
        const double t=std::abs(travel)<.001 ? 0. : Limit(-to.dot(axis)/travel,0.,1.);
        const auto hit=to+step*t;
        return std::abs(hit.dot(axis))<(spikes ? 1.55 : 2.5) && std::abs(hit.dot(axis.normal()))<Radius()+.82;
    }
};
struct CrashShot
{
    static constexpr double Duration=3.05;
    double remaining=0,force=0,side=1,immunity=0;
    Point origin{},incoming{},velocity{};
    double lift=0,roll=0,spin=0,vertical=0,tumble=0,pitch=0,pitchRate=0;
    bool tracking=false;
    bool Active() const { return remaining>0; }
    bool Sliding() const { return Active() && !tracking; }
    double Time() const { return Duration-remaining; }
    void Advance(Car& player,Chassis chassis,double dt);
};

// A duel has no map ID and never owns a career record. The offer is
// short-lived. Only an accepted race is persisted.
struct DuelState
{
    static constexpr int Peer=BotCount;
    static constexpr double Range=95.,Window=8.,MinLength=170.;
    Destination course{Event::Duel,{},0.,0.,1,2,0,4500};
    int rival=-1,offer=-1;
    double seconds=0.,cooldown=85.;
    bool lost=false,guestDriver=false;
    // Preserve the surveyed station only for an alternate route. Saves
    // and late joiners rebuild its directed path from the same two points.
    double survey=0.;
    bool RestorePath(RaceRoute& route,Lane start) const
    {
        if(!survey) { route.Build(start,course.metres,1); return true; }
        if(!(survey>=MinLength && survey<=4250. && survey>course.metres)) return false;
        RoadPath path;
        if(!path.Find(start,start.Ahead(survey),false) || std::abs(path.metres-course.metres)>.02) return false;
        route.BuildDirect(path);
        return true;
    }
    bool Active() const { return rival>=0; }
    bool Human() const { return rival==Peer; }
    bool Spectating(bool visitor) const { return Active() && !Human() && visitor!=guestDriver; }
    void Set(int slot,Lane origin,double length)
    {
        *this={};
        rival=slot;
        course.start=origin.Centre();
        course.heading=origin.Dir().heading();
        course.metres=length;
    }
};
struct RacePartner
{
    bool active=false,finished=false;
    int cleared=0;
    double progress=0;
    Point previous{};
};

class RoadSession
{
    friend struct Convoy;
    friend struct SaveBlob;
    unsigned seed=19551;
    unsigned Random() { seed=seed*1664525u+1013904223u; return seed>>8; }
    double unit() { return double(Random()%10000)/10000.; }
    double refillDelay=0,impact=0,spawnDelay=0,drift=0,fast=0,pursuitClock=0;
    double zoneDelay=0,zoneTime=0,zoneDistance=0,serviceDelay=0,empDelay=0;
    int zone=-1;
    bool rail=false;
    Point previous;
    void Spawn(int i,Lane lane,double lateral,double speed,bool rival=false,int reserve=-1);
    void FillRoad(const Car& player,bool initial,const Car* guest);
    void Arrival(Car& player,double dt,const Car* guest=nullptr);
    void Think(int i,const Car& player,const Car* guest,int guestModel,bool reacted);
    void Patrol(int i);
    void MoveTraffic(double dt,const Car& player,const Car* guest,int guestModel);
    void Shift(Motorist& bot,Point separation,Point impulse,double rotation=0);
    void SeparateTraffic(double dt);
    void Collision(double dt,Car& player);
    void BeginCrash(Car& player,double energy,Point incoming={},bool outside=false);
    void EndCrash(Car& player);
    void Mark(int id);
    void TrackTargets(double dt,const Car& player);
    void CopAI(double dt,Car& player);
    void HeatUp();
    void Damage(double amount);
    void Hit(int i,double amount,double seconds,bool credit=true);
    void Retire(int i,bool detained,bool credit);
    void Track(Objective goal,double number=1);
    void Service(Car& player);
    void Awards(double dt,Car& player);
    void Finish(bool busted=false,bool failure=false);
    void Invitations(double dt,const Car& player);
    void UpdateDuel(Car& player,const Car* guest);
    void Refill();
    void Say(Notice what,int value=0,double duration=2);
    void Award(int amount,Notice why);
public:
    static constexpr double IntroDuration=7.6;
    static constexpr int StartLimitKmh=50,GarageLimitKmh=20;
    static bool CanPark(const Car& car) { return std::abs(car.speed)<=GarageLimitKmh/3.6; }
    static bool TooFastToStart(const Car& car) { return car.speed>StartLimitKmh/3.6; }
    static constexpr double LostTime=10., BreakDistance=218.;
    static constexpr double OfficerArrestTime=3.2;
    Profile profile;
    std::array<Motorist,BotCount> bots{};
    RaceRoute route;
    DuelState duel;
    RacePartner partner;
    // The lobby tracks each additional entrant independently on the host.
    int groupSize=0,groupAhead=0;
    Phase phase=Phase::Drive;
    Reward result;
    CrashShot crash;
    int suspects=0;
    double lostContact=0;
    int arrestTarget=-1;
    int event=0,cleared=0,grid=0,busts=0;
    double clock=0,elapsed=0,countdown=0,penalty=0,progress=0;
    Point pulseOrigin{};
    double pulseRadius=0;
    double health=0,nitro=0,hitFlash=0,pulse=0,turbo=0,shield=0,jammer=0,disabled=0;
    // Transient camera envelope, independent of the audio damage cue.
    double impactShake=0;
    int heat=0,multiplier=1,unbanked=0;
    bool boosting=false,pursuit=false,dirty=false;
    double chaseBanner=0;
    bool reacquired=false;
    bool Pursuing() const { return profile.police ? suspects || RacePolice() : pursuit; }
    double EscapeProgress() const
    {
        if(!Pursuing() || Kind()==Event::Sweep) return 0;
        return Limit(profile.police ? lostContact/LostTime : escape/balance.escapeTime,0.,1.);
    }
    static double SpeedLimit(const Car& car) { return (car.mainRoad ? 110. : 72.)*balance.speedLimit/3.6; }
    double lockOn=0,escape=0,arrest=0,grace=0;
    std::array<int,2> ammo{};
    std::array<double,2> cooldown{};
    std::array<Trap,Trap::Count> traps{};
    double remoteLevelClock=0,remoteGate=0,remoteEscape=0;
    int remoteHeat=1;
    bool remotePursuit=false,apart=false,guestAction=false;
    // A roadblock is a parking assignment for an ordinary traffic actor.
    // Its exact parked pose is already part of saved and replicated traffic.
    bool Guarding(const Motorist& b) const
    {
        if(!b.active || !b.Cop() || b.model!=Trap::ParkedModel) return false;
        for(int i:{3,3+Trap::Area})
        {
            const auto& t=traps[i];
            if(t.remaining && t.level==Trap::Crewed && (b.Pos()-t.pos).length()<.02) return true;
        }
        return false;
    }
    int GuardSlot(const Trap& t) const;
    int FreePatrol(const Car& driver,const Car* guest) const;
    int DistrictHeat(bool remote=false) const
    {
        return apart ? (remote ? remoteHeat : heat) : std::max(heat,remotePursuit?remoteHeat:0);
    }
    static int Units(int level) { return std::min(UnitCount,1+level/3); }
    void Pressure(Point origin,int level,int source,Car* driver,bool main);
    Point waveOrigin{};
    double waveTime=0,waveRadius=0;
    unsigned waveSerial=0,hostSeen=0,guestSeen=0;
    int waveSource=0;
    bool waveMain=false;
    void ReceiveWave(Car& car,bool guest,bool sourceEligible=true);
    void Support(double dt,const Car& driver,const Car* guest,int base,int level,bool active);
    bool LayStrip(const Car& car,int level,int first,int last);
    void DispatchTraffic(double dt,Car& driver,const Car* guest);
    void AdvanceEquipment(double dt,const Car& driver,const Car* guest);
    void TouchEquipment(double dt,Car& car,int model,int index);
    void CapTraffic();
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
    const Destination& Mission() const { return duel.Active() ? duel.course : Events[event]; }
    Event Kind() const { return Mission().kind; }
    double StartMarkAlpha() const
    {
        if(phase==Phase::Drive) return 1.;
        return phase==Phase::Intro ? 1.-Smooth((IntroDuration-countdown)/.48) : 0.;
    }
    bool Racing() const { return Kind()==Event::Race || Kind()==Event::Duel || Kind()==Event::Pursuit; }
    bool RacePolice() const { return Kind()==Event::Intercept || Kind()==Event::Sweep; }
    bool Arriving(const Motorist& b) const
    {
        return phase==Phase::Intro && b.active && !b.intervening && (b.competitor || (b.Cop() && (b.chasing || RacePolice())));
    }
    bool Concealed(const Motorist& b) const { return Arriving(b) && countdown>IntroDuration-.3; }
    static constexpr int Driver=-1,Friend=-2;
    int Position(int entrant=Driver) const;
    // Reserve a fixed place for every finisher as soon as the front
    // axle crosses. A later finisher cannot overtake a parked friend.
    double FinishProgress() const
    {
        int ahead=int(partner.finished);
        for(const auto& other:bots) if(other.competitor && other.finished) ++ahead;
        return route.length+RivalCount+2-ahead;
    }
    int Entrants() const { return duel.Active() ? 2 : grid+(groupSize ? groupSize : 1+int(partner.active)); }
    bool FreeToDuel() const { return phase==Phase::Drive && !profile.police && !crash.Active() && health>0; }
    static bool Alongside(const Car& player,const Car& rival,double limit=DuelState::Range);
    int DuelOpponent(const Car& player) const;
    bool StartDuel(Car& player,int rival,const Car* guest=nullptr,bool visitor=false);
    void Offscreen(Car& player);
    bool Siren(const Car& player);
    void ScanPatrol(const Car& player);
    bool Suspect(int id) const
    {
        return id>=CivilCount && id<CivilCount+RivalCount && (suspects&(1<<(id-CivilCount)));
    }
    int Suspects() const;
    int ActivePolice() const;
    int NearbyRival(const Car& player,double range) const;
    int NearbyEvent(const Car& player,double range) const;
    bool AtStart(int id,const Car& player,bool checkHeading=true) const;
    bool StartEvent(int id,Car& player,int humans=0);
    void Depart(int district,const Lane& lane,Car& player);
    void Begin(int id,Car& player,bool rolling=false,bool inPlace=false,int humans=0);
    void Cruise(Car& player);
    void CoastAfterEvent(double dt,const Car& player);
    void Recover(Car& player);
    void Bank();
    bool SoloIntercept() const { return Kind()==Event::Intercept && Mission().tier==3 && elapsed<18.; }
    void RaiseDispatch() { multiplier=heat=std::min(10,heat+1); }
    void Dispatch(double dt,Car& driver,const Car* guest=nullptr);
    void CrossTraps(double dt,Car& driver,RoadSession& owner);
    void Activate(int which,const Car& player);
    Tuning Controls(double dt,bool nitrous,int gas,const Tuning& base);
    void Drive(Car& player,double dt,int gas,double steering,bool brake,bool nitrous,const Tuning& base,
               bool handbrake=false,double pedal=1.,const Car* guest=nullptr,int guestModel=0);
    void Tick(double dt,Car& player,const Car* guest=nullptr,int guestModel=0);
};
}
