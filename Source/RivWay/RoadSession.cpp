#include "RoadSession.h"
#include "VehicleContact.h"

namespace RivWay
{
int RoadSession::Position() const
{
    int pos=1;
    for(const auto& b:bots)
        if(b.competitor && (b.finished || (b.active && b.progress>progress))) ++pos;
    return pos;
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
        if(d<range) { range=d; id=i; }
    }
    return id;
}

void RoadSession::Refill()
{
    health=profile.Specs().armour;
    nitro=profile.Specs().nitro;
    for(int i=0;i<2;++i)
        ammo[i]=2+profile.Current().tech[int(profile.Current().slots[i])];
    cooldown={};
    disabled=0;
}

void RoadSession::Begin(int id,Car& player,bool rolling)
{
    if(id<0 || id>=EventCount || !Events[id].Available(profile.police)) return;
    // A rolling duel starts where the cars meet and retains the opponent.
    const int rivalId=rolling ? NearbyRival(player,120) : -1;
    const auto other=rivalId>=0 ? bots[rivalId] : Motorist{};
    const double carriedHealth=health,carriedNitro=nitro;
    const auto carriedAmmo=ammo;
    event=id;
    bots={};
    traps={};
    result={};
    crash={};
    route={};
    progress=elapsed=penalty=arrest=escape=lockOn=clock=0;
    countdown=Kind()==Event::Cruise || rolling ? 0 : 3.8;
    phase=countdown>0 ? Phase::Intro : Kind()==Event::Cruise ? Phase::Drive : Phase::Running;
    cleared=busts=grid=suspects=0;
    lostContact=0;
    notice=bonus=Notice::None;
    noticeTime=awardTime=hitFlash=pulse=shield=jammer=disabled=turbo=0;
    refillDelay=impact=spawnDelay=drift=fast=pursuitClock=0;
    taskTime=cleanMetres=0; listPrize=0;
    zone=-1; zoneDelay=serviceDelay=zoneDistance=zoneTime=0; empDelay=6;
    rail=boosting=false;
    pursuit=Kind()==Event::Pursuit || Kind()==Event::Escape;
    heat=profile.police ? 0 : pursuit ? Mission().tier+1 : 1;
    grace=pursuit ? 0 : Kind()==Event::Race ? 9 : 4;
    const Lane start=rolling ? Lane::Under(player) : StartLine(id,profile.police);
    if(!rolling)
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
    if(Racing()) grid=Kind()==Event::Duel ? 1 : 5;
    if(RacePolice()) grid=Kind()==Event::Intercept ? 1 : 3;
    for(int n=0;n<grid;++n)
    {
        double s=rolling ? 6 : (RacePolice() ? 58 : 7)+14*(n/2);
        double side=(n%2 ? 1 : -1)*2.4;
        if(rolling && other.active)
        {
            const double ahead=route.Progress(other.body,0);
            const auto at=route.At(ahead);
            const auto delta=other.Pos()-at.Centre();
            if(ahead>5 && ahead<125 && delta.length()<at.Road().startWidth-1.)
            {
                s=ahead;
                side=delta.dot(at.Dir().normal());
            }
        }
        Spawn(CivilCount+n,route.At(s),side,rolling ? std::max(10.,player.speed) : RacePolice() ? 13. : 0,true);
        auto& b=bots[CivilCount+n];
        b.progress=s;
        if(rolling && other.active)
        {
            b.model=other.model; b.paint=other.paint;
            b.health=other.health; b.body.speed=other.body.speed;
            b.nitro=other.nitro; b.recharge=other.recharge;
            b.cruise=std::min(b.cruise,Fleet[b.model].top/3.6);
        }
    }
    FillRoad(player,true);
    if(rolling) Say(Notice::Start);
}

void RoadSession::Cruise(Car& player)
{
    const bool refill=health<=0 || result.busted;
    const auto savedHeat=heat;
    const bool chased=pursuit && !result.busted;
    if(result.busted) player.ResetToRoad();
    Begin(0,player,true);
    notice=Notice::None;
    if(refill) Refill();
    if(chased) { HeatUp(); heat=savedHeat; }
}

void RoadSession::Bank()
{
    profile.bank=std::min(999999999,profile.bank+unbanked);
    unbanked=0;
    multiplier=1;
    dirty=true;
}

