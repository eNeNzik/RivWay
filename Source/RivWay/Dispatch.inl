// Included in RoadSession.cpp so the headless simulator and game share
// the same placement, swept contact and pursuit timing.
void RoadSession::Activate(int which,const Car& player)
{
    if(!profile.police || unsigned(which)>=2 || crash.Active() || health<=0 ||
       phase==Phase::Intro || phase==Phase::Results) return;
    const auto& kit=profile.Current();
    const auto device=kit.slots[which];
    if(!PursuitItem(int(device))) return;
    const int level=std::min(PursuitLimit,kit.tech[int(device)]);
    if(!level || !ammo[which]) { Say(Notice::Empty); return; }
    if(cooldown[which]>0) { Say(Notice::Cooldown,int(std::ceil(cooldown[which]))); return; }
    if(device==Gadget::Spikes)
    {
        auto& strip=traps[traps[0].remaining>traps[1].remaining ? 1 : 0];
        if(strip.remaining>0) { Say(Notice::Cooldown); return; }
        const Point behind=Point{player.x,player.y}-Point{std::cos(player.heading),std::sin(player.heading)}*6.;
        const auto ground=DrivingRoad(behind,player.mainRoad);
        if(ground.distance>ground.halfWidth || player.speed<0) { Say(Notice::Denied); return; }
        strip={behind,10.+level,level,player.mainRoad,true};
        Say(Notice::Spikes);
    }
    else
    {
        pulse=.68;
        const double radius=10.+level*3.;
        pulseOrigin={player.x,player.y};
        pulseRadius=radius;
        for(int i=CivilCount;i<CivilCount+RivalCount;++i)
        {
            auto& b=bots[i];
            if(!b.active || b.finished || !Traffic::Visible(player,b.body,true)) continue;
            const Point offset=b.Pos()-Point{player.x,player.y};
            const double d=offset.length();
            if(d<.01 || d>=radius) continue;
            const double pressure=1.-Smooth(d/radius);
            Mark(i);
            Contact::ApplyImpulse(b.body,offset*((6.+level*3.)*pressure/d),0.);
            Hit(i,(18.+level*11.)*pressure,.16+.36*pressure,true);
        }
        Say(Notice::Pulse);
    }
    --ammo[which];
    cooldown[which]=14.-2.*level;
    dirty=true;
}

// Slots 0/1 are hand-laid strips, 2/3 are lightweight road gates,
// 4 is an air drop and 5 is the aircraft. The same six records travel
// in save games and convoy snapshots. Each strip is spent on first hit.
void RoadSession::CrossTraps(double dt,Car& driver,RoadSession& owner)
{
    for(int j=0;j<5;++j)
    {
        auto& t=traps[j];
        if((j==4 && t.remaining>13.25) || !t.Crossed(driver,dt)) continue;
        driver.speed*=t.spikes ? .65-.08*t.level : .87;
        if(t.spikes) owner.disabled=std::max(owner.disabled,.85+.45*t.level);
        owner.Damage(t.spikes ? 12.+8.*t.level : 6.);
        owner.Say(Notice::TechHit);
        t.remaining=0.;
    }
}

