// Authoritative world equipment. Both drivers use the same swept contact
// tests as traffic. A strip has its own lifetime independent of its victims.
bool RoadSession::LayStrip(const Car& car,int level,int first,int last)
{
    const Point pos=Point{car.x,car.y}-car.Direction()*5.;
    const auto road=DrivingRoad(pos,car.mainRoad);
    if(road.distance>road.halfWidth || car.speed<0) return false;
    for(int j=first;j<last;++j) if(traps[j].remaining<=0)
    {
        traps[j]={pos,30.,level,car.mainRoad,true};
        return true;
    }
    return false;
}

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
        const int base=guestAction ? Trap::Area : 0;
        if(!LayStrip(player,level,base,base+2) && !LayStrip(player,level,14,Trap::Count))
        { Say(Notice::Denied); return; }
        Say(Notice::Spikes);
    }
    else
    {
        Pressure({player.x,player.y},level,guestAction ? Friend : Driver,nullptr,player.mainRoad);
        Say(Notice::Pulse);
    }
    --ammo[which];
    cooldown[which]=14.-2.*level;
    dirty=true;
}

namespace
{
void Toss(Trap& t,Point kick,double power)
{
    const bool sliding=t.loose;
    t.loose=true;
    t.velocity=kick+t.velocity*(sliding?.23:0.);
    t.rise=Limit((power-5.)*.24,0.,11.);
    t.spin=(kick.dot(t.Axis().normal())<0 ? -1. : 1.)*Limit(power*.47,2.,15.);
    t.lift=std::max(.01,t.lift);
}
double Gust(Car& car,Point origin,double radius)
{
    const Point offset=Point{car.x,car.y}-origin;
    const double d=offset.length();
    if(d>=radius) return 0.;
    const double force=1.-Smooth((d/radius-.18)/.82);
    const Point axis=d>.01 ? offset*(1./d) : car.Direction();
    car.blast=axis*((radius*.93+4.)*force);
    Contact::ApplyImpulse(car,axis*((radius*.46+2.)*force),axis.dot(car.Direction().normal())*force*.48);
    return force;
}
}
void RoadSession::ReceiveWave(Car& car,bool guest,bool sourceEligible)
{
    auto& seen=guest ? guestSeen : hostSeen;
    if(seen==waveSerial) return;
    seen=waveSerial;
    if(waveTime<=0. || (car.mainRoad!=waveMain && DeckRise(waveOrigin)>3.1)) return;
    if(sourceEligible && waveSource==(guest ? Friend : Driver))
    {
        car.blast=car.Direction()*(-.34*waveRadius);
        impactShake=std::max(impactShake,.78);
        return;
    }
    const double kick=Gust(car,waveOrigin,waveRadius);
    if(kick>0.)
    {
        impactShake=std::max(impactShake,.42+.55*kick);
        const int level=std::clamp(int(std::lround((waveRadius-13.)/3.)),1,PursuitLimit);
        Damage(Car::WaveDamage(level)*kick);
    }
}