void RoadSession::Recover(Car& player)
{
    if(crash.Active()) return;
    if(phase==Phase::Running && Mission().gates && !RacePolice())
    {
        const double back=Limit(progress-12,route.Gate(cleared),route.Gate(cleared+1)-1);
        player={};
        route.At(back).Place(player,1.5);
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
    const auto change=driver.lists.Report(profile.police,goal,number,event);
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
    pursuit=true;
    heat=std::min(10,heat+1);
    for(auto& b:bots)
        if(b.active && b.Cop() && !b.chasing) { b.chasing=true; b.quarry=-1; b.decision=0; }
    Say(Notice::Police);
}
void RoadSession::Damage(double amount)
{
    cleanMetres=0;
    if(shield>0 || crash.immunity>0) return;
    health=std::max(0.,health-amount);
    hitFlash=.46;
}
void RoadSession::Hit(int i,double amount,double seconds,bool credit)
{
    auto& b=bots[i];
    if(!b.active || b.finished) return;
    if(credit && profile.police && b.role==Role::Racer) Mark(i);
    b.stun=std::max(seconds,b.stun);
    b.health=std::max(0.,b.health-amount);
    b.lock=0;
    if(b.health>0) return;
    b.active=false;
    b.retired=8;
    if(Suspect(i)) suspects&=~(1<<(i-CivilCount));
    if(!credit) return;
    if(profile.police && b.role==Role::Racer)
    {
        ++busts;
        ++profile.Driver().busts;
        Say(Notice::Arrest);
        Award(1500,Notice::Arrest);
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
        tune.boost=7.5;
        nitro=std::max(0.,nitro-dt);
        refillDelay=1.6;
    }
    else if(refillDelay>0) refillDelay-=dt;
    else if(gas>0 && disabled<=0)
        nitro=std::min(profile.Specs().nitro,nitro+.18*dt);
    if(turbo>0) tune.boost=14;
    if(disabled>0) { tune.acceleration*=.18; tune.top*=.55; tune.boost=0; }
    return tune;
}

void RoadSession::Activate(int which,const Car& player)
{
    if(crash.Active()) return;
    if(which<0 || which>=2 || phase==Phase::Intro || phase==Phase::Results) return;
    if(disabled>0) { Say(Notice::Disabled); return; }
    if(ammo[which]<=0) { Say(Notice::Empty); return; }
    if(cooldown[which]>0) { Say(Notice::Cooldown); return; }
    const auto item=profile.Current().slots[which];
    const int level=profile.Current().tech[int(item)];
    const Point p{player.x,player.y},forward{std::cos(player.heading),std::sin(player.heading)};
    const bool cop=profile.police;
    int hits=0;
    if(item==Gadget::Pulse || item==Gadget::Emp)
    {
        int target=-1;
        double range=135+35*level;
        for(int i=CivilCount;i<BotCount;++i)
        {
            const auto& b=bots[i];
            const Point d=b.Pos()-p;
            if(!b.active || b.finished || (cop && b.Cop()) || (b.body.mainRoad!=player.mainRoad && DeckRise(p)>4)) continue;
            if(item==Gadget::Pulse && d.length()<23+level*5)
            {
                Hit(i,25+level*7,.9+.22*level); ++hits;
            }
            if(item==Gadget::Emp && d.length()<range && d.dot(forward)>.78*d.length())
            { range=d.length(); target=i; }
        }
        if(item==Gadget::Emp)
        {
            if(target<0) { Say(Notice::NoTarget); return; }
            Hit(target,38+level*8,1.2+.36*level); ++hits;
            Say(Notice::TechHit);
        }
        else { pulse=.8; Say(Notice::Pulse); }
    }
    if(item==Gadget::Turbo) { turbo=1.8+.55*level; Say(Notice::Turbo); }
    if(item==Gadget::Jammer)
    {
        jammer=4+level;
        for(auto& b:bots) b.lock=0;
        Say(Notice::Jammed);
    }
    if(item==Gadget::Shield) { shield=3+level; Say(Notice::Shield); }
    if(item==Gadget::Mine || item==Gadget::Spikes)
    {
        auto& t=*std::min_element(traps.begin(),traps.end(),
            [](const Trap& a,const Trap& b){return a.remaining<b.remaining;});
        t={p-forward*3,12.+level,level,player.mainRoad,item==Gadget::Spikes};
        Say(t.spikes ? Notice::Spikes : Notice::Mine);
    }
    cooldown[which]=9-level;
    --ammo[which];
    Track(Objective::Use);
    if(hits) Award(250*hits,Notice::TechHit);
}

void RoadSession::BeginCrash(Car& player,double energy,double side,bool outside)
{
    if(crash.Active() || (!outside && health>0 && crash.immunity>0)) return;
    if(outside)
    {
        // Recover a finite, local shot origin even if a transform left the island.
        const auto road=DrivingRoad(previous,player.mainRoad);
        player.Recover(road);
        if(Mission().gates && !route.spans.empty()) route.At(progress).Place(player,1.5);
        Damage(24);
    }
    crash.remaining=CrashShot::Duration;
    crash.force=Limit(energy,21,108);
    crash.side=side<0 ? -1 : 1;
    player.speed=player.steer=player.slip=player.yawRate=player.driftSide=0;
    player.brakeWindow=player.coastWindow=player.railSpeed=0;
    player.contact=rail=boosting=false;
    drift=turbo=pulse=lockOn=arrest=0;
    previous={player.x,player.y};
    dirty=true;
}

void RoadSession::EndCrash(Car& player)
{
    if(health<=0)
    {
        // Keep the camera for its full duration. No launch boost or repair
        // before the driver acknowledges the lost run.
        crash={};
        player.speed=0;
        Finish(true);
        return;
    }
    const bool race=phase==Phase::Running;
    const bool guided=race && Mission().gates && !route.spans.empty();
    const Lane here=Lane::Under(player);
    const double nearest=guided ? route.Gate(cleared) : 0;
    const double maxDist=guided && cleared<Mission().gates ? route.Gate(cleared+1)-.5 : progress;
    double best=-1e6,position=progress;
    Car chosen;
    for(int i=0;i<18;++i)
    {
        const double back=7.*(i/3);
        const double place=Limit(progress-back,nearest,maxDist);
        const auto lane=guided ? route.At(place) : here.Ahead(-back);
        Car candidate;
        lane.Place(candidate,i%3==0 ? 2.4 : i%3==1 ? -2.4 : 0.);
        const Point spot{candidate.x,candidate.y};
        double clearance=40;
        for(const auto& b:bots)
            if(b.active && (b.body.mainRoad==candidate.mainRoad || DeckRise(spot)<3))
                clearance=std::min(clearance,(b.Pos()-spot).length());
        if(clearance>best) { best=clearance; chosen=candidate; position=place; }
        if(clearance>9) break;
    }
    player=chosen;
    cleanMetres=0;
    if(guided) progress=position;
    player.speed=race ? Limit(crash.force*.36,16.,26.) : 0.;
    impact=1.25; crash.immunity=2.4; crash.remaining=0;
    previous={player.x,player.y};
    Say(Notice::Reset,0,1.3);
    dirty=true;
}

void RoadSession::Collision(double dt,Car& player)
{
    const Point p{player.x,player.y},forward{std::cos(player.heading),std::sin(player.heading)};
    if(player.contact && !rail && impact<=0)
    {
        if(Kind()==Event::Response) { penalty+=2; Say(Notice::Penalty,2); }
        Damage(2+std::abs(player.speed)*.05+std::abs(player.longitudinalG)*2.5+player.railSpeed*.42);
        if(player.railSpeed>=39 && shield<=0 && crash.immunity<=0)
        {
            BeginCrash(player,player.railSpeed,player.slip>=0 ? -1 : 1);
            return;
        }
        impact=.6;
    }
    rail=player.contact;
    for(int i=0;i<BotCount;++i)
    {
        auto& b=bots[i];
        if(!b.active) continue;
        const auto at=b.Pos();
        const Point d=at-p;
        if(b.role!=Role::Civilian && !(profile.police && b.Cop()))
            for(auto& t:traps)
                if(t.remaining>0 && (t.main==b.body.mainRoad || DeckRise(at)<4) &&
                    (at-t.pos).length()<t.Radius())
                {
                    Hit(i,(t.spikes ? 22 : 34)+t.level*6,(t.spikes ? 2.8 : 1.5)+t.level*.15);
                    t.remaining=0;
                    Award(250,Notice::TechHit);
                    break;
                }
        if(!b.active || d.dot(d)>169 || (b.body.mainRoad!=player.mainRoad && DeckRise(p)>4)) continue;
        const double side=d.dot(forward.normal()),along=d.dot(forward);
        if(!b.passed && along<0 && along>-6 && std::abs(side)>2.08 && std::abs(side)<3.65 &&
            player.speed>22 && !b.impact && b.role==Role::Civilian)
        {
            Award(170,Notice::NearMiss);
            nitro=std::min(profile.Specs().nitro,nitro+.55);
            b.passed=true;
        }
        const ContactBody driver(player,profile.selected,profile.police),object(b.body,b.model,b.Cop());
        auto hit=Contact::Sweep(driver,object,dt);
        if(!hit) continue;
        const bool attack=profile.police && b.role==Role::Racer;
        const bool empowered=shield>0;
        const auto strike=hit.Classify(driver,object);
        const bool sideHit=strike==Contact::Strike::Side;
        const bool ramming=strike!=Contact::Strike::None;
        const bool power=ramming && (boosting || turbo>0);
        const double driverMass=driver.mass*(empowered ? 5. : attack ? 1.45 : 1.1);
        const bool stopped=b.chasing && std::abs(player.speed)<3.6;
        const double split=stopped ? 0. : object.mass/(driverMass+object.mass);
        const double closing=hit.closing;
        if(b.impact<=0 && closing>1.5)
        {
            if(Kind()==Event::Response) { penalty+=3; Say(Notice::Penalty,3); }
            const double damage=Limit(1.5+closing*.34,2,49);
            Damage(damage);
            if(!profile.police && b.Cop() && !pursuit && grace<=0) HeatUp();
            if(empowered && b.role!=Role::Civilian) Award(200,Notice::TechHit);
            if(ramming && !b.finished && (attack || (!profile.police && b.role!=Role::Civilian)))
            {
                const auto type=sideHit ? (power ? Notice::NitroSide : Notice::SideSlam) :
                                           (power ? Notice::NitroRam : Notice::Ram);
                Award((sideHit ? 250 : 175)+(power ? 175 : 0),type);
            }
            const double contactDamage=ramming ? (sideHit ? 10 : 5)+(power ? 14 : 0) : 0;
            Hit(i,damage+(attack && ramming ? 26 : 0)+contactDamage+(empowered ? 40 : 0),attack ? .7 : .22);
            b.impact=b.Cop() ? 3.8 : 1.3;
        }
        const auto push=hit.normal*(hit.depth+.01);
        const auto impulse=hit.normal*(closing*(1+Contact::Restitution(closing)));
        Contact::PushDriver(player,push*(-split),impulse*(-split),hit.Rotation(driver,object,impulse*(-split)),{profile.selected,profile.police});
        Shift(b,push*(1-split),impulse*(1-split),hit.Rotation(object,driver,impulse*(1-split)));
        if(b.active)
        {
            // A rail or lane edge may have limited one partner's displacement.
            // Apply the residual to the free side without another impact.
            for(int pass=0;pass<3;++pass)
            {
                const auto rest=Contact::Sweep(ContactBody(player,profile.selected,profile.police),ContactBody(b.body,b.model,b.Cop()),0);
                if(!rest || rest.depth<.001) break;
                if(pass%2) Shift(b,rest.normal*(rest.depth+.003),{});
                else Contact::PushDriver(player,rest.normal*(-rest.depth-.003),{},0.,{profile.selected,profile.police});
            }
        }
        if(!empowered && !attack && closing>61 && crash.immunity<=0)
        {
            BeginCrash(player,closing,side);
            return;
        }
    }
}

bool RoadSession::Siren(const Car& player)
{
    if(!profile.police || phase!=Phase::Drive || crash.Active()) return false;
    if(suspects)
    {
        suspects=0;
        lostContact=0;
        Say(Notice::TargetLost);
        dirty=true;
        return true;
    }
    const int id=NearbyRival(player,125);
    if(id<0) { Say(Notice::NoTarget); return false; }
    Mark(id);
    return true;
}

void RoadSession::Mark(int id)
{
    if(id<CivilCount || id>=CivilCount+RivalCount || !profile.police || phase!=Phase::Drive ||
       !bots[id].active || Suspect(id)) return;
    suspects|=1<<(id-CivilCount);
    lostContact=0;
    bots[id].decision=0;
    Say(Notice::Siren);
    dirty=true;
}
int RoadSession::Suspects() const
{
    int n=0;
    for(int i=0;i<RivalCount;++i) if(suspects&(1<<i)) ++n;
    return n;
}

void RoadSession::TrackTargets(double dt,Point p,bool main)
{
    if(!suspects || !profile.police || phase!=Phase::Drive) return;
    bool inSight=false;
    for(int i=CivilCount;i<CivilCount+RivalCount;++i)
    {
        const auto& b=bots[i];
        if(!b.active || b.finished)
        {
            suspects&=~(1<<(i-CivilCount));
            continue;
        }
        if(main!=b.body.mainRoad && DeckRise(p)>4) continue;
        const double range=(b.Pos()-p).length();
        if(range<97) Mark(i);
        if(Suspect(i) && range<320) inSight=true;
    }
    lostContact=inSight || !suspects ? 0 : lostContact+dt;
    if(lostContact>=5)
    {
        suspects=0;
        lostContact=0;
        Say(Notice::TargetLost);
        dirty=true;
    }
}

void RoadSession::CopAI(double dt,Car& player)
{
    const Point p{player.x,player.y};
    if(profile.police)
    {
        TrackTargets(dt,p,player.mainRoad);
        const int id=NearbyRival(player,9);
        if(id>=0 && std::abs(player.speed)<6 && bots[id].body.speed<6)
        {
            arrest+=dt;
            if(arrest>=1.6) { Hit(id,bots[id].health,0); arrest=0; }
        }
        else arrest=0;
        return;
    }
    double closest=1e8;
    lockOn=0;
    for(int i=CivilCount+RivalCount;i<BotCount;++i)
    {
        auto& b=bots[i];
        if(!b.active) continue;
        const Point diff=p-b.Pos();
        const double d=diff.length();
        if(b.body.mainRoad!=player.mainRoad && DeckRise(p)>4 && d<80) continue;
        if(!b.chasing && grace<=0 && d<140 && (pursuit || player.speed>35 || heat>1)) HeatUp();
        if(!b.chasing) continue;
        if(b.stun<=0) closest=std::min(closest,d);
        const bool aiming=jammer<=0 && empDelay<=0 && b.stun<=0 && heat>=2 && b.tech<=0 && d>11 && d<135 &&
            diff.dot(b.lane.Dir())>d*.85;
        if(aiming)
        {
            if(b.lock<=0) Say(Notice::EmpWarning);
            b.lock+=dt;
            lockOn=std::max(lockOn,b.lock/2.35);
            if(b.lock>=2.35)
            {
                if(shield<=0) { Damage(9); player.speed*=.73; disabled=1.75; Say(Notice::EmpHit); }
                if(health<=0) { BeginCrash(player,42,1); return; }
                empDelay=12; b.lock=0; b.tech=12+unit()*9;
            }
        }
        else b.lock=0;
    }
    if(!pursuit) return;
    pursuitClock+=dt;
    if(pursuitClock>=34) { pursuitClock=0; HeatUp(); }
    arrest=closest<10 && std::abs(player.speed)<3.6 ? arrest+dt : std::max(0.,arrest-2*dt);
    escape=closest>175 || (jammer>0 && closest>65) ? escape+dt : 0;
    if(escape>=5.5)
    {
        pursuit=false; escape=arrest=0; grace=12;
        for(auto& b:bots) if(b.Cop()) { b.chasing=false; b.lock=0; }
        ++profile.Driver().escapes;
        Award(700+200*heat,Notice::Escaped);
        multiplier=std::min(10,multiplier+1);
        dirty=true;
        Say(Notice::Escaped);
        if(Kind()==Event::Escape) Finish();
    }
    else if(arrest>=3) Finish(true);
}

void RoadSession::Service(const Car& player)
{
    if(health<=0 || serviceDelay>0 || std::abs(player.speed)<1) return;
    for(const auto& stop:Roadside())
        if(stop.Entered(previous,player))
        {
            Refill();
            serviceDelay=12;
            Say(Notice::Repaired);
            dirty=true;
            return;
        }
}
void RoadSession::Awards(double dt,const Car& player)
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
        nitro=std::min(profile.Specs().nitro,nitro+dt*.4);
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
    phase=Phase::Results;
    result.seconds=elapsed+penalty;
    result.place=Racing() ? Position() : 0;
    result.busted=busted;
    auto& driver=profile.Driver();
    if(busted)
    {
        result.lost=unbanked;
        unbanked=0; multiplier=1; pursuit=false; suspects=0;
        arrest=escape=lockOn=0;
        awardTime=taskTime=0;
        dirty=true;
        return;
    }
    int medal=0;
    if(!failure)
    {
        if(Racing()) medal=Kind()==Event::Duel ? (result.place==1 ? 3 : 0) : std::max(0,4-result.place);
        else if(Kind()==Event::Sweep) medal=std::min(3,busts);
        else if(Mission().gold>0)
            medal=result.seconds<=Mission().gold ? 3 : result.seconds<=Mission().gold*1.28 ? 2 :
                result.seconds<=Mission().gold*1.65 ? 1 : 0;
    }
    result.medal=medal;
    if(medal>0)
    {
        const int ms=std::max(1,int(result.seconds*1000));
        const int best=driver.bestMs[event];
        result.record=best==0 || ms<best;
        if(result.record) driver.bestMs[event]=ms;
        driver.stars[event]=std::max(medal,driver.stars[event]);
        ++driver.medals;
        if(medal==3) ++driver.wins;
        const int rate=medal==3 ? 100 : medal==2 ? 70 : 50;
        result.payout=Mission().reward*rate/100;
        // Honour a previously selected single mission on imported careers.
        if(driver.contract==event && driver.lists.active<0)
        {
            result.payout+=2500;
            driver.contract=0;
        }
        Track(Objective::Medal);
        unbanked=std::min(99999999,unbanked+result.payout);
        driver.points=std::min(999999999,driver.points+result.payout);
        multiplier=std::min(10,multiplier+1);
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
        if(!crash.Active() && phase!=Phase::Intro)
        {
            const Point at{player.x,player.y};
            if(!std::isfinite(at.x+at.y) || std::abs(at.x)>20000 || std::abs(at.y)>20000 ||
               BeyondBoundary(DrivingRoad(at,player.mainRoad),at))
                BeginCrash(player,std::max(30.,std::abs(player.speed)),1,true);
            else player.Update(h,gas,steering,brake,Controls(h,nitrous,gas,base),handbrake,pedal,{profile.selected,profile.police});
        }
        Tick(h,player,guest,guestModel);
    }
}

