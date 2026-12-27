#include "RoadSession.h"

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
        const auto lane=Events[i].Line();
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
    route={};
    progress=elapsed=penalty=arrest=escape=lockOn=clock=0;
    countdown=Kind()==Event::Cruise || rolling ? 0 : 3.8;
    phase=countdown>0 ? Phase::Intro : Kind()==Event::Cruise ? Phase::Drive : Phase::Running;
    cleared=busts=grid=0;
    notice=bonus=Notice::None;
    noticeTime=awardTime=hitFlash=pulse=shield=jammer=disabled=turbo=0;
    refillDelay=impact=spawnDelay=drift=fast=pursuitClock=0;
    zone=-1; cameraDelay=serviceDelay=zoneDistance=zoneTime=0; empDelay=6;
    rail=boosting=false;
    pursuit=Kind()==Event::Pursuit || Kind()==Event::Escape;
    heat=profile.police ? 0 : pursuit ? Mission().tier+1 : 1;
    grace=pursuit ? 0 : 4;
    const Lane start=rolling ? Lane::Under(player) : Mission().Line();
    if(!rolling)
    {
        player={};
        start.Place(player,2.1);
        Refill();
    }
    else
    {
        health=carriedHealth; nitro=carriedNitro; ammo=carriedAmmo;
    }
    previous={player.x,player.y};
    if(Mission().gates>0) route.Build(start,Mission().metres,Mission().gates);
    if(Racing()) grid=Kind()==Event::Duel ? 1 : 5;
    if(RacePolice()) grid=Kind()==Event::Intercept ? 1 : 3;
    for(int n=0;n<grid;++n)
    {
        const double s=rolling ? 6 : (RacePolice() ? 58 : 7)+14*(n/2);
        const double side=(n%2 ? 1 : -1)*2.4;
        Spawn(CivilCount+n,route.At(s),side,rolling ? std::max(10.,player.speed) : RacePolice() ? 13. : 0,true);
        auto& b=bots[CivilCount+n];
        b.progress=s;
        if(rolling && other.active) { b.model=other.model; b.paint=other.paint; }
    }
    FillRoad(player,true);
    if(rolling) Say(Notice::Start);
}

void RoadSession::Cruise(Car& player)
{
    const bool refill=health<=0 || result.busted;
    const auto savedHeat=heat;
    const bool chased=pursuit && !result.busted;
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
    impact=1;
    Say(Notice::Reset);
}

void RoadSession::Say(Notice what,int number,double duration)
{
    notice=what;
    noticeTime=duration;
    value=number;
}
void RoadSession::Award(int amount,Notice why)
{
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
    if(shield>0) return;
    health=std::max(0.,health-amount);
    hitFlash=.46;
}
void RoadSession::Hit(int i,double amount,double seconds)
{
    auto& b=bots[i];
    if(!b.active || b.role==Role::Civilian || b.finished) return;
    b.stun=std::max(seconds,b.stun);
    b.health-=amount;
    b.lock=0;
    if(b.health>0) return;
    b.active=false;
    b.retired=8;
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
    if(hits) Award(250*hits,Notice::TechHit);
}

void RoadSession::Collision(double dt,Car& player)
{
    const Point p{player.x,player.y},forward{std::cos(player.heading),std::sin(player.heading)};
    if(player.contact && !rail && impact<=0)
    {
        if(Kind()==Event::Response) { penalty+=2; Say(Notice::Penalty,2); }
        Damage(2+std::abs(player.speed)*.08+std::abs(player.longitudinalG)*3.5);
        impact=.6;
    }
    rail=player.contact;
    for(int i=0;i<BotCount;++i)
    {
        auto& b=bots[i];
        if(!b.active || b.finished) continue;
        const auto at=b.Pos();
        const Point d=at-p;
        if(b.role!=Role::Civilian && !(profile.police && b.Cop()))
            for(auto& t:traps)
                if(t.remaining>0 && (t.main==b.body.mainRoad || DeckRise(at)<4) &&
                    (at-t.pos).length()<(t.spikes ? 4.8 : 3.4))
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
        if(std::abs(side)>=2.02 || std::abs(along)>=4.25) continue;
        const double closing=(forward*player.speed-b.lane.Dir()*b.body.speed).length();
        if(b.impact<=0 && closing>1.5)
        {
            if(Kind()==Event::Response) { penalty+=3; Say(Notice::Penalty,3); }
            Damage(Limit(1.5+closing*.24,2,26));
            const bool attack=profile.police && b.role==Role::Racer;
            if(!profile.police && b.Cop() && !pursuit && grace<=0) HeatUp();
            const bool empowered=shield>0;
            if(!empowered) player.speed*=along<0 ? .96 : std::abs(side)>1.4 ? .85 : .62;
            else if(b.role!=Role::Civilian) Award(200,Notice::TechHit);
            b.body.speed*=attack ? .38 : .69;
            Hit(i,(attack ? 26 : 9)+closing*.39+(empowered ? 40 : 0),attack ? .7 : .22);
            b.impact=b.Cop() ? 3.8 : 1.3;
        }
        const double push=std::copysign(std::min(2.03-std::abs(side),6*dt),side);
        b.lateral=Limit(b.lateral+push*(b.lane.Dir().dot(forward)>0 ? 1 : -1),-5.4,5.4);
        if(std::abs(along)<3.6)
        {
            const Point away=forward.normal()*(push*.5);
            player.x-=away.x; player.y-=away.y;
            player.Confine(dt);
        }
    }
}

