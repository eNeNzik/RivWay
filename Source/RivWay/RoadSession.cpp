#include "RoadSession.h"
#include "VehicleContact.h"
#include "TrafficPlanner.h"
#include "Pavement.h"
#include "Terrain.h"

namespace RivWay
{
int RoadSession::Position(int entrant) const
{
    const auto ahead=[&](int slot) {
        if(slot==Driver) return progress;
        if(slot==Friend) return partner.finished ? std::max(route.length+.01,partner.progress) : partner.progress;
        const auto& b=bots[slot];
        return b.finished ? std::max(route.length+.01,b.progress) : b.progress;
    };
    if(entrant!=Driver && entrant!=Friend &&
       (entrant<CivilCount || entrant>=CivilCount+RivalCount || !bots[entrant].competitor)) return 0;
    if(entrant==Friend && !partner.active) return 0;
    const double mine=ahead(entrant);
    int pos=1+(entrant==Driver ? groupAhead : 0);
    auto count=[&](int other)
    {
        if(other==entrant) return;
        const double theirs=ahead(other);
        if(theirs>mine || (theirs==mine && other<entrant)) ++pos;
    };
    count(Driver);
    if(partner.active) count(Friend);
    for(int i=CivilCount;i<CivilCount+RivalCount;++i)
        if(bots[i].competitor && (bots[i].finished || bots[i].active)) count(i);
    return pos;
}

namespace
{
bool SharedApproach(const Car& driver,const Motorist& bot,Lane& start,double& offset)
{
    start=Lane::Aligned(driver);
    const auto fits=[&] {
        offset=(bot.Pos()-start.Centre()).dot(start.Dir());
        auto match=start.Ahead(offset);
        for(int n=0;n<2;++n)
        {
            const double along=(bot.Pos()-match.Centre()).dot(match.Dir());
            if(std::abs(along)<.01 || std::abs(along)>25.) break;
            offset+=along;
            match=start.Ahead(offset);
        }
        return (bot.Pos()-match.Centre()).length()<=match.Road().startWidth+2.;
    };
    if(fits()) return true;
    // The two front axles may already straddle the fork. Trace the
    // other car's incoming arm before discarding a real neighbour.
    const Point p{driver.x,driver.y};
    for(int edge:Lane{bot.lane.edge^1}.Options())
    {
        start={edge^1};
        if(start.Dir().dot(driver.Direction())<=.45) continue;
        start.offset=Limit((p-start.Centre()).dot(start.Dir()),0.,start.Road().length);
        if((start.Centre()-p).length()<start.Road().startWidth+2. && fits()) return true;
    }
    start=bot.lane.Ahead((p-bot.lane.Centre()).dot(bot.lane.Dir()));
    return (start.Centre()-p).length()<start.Road().startWidth+2. &&
           start.Dir().dot(driver.Direction())>.45 && fits();
}
}

bool RoadSession::Alongside(const Car& driver,const Car& rival,double limit)
{
    if(!Traffic::WithinReach(driver,rival,limit) || driver.speed< -1. || rival.speed< -1.) return false;
    const Point delta{rival.x-driver.x,rival.y-driver.y};
    const auto f=driver.Direction(),other=rival.Direction();
    if(f.dot(other)>.45 && std::abs(delta.dot((f+other).normal()))<34.) return true;
    // On a tight bend the second car can already be on the exit arm.
    if(f.dot(other)<-.05 || delta.length()>35.) return false;
    const auto follows=[](const Car& a,const Car& b,Point gap)
    {
        if(a.Direction().dot(gap)<.06*gap.length()) return false;
        const auto exit=Lane::Aligned(a).Ahead(gap.length());
        return exit.Dir().dot(b.Direction())>.87 &&
               (exit.Centre()-Point{b.x,b.y}).length()<exit.Road().startWidth+.8;
    };
    return follows(driver,rival,delta) || follows(rival,driver,delta*(-1.));
}

int RoadSession::DuelOpponent(const Car& player) const
{
    if(!FreeToDuel()) return -1;
    int target=-1;
    double nearest=DuelState::Range;
    for(int i=CivilCount;i<CivilCount+RivalCount;++i)
    {
        const auto& b=bots[i];
        if(!b.active || b.competitor || b.role!=Role::Racer || b.health<=0 ||
           !Alongside(player,b.body,i==duel.offer ? DuelState::Range : nearest)) continue;
        Lane approach;
        double offset=0.;
        if(!SharedApproach(player,b,approach,offset)) continue;
        if(i==duel.offer && duel.seconds>0) return i;
        nearest=(b.Pos()-Point{player.x,player.y}).length();
        target=i;
    }
    return target;
}

void RoadSession::Invitations(double dt,const Car& player)
{
    if(duel.Active()) return;
    duel.cooldown=std::max(0.,duel.cooldown-dt);
    if(duel.offer>=0)
    {
        duel.seconds=std::max(0.,duel.seconds-dt);
        const auto& b=bots[duel.offer];
        if(!duel.seconds || !FreeToDuel() || pursuit || !b.active || !Alongside(player,b.body))
        {
            duel.seconds=0.;
            duel.offer=-1;
        }
        return;
    }
    if(duel.cooldown>0. || !FreeToDuel() || pursuit || player.speed<7.) return;
    const int candidate=DuelOpponent(player);
    if(candidate<0 || std::abs(bots[candidate].body.speed-player.speed)>15. || unit()>.34)
    {
        duel.cooldown=14.+unit()*16.;
        return;
    }
    duel.offer=candidate;
    duel.seconds=DuelState::Window;
    duel.cooldown=180.+unit()*180.;
}

bool RoadSession::StartDuel(Car& player,int rival,const Car* guest,bool visitor)
{
    const bool human=rival==DuelState::Peer;
    if(!FreeToDuel() || ((visitor || human) && !guest) || (visitor && human)) return false;
    if(!human && (rival<CivilCount || rival>=CivilCount+RivalCount || !bots[rival].active ||
        bots[rival].health<=0 || bots[rival].competitor || bots[rival].role!=Role::Racer)) return false;
    const auto& driver=visitor ? *guest : player;
    const auto& other=human ? *guest : bots[rival].body;
    if(!Alongside(driver,other)) return false;
    Lane start=Lane::Aligned(driver);
    const auto forward=driver.Direction();
    double offset=(Point{other.x,other.y}-start.Centre()).dot(start.Dir());
    if(!human && !SharedApproach(driver,bots[rival],start,offset)) return false;
    // Select a real point on the outgoing road. Reject loops back to
    // the start, then shorten the search if the road doubles back.
    double length=0.;
    RoadPath path;
    bool found=false;
    for(int k=0;k<41;++k)
    {
        // A hairpin can put the entire long route behind the start.
        // Keep moving forward on this road and try a closer bend.
        const bool hairpin=k>=27;
        if(!k) length=1650.+double(Random()%2601);
        else if(k<16) length=1350.+double(Random()%2901);
        else if(!hairpin) length=1320.-100.*(k-16);
        else if(k<35) length=340.+double(Random()%1521);
        else if(k<39) length=251.+(38-k)*17.;
        else length=DuelState::MinLength+1.+(40-k)*40.;
        const auto goal=start.Ahead(length);
        const Point ray=goal.Centre()-start.Centre();
        const double lead=hairpin ? 5. : std::max(90.,.18*ray.length());
        if(ray.dot(forward)>lead && ray.length()>std::min(620.,length*(hairpin ? .45 : .60)) &&
           path.Find(start,goal) && path.chain.front().edge==start.edge &&
           path.metres>=std::max(DuelState::MinLength,std::min(920.,length*.68)))
        {
            // Do not put a turn before a rival who is already ahead.
            if(path.metres>=length-1.) { found=true; break; }
            RaceRoute line;
            line.BuildDirect(path);
            const auto near=line.At(offset);
            if((Point{other.x,other.y}-near.Centre()).length()<near.Road().startWidth+2.)
            {
                found=true;
                break;
            }
        }
    }
    if(!found) return false;
    event=0;
    phase=Phase::Running;
    const bool shortcut=path.metres<length-1.;
    if(shortcut) route.BuildDirect(path);
    else route.Build(start,length,1);
    duel.Set(rival,start,route.length);
    duel.survey=shortcut ? length : 0.;
    duel.guestDriver=visitor;
    grid=human ? 0 : 1;
    result={};
    cleared=busts=0;
    progress=elapsed=countdown=penalty=0.;
    previous={driver.x,driver.y};
    partner={};
    partner.previous={other.x,other.y};
    if(human)
    {
        partner.active=true;
        partner.progress=std::max(0.,offset);
    }
    else
    {
        // Keep the chosen car, wear, upgrades, charge and actual motion.
        auto& b=bots[rival];
        b.competitor=true;
        b.finished=false;
        b.progress=offset;
        b.lane=route.At(offset);
        b.lateral=(b.Pos()-b.lane.Centre()).dot(b.lane.Dir().normal());
        b.preferred=b.goal=Limit(b.lateral,-3.2,3.2);
        b.cruise=b.Specs(profile).top/3.6;
        b.decision=b.commit=0;
    }
    Say(Notice::Start);
    dirty=true;
    return true;
}

void RoadSession::UpdateDuel(Car& player,const Car* guest)
{
    if((duel.Human() || duel.guestDriver) && !guest) { Cruise(player); return; }
    const auto& driver=duel.guestDriver ? *guest : player;
    const auto& other=duel.Human() ? *guest : bots[duel.rival].body;
    const double mine=route.FinishFraction(previous,driver,true);
    const double theirs=route.FinishFraction(partner.previous,other,true);
    previous={driver.x,driver.y};
    partner.previous={other.x,other.y};
    progress=route.Progress(driver,0);
    if(duel.Human()) partner.progress=route.Progress(other,0);
    const bool rivalOut=!duel.Human() && !bots[duel.rival].active && !bots[duel.rival].finished;
    const bool rivalFinished=theirs<=1. || (!duel.Human() && bots[duel.rival].finished);
    if(mine>1. && !rivalFinished && !rivalOut) return;
    duel.lost=rivalFinished && (mine>1. || theirs<mine);
    if(!duel.lost && !rivalOut) { cleared=1; progress=route.length; }
    Finish(false,duel.lost);
}
int RoadSession::ActivePolice() const
{
    int count=0;
    for(const auto& b:bots) if(b.active && b.chasing) ++count;
    return count;
}
int RoadSession::NearbyEvent(const Car& player,double range) const
{
    int id=-1;
    const Point p{player.x,player.y};
    for(int i=1;i<EventCount;++i)
    {
        if(!Events[i].Available(profile.police) || Events[i].kind==Event::Cruise) continue;
        const auto& lane=StartLine(i);
        if(lane.Road().main()!=player.mainRoad && DeckRise(p)>4) continue;
        const double d=(p-lane.Centre()).length();
        if(d>=range) continue;
        if(AtStart(i,player)) return i;
        range=d; id=i;
    }
    return id;
}

bool RoadSession::AtStart(int id,const Car& player,bool checkHeading) const
{
    if(id<0 || id>=EventCount || !Events[id].Available(profile.police) || Events[id].kind==Event::Cruise)
        return false;
    const Lane& lane=StartLine(id);
    const Point p{player.x,player.y},delta=p-lane.Centre(),axis=lane.Dir();
    const double width=std::min(10.,lane.Road().startWidth);
    const Point facing{std::cos(player.heading),std::sin(player.heading)};
    return (lane.Road().main()==player.mainRoad || DeckRise(p)<=4) &&
           std::abs(delta.dot(axis))<=18 && std::abs(delta.dot(axis.normal()))<=width &&
           (!checkHeading || (facing.dot(axis)>=.70710678 && player.speed>=-1. &&
                              (player.speed<2. || player.Direction().dot(axis)>0.)));
}

bool RoadSession::StartEvent(int id,Car& player,int humans)
{
    if(phase!=Phase::Drive || crash.Active() || health<=0 || TooFastToStart(player) || !AtStart(id,player)) return false;
    Begin(id,player,false,true,humans);
    return true;
}

void RoadSession::Depart(int district,const Lane& lane,Car& player)
{
    if(district<0 || district>=EventCount || Events[district].kind!=Event::Cruise) return;
    player={};
    lane.Place(player,2.1);
    Begin(district,player,false,true);
    Refill();
}

void RoadSession::Refill()
{
    health=profile.Specs().armour;
    nitro=profile.Specs().nitro;
    ammo={};
    if(profile.police) for(int k=0;k<2;++k)
    {
        const int id=int(profile.Current().slots[k]),level=profile.Current().tech[id];
        if(PursuitItem(id) && level) ammo[k]=level+2;
    }
    cooldown={};
    disabled=0;
}

void RoadSession::Begin(int id,Car& player,bool rolling,bool inPlace,int humans)
{
    if(id<0 || id>=EventCount || !Events[id].Available(profile.police)) return;
    duel={};
    partner={};
    groupSize=std::clamp(humans,0,100); groupAhead=0;
    const double carriedHealth=health,carriedNitro=nitro;
    const auto carriedAmmo=ammo;
    const bool pursued=inPlace && pursuit && !profile.police && Events[id].kind!=Event::Cruise;
    const bool streetStart=inPlace && Events[id].kind!=Event::Cruise;
    const double oldArrest=arrest,oldClock=pursuitClock,oldEscape=escape;
    const int oldHeat=heat;
    event=id;
    if(!streetStart) { bots={}; traps={}; remoteGate=0; remotePursuit=apart=false; remoteHeat=1; remoteLevelClock=remoteEscape=0; }
    waveTime=0; hostSeen=guestSeen=waveSerial;
    result={};
    crash={};
    route={};
    progress=elapsed=penalty=arrest=escape=lockOn=clock=0;
    countdown=Kind()==Event::Cruise || rolling ? 0 : IntroDuration;
    phase=countdown>0 ? Phase::Intro : Kind()==Event::Cruise ? Phase::Drive : Phase::Running;
    cleared=busts=grid=suspects=0;
    arrestTarget=-1;
    lostContact=0;
    notice=bonus=Notice::None;
    noticeTime=awardTime=impactShake=hitFlash=pulse=shield=jammer=disabled=turbo=0;
    refillDelay=impact=spawnDelay=drift=fast=pursuitClock=0;
    taskTime=cleanMetres=0; listPrize=0;
    zone=-1; zoneDelay=serviceDelay=zoneDistance=zoneTime=0; empDelay=6;
    rail=boosting=false;
    pursuit=Kind()==Event::Pursuit || Kind()==Event::Escape;
    heat=profile.police ? std::max(1,multiplier) : pursuit ? Mission().tier+1 : 1;
    grace=pursuit ? 0 : Kind()==Event::Race ? 9 : 4;
    const Lane start=rolling ? Lane::Under(player) : StartLine(id,profile.police);
    if(!rolling && !inPlace)
    {
        player={};
        start.Place(player,2.1);
        Refill();
    }
    else
    {
        health=carriedHealth; nitro=carriedNitro; ammo=carriedAmmo;
        if(health<=0) Refill();
    }
    previous={player.x,player.y};
    if(Mission().gates>0) route.Build(start,Mission().metres,Mission().gates);
    chaseBanner=(pursuit || RacePolice()) && countdown==0 ? 1. : 0.;
    reacquired=false;
    // Build the course from the surveyed line. Move the grid, never the driver.
    if(Racing()) grid=std::max(0,RivalCount-std::max(0,groupSize-1));
    if(RacePolice()) grid=Kind()==Event::Intercept ? 1 : 4;
    bool join[RivalCount]{};
    if(streetStart)
    {
        // The fixed network pool is shared by the approach and the open
        // road. Keep existing cars moving through the shot. A racer whose
        // slot is needed for the grid takes a free or more distant traffic
        // slot, carrying its entire body, driver and damage history.
        const auto range=[&](const Motorist& b) {
            return b.active || b.Retained() ? (b.Pos()-previous).length() : 1.e9;
        };
        for(int i=0;i<BotCount;++i)
        {
            auto& b=bots[i];
            if(!b.active && !b.Retained()) continue;
            b.intervening=true;
            if(!b.Cop() || !b.active) continue;
            const int unit=Motorist::Reserve(i) ? 2+(i-CivilCount+UnitCount)/2 : i-CivilCount-RivalCount;
            const bool backup=(Kind()==Event::Pursuit && unit<2) ||
                              (Kind()==Event::Escape && unit<Mission().tier);
            b.quarry=RacePolice() && !SoloIntercept() ? CivilCount+unit%grid : -1;
            b.chasing=backup || (pursued && b.chasing);
            b.decision=0;
        }
        for(int i=CivilCount;i<CivilCount+grid;++i)
        {
            const auto& old=bots[i];
            if(!old.active && !old.Retained()) continue;
            int spare=-1;
            double far=range(old);
            for(int j=0;j<CivilCount+RivalCount;++j)
            {
                if(j>=CivilCount && j<CivilCount+grid) continue;
                const double distance=range(bots[j]);
                if(distance>far) { spare=j; far=distance; }
            }
            if(far<300. && old.active && old.role==Role::Racer)
            {
                // There is no unseen traffic slot. Enrol this driver in
                // place instead of deleting another visible car.
                join[i-CivilCount]=true;
            }
            else if(spare>=0) bots[spare]=old;
        }
    }
    for(int n=0;n<grid;++n)
    {
        const double side=(n%2 ? 1 : -1)*2.4;
        if(join[n])
        {
            auto& racer=bots[CivilCount+n];
            racer.competitor=true; racer.finished=false; racer.intervening=true;
            racer.progress=Limit(route.Progress(racer.body,0),-250.,route.length);
            racer.decision=0.; racer.preferred=side;
        }
        else Spawn(CivilCount+n,route.At(0.),side,0.,true);
    }
    FillRoad(player,true,nullptr);
    if(pursued)
    {
        pursuit=true;
        arrest=oldArrest; escape=oldEscape; pursuitClock=oldClock;
        heat=std::max(heat,oldHeat); grace=0;
    }
    if(phase==Phase::Intro) Arrival(player,0);
    if(rolling) Say(Notice::Start);
}

void RoadSession::Cruise(Car& player)
{
    if(result.busted || health<=0) return;
    // Release the course, not the vehicles. Every driver retains its lane,
    // speed and contacts, even when leaving during the rolling approach.
    event=0;
    phase=Phase::Drive;
    route={}; result={};
    duel={}; partner={}; groupSize=groupAhead=0;
    progress=elapsed=countdown=penalty=0;
    cleared=grid=busts=0;
    suspects=0;
    lostContact=0;
    if(pursuit) grace=0;
    else
    {
        arrest=escape=chaseBanner=pursuitClock=0;
        reacquired=false;
        grace=std::max(grace,4.);
    }
    previous={player.x,player.y};
    notice=Notice::None; noticeTime=0;
    for(auto& bot:bots)
    {
        if(bot.Cop() && !pursuit) { bot.chasing=false; bot.quarry=-1; bot.memory=bot.lock=0; }
        if(!bot.competitor) continue;
        bot.competitor=bot.finished=false;
        bot.progress=bot.decision=0;
        bot.preferred=3.1;
    }
    dirty=true;
}

void RoadSession::CoastAfterEvent(double dt,const Car& player)
{
    if(phase!=Phase::Results || result.busted || dt<=0) return;
    const int steps=std::max(1,int(std::ceil(dt*60.)));
    for(int i=0;i<steps;++i) MoveTraffic(dt/steps,player,nullptr,0);
}

void RoadSession::Bank()
{
    profile.bank=std::min(999999999,profile.bank+unbanked);
    unbanked=0;
    multiplier=1;
    if(profile.police) heat=1;
    dirty=true;
}

void RoadSession::Recover(Car& player)
{
    if(crash.Active()) return;
    if(phase==Phase::Running && Mission().gates && !RacePolice() && !duel.Active())
    {
        const double back=Limit(progress-12,route.Gate(cleared),route.Gate(cleared+1)-1);
        const auto previousCar=player;
        player={};
        route.At(back).Place(player,1.5);
        player.dents=previousCar.dents;
        player.impressions=previousCar.impressions;
        player.wearRevision=previousCar.wearRevision;
        progress=back;
        penalty+=3;
    }
    else player.ResetToRoad();
    previous={player.x,player.y};
    cleanMetres=0;
    impact=1;
    Say(Notice::Reset);
}

void RoadSession::Say(Notice what,int number,double duration)
{
    notice=what;
    noticeTime=duration;
    value=number;
}
void RoadSession::Track(Objective goal,double number)
{
    auto& driver=profile.Driver();
    const int active=driver.lists.active;
    if(active<0) return;
    const auto change=driver.lists.Report(profile.police,goal,number,event,result.medal);
    if(change==Speedlist::Change::None) return;
    taskTime=2.4; listPrize=0;
    if(change==Speedlist::Change::List)
    {
        listPrize=driver.lists.Card(profile.police,active).reward;
        taskTime=4.5;
        // Career progress persists. All spendable SP travel with the car
        // until the driver actually checks in at a hideout.
        unbanked=std::min(99999999,unbanked+listPrize);
        driver.points=std::min(999999999,driver.points+listPrize);
        driver.contract=0;
    }
    dirty=true;
}
void RoadSession::Award(int amount,Notice why)
{
    if(why==Notice::NearMiss) Track(Objective::Overtake);
    if(why==Notice::TechHit) Track(Objective::Hit,std::max(1,amount/250));
    if(why==Notice::Ram || why==Notice::NitroRam) Track(Objective::Ram);
    if(why==Notice::SideSlam || why==Notice::NitroSide) Track(Objective::SideSlam);
    if(why==Notice::NitroRam || why==Notice::NitroSide) Track(Objective::NitroHit);
    if(why==Notice::Escaped) Track(Objective::Escape);
    if(why==Notice::Arrest) Track(Objective::Arrest);
    lastAward=amount*multiplier;
    unbanked=std::min(99999999,unbanked+lastAward);
    bonus=why;
    awardTime=1.65;
}
void RoadSession::HeatUp()
{
    if(!pursuit)
    {
        chaseBanner=1;
        reacquired=false;
        pursuitClock=0;
        Say(Notice::Police);
    }
    pursuit=true;
    heat=std::min(10,heat+1);
}
void RoadSession::Damage(double amount)
{
    cleanMetres=0;
    if(amount<=0) return;
    health=std::max(0.,health-amount*balance.damage);
    if(amount>3.) impactShake=std::max(impactShake,Limit((amount-3.)/75.,0.,1.));
    hitFlash=.46;
}
void RoadSession::Hit(int i,double amount,double seconds,bool credit)
{
    auto& b=bots[i];
    if(!b.active || b.finished) return;
    b.stun=std::max(seconds,b.stun);
    // Keep the same baseline durability and minor scrapes. A major crash
    // can total a commuter even if the player has a fully upgraded car.
    if(b.role==Role::Civilian && seconds>0.)
        amount*=1.+2.8*Smooth((amount-22.)/66.);
    b.health=std::max(0.,b.health-amount*(seconds>0 ? balance.damage : 1.));
    if(b.Cop()) b.lock=0;
    if(b.health<=0) Retire(i,false,credit);
}

void RoadSession::Retire(int i,bool detained,bool credit)
{
    auto& b=bots[i];
    if(!b.active || b.finished) return;
    if(credit && profile.police && b.role==Role::Racer)
        credit=Suspect(i) || (RacePolice() && b.competitor);
    b.active=false;
    b.arrested=detained;
    if(detained) b.body.steer=0.;
    // Keep more of the post-contact momentum in a high-speed wreck.
    // A parked car nudged at walking pace still stops within a few metres.
    const double inertia=.32+.29*Smooth((std::abs(b.body.speed)-14.)/29.);
    b.body.speed=detained ? 0. : Limit(b.body.speed*inertia,-Motorist::WreckSpeed,Motorist::WreckSpeed);
    b.body.yawRate=detained ? 0. : Limit(b.body.yawRate,-1.6,1.6);
    b.body.burnout=false;
    if(!b.body.speed) b.body.slip=0.;
    b.body.driftSide=b.body.spinOut=b.body.impactTime=0.;
    b.retired=detained ? 1. : 1.+Motorist::FireSeconds;
    b.boosting=false;
    b.body.longitudinalG=b.body.lateralG=0.;
    if(Suspect(i)) suspects&=~(1<<(i-CivilCount));
    if(!credit) return;
    if(profile.police && b.role==Role::Racer)
    {
        ++busts;
        ++profile.Driver().busts;
        Say(Notice::Arrest);
        Award(1500,Notice::Arrest);
        if(!RacePolice()) RaiseDispatch();
        dirty=true;
    }
    else if(b.Cop()) Award(1200,Notice::Wrecked);
}

Tuning RoadSession::Controls(double dt,bool nitrous,int gas,const Tuning& base)
{
    Tuning tune=base;
    boosting=nitrous && gas>0 && nitro>0 && disabled<=0 && turbo<=0;
    if(boosting)
    {
        Track(Objective::Boost,std::min(dt,nitro));
        tune.boost=Nitrous::Power()*(profile.police ? 2. : 1.);
        nitro=std::max(0.,nitro-dt);
        refillDelay=Nitrous::Delay;
    }
    else if(refillDelay>0) refillDelay-=dt;
    else if(gas>0 && disabled<=0)
        nitro=std::min(profile.Specs().nitro,nitro+Nitrous::Refill*dt);
    if(turbo>0) tune.boost=14;
    if(disabled>0) { tune.acceleration*=.18; tune.top*=.55; tune.boost=0; }
    return tune;
}

#include "Dispatch.inl"

void RoadSession::Offscreen(Car& player)
{
    if(crash.Active() || crash.immunity>0 || phase==Phase::Results || phase==Phase::Intro) return;
    crash={};
    crash.tracking=true;
    crash.origin={player.x,player.y};
    crash.velocity=crash.incoming=player.Direction()*player.speed;
    crash.remaining=CrashShot::Duration;
}

void RoadSession::BeginCrash(Car& player,double energy,Point incoming,bool outside)
{
    if(outside)
    {
        // Only a genuine out-of-bounds state may relocate a car. Use the
        // nearest local road, even with an active race or route selected.
        Point p{player.x,player.y};
        if(!std::isfinite(p.x+p.y) || std::abs(p.x)>20000 || std::abs(p.y)>20000) p=previous;
        player.Recover(DrivingRoad(p,player.mainRoad));
        previous={player.x,player.y};
        Damage(24);
        crash={};
        if(health>0) { Offscreen(player); dirty=true; return; }
    }
    if(crash.Sliding()) return;
    crash={};
    crash.remaining=CrashShot::Duration;
    crash.force=Limit(energy,21,108);
    crash.origin={player.x,player.y};
    crash.velocity=player.Direction()*player.speed;
    crash.incoming=incoming.length()>0 ? incoming : crash.velocity;
    const Point forward{std::cos(player.heading),std::sin(player.heading)};
    const Point change=crash.incoming-crash.velocity;
    const double lateral=change.dot(forward.normal());
    const double longitudinal=change.dot(forward);
    crash.spin=Limit(player.yawRate*1.35-lateral*.037,-3.2,3.2);
    crash.side=(std::abs(lateral)>.1 ? lateral : crash.spin)<0 ? -1. : 1.;
    // A bumper strike loads the suspension. A wheel caught sideways can
    // trip the chassis; speed alone cannot launch a centred, square impact.
    const double trip=Smooth((std::abs(lateral)+3.5*std::abs(player.yawRate)-8.)/19.);
    const double violence=Smooth((energy-20.)/32.);
    const double forwardSpeed=crash.velocity.dot(forward);
    crash.pitchRate=Limit(-longitudinal*.051,-2.7,2.7);
    crash.vertical=trip*(3.4+4.1*violence)+
        (trip>.01 ? Limit(Gradient(crash.origin,player.mainRoad).dot(crash.velocity),-2.,2.) : 0.);
    crash.tumble=crash.side*(2.8+3.3*violence+.42*std::abs(player.yawRate))*trip;
    player.yawRate=crash.spin;
    player.longitudinalG=Limit((forwardSpeed-crash.incoming.dot(forward))*.08,-1.6,1.1);
    player.spinOut=player.steer=player.driftSide=player.brakeWindow=player.coastWindow=0;
    boosting=false;
    drift=0;
    dirty=true;
}

namespace
{
// The lowest point changes dramatically from wheels to door to roof.
// Allow suspension compression at small angles, never bury a flank.
double TiltRise(int model,double roll,double pitch)
{
    const double height=.5*(model<CarCount ? Fleet[model].roof : CivilFleet[model-CarCount].roof);
    const double side=.01*HalfWidthCm[model]*std::abs(std::sin(roll));
    const double end=.01*HalfLengthCm[model]*std::abs(std::sin(pitch));
    return std::max(0.,(side+height*std::abs(std::cos(roll)))*std::abs(std::cos(pitch))+end-height-.075);
}

// Solve the two axle contact velocities in body space. Tyres scrub
// sideways but keep rolling longitudinally. A door or roof slides with
// much more drag along the body. Each impulse is limited by normal load.
Point GroundImpulse(Car& car,int model,Point velocity,double roll,double h,double landing)
{
    const double inertia=(HalfLengthCm[model]*HalfLengthCm[model]+HalfWidthCm[model]*HalfWidthCm[model])/30000.;
    return car.Tyres(velocity,AxleSpacing(model),inertia,h,roll,landing,true);
}
}

void CrashShot::Advance(Car& player,Chassis chassis,double dt)
{
    if(Sliding())
    {
        player.contact=false;
        player.railSpeed=player.scrapeWear=0;
        const int steps=std::max(1,int(std::ceil(std::min(remaining,dt)*120)));
        const double h=std::min(remaining,dt)/steps;
        for(int i=0;i<steps;++i)
        {
            const Point at{player.x,player.y};
            const double road=Pavement::Height(at,player.mainRoad);
            const bool air=player.clearance>.001 || vertical>.01;
            Point travel=player.Direction()*player.speed;
            if(air)
            {
                player.yawRate*=std::exp(-.07*h);
                tumble*=std::exp(-.09*h);
                pitchRate*=std::exp(-1.65*h);
            }
            else
            {
                const Point grade=Gradient(at,player.mainRoad);
                travel=travel-grade*(9.81*h/(1.+grade.dot(grade)));
                travel=GroundImpulse(player,chassis.model,travel,roll,h,0.);
                // Damped load transfer, not an elastic bounce on the roof.
                tumble-=h*(83.*std::remainder(roll,2.*Pi)+17.*tumble);
                pitchRate-=h*(156.*pitch+21.*pitchRate);
            }
            roll=std::remainder(roll+tumble*h,2.*Pi);
            pitch=Limit(pitch+pitchRate*h,-.72,.72);
            if(std::abs(pitch)>=.72) pitchRate=0.;
            spin=player.yawRate;
            player.heading=std::remainder(player.heading+spin*h,2*Pi);
            travel=travel*std::exp(-h*.00145*travel.length());
            const Point step=travel*h;
            player.x+=step.x; player.y+=step.y;
            const Point next{player.x,player.y};
            const auto lane=DrivingRoad(next,player.mainRoad);
            if(!air || DeckRise(next)<3.1) player.mainRoad=lane.main();
            const double surface=Pavement::Height(next,player.mainRoad);
            const double earth=lane.distance>lane.halfWidth+1. && !lane.segment->tunnel() &&
                !Pavement::Mesh().Find(next,player.mainRoad) ? Ground(next) : surface;
            const double lowest=earth+TiltRise(chassis.model,roll,pitch);
            // Integrate in world Z. A descending road must not pull the
            // airborne body down with it, or a crest push it into the sky.
            const double z=road+lift+(vertical-4.905*h)*h;
            if(air && z>lowest)
            {
                vertical-=9.81*h;
                lift=z-surface;
            }
            else
            {
                if(air)
                {
                    const double landing=std::max(0.,(surface-road)/h-vertical);
                    travel=GroundImpulse(player,chassis.model,travel,roll,h,landing);
                    tumble*=.31;
                    pitchRate=Limit(.21*pitchRate-.09*landing,-2.7,2.7);
                }
                vertical=0;
                lift=lowest-surface;
            }
            player.clearance=std::max(0.,surface+lift-lowest);
            player.SetVelocity(travel);
            // Project actual travel onto the axle's rolling direction. SetVelocity
            // suppresses slip near rest, so even pure lateral drift on a slope
            // would otherwise turn the wheels.
            if(!air) player.RollWheels(step.dot({std::cos(player.heading),std::sin(player.heading)}),
                                       RollingRadius(chassis.model));
            player.Confine(h,chassis,step,!air);
            player.lateralG*=std::exp(-h*6.);
            player.longitudinalG*=std::exp(-h*6.);
        }
    }
    velocity=player.Direction()*player.speed;
    remaining=std::max(0.,remaining-dt);
}

void RoadSession::EndCrash(Car& player)
{
    const bool tumble=!crash.tracking;
    crash={};
    player.clearance=0;
    if(health<=0)
    {
        player.speed=player.slip=player.yawRate=0;
        boosting=false;
        Finish(true);
        return;
    }
    if(tumble)
    {
        const Point here{player.x,player.y};
        const auto road=DrivingRoad(here,player.mainRoad);
        Point outward;
        if(BeyondBoundary(road,here) || (road.distance>road.halfWidth && Clearance(road,here,outward)<-.8))
        {
            // Only recover after the shot: no mid-flight teleport, no
            // checkpoint credit for the line from the landing to the road.
            const auto dents=player.dents;
            player.Recover(road);
            player.dents=dents;
            previous={player.x,player.y};
        }
        else
        {
            player.SetVelocity(player.Direction()*player.speed);
            player.speed=std::max(-16.,player.speed);
            player.impactTime=Limit(std::abs(player.speed*std::sin(player.slip))*.055-.025,0.,.65);
        }
    }
    crash.immunity=1.2;
    dirty=true;
}

void RoadSession::Collision(double dt,Car& player)
{
    const Point p{player.x,player.y},forward{std::cos(player.heading),std::sin(player.heading)};
    auto penalize=[&] {
        const double seconds=Mission().ImpactPenalty();
        if(seconds>0) { penalty+=seconds; Say(Notice::Penalty,int(seconds*10)); }
    };
    auto hurt=[&](double amount,double energy,Point incoming,Point toward,Car::ContactPatch patch) {
        const double before=health;
        Damage(amount);
        const double armour=profile.Specs().armour;
        player.Dent(toward,Contact::SheetLoad(energy,(before-health)/armour),patch);
        if(health>0 && crash.immunity<=0. && Contact::Major(before-health,armour))
            BeginCrash(player,energy,incoming);
    };
    if(player.contact && player.railSpeed>1.5 && ((!rail && impact<=0) || player.railSpeed>16))
    {
        penalize();
        impactShake=std::max(impactShake,Contact::Shake(player.railSpeed));
        hurt(Contact::Damage(player.railSpeed),player.railSpeed,player.railIncoming,
             player.railNormal.dot(player.railNormal)>.5 ? player.railNormal : player.railIncoming-player.Direction()*player.speed,player.railLocal);
        impact=.45;
    }
    else if(player.contact && player.scrapeWear>0.)
    {
        // Minor abrasion must not keep restarting the impact flash or
        // stun the driver every frame while the car slides along a rail.
        health=std::max(0.,health-player.scrapeWear*balance.damage);
        cleanMetres=0;
    }
    player.scrapeWear=0.;
    rail=player.contact;
    for(int i=0;i<BotCount;++i)
    {
        auto& b=bots[i];
        const bool debris=b.Retained();
        if((!b.active && !debris) || Guarding(b)) continue;
        const Point d=b.Pos()-p;
        if(d.dot(d)>169 || (b.body.mainRoad!=player.mainRoad && DeckRise(p)>4)) continue;
        const double side=d.dot(forward.normal()),along=d.dot(forward);
        if(!debris && !b.passed && along<0 && along>-6 && std::abs(side)>2.08 && std::abs(side)<3.65 &&
            player.speed>22 && !b.impact && b.role==Role::Civilian)
        {
            Award(170,Notice::NearMiss);
            nitro=std::min(profile.Specs().nitro,nitro+.55);
            b.passed=true;
        }
        const ContactBody driver(player,profile.selected,profile.police),object(b.body,b.model,b.Cop());
        const auto hit=Contact::Sweep(driver,object,dt);
        if(!hit) continue;
        const double split=Contact::Split(driver,object,false,debris);
        const double damageShare=object.mass/(driver.mass+object.mass);
        const bool civilian=b.role==Role::Civilian;
        const int ram=debris || civilian ? 0 : hit.Rammer(driver,object);
        const double closing=hit.closing;
        const bool fresh=(debris ? impact<=0 : b.impact<=0) && closing>1.5;
        if(fresh && !debris && profile.police && b.role==Role::Racer) Mark(i);
        const bool attack=profile.police && b.role==Role::Racer &&
            (Suspect(i) || (RacePolice() && b.competitor));
        const auto push=hit.Correction();
        const auto response=hit.Resolve(driver,object,split,!debris);
        Contact::PushDriver(player,push*(-split),response.first,response.turnA,{profile.selected,profile.police},hit.Brace(driver,object,response,1));
        if(ram<0 && b.chasing && driver.velocity.length()<3.6 && closing<21.)
        {
            // At parking speed tyres absorb a low-speed push. Hard strikes
            // still impart their full momentum, including during the intro.
            player.speed=Limit(player.speed,-3.1,3.1);
        }
        Shift(b,push*(1-split),response.second,response.turnB);
        for(int pass=0;pass<3;++pass)
        {
            const auto rest=Contact::Sweep(ContactBody(player,profile.selected,profile.police),ContactBody(b.body,b.model,b.Cop()),0);
            if(!rest || rest.mirror || rest.depth<.001) break;
            // Give the other chassis room first if the player is against a wall.
            if(pass%2==0) Shift(b,rest.Correction(),{});
            else Contact::PushDriver(player,rest.Correction()*(-1.),{},0.,{profile.selected,profile.police});
        }
        if(!fresh) continue;
        penalize();
        impactShake=std::max(impactShake,Contact::Shake(response.first.length()));
        if(ram!=1)
        {
            const double loss=hit.Force(driver,object,ram)*Contact::VehicleDamage(closing,damageShare,ram,civilian,hit.Broadside(driver,object,ram));
            hurt(loss,closing,driver.velocity,hit.normal,Contact::Patch(driver,object,hit.normal));
        }
        else player.Dent(hit.normal,hit.Crush(0.,true),Contact::Patch(driver,object,hit.normal));
        if(debris)
        {
            b.body.Dent(hit.normal*(-1.),hit.Crush(),Contact::Patch(object,driver,hit.normal*(-1.)));
            impact=.45;
            continue;
        }
        if(ram==1 && !profile.police && b.Cop() && !pursuit && grace<=0)
        {
            HeatUp();
            b.chasing=true; b.quarry=-1;
        }
        if(ram==1 && !b.finished && (attack || !profile.police) && closing>=3.2)
        {
            const bool sideHit=hit.Classify(driver,object)==Contact::Strike::Side;
            const auto type=sideHit ? (boosting ? Notice::NitroSide : Notice::SideSlam) :
                                       (boosting ? Notice::NitroRam : Notice::Ram);
            Award((sideHit ? 250 : 175)+(boosting ? 175 : 0),type);
        }
        if(ram!=-1)
        {
            const double old=b.health;
            Hit(i,hit.Force(driver,object,ram)*Contact::VehicleDamage(closing,1-damageShare,ram,civilian,hit.Broadside(driver,object,ram)),attack ? .7 : .22,!civilian);
            b.body.Dent(hit.normal*(-1.),hit.Crush((old-b.health)/b.Specs(profile).armour),Contact::Patch(object,driver,hit.normal*(-1.)));
        }
        else b.body.Dent(hit.normal*(-1.),hit.Crush(0.,true),Contact::Patch(object,driver,hit.normal*(-1.)));
        if(b.Retained()) impact=.45;
        b.impact=.55;
    }
}

bool RoadSession::Siren(const Car& player)
{
    if(!profile.police || phase!=Phase::Drive || crash.Active()) return false;
    if(suspects)
    {
        suspects=0;
        chaseBanner=0;
        lostContact=0;
        arrest=0; arrestTarget=-1;
        Say(Notice::TargetLost);
        dirty=true;
        return true;
    }
    ScanPatrol(player);
    return suspects!=0;
}

void RoadSession::ScanPatrol(const Car& player)
{
    if(!profile.police || phase!=Phase::Drive || crash.Active()) return;
    for(int i=CivilCount;i<CivilCount+RivalCount;++i)
    {
        const auto& b=bots[i];
        if(b.active && !b.finished && !Suspect(i) && Traffic::WithinReach(player,b.body,125.) &&
            (Traffic::Visible(player,b.body,true) || Traffic::WithinReach(player,b.body,45.)))
            Mark(i);
    }
}

void RoadSession::Mark(int id)
{
    if(id<CivilCount || id>=CivilCount+RivalCount || !profile.police || phase!=Phase::Drive ||
       !bots[id].active || Suspect(id) || !Traffic::Violation(bots[id].body)) return;
    if(!suspects) { chaseBanner=1; reacquired=false; }
    suspects|=1<<(id-CivilCount);
    lostContact=0;
    bots[id].decision=bots[id].lock=0;
    // Share a sighting by radio. A local support unit can approach the
    // reported position, but cannot track subsequent turns until it sees
    // the suspect itself.
    Motorist* support=nullptr;
    double nearest=360.;
    for(auto& unitCar:bots)
    {
        if(!unitCar.active || !unitCar.Cop() || unitCar.chasing || Guarding(unitCar)) continue;
        if(unitCar.quarry==id) { support=&unitCar; break; }
        if(unitCar.quarry>=0 && Suspect(unitCar.quarry)) continue;
        const double distance=(unitCar.Pos()-bots[id].Pos()).length();
        if(distance<nearest) { nearest=distance; support=&unitCar; }
    }
    if(support)
    {
        support->quarry=id;
        support->seen=bots[id].Pos();
        support->seenVelocity=bots[id].body.Direction()*bots[id].body.speed;
        support->memory=Traffic::SearchTime();
        support->decision=support->lock=0;
    }
    Say(Notice::Siren);
    dirty=true;
}
int RoadSession::Suspects() const
{
    int n=0;
    for(int i=0;i<RivalCount;++i) if(suspects&(1<<i)) ++n;
    return n;
}

void RoadSession::TrackTargets(double dt,const Car& player)
{
    if(!profile.police || RacePolice()) return;
    if(!suspects) { lostContact=0; return; }
    ScanPatrol(player);
    const double old=lostContact;
    double closest=LostTime;
    bool escaped=false;
    for(int i=CivilCount;i<CivilCount+RivalCount;++i)
    {
        if(!Suspect(i)) continue;
        auto& b=bots[i];
        if(!b.active || b.finished)
        {
            suspects&=~(1<<(i-CivilCount));
            continue;
        }
        auto sees=[&](const Car& observer) {
            return Traffic::Visible(observer,b.body,true) || Traffic::WithinReach(observer,b.body,76.);
        };
        bool seen=sees(player);
        if(!seen)
            for(const auto& squad:bots)
                if(squad.active && squad.quarry==i && sees(squad.body)) { seen=true; break; }
        // The lock timer on a racer stores its own time out of sight.
        // A different suspect staying in view cannot keep this one marked.
        b.lock=seen ? 0. : b.lock+dt;
        if(b.lock>=LostTime)
        {
            b.lock=0;
            suspects&=~(1<<(i-CivilCount));
            dirty=escaped=true;
        }
        else closest=std::min(closest,b.lock);
    }
    lostContact=suspects ? closest : 0.;
    if(suspects && old>.15 && !closest) { chaseBanner=1; reacquired=true; }
    if(!suspects && escaped) Say(Notice::TargetLost);
}

void RoadSession::CopAI(double dt,Car& player)
{
    const Point p{player.x,player.y};
    chaseBanner=std::max(0.,chaseBanner-dt);
    lockOn=0;
    for(auto& squad:bots)
    {
        if(!squad.active || !squad.Cop() || squad.quarry<0 || Guarding(squad)) continue;
        auto& target=bots[squad.quarry];
        const bool blocked=target.active && !target.finished && squad.stun<=0 &&
            std::abs(squad.body.speed)<6. && std::abs(target.body.speed)<6. &&
            (squad.Pos()-target.Pos()).length()<9. && Traffic::Visible(squad.body,target.body,true);
        squad.lock=blocked ? squad.lock+dt : 0.;
        if(squad.lock<balance.arrestTime) continue;
        Retire(squad.quarry,true,profile.police);
        squad.quarry=-1;
        squad.lock=squad.memory=squad.decision=0;
    }
    if(profile.police)
    {
        TrackTargets(dt,player);
        if(phase==Phase::Results) return;
        int id=-1;
        double nearest=9;
        for(int i=CivilCount;i<CivilCount+RivalCount;++i)
        {
            const auto& b=bots[i];
            if(!b.active || b.finished || (!Suspect(i) && !(RacePolice() && b.competitor)) ||
               !Traffic::Visible(player,b.body,true)) continue;
            const double d=(b.Pos()-p).length();
            if(d<nearest) { id=i; nearest=d; }
        }
        if(id!=arrestTarget) { arrest=0; arrestTarget=id; }
        if(id>=0 && std::abs(player.speed)<6 && std::abs(bots[id].body.speed)<6)
        {
            arrest+=dt;
            if(arrest>=OfficerArrestTime)
            {
                Retire(id,true,true);
                arrest=0;
            }
        }
        else arrest=0;
        return;
    }
    double closest=1e8;
    bool nearPatrol=false;
    for(int i=CivilCount-UnitCount;i<BotCount;++i)
    {
        auto& b=bots[i];
        if(phase==Phase::Intro && !b.intervening) continue;
        if(!b.active || !b.Cop() || Guarding(b)) continue;
        if(b.guestTarget && remotePursuit && apart) continue;
        if(b.guestTarget && !remotePursuit) { b.guestTarget=false; b.chasing=false; }
        // Losing the windscreen or mirrors for a moment does not create
        // physical distance. A nearby unit can still radio our location
        // while its own bumper stays committed to another racer.
        nearPatrol|=Traffic::WithinReach(b.body,player,BreakDistance);
        if(b.stun>0 || !Traffic::Visible(b.body,player,true)) continue;
        const double d=(p-b.Pos()).length();
        // A patrol engaged with another entrant keeps its own target.
        if(Kind()==Event::Pursuit && b.quarry>=0) continue;
        if(!b.chasing && grace<=0 && d<150 && (pursuit || Traffic::Violation(player)))
        {
            if(!pursuit) HeatUp();
            b.chasing=true;
            b.quarry=-1;
            b.decision=0;
        }
        if(b.chasing) closest=std::min(closest,d);
    }
    if(!pursuit) return;
    pursuitClock+=dt;
    if(pursuitClock>=34) { pursuitClock=0; HeatUp(); }
    arrest=closest<10 && std::abs(player.speed)<3.6 ? arrest+dt : std::max(0.,arrest-2*dt);
    if(arrest>=balance.arrestTime)
    {
        player.speed=player.steer=player.slip=player.yawRate=player.spinOut=player.driftSide=0.;
        player.longitudinalG=player.lateralG=0.;
        player.burnout=boosting=false;
        Finish(true);
        return;
    }
    if(phase==Phase::Intro) return;
    if(nearPatrol && escape>.15) { chaseBanner=1; reacquired=true; }
    escape=nearPatrol ? 0 : escape+dt;
    if(escape>=balance.escapeTime)
    {
        pursuit=false; escape=arrest=0; grace=12;
        for(auto& b:bots) if(b.Cop() && !b.guestTarget) { b.chasing=false; b.lock=0; }
        ++profile.Driver().escapes;
        Award(700+200*heat,Notice::Escaped);
        multiplier=std::min(10,multiplier+1);
        dirty=true;
        Say(Notice::Escaped);
        if(Kind()==Event::Escape) Finish();
    }
}

void RoadSession::Service(Car& player)
{
    if(health<=0 || serviceDelay>0 || std::abs(player.speed)<1) return;
    for(const auto& stop:Roadside())
        if(stop.Entered(previous,player))
        {
            Refill();
            player.Repair();
            serviceDelay=12;
            Say(Notice::Repaired);
            dirty=true;
            return;
        }
}
void RoadSession::Awards(double dt,Car& player)
{
    const double speed=std::abs(player.speed);
    auto& career=profile.Driver();
    const int kmh=int(speed*3.6+.5);
    career.bestSpeed=std::max(kmh,career.bestSpeed);
    Track(Objective::Peak,kmh);
    Track(Objective::Travel,speed*dt);
    if(pursuit || suspects || RacePolice()) Track(Objective::Chase,dt);
    if(kmh>=180) Track(Objective::HighSpeed,dt);
    if(player.contact || player.speed<0 || hitFlash>.1) cleanMetres=0;
    else cleanMetres=std::min(1.e7,cleanMetres+player.speed*dt);
    Track(Objective::Clean,cleanMetres);
    if(speed>52)
    {
        fast+=dt;
        if(fast>=5) { Award(200,Notice::Speed); fast=0; }
    }
    else fast=0;
    if(player.Drifting() && !player.contact)
    {
        drift+=dt*speed;
        Track(Objective::Slide,dt*speed);
        nitro=std::min(profile.Specs().nitro,nitro+dt*Nitrous::DriftRefill);
    }
    else if(drift>0)
    {
        if(drift>10) Award(int(std::round(drift)),Notice::Drift);
        drift=0;
    }
    // Continuous 400 m sprint anywhere on the road. No speed traps.
    if(speed<25) zone=-1;
    if(zone<0 && zoneDelay<=0 && speed>40)
    {
        zone=1; zoneDistance=zoneTime=0;
    }
    if(zone>=0)
    {
        zoneTime+=dt;
        zoneDistance+=speed*dt;
        if(zoneDistance>=400)
        {
            const int average=int(zoneDistance*3.6/zoneTime+.5);
            auto& best=profile.Driver().bestZone;
            Award(average>best ? 450 : 120,Notice::Zone);
            best=std::max(best,average);
            dirty=true;
            Say(Notice::Zone,average);
            zoneDelay=12;
            zone=-1;
        }
    }
    Service(player);
}

void RoadSession::Finish(bool busted,bool failure)
{
    if(phase==Phase::Results) return;
    duel.offer=-1;
    duel.seconds=0.;
    phase=Phase::Results;
    result.seconds=elapsed+penalty;
    result.place=Racing() ? Position() : 0;
    result.busted=busted;
    auto& driver=profile.Driver();
    if(busted)
    {
        // Save the cause for the result screen before the chase is cleared.
        // A wreck notice carries the pursuit flag across save/resume.
        if(health<=0) Say(Notice::Wrecked,int(Pursuing()),0);
        else Say(Notice::Busted,0,0);
        result.lost=unbanked;
        unbanked=0; multiplier=1; pursuit=false; suspects=0;
        arrest=escape=lockOn=0;
        awardTime=taskTime=0;
        dirty=true;
        return;
    }
    if(duel.Active())
    {
        result.place=duel.lost || failure ? 2 : 1;
        if(result.place==1)
        {
            result.medal=3;
            result.payout=Mission().reward;
            if(!duel.guestDriver)
            {
                ++driver.wins;
                driver.points=std::min(999999999,driver.points+result.payout);
                unbanked=std::min(99999999,unbanked+result.payout);
            }
        }
        dirty=true;
        return;
    }
    int medal=0;
    if(!failure)
    {
        if(Racing()) medal=std::max(0,4-result.place);
        else if(Kind()==Event::Sweep) medal=std::min(3,busts);
        else if(Mission().gold>0)
            medal=result.seconds<=Mission().GoldTime() ? 3 : result.seconds<=Mission().GoldTime()*1.28 ? 2 :
                result.seconds<=Mission().TimeLimit() ? 1 : 0;
    }
    result.medal=medal;
    if(medal>0)
    {
        const int ms=std::max(1,int(result.seconds*1000));
        result.record=driver.RecordTime(event,ms);
        driver.stars[event]=std::max(medal,driver.stars[event]);
        ++driver.medals;
        if(medal==3) ++driver.wins;
        const int rate=medal==3 ? 100 : medal==2 ? 70 : 50;
        result.payout=Mission().reward*rate/100*(profile.police ? multiplier : 1);
        // Honour a previously selected single mission on imported careers.
        if(driver.contract==event && driver.lists.active<0)
        {
            result.payout+=2500;
            driver.contract=0;
        }
        Track(Objective::Medal);
        unbanked=std::min(99999999,unbanked+result.payout);
        driver.points=std::min(999999999,driver.points+result.payout);
        if(profile.police) RaiseDispatch();
        else multiplier=std::min(10,multiplier+1);
        dirty=true;
    }

}

void RoadSession::Drive(Car& player,double dt,int gas,double steering,bool brake,bool nitrous,const Tuning& base,
                        bool handbrake,double pedal,const Car* guest,int guestModel)
{
    // Integrate the player and traffic on the same short steps. A pair of
    // oncoming cars can otherwise pass through one another at low frame rates.
    const double time=std::min(.25,dt);
    const int steps=int(std::ceil(time*60.));
    for(int i=0;i<steps && phase!=Phase::Results;++i)
    {
        const double h=time/steps;
        if(phase!=Phase::Intro && !crash.Sliding())
        {
            const Point at{player.x,player.y};
            if(!std::isfinite(at.x+at.y) || std::abs(at.x)>20000 || std::abs(at.y)>20000 ||
               BeyondBoundary(DrivingRoad(at,player.mainRoad),at))
                BeginCrash(player,std::max(30.,std::abs(player.speed)),{},true);
            else if(health>0)
                player.Update(h,gas,steering,brake,player.TyreTune(Controls(h,nitrous && player.flatTime<=0,gas,base)),handbrake,pedal,{profile.selected,profile.police});
        }
        Tick(h,player,guest,guestModel);
    }
}

void RoadSession::Tick(double dt,Car& player,const Car* guest,int guestModel)
{
    if(dt<=0 || phase==Phase::Results) return;
    if(health<=0) { EndCrash(player); return; }
    if(phase==Phase::Intro)
    {
        // Keep the contact solver live while the camera follows the pack.
        // Substep at the same rate as driving to avoid skipping a car.
        if(dt>1./60.+1e-8)
        {
            const int parts=int(std::ceil(dt*60.));
            for(int i=0;i<parts && phase==Phase::Intro;++i) Tick(dt/parts,player,guest,guestModel);
            return;
        }
        const double step=std::min(dt,countdown);
        countdown=countdown<=dt+1.e-8 ? 0. : countdown-dt;
        impact=std::max(0.,impact-step);
        hitFlash=std::max(0.,hitFlash-step);
        impactShake=std::max(0.,impactShake-step/.46);
        Arrival(player,step,guest);
        if(pursuit) clock+=step;
        MoveTraffic(step,player,guest,guestModel);
        if(crash.Active())
        {
            crash.Advance(player,{profile.selected,profile.police},step);
            if(!crash.Active()) EndCrash(player);
            if(phase==Phase::Results) return;
        }
        Collision(step,player);
        if(health<=0) { EndCrash(player); return; }
        if(pursuit) CopAI(step,player);
        if(phase==Phase::Results) return;
        if(countdown<=0)
        {
            for(auto& b:bots) b.intervening=false;
            previous={player.x,player.y};
            if(Mission().gates) progress=route.Progress(player,0);
            phase=Phase::Running;
            if(pursuit || RacePolice()) chaseBanner=1.;
            Say(Notice::Start);
        }
        return;
    }
    if(crash.Active())
    {
        crash.Advance(player,{profile.selected,profile.police},dt);
        if(!crash.Active()) EndCrash(player);
        if(phase==Phase::Results) return;
    }
    crash.immunity=std::max(0.,crash.immunity-dt);
    impactShake=std::max(0.,impactShake-dt/.46);
    clock+=dt;
    if(phase==Phase::Running) elapsed+=dt;
    auto reduce=[dt](double& v){ v=std::max(0.,v-dt); };
    for(double* v:{&taskTime,&grace,&impact,&hitFlash,&noticeTime,&awardTime,&zoneDelay,&serviceDelay,
        &pulse,&turbo,&jammer,&shield,&disabled,&cooldown[0],&cooldown[1]}) reduce(*v);
    player.RollTyres(dt);
    MoveTraffic(dt,player,guest,guestModel);
    Collision(dt,player);
    if(health>0) Dispatch(dt,player,guest);
    CapTraffic();
    if(health<=0) { EndCrash(player); return; }
    if(Mission().gold && elapsed+penalty>Mission().TimeLimit()) { Finish(false,true); return; }
    CopAI(dt,player);
    if(phase==Phase::Results) return;
    if(!crash.Sliding()) Awards(dt,player);
    if(phase==Phase::Drive) Invitations(dt,player);
    if(duel.Active())
    {
        // Convoy tests a shared finish after both drivers have integrated
        // the same time slice. Without the visitor this also cancels it.
        if(!guest || (!duel.Human() && !duel.guestDriver)) UpdateDuel(player,guest);
        return;
    }
    if(!guest) partner={};
    if(!groupSize && phase==Phase::Running && Racing() && guest && !partner.finished)
    {
        if(!partner.active)
        {
            partner.active=true;
            partner.previous={guest->x,guest->y};
        }
        const int gate=partner.cleared+1;
        if(gate<Mission().gates && route.Crossed(partner.previous,*guest,gate)) ++partner.cleared;
        else if(gate==Mission().gates && route.FinishFraction(partner.previous,*guest)<=1.)
        {
            partner.progress=FinishProgress();
            partner.finished=true;
            ++partner.cleared;
        }
        partner.previous={guest->x,guest->y};
        if(!partner.finished) partner.progress=route.Progress(*guest,partner.cleared);
    }
    if(phase==Phase::Running && Mission().gates)
    {
        const auto passed=[&]()
        {
            if(cleared>=Mission().gates || !route.Crossed(previous,player,cleared+1)) return false;
            if(!Racing() || cleared+1<Mission().gates) return true;
            return route.FinishFraction(previous,player)<=1.;
        };
        if(passed())
        {
            ++cleared;
            if(!RacePolice()) Track(Objective::Gates);
            if(!RacePolice()) Say(Notice::Gate,cleared,.85);
        }
        if(cleared>=Mission().gates)
        {
            progress=route.length;
            if(!RacePolice()) { Finish(); return; }
        }
        else progress=route.Progress(player,cleared);
        if(RacePolice())
        {
            int done=0;
            double closest=1e7;
            for(const auto& b:bots)
            {
                if(!b.competitor) continue;
                if(b.finished || !b.active) ++done;
                else if(b.active) closest=std::min(closest,(b.Pos()-Point{player.x,player.y}).length());
            }
            if(done>=grid || (Kind()==Event::Intercept && closest>610))
            {
                Finish(false,busts==0);
                return;
            }
        }
    }
    previous={player.x,player.y};
}
}