void RoadSession::Tick(double dt,Car& player,const Car* guest,int guestModel)
{
    if(dt<=0 || phase==Phase::Results) return;
    if(phase==Phase::Intro)
    {
        countdown=std::max(0.,countdown-dt);
        if(countdown<=0) { phase=Phase::Running; Say(Notice::Start); }
        return;
    }
    if(health<=0 && !crash.Active()) { BeginCrash(player,42,1); return; }
    if(crash.Active())
    {
        // While the camera tracks the crash, controls, gates and scoring are
        // disabled. Count elapsed race time without running past a checkpoint.
        if(phase==Phase::Running) elapsed+=dt;
        crash.remaining=std::max(0.,crash.remaining-dt);
        if(crash.remaining<=0) EndCrash(player);
        return;
    }
    crash.immunity=std::max(0.,crash.immunity-dt);
    clock+=dt;
    if(phase==Phase::Running) elapsed+=dt;
    auto reduce=[dt](double& v){ v=std::max(0.,v-dt); };
    for(double* v:{&taskTime,&grace,&impact,&hitFlash,&noticeTime,&awardTime,&zoneDelay,&serviceDelay,&empDelay,
        &pulse,&turbo,&jammer,&shield,&disabled,&cooldown[0],&cooldown[1]}) reduce(*v);
    for(auto& t:traps) reduce(t.remaining);
    MoveTraffic(dt,player,guest,guestModel);
    Collision(dt,player);
    if(crash.Active()) return;
    if(health<=0) { BeginCrash(player,42,1); return; }
    CopAI(dt,player);
    if(crash.Active() || phase==Phase::Results) return;
    Awards(dt,player);
    if(phase==Phase::Running && Mission().gates)
    {
        if(cleared<Mission().gates && route.Crossed(previous,player,cleared+1))
        {
            ++cleared;
            Track(Objective::Gates);
            Say(Notice::Gate,cleared,.85);
        }
        if(cleared>=Mission().gates)
        {
            progress=route.length;
            if(!RacePolice()) { Finish(); return; }
        }
        else progress=route.Progress(player,cleared);
        if(RacePolice())
        {
            int done=busts;
            double closest=1e7;
            for(const auto& b:bots)
            {
                if(!b.competitor) continue;
                if(b.finished) ++done;
                else if(b.active) closest=std::min(closest,(b.Pos()-Point{player.x,player.y}).length());
            }
            if(done>=grid || closest>610)
            {
                Finish(false,busts==0);
                return;
            }
        }
    }
    if(Kind()==Event::Escape && elapsed>Mission().gold*1.65) Finish(false,true);
    previous={player.x,player.y};
}
}