void RoadSession::CopAI(double dt,Car& player)
{
    const Point p{player.x,player.y};
    if(profile.police)
    {
        const int id=NearbyRival(player,9);
        if(id>=0 && std::abs(player.speed)<6 && bots[id].body.speed<6)
        {
            arrest+=dt;
            if(arrest>=1.6) { Hit(id,200,0); arrest=0; }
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

void RoadSession::Awards(double dt,const Car& player)
{
    const Point p{player.x,player.y};
    const double speed=std::abs(player.speed);
    if(speed>52)
    {
        fast+=dt;
        if(fast>=5) { Award(200,Notice::Speed); fast=0; }
    }
    else fast=0;
    if(player.Drifting() && !player.contact)
    {
        drift+=dt*speed;
        nitro=std::min(profile.Specs().nitro,nitro+dt*.4);
    }
    else if(drift>0)
    {
        if(drift>10) Award(int(std::round(drift)),Notice::Drift);
        drift=0;
    }
    // A speed camera and a service point on the approach to each start.
    bool camera=false,service=false;
    if(Kind()==Event::Cruise || !Mission().gates)
    {
        for(const auto& e:Events)
        {
            if((p-e.start).length()>680) continue;
            auto line=e.Line();
            if(line.Road().main()!=player.mainRoad && DeckRise(p)>4) continue;
            camera|=(line.Ahead(230).Centre()-p).length()<16;
            service|=(line.Ahead(-150).Centre()-p).length()<16;
        }
    }
    else if(cleared<Mission().gates)
    {
        const auto n=cleared+1;
        const double s=route.Gate(n);
        if(n%4==1) camera=(p-route.At(s-96).Centre()).length()<16;
        if(n%(Mission().gates>30 ? 2 : 4)==0) service=(p-route.At(s-90).Centre()).length()<16;
    }
    if(camera && cameraDelay<=0 && speed>18)
    {
        auto& career=profile.Driver();
        const int kmh=int(speed*3.6+.5);
        Award(kmh>career.bestSpeed ? 500 : 100,Notice::Camera);
        career.bestSpeed=std::max(kmh,career.bestSpeed);
        dirty=true;
        Say(Notice::Camera,kmh);
        cameraDelay=12;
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
            zone=-1;
        }
    }
    if(service && serviceDelay<=0 && speed>3)
    {
        Refill();
        serviceDelay=12;
        Say(Notice::Repaired);
    }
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
        unbanked=0; multiplier=1; pursuit=false;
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
        if(driver.contract==event)
        {
            result.payout+=2500;
            driver.contract=0;
        }
        unbanked=std::min(99999999,unbanked+result.payout);
        driver.points=std::min(999999999,driver.points+result.payout);
        multiplier=std::min(10,multiplier+1);
        dirty=true;
    }
    if(profile.police) Bank();
}

void RoadSession::Drive(Car& player,double dt,int gas,double steering,bool brake,bool nitrous,const Tuning& base,bool handbrake)
{
    // Integrate the player and traffic on the same short steps. A pair of
    // oncoming cars can otherwise pass through one another at low frame rates.
    const double time=std::min(.25,dt);
    const int steps=int(std::ceil(time*60.));
    for(int i=0;i<steps && phase!=Phase::Results;++i)
    {
        const double h=time/steps;
        if(phase!=Phase::Intro)
            player.Update(h,gas,steering,brake,Controls(h,nitrous,gas,base),handbrake);
        Tick(h,player);
    }
}

void RoadSession::Tick(double dt,Car& player)
{
    if(dt<=0 || phase==Phase::Results) return;
    if(phase==Phase::Intro)
    {
        countdown=std::max(0.,countdown-dt);
        if(countdown<=0) { phase=Phase::Running; Say(Notice::Start); }
        return;
    }
    clock+=dt;
    if(phase==Phase::Running) elapsed+=dt;
    auto reduce=[dt](double& v){ v=std::max(0.,v-dt); };
    for(double* v:{&grace,&impact,&hitFlash,&noticeTime,&awardTime,&cameraDelay,&serviceDelay,&empDelay,
        &pulse,&turbo,&jammer,&shield,&disabled,&cooldown[0],&cooldown[1]}) reduce(*v);
    for(auto& t:traps) reduce(t.remaining);
    MoveTraffic(dt,player);
    Collision(dt,player);
    if(health<=0) { Finish(true); return; }
    CopAI(dt,player);
    if(phase==Phase::Results) return;
    Awards(dt,player);
    if(phase==Phase::Running && Mission().gates)
    {
        if(cleared<Mission().gates && route.Crossed(previous,player,cleared+1))
        {
            ++cleared;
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