void RoadSession::Pressure(Point origin,int level,int source,Car* driver,bool main)
{
    waveTime=pulse=.68;
    waveOrigin=pulseOrigin=origin;
    waveRadius=pulseRadius=13.+level*3.;
    ++waveSerial;
    waveMain=main;
    waveSource=source;
    if(source<0)
    {
        impactShake=std::max(impactShake,.78);
    }
    if(driver) ReceiveWave(*driver,false);
    for(int i=0;i<BotCount;++i)
    {
        auto& b=bots[i];
        if(i==source || Guarding(b) || (!b.active && !b.Retained()) ||
           (DeckRise(origin)>3.1 && b.body.mainRoad!=main)) continue;
        const double pressure=Gust(b.body,origin,waveRadius);
        if(!b.active)
        {
            // Reuse the same envelope as a car-to-wreck collision so
            // the wreck is still a valid traffic snapshot on the peer.
            const double maxSlide=b.Wreck() ? Motorist::WreckSpeed : 8.;
            b.body.speed=Limit(b.body.speed,-maxSlide,maxSlide);
            b.body.yawRate=Limit(b.body.yawRate,-1.6,1.6);
            continue;
        }
        if(!pressure) continue;
        b.decision=0.;
        if(b.role==Role::Racer && source<0) Mark(i);
        Hit(i,Car::WaveDamage(level)*pressure,.12+.28*pressure,source<0 && b.role==Role::Racer);
    }
    CapTraffic();
    for(int i=0;i<Trap::Count;++i)
    {
        auto& t=traps[i];
        if((Trap::Cruiser(i) && t.level==Trap::Crewed) || t.remaining<=0 || (main!=t.main && DeckRise(origin)>3.1) || Trap::Aircraft(i) || (t.airdrop && !t.Armed())) continue;
        const auto offset=t.pos-origin;
        const double d=offset.length();
        if(d>=waveRadius) continue;
        const double power=(waveRadius+3.)*(1.-Smooth(d/waveRadius));
        Toss(t,offset*(power/std::max(.1,d)),power);
        if(Trap::Cruiser(i)) { t.velocity=t.velocity*.56; t.rise=0; t.spin*=.18; }
    }
}

void RoadSession::TouchEquipment(double dt,Car& car,int model,int index)
{
    int touched=0;
    for(int j=0;j<Trap::Count;++j)
    {
        auto& t=traps[j];
        if(t.remaining<=0 || Trap::Aircraft(j) || t.lift>(Trap::Barrier(j)?1.32:.32)) continue;
        const Point delta=Point{car.x,car.y}-t.pos;
        const double span=7.+std::abs(car.speed)*dt;
        if(delta.dot(delta)>span*span || (car.mainRoad!=t.main && DeckRise(t.pos)>3.1)) continue;
        if(t.spikes)
        {
            const int mask=t.Wheels(car,model,dt);
            if(!mask) continue;
            const bool first=car.flatTime<9.45 && !(car.stripContact&(1<<j));
            touched|=1<<j;
            car.flatLevel=std::max(car.flatTime>0 ? car.flatLevel : 1,std::clamp(t.level,1,PursuitLimit));
            car.flatMask|=mask;
            if(!first) continue;
            car.flatTime=10.;
            const double side=(mask&5) && !(mask&10) ? -1. : (mask&10) && !(mask&5) ? 1. : delta.dot(t.Axis().normal())<0 ? -1. : 1.;
            const double slip=side*Smooth(std::abs(car.speed)/16.);
            car.yawRate+=slip*.23;
            car.slip-=slip*.045;
            car.speed*=.93-.06*(car.flatLevel-1);
            const double loss=7.+4.*t.level;
            if(index<0) { Damage(loss); Say(Notice::TechHit); }
            else
            {
                auto& b=bots[index];
                b.boosting=false; b.decision=0.;
                Hit(index,loss,0.,profile.police && b.role==Role::Racer);
            }
        }
        else if(Trap::Barrier(j))
        {
            const auto relative=car.Direction()*car.speed-t.velocity;
            const double speed=relative.length();
            if(!t.PanelHit(car,dt)) continue;
            touched|=1<<j;
            if(speed<.45 || (t.loose && (car.stripContact&(1<<j)))) continue;
            const auto forward=relative*(1./speed);
            const double offset=Limit(delta.dot(forward.normal())/t.Radius(),-1.,1.);
            const double side=offset>0. ? -1. : 1.;
            const bool down=t.loose;
            Toss(t,forward*std::min(39.,speed*.76+.36)+
                forward.normal()*(side*Limit(speed*(.16+.18*std::abs(offset)),.75,8.)),speed);
            t.spin=side*Limit(speed*(.09+.49*std::abs(offset)),1.4,15.);
            if(down) { t.rise*=.65; t.remaining=29.64; }
            else t.remaining=30.;
        }
        else if(Trap::Cruiser(j))
        {
            // A parked road unit is a solid obstacle, never a powered ram.
            const auto parked=t.Parked();
            const ContactBody one(car,model,index<0 ? profile.police : bots[index].Cop());
            const ContactBody two(parked,Trap::ParkedModel,true);
            const auto hit=Contact::Sweep(one,two,dt);
            if(!hit) continue;
            const double v=std::max(0.,hit.closing);
            Contact::PushDriver(car,hit.Correction()*-1.,hit.normal*(-v*1.06),0.,{model,index<0 ? profile.police : bots[index].Cop()});
            if(v<1.8) continue;
            const double loss=Contact::Damage(v);
            t.armour=std::max(0.,t.armour-loss);
            const int slot=GuardSlot(t);
            if(slot>=0)
            {
                auto& patrol=bots[slot];
                patrol.body.Dent(hit.normal*-1.,Contact::SheetLoad(v,loss));
                patrol.health=t.armour;
                if(t.armour<=0.) { Retire(slot,false,false); t={}; }
            }
            car.Dent(hit.normal,Contact::SheetLoad(v,loss));
            if(index<0) Damage(loss);
            else Hit(index,loss,.12,false);
        }
        if(index>=0 && !bots[index].active) break;
    }
    car.stripContact=touched;
}
void RoadSession::CrossTraps(double dt,Car& driver,RoadSession& owner)
{
    const auto push=driver.BlastStep(dt);
    if(push.dot(push)>0.)
    {
        driver.x+=push.x; driver.y+=push.y;
        driver.Confine(dt,{owner.profile.selected,owner.profile.police},push);
        if(driver.contact) driver.blast={};
    }
    TouchEquipment(dt,driver,owner.profile.selected,Driver);
}