void RoadSession::Dispatch(double dt,Car& driver)
{
    empDelay=std::max(0.,empDelay-dt);
    CrossTraps(dt,driver,*this);
    for(int j=0;j<5;++j)
    {
        auto& t=traps[j];
        if(t.remaining<=0 || (j==4 && t.remaining>13.25)) continue;
        for(int i=0;i<BotCount;++i)
        {
            auto& b=bots[i];
            if(!b.active || !t.Crossed(b.body,dt)) continue;
            b.body.speed*=t.spikes ? .65-.08*t.level : .87;
            b.boosting=false;
            Hit(i,t.spikes ? 12.+8.*t.level : 6.,t.spikes ? .85+.45*t.level : .08,
                profile.police && b.role==Role::Racer);
            t.remaining=0.;
            break;
        }
    }
    auto& aircraft=traps[5];
    if(!Pursuing() || SoloIntercept() || phase==Phase::Intro || phase==Phase::Results)
    {
        aircraft.remaining=0.;
        return;
    }
    if(profile.police)
    {
        pursuitClock+=dt;
        if(pursuitClock>=22.) { pursuitClock-=22.; RaiseDispatch(); }
    }
    if(heat<5) return;
    int id=-1;
    if(profile.police)
    {
        double nearest=1.e10;
        for(int i=CivilCount;i<CivilCount+RivalCount;++i)
        {
            const auto& b=bots[i];
            if(!b.active || b.finished || !(Suspect(i) || (RacePolice() && b.competitor))) continue;
            const double range=(b.Pos()-Point{driver.x,driver.y}).length();
            if(range<nearest) { nearest=range; id=i; }
        }
        if(id<0) { aircraft.remaining=0.; return; }
    }
    const auto& target=id<0 ? driver : bots[id].body;
    const auto lane=id<0 ? Lane::Aligned(target) : bots[id].lane;
    const double speed=std::max(0.,target.speed);
    const Point here{target.x,target.y};
    auto ahead=[&](double distance)
    {
        if(id>=0 && bots[id].competitor) return route.At(bots[id].progress+distance);
        Lane next=lane;
        next.Advance(distance,nullptr,id+1);
        return next;
    };
    auto clear=[&](Point p)
    {
        if((Point{driver.x,driver.y}-p).length()<50.) return false;
        for(const auto& b:bots) if(b.active && (b.Pos()-p).length()<26.) return false;
        return true;
    };
    if(empDelay<=0 && speed>6.)
    {
        const auto site=ahead(std::max(155.,speed*3.9));
        const auto& segment=site.Road();
        const double width=std::min(segment.startWidth,segment.endWidth);
        const Point centre=site.Centre();
        if(!segment.tunnel() && (centre-here).length()>100. && width>=4.5 && clear(centre) &&
           site.Ahead(12.).Dir().dot(site.Dir())>.92)
        {
            // Fill from one verge only. Keep a continuous opening >= 4.6 m.
            const double side=(Random()&1) ? 1. : -1.;
            for(int k=0;k<2;++k)
            {
                if(width*2.-3.8*(k+1)<4.6) break;
                traps[2+k]={centre+site.Dir().normal()*(side*(width-2.-3.75*k)),15.,1,segment.main(),false};
            }
            empDelay=26.;
            Say(Notice::Reinforced);
        }
        else empDelay=1.;
    }
    if(heat<7 || lane.Road().tunnel()) { aircraft.remaining=0.; return; }
    const double lead=std::max(88.,speed*2.45);
    const auto dropZone=ahead(lead);
    const Point aim=dropZone.Centre();
    if(aircraft.remaining<=0)
        aircraft={here+lane.Dir().normal()*32.-lane.Dir()*18.,1.,0,lane.Road().main(),false};
    const Point delta=aim-aircraft.pos;
    const double gap=delta.length();
    aircraft.pos=aircraft.pos+delta*std::min(1.,dt*std::min(96.,speed+gap*.73)/std::max(.01,gap));
    aircraft.remaining=std::max(1.,aircraft.remaining);
    aircraft.main=dropZone.Road().main();
    if(aircraft.remaining<=1. && traps[4].remaining<=0 && !dropZone.Road().tunnel() && gap<10. && speed>7. &&
       (aim-here).length()>lead*.7 && clear(aim) &&
       (traps[2].remaining<=0 || (traps[2].pos-aim).length()>65.))
    {
        const double line=Limit((here-lane.Centre()).dot(lane.Dir().normal()),-2.,2.);
        aircraft.remaining=17.; // Avoid immediately replacing a spent strip.
        traps[4]={dropZone.At(line),14.,2,dropZone.Road().main(),true};
        Say(Notice::Spikes);
    }
}