int RoadSession::GuardSlot(const Trap& t) const
{
    if(t.level==Trap::Crewed && t.remaining>0)
        for(int i=0;i<BotCount;++i)
            if(Guarding(bots[i]) && (bots[i].Pos()-t.pos).length()<.02) return i;
    return -1;
}

int RoadSession::FreePatrol(const Car& driver,const Car* guest) const
{
    int best=-1;
    double far=520.;
    for(int i=BotCount-1;i>=0;--i)
    {
        const auto& b=bots[i];
        if((i<CivilCount+RivalCount && !Motorist::Reserve(i)) ||
           b.retired>0 || b.competitor || Guarding(b)) continue;
        if(!b.active) return i;
        if(b.Responding()) continue;
        double distance=(b.Pos()-Point{driver.x,driver.y}).length();
        if(guest) distance=std::min(distance,(b.Pos()-Point{guest->x,guest->y}).length());
        if(distance>far) { far=distance; best=i; }
    }
    return best;
}

// Fly in world height. The replicated lift is relative to the local road,
// which can be far below the visible ridge, particularly over tunnels.
static void FlyClear(Trap& craft,Point aim,double speed,double dt,bool main)
{
    const auto delta=aim-craft.pos;
    const double distance=delta.length();
    const double baseline=Pavement::Height(craft.pos,craft.main)+16.;
    const double altitude=baseline+craft.lift;
    const double reach=std::min(distance,Limit(speed*1.7,50.,198.));
    const double desired=distance>.05 ? delta.heading() : craft.yaw;
    craft.probeTime-=dt;
    if(craft.probeTime<=0. || distance<9.)
    {
        craft.probeTime=.12;
        double best=1.e10;
        const double targetFloor=Pavement::Height(aim,main)+16.;
        for(double turn:{0.,.56,-.56,1.08,-1.08})
        {
            const double heading=desired+turn;
            const Point dir{std::cos(heading),std::sin(heading)};
            double need=0.;
            for(double u=std::min(8.,reach);u<=reach;u+=14.)
            {
                const Point p=craft.pos+dir*u;
                const double hill=std::max({Ground(p),Ground(p+dir.normal()*7.),Ground(p-dir.normal()*7.)});
                need=std::max(need,hill+18.-.16*u);
            }
            const double cost=std::max(0.,need-std::max(targetFloor,baseline))+
                21.*std::abs(turn)+5.*std::abs(std::remainder(heading-craft.yaw,2.*Pi));
            if(cost<best) { best=cost; craft.flightFloor=need; craft.flightTurn=turn; }
            if(!turn && (distance<36. || cost<12.)) break;
        }
    }
    const auto course=desired+craft.flightTurn;
    const Point dir{std::cos(course),std::sin(course)};
    // Fly the velocity vector, not instantaneous changes in the suspect's heading.
    const double change=std::remainder(course-craft.yaw,2.*Pi);
    if(distance>2.) craft.yaw=std::remainder(craft.yaw+Limit(change,-1.6*dt,1.6*dt),2.*Pi);
    const auto desiredVelocity=dir*std::min(speed,distance*2.4);
    craft.airSpeed=craft.airSpeed+(desiredVelocity-craft.airSpeed)*(1.-std::exp(-dt*4.3));
    const Point step=craft.airSpeed*dt;
    const double travel=step.length();
    const auto path=step*(1./std::max(.001,travel));
    double floor=0.;
    for(int i=1,count=1+int(travel/5.);i<=count;++i)
    {
        const auto p=craft.pos+step*(double(i)/count);
        floor=std::max({floor,Ground(p),Ground(p+path.normal()*6.),Ground(p-path.normal()*6.)});
    }
    craft.pos=craft.pos+step;
    craft.main=main;
    const double road=Pavement::Height(craft.pos,main)+16.;
    const double next=craft.departing ? altitude+29.*dt :
        Approach(altitude,std::max(road,craft.flightFloor),dt*(altitude<craft.flightFloor?65.:48.));
    craft.lift=Limit(std::max(next,floor+10.)-road,0.,890.);
}

void RoadSession::AdvanceEquipment(double dt,const Car& driver,const Car* guest)
{
    const auto distant=[&](Point p,double range){
        return (p-Point{driver.x,driver.y}).length()>range &&
            (!guest || (p-Point{guest->x,guest->y}).length()>range);
    };
    waveTime=std::max(0.,waveTime-dt);
    for(int i=0;i<Trap::Count;++i)
    {
        auto& t=traps[i];
        if(t.remaining<=0) continue;
        if(Trap::Aircraft(i))
        {
            t.remaining=std::max(1.,t.remaining-dt);
            if(t.departing)
            {
                FlyClear(t,t.pos+t.velocity*2.,t.velocity.length(),dt,t.main);
                if(distant(t.pos,1200.) || t.lift>850.) t={};
            }
            continue;
        }
        if(Trap::Cruiser(i) && t.level==Trap::Crewed)
        {
            const int slot=GuardSlot(t);
            if(slot<0) { t={}; continue; }
            auto& patrol=bots[slot];
            const bool visitor=i>=Trap::Area && guest;
            int quarry=-1;
            Point target=visitor ? Point{guest->x,guest->y} : Point{driver.x,driver.y};
            if(profile.police)
            {
                double best=800.;
                for(int k=CivilCount;k<CivilCount+RivalCount;++k)
                {
                    const auto& b=bots[k];
                    if(!b.active || b.finished || !(Suspect(k) || (RacePolice() && b.competitor))) continue;
                    const double d=(b.Pos()-t.pos).length();
                    if(d<best) { quarry=k; target=b.Pos(); best=d; }
                }
            }
            const bool live=visitor ? remotePursuit : Pursuing() || (!apart && remotePursuit);
            const auto delta=target-t.pos;
            if(!live || distant(t.pos,950.)) t.remaining=0.;
            else if((delta.dot(t.velocity)>5. && delta.length()<175.) || t.armour<240.)
                t.remaining=std::min(t.remaining,1.25);
            if(t.remaining<=1.25) t.remaining-=dt;
            if(t.remaining<=0.)
            {
                patrol.chasing=live && !profile.police;
                patrol.guestTarget=visitor; patrol.quarry=quarry;
                patrol.seen=target; patrol.memory=live ? 4. : 0.;
                patrol.decision=0.;
                t={};
            }
            continue;
        }
        if(t.spikes) t.remaining=std::max(0.,t.remaining-dt);
        if(distant(t.pos,950.)) { t={}; continue; }
        if(!t.loose) continue;
        if(Trap::Barrier(i)) t.remaining=std::max(29.,t.remaining-dt);
        t.pos=t.pos+t.velocity*dt;
        t.yaw=std::remainder(t.yaw+t.spin*dt,2.*Pi);
        t.rise-=12.*dt;
        t.lift+=t.rise*dt;
        if(t.lift<0)
        {
            t.lift=0;
            if(t.rise< -2.) { t.rise*=-.32; t.velocity=t.velocity*.77; t.spin*=-.68; }
            else t.rise=0.;
        }
        const double damping=std::exp(-(t.lift>0 ? .54 : 3.8)*dt);
        t.velocity=t.velocity*damping; t.spin*=damping;
    }
}

void RoadSession::CapTraffic()
{
    for(auto& b:bots) if(b.active)
    {
        const double top=b.Specs(profile).top/3.6;
        b.body.speed=Limit(b.body.speed,-TrafficReverse,b.role==Role::Civilian ? std::min(top,CivilMax) : top);
    }
}

void RoadSession::DispatchTraffic(double dt,Car& driver,const Car* guest)
{
    for(int i=0;i<BotCount;++i)
    {
        auto& b=bots[i];
        if(!b.active || Guarding(b)) continue;
        TouchEquipment(dt,b.body,b.model,i);
        if(!b.active || !b.Cop()) continue;
        b.deviceDelay=std::max(0.,b.deviceDelay-dt);
        if(!b.Responding() || b.deviceDelay>0 || b.stun>0 || SoloIntercept() ||
           b.body.speed<5. || (b.quarry<0 && profile.police)) continue;
        const Car& target=b.quarry>=0 ? bots[b.quarry].body : b.guestTarget && guest ? *guest : driver;
        const Point offset=Point{target.x,target.y}-b.Pos();
        if(offset.dot(offset)>50*50 || !Traffic::Visible(b.body,target,true)) continue;
        const auto f=b.body.Direction();
        const double along=offset.dot(f);
        if(b.strips && along< -12 && along> -46 && std::abs(offset.dot(f.normal()))<2.8 &&
           f.dot(target.Direction())>.82 && LayStrip(b.body,1,14,Trap::Count))
        {
            --b.strips; b.deviceDelay=16.;
        }
        else if(b.waves && offset.length()<8.8 && waveTime<=0 && target.speed>6. && b.impact<=0.)
        {
            Pressure(b.Pos(),1,i,&driver,b.body.mainRoad);
            --b.waves; b.deviceDelay=18.;
        }
    }
}

void RoadSession::Dispatch(double dt,Car& driver,const Car* guest)
{
    AdvanceEquipment(dt,driver,guest);
    ReceiveWave(driver,false);
    CrossTraps(dt,driver,*this);
    DispatchTraffic(dt,driver,guest);
    const bool live=!SoloIntercept() && phase!=Phase::Intro && phase!=Phase::Results;
    apart=guest && (Point{driver.x,driver.y}-Point{guest->x,guest->y}).length()>(apart ? 570. : 710.);
    if(!guest) { remotePursuit=false; remoteHeat=1; remoteLevelClock=remoteEscape=0; }
    else
    {
        bool nearby=false;
        for(auto& b:bots) if(b.active && b.Cop() && !Guarding(b) && Traffic::WithinReach(b.body,*guest,BreakDistance))
        {
            nearby=true;
            if(!profile.police && !b.chasing && Traffic::Violation(*guest) && Traffic::Visible(b.body,*guest,true))
            {
                b.quarry=-1; b.chasing=true; b.guestTarget=true;
                remotePursuit=true;
            }
        }
        if(profile.police) remotePursuit=Pursuing();
        else if(!apart && pursuit && !remotePursuit) { remotePursuit=true; remoteHeat=heat; }
        if(remotePursuit)
        {
            remoteEscape=nearby || profile.police ? 0. : remoteEscape+dt;
            if(remoteEscape>balance.escapeTime) { remotePursuit=false; remoteLevelClock=0; }
            else if(live && (remoteLevelClock+=dt)>=(profile.police?22.:34.))
            { remoteLevelClock=0; remoteHeat=std::min(10,remoteHeat+1); }
        }
    }
    if(live && profile.police && Pursuing())
    {
        pursuitClock+=dt;
        if(pursuitClock>=22.) { pursuitClock-=22.; RaiseDispatch(); }
    }
    Support(dt,driver,guest,0,DistrictHeat(),live && (Pursuing() || (!apart && remotePursuit)));
    Support(dt,guest ? *guest : driver,&driver,Trap::Area,DistrictHeat(true),live && apart && remotePursuit);
}

void RoadSession::Support(double dt,const Car& driver,const Car* guest,int base,int level,bool active)
{
    auto& delay=base ? remoteGate : empDelay;
    delay=std::max(0.,delay-dt);
    auto& aircraft=traps[base+5];
    auto leave=[&](){
        if(aircraft.remaining>0 && !aircraft.departing)
        {
            aircraft.departing=true;
            aircraft.velocity=Point{std::cos(aircraft.yaw),std::sin(aircraft.yaw)}*107.;
        }
    };
    if(!active || level<4) { leave(); return; }
    int id=-1;
    if(profile.police)
    {
        double nearest=apart ? 600. : 1.e10;
        for(int i=CivilCount;i<CivilCount+RivalCount;++i)
        {
            const auto& b=bots[i];
            if(!b.active || b.finished || !(Suspect(i) || (RacePolice() && b.competitor))) continue;
            const double range=(b.Pos()-Point{driver.x,driver.y}).length();
            if(range<nearest) { nearest=range; id=i; }
        }
        if(id<0) { leave(); return; }
    }
    const Car& target=id<0 ? driver : bots[id].body;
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
        if((Point{driver.x,driver.y}-p).length()<50. || (guest && (Point{guest->x,guest->y}-p).length()<50.)) return false;
        for(const auto& b:bots) if(b.active && (b.Pos()-p).length()<26.) return false;
        return true;
    };
    auto& gate=traps[base+2];
    auto& cruiser=traps[base+3];
    auto& teeth=traps[base+6];
    if(delay<=0 && speed>6. && !gate.remaining && !cruiser.remaining && !teeth.remaining)
    {
        const auto site=ahead(std::max(185.,speed*4.3));
        const auto& segment=site.Road();
        const double width=std::min(segment.startWidth,segment.endWidth);
        const Point centre=site.Centre();
        const int slot=FreePatrol(driver,guest);
        if(slot>=0 && !segment.tunnel() && (centre-here).length()>120. && width>=4.55 && clear(centre) &&
           site.Ahead(12.).Dir().dot(site.Dir())>.96)
        {
            const double side=(Random()&1) ? 1. : -1.;
            const auto across=site.Dir().normal()*side;
            // The cruiser and spikes occupy the same edge on a narrow road.
            // Stagger the strip in front. Only a breakaway panel spans the exit.
            const double hard=(level-4)/6.;
            const double gap=std::min(2*width-5.25,6.8-3.4*hard);
            const double covered=2*width-5.25-gap;
            const bool main=segment.main();
            cruiser={centre+across*(width-2.67),30.,Trap::Crewed,main,false};
            cruiser.velocity=site.Dir(); // approach direction, including reverse lanes
            if(cruiser.Parked().Direction().dot(across)>0.) cruiser.yaw=Pi;
            const auto overlap=RoadsideContact::Find(cruiser.pos,cruiser.pos,cruiser.Parked().Direction(),
                {Trap::ParkedModel,true},main);
            if(overlap.depth>0.) cruiser.pos=cruiser.pos-across*(overlap.depth+.08);
            auto& patrol=bots[slot];
            patrol={};
            patrol.active=true; patrol.role=Role::Patrol;
            patrol.model=Trap::ParkedModel; patrol.paint=Fleet[patrol.model].paint;
            patrol.body=cruiser.Parked(); patrol.lane=site;
            patrol.lateral=(patrol.Pos()-centre).dot(site.Dir().normal());
            patrol.goal=patrol.preferred=2.; patrol.cruise=31.;
            patrol.health=cruiser.armour; patrol.nitro=patrol.Specs(profile).nitro;
            teeth={centre+across*(gap-width+std::min(2.,(covered+1.8)*.5))-site.Dir()*3.8,30.,1,main,true};
            teeth.width=Limit((covered+1.8)/4.,.44,1.6);
            if(covered>4.6) teeth.pos=centre+across*(gap-width+2.*teeth.width)-site.Dir()*3.8;
            gate={centre+across*(gap*.5-width),30.,1,main,false};
            gate.width=std::min(1.,(gap-.22)/3.7);
            delay=26.;
            Say(Notice::Reinforced);
        }
        else delay=1.;
    }
    if(level<7 || lane.Road().tunnel()) { leave(); return; }
    if(aircraft.departing) return;
    const double lead=std::max(88.,speed*2.45);
    const auto dropZone=ahead(lead);
    const Point aim=dropZone.Centre();
    if(aircraft.remaining<=0)
    {
        const auto axis=lane.Dir();
        const double side=guest && (Point{guest->x,guest->y}-here).dot(axis.normal())>0. ? -1. : 1.;
        aircraft={here+axis.normal()*(side*620.)-axis*260.,1.,0,lane.Road().main(),false};
        aircraft.lift=260.;
        aircraft.yaw=(aim-aircraft.pos).heading();
    }
    // Hold a world-space orbit point when the target shuffles or spins.
    // Lead is only useful at sustained forward speed, never in reverse.
    const double moving=Smooth((speed-4.)/12.);
    if(!aircraft.acquired)
    {
        aircraft.acquired=true;
        aircraft.hover=here;
        aircraft.cruiseBlend=moving;
        aircraft.flightAim=here+(aim-here)*moving;
    }
    const auto displacement=here-aircraft.hover;
    const double range=displacement.length();
    if(range>4.) aircraft.hover=aircraft.hover+displacement*((range-4.)/range);
    aircraft.cruiseBlend+=(moving-aircraft.cruiseBlend)*(1.-std::exp(-dt*2.8));
    const Point goal=aircraft.hover+(aim-aircraft.hover)*aircraft.cruiseBlend;
    aircraft.flightAim=aircraft.flightAim+(goal-aircraft.flightAim)*(1.-std::exp(-dt*(2.+4.*moving)));
    const double gap=(aim-aircraft.pos).length();
    const double follow=(aircraft.flightAim-aircraft.pos).length();
    const double velocity=std::min(132.,speed*moving+follow*1.16);
    FlyClear(aircraft,aircraft.flightAim,velocity,dt,moving>.5 ? dropZone.Road().main() : target.mainRoad);
    auto& drop=traps[base+4];
    if(aircraft.remaining<=1. && drop.remaining<=0 && !dropZone.Road().tunnel() && gap<10. &&
       aircraft.lift<1. && speed>7. && (aim-here).length()>lead*.7 && clear(aim) &&
       (!cruiser.remaining || (cruiser.pos-aim).length()>72.))
    {
        const double line=Limit((here-lane.Centre()).dot(lane.Dir().normal()),-2.,2.);
        aircraft.remaining=17.;
        drop={dropZone.At(line),30.,2,dropZone.Road().main(),true};
        drop.airdrop=true;
        Say(Notice::Spikes);
    }
}
