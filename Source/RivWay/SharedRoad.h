#pragma once
#include "DrivePair.h"
#include "RoadSession.h"
#include "VehicleContact.h"
#include "ConvoyState.h"
#include <type_traits>

namespace RivWay
{
// The host owns the road, the event clock and both vehicles. Only a validated
// loadout and inputs may come from the guest. No career files travel to peers.
struct DriverStyle
{
    uint8_t model=0,paint=0,rims=0,stripe=0;
    std::array<uint8_t,StatCount> levels{};
    std::array<uint8_t,2> tech{},power{};
    std::array<char,8> plate{};
    static DriverStyle Pack(const Profile& p)
    {
        DriverStyle o;
        const auto& c=p.Current();
        o.model=uint8_t(p.selected); o.paint=uint8_t(c.paint);
        o.rims=uint8_t(c.rims); o.stripe=uint8_t(c.stripe); o.plate=c.plate;
        for(int i=0;i<StatCount;++i) o.levels[i]=uint8_t(c.levels[i]);
        for(int i=0;i<2;++i)
        {
            o.tech[i]=uint8_t(c.slots[i]);
            o.power[i]=uint8_t(c.tech[o.tech[i]]);
        }
        return o;
    }
    bool Valid() const
    {
        if(model>=CarCount || paint>=PaintCount || rims>=6 || stripe>=4 || !plate[0] ||
            plate.back() || tech[0]==tech[1]) return false;
        for(char ch:plate) if(ch && !(ch>='A' && ch<='Z') && !(ch>='0' && ch<='9')) return false;
        for(auto level:levels) if(level>MaxLevel) return false;
        for(int i=0;i<2;++i)
            if(tech[i]>=GadgetCount || (!power[i] && !PursuitItem(tech[i])) || power[i]>TechLimit ||
               (InGarage(true,model) && PursuitItem(tech[i]) && power[i]>PursuitLimit)) return false;
        return true;
    }
    Setup Look() const
    {
        Setup out;
        out.paint=paint; out.stripe=stripe; out.rims=rims; out.plate=plate; out.owned=true;
        for(int i=0;i<StatCount;++i) out.levels[i]=levels[i];
        for(int i=0;i<2;++i) { out.slots[i]=Gadget(tech[i]); out.tech[tech[i]]=power[i]; }
        return out;
    }
};
struct Commands
{
    Packet link{};
    DriverStyle style;
    uint8_t boost=0, pedal=255;
    ChallengeKey request;
    uint8_t lights=0,garage=0;
};
struct TrafficPose
{
    float x=0,y=0,heading=0,speed=0,progress=0,hp=0;
    uint8_t role=0,model=0,paint=0,flags=0;
    static TrafficPose Pack(const Motorist& b)
    {
        return {float(b.body.x),float(b.body.y),float(b.body.heading),float(b.body.speed),float(b.progress),
            float(b.health),uint8_t(b.role),uint8_t(b.model),uint8_t(b.paint),
            uint8_t(int(b.active) | b.competitor<<1 | b.chasing<<2 | b.finished<<3 | b.body.mainRoad<<4 |
                    b.Responding()<<5 | (b.active ? b.boosting : b.Impounded())<<6 | b.Retained()<<7)};
    }
    bool Valid(int slot) const
    {
        if(role>uint8_t(Role::Enforcer) || paint>=PaintCount ||
            model>=CarCount+(role==0 ? CivilModels : 0)) return false;
        if(flags&128)
        {
            if((flags&1) || std::abs(speed)>((flags&64) ? 8.1 : Motorist::WreckSpeed+.1)) return false;
            if(flags&64)
            {
                if(hp<0 || role!=uint8_t(Role::Racer) || slot>=CivilCount+RivalCount)
                    return false;
            }
            else if(hp!=0) return false;
        }
        if((flags&1) && ((slot<CivilCount ? (flags&2)!=0 : role==0) || (!Motorist::Reserve(slot) && (slot>=CivilCount+RivalCount)!=(role>=2)))) return false;
        return std::abs(x)<25000 && std::abs(y)<25000 && std::abs(heading)<6.4 && ((flags&128) || speed>=-TrafficReverse-.001) &&
            speed<=145 && progress>=((flags&2) ? -300. : 0.) && progress<50000*Destination::DistanceFactor && std::abs(hp)<1500;
    }
    void Apply(Motorist& b,double dt,bool snap) const
    {
        const bool newCar=(!b.active && !b.Retained()) || b.model!=model || b.paint!=paint ||
            int(b.role)!=role || std::hypot(x-b.body.x,y-b.body.y)>15;
        const double fireLeft=!newCar && b.Wreck() ? std::max(0.,b.FireLeft()-dt) : Motorist::FireSeconds;
        const double a=(snap || newCar) ? 1. : 1-std::exp(-24*dt);
        // Derive front wheel lock from the interpolated arc, without adding
        // a second stream of steering data to every network frame.
        if(newCar)
        {
            // Clear the old occupant even while the companion datagram
            // carrying this car's panels and wheels is still in transit.
            b.body={}; b.nitro=0.;
            b.intervening=b.emergency=false;
        }
        else if(dt>0 && !(flags&128))
        {
            const double yaw=std::remainder(heading-b.body.heading,2*Pi)*a;
            const double axle=AxleSpacing(model);
            const double travel=std::copysign(std::max(1.,std::abs(double(speed))),double(speed))*dt;
            const double steer=std::atan(axle*yaw/travel);
            b.body.steer+=(Limit(steer,-.64,.64)-b.body.steer)*(1-std::exp(-15*dt));
        }
        b.body.x+=(x-b.body.x)*a; b.body.y+=(y-b.body.y)*a;
        b.body.heading=std::remainder(b.body.heading+std::remainder(heading-b.body.heading,2*Pi)*a,2*Pi);
        b.body.speed=speed; b.body.mainRoad=(flags&16)!=0;
        if(!(flags&128)) b.body.wheelAngle=std::remainder(b.body.wheelAngle+speed*dt/RollingRadius(model),2*Pi);
        b.progress=progress; b.health=hp;
        b.role=Role(role); b.model=model; b.paint=paint;
        b.active=(flags&1)!=0; b.competitor=(flags&2)!=0; b.chasing=(flags&4)!=0; b.finished=(flags&8)!=0;
        // A retired vehicle cannot use nitrous. Reuse that bit so an
        // impound never flashes as a fire before the wheel packet arrives.
        b.boosting=b.active && (flags&64);
        b.arrested=(flags&192)==192;
        // Advance through lost wheel packets instead of restarting halfway
        // through the fire on every pose. New wrecks begin at ignition.
        b.retired=b.arrested ? 1. : (flags&128) ? 1.+fireLeft : 0.;
        b.quarry=(flags&32) && !b.chasing ? CivilCount : -1;
    }
};

struct SharedFrame
{
    Commands driver;
    double time=0,islandClock=0;
    std::array<TrafficPose,BotCount> traffic{};
    // Separate bytes avoid padding each pose. Guests see the same armour and body damage.
    std::array<uint8_t,BotCount> upgrades{};
    int32_t edge=0,event=0,phase=0,cleared=0,grid=0,busts=0,heat=0,score=0,multiplier=1;
    double origin=0.;
    float elapsed=0,countdown=0,progress=0,penalty=0,escape=0,arrest=0;
    float nitro=0,health=0,cooldown[2]{},pulse=0,turbo=0,shield=0,jammer=0;
    uint8_t ammo[2]{},flags=0,message=0,suspects=0;
    float noticeTime=0,chaseBanner=0;
    float crashTime=0,crashForce=0,crashSide=1;
    float roll=0,lift=0,originX=0,originY=0,incomingX=0,incomingY=0;
    uint8_t tracking=0,condition=255,groupSize=0,groupAhead=0,correction=0,checks=2;
    AirPose hostBody;
    float pitch=0,sessionClock=0,shock=0;
    MatchState match;
    bool Valid() const
    {
        if(checks>3 || groupSize>100 || (groupSize && groupAhead>=groupSize) || (!groupSize && groupAhead) || !(std::abs(chaseBanner)<=1) || !hostBody.Valid() || !(std::abs(pitch)<=1.) ||
           !(sessionClock>=0 && sessionClock<1e9 && shock>=0 && shock<=1) || driver.lights>1) return false;
        if(!(crashTime>=0 && crashTime<=3.06 && crashForce>=0 && crashForce<=108 && std::abs(crashSide)==1)) return false;
        if(!(std::abs(roll)<25 && std::abs(lift)<=100 && std::abs(originX)<25000 && std::abs(originY)<25000 &&
            std::abs(incomingX)<155 && std::abs(incomingY)<155 && tracking<2)) return false;
        if(!(time>=0 && time<1.e9 && islandClock>=0 && islandClock<1.e9) ||
           !driver.style.Valid() || !CanDrive((flags&1)!=0,driver.style.model) ||
           event<0 || event>=EventCount || phase<0 || phase>int(Phase::Results) ||
           edge<0 || edge>=int(Roads().size())*2 || !(origin>=0 && origin<=Lane{edge}.Road().length+.001) ||
           !Events[event].Available((flags&1)!=0) || flags>=32 || driver.boost>1 ||
           !match.Valid(event,phase,grid,(flags&1)!=0) ||
           cleared<0 || cleared>(match.rival>=0 ? 1 : Events[event].gates) || grid<0 || grid>RivalCount ||
           heat<0 || heat>10 || score<0 || score>99999999 || multiplier<1 || multiplier>10 ||
           busts<0 || busts>100000 || message>uint8_t(Notice::NitroSide) || suspects>=(1<<RivalCount)) return false;
        if(!(progress>=0 && progress<=(match.rival>=0 ? match.distance : Events[event].metres)+.01 && elapsed>=0 && elapsed<1e8 &&
             penalty>=0 && penalty<1e8 && health>=0 && health<=475 && nitro>=0 && nitro<=10.01 &&
             countdown>=0 && countdown<=RoadSession::IntroDuration+.001 && ammo[0]<=TechLimit+2 && ammo[1]<=TechLimit+2)) return false;
        for(float n:{cooldown[0],cooldown[1],escape,arrest,pulse,turbo,shield,jammer,noticeTime})
            if(!(n>=0 && n<100)) return false;
        for(int i=0;i<BotCount;++i) if(!traffic[i].Valid(i) || upgrades[i]>MaxLevel) return false;
        return true;
    }
};
static_assert(sizeof(SharedFrame)<1150 && std::is_trivially_copyable_v<SharedFrame>);
static_assert(sizeof(Commands)<=160 && std::is_trivially_copyable_v<Commands>);

// Interpolate at a point just behind the host's monotonic simulation clock.
// Wall clocks are never compared between devices. Keep two or three frames
// of slack for jitter and drop old samples after a teleport or new event.
struct MotionBuffer
{
    static constexpr double Delay=.055;
    std::array<SharedFrame,6> ring{};
    int size=0;
    double play=0;
    void Push(const SharedFrame& frame)
    {
        if(size)
        {
            const auto& last=ring[size-1];
            if(last.event!=frame.event || last.match.rival!=frame.match.rival ||
               last.match.distance!=frame.match.distance || frame.time<last.time || frame.time-last.time>.4) size=0;
            else if(frame.time==last.time) { ring[size-1]=frame; return; }
        }
        if(!size) play=frame.time-Delay;
        if(size==int(ring.size()))
        {
            for(int i=1;i<size;++i) ring[i-1]=ring[i];
            --size;
        }
        ring[size++]=frame;
    }
    static double Angle(double a,double b,double t)
    { return std::remainder(a+std::remainder(b-a,2*Pi)*t,2*Pi); }
    static Car Blend(const Pose& a,const Pose& b,double t)
    {
        Car out=b.Unpack();
        if(std::hypot(b.x-a.x,b.y-a.y)>15 || ((b.edge^a.edge)&2)) return out;
        out.x=a.x+t*(b.x-a.x); out.y=a.y+t*(b.y-a.y);
        out.heading=Angle(a.heading,b.heading,t);
        out.wheelAngle=Angle(a.angle,b.angle,t);
        out.rearOffset=Angle(a.rear,b.rear,t);
        out.steer=a.steer+t*(b.steer-a.steer);
        out.speed=a.speed+t*(b.speed-a.speed);
        out.slip=Angle(a.slip,b.slip,t);
        out.yawRate=a.yaw+t*(b.yaw-a.yaw);
        out.driftSide=a.slide+t*(b.slide-a.slide);
        return out;
    }
    void Sample(double dt,Car& owner,Car& guest,RoadSession& scene)
    {
        if(!size) return;
        const double newest=ring[size-1].time;
        play=std::max(play,newest-.16);
        play=std::min(newest,play+dt*Limit(1+(newest-Delay-play-dt)*3,.91,1.12));
        int i=0;
        while(i+1<size && ring[i+1].time<play) ++i;
        const auto& a=ring[i];
        const auto& b=ring[std::min(size-1,i+1)];
        const double t=b.time>a.time ? Limit((play-a.time)/(b.time-a.time),0,1) : 1;
        owner=Blend(a.driver.link.host,b.driver.link.host,t);
        guest=Blend(a.driver.link.guest,b.driver.link.guest,t);
        for(int k=0;k<BotCount;++k)
        {
            const auto& p=a.traffic[k];
            auto q=b.traffic[k];
            if((p.flags&1) && (q.flags&1) && p.model==q.model && std::hypot(q.x-p.x,q.y-p.y)<15)
            {
                q.x=float(p.x+t*(q.x-p.x)); q.y=float(p.y+t*(q.y-p.y));
                q.heading=float(Angle(p.heading,q.heading,t));
                q.speed=float(p.speed+t*(q.speed-p.speed));
            }
            const auto& latest=ring[size-1].traffic[k];
            // A changing siren or boost is not a teleport. Keep the buffered
            // position and apply only the newest presentation flags.
            if(latest.model!=q.model || latest.paint!=q.paint || latest.role!=q.role ||
               ((latest.flags^q.flags)&1) || std::hypot(latest.x-q.x,latest.y-q.y)>34.) q=latest;
            else
            {
                q.flags=latest.flags;
                // Rank and health refer to the same tick as the humans.
                q.progress=latest.progress;
                q.hp=latest.hp;
            }
            q.Apply(scene.bots[k],(b.flags&4) ? 0. : dt,true);
            scene.bots[k].upgradeFloor=ring[size-1].upgrades[k];
        }
    }
    void Details(const RoadObjects& details,RoadSession& scene,Car& owner,Car& guest) const
    {
        // A late packet is useful while it still describes this car.
        // Join on the original snapshot, not just on a reusable slot.
        for(int i=size-1;i>=0;--i)
        {
            const auto& frame=ring[i];
            if(frame.driver.link.sequence!=details.sequence) continue;
            for(int k=0;k<BotCount;++k)
            {
                auto& b=scene.bots[k];
                const auto& pose=frame.traffic[k];
                if(b.model!=pose.model || b.paint!=pose.paint || int(b.role)!=pose.role ||
                   std::hypot(b.body.x-pose.x,b.body.y-pose.y)>34.) continue;
                if(bool(pose.flags&128)!=b.Retained() ||
                   (b.Retained() && bool(pose.flags&64)!=b.Impounded())) continue;
                details.cars[k].Apply(b);
                if(details.damaged==k) details.traffic.Apply(b.body);
            }
            details.owner.Apply(owner);
            details.visitor.Apply(guest);
            details.ApplyTraps(scene);
            return;
        }
    }
};

struct Convoy
{
    Pair pair;
    DriverStyle friendStyle;
    RoadSession support;
    SharedFrame frame;
    RaceRoute alternate;
    MotionBuffer motion;
    double time=0;
    bool waiting=true,peerBoost=false,first=true,awaitingCareer=false;
    explicit Convoy(uint64_t id=0,bool owner=false):pair(id,owner) {}

    // Only the owner chooses endpoints, advances the invitation timer and
    // awards places. A client can name a nearby car but never a position.
    ChallengeKey key;
    bool pending=false,lights=false,peerLights=false,settled=false,reported=false;
    bool parked=false,wantGarage=false,inGroup=false;
    RacePartner entrant;
    uint32_t waveReceived=0,waveFired=0;
    int garage=-1;
    uint8_t inviting=0;
    uint16_t delivered=0;
    double remaining=0.,receiptLife=0.;
    MatchState receipt;
    RoadObjects objects,queued;
    DispatchFrame equipment,nextEquipment;
    DispatchFrame SendEquipment(const RoadSession& s,const Car& host) const
    {
        DispatchFrame out;
        out.lobby=pair.lobby; out.sequence=pair.sent;
        out.Capture(s,host,pair.other);
        return out;
    }
    bool ReadEquipment(const DispatchFrame& in)
    {
        if(pair.host || !pair.lobby || in.lobby!=pair.lobby || in.signature!=Pair::version ||
           in.sequence<=equipment.sequence || in.sequence==nextEquipment.sequence || !in.Valid()) return false;
        if(in.sequence>pair.received)
        {
            if(in.sequence<nextEquipment.sequence) return false;
            nextEquipment=in;
        }
        else equipment=in;
        return true;
    }
    double islandClock=0.;
    double SceneTime(double local)
    {
        // Preserve the existing phase on the host as people join and leave.
        if(pair.host || !pair.received) return islandClock=local;
        return std::max(0.,frame.islandClock-Limit(frame.time-motion.play,0.,.16));
    }
    AirPose FriendBody() const { return pair.host ? AirPose::Pack(support.crash) : frame.hostBody; }
    bool Ready() const { return pair.received && pair.silence<=.5 && !parked && (pair.host || !waiting); }
    int Prompt(const RoadSession& s,const Car& car) const
    {
        if(!Ready() || !s.FreeToDuel()) return -1;
        const bool near=RoadSession::Alongside(car,pair.other);
        if(inviting) return near ? DuelState::Peer : -1;
        if(s.duel.seconds>0 && s.duel.offer>=0 && s.DuelOpponent(car)==s.duel.offer) return s.duel.offer;
        return near ? DuelState::Peer : s.DuelOpponent(car);
    }
    bool Sent() const { return inviting==(pair.host ? 1 : 2); }
    bool Action(RoadSession& s,Car& host,bool visitor,int rival,bool accept)
    {
        if(!Ready() || !s.FreeToDuel() || support.health<=0 || support.crash.Active()) return false;
        if(rival==DuelState::Peer)
        {
            if(!RoadSession::Alongside(host,pair.other)) return false;
            if(inviting)
            {
                // Both pressing H on the same network tick is also consent.
                if(inviting==(visitor ? 2 : 1) || remaining<=0.) return false;
                inviting=0; remaining=0.;
                return s.StartDuel(host,rival,&pair.other);
            }
            if(accept) return false; // The original invitation expired.
            inviting=visitor ? 2 : 1;
            remaining=DuelState::Window;
            s.duel.offer=support.duel.offer=-1;
            s.duel.seconds=support.duel.seconds=0.;
            return true;
        }
        if(inviting || !ChallengeKey::Racer(rival)) return false;
        const auto& choice=visitor ? support.duel : s.duel;
        if(accept && (choice.offer!=rival || choice.seconds<=0.)) return false;
        return s.StartDuel(host,rival,&pair.other,visitor);
    }
    bool Challenge(RoadSession& s,Car& car)
    {
        const int rival=Prompt(s,car);
        if(rival<0 || Sent()) return false;
        const bool accept=inviting!=0 || s.duel.offer==rival;
        if(pair.host) return Action(s,car,false,rival,accept);
        key.target=int8_t(rival);
        key.accept=uint8_t(accept);
        ++key.serial;
        return true;
    }
    void Offers(RoadSession& s,Car& host,double dt,bool paused)
    {
        if(pending && key.target==ChallengeKey::Device)
        {
            pending=false;
            if(!paused && Ready() && s.profile.police && support.profile.police)
            {
                SwitchDriver(s);
                s.guestAction=true;
                const auto serial=s.waveSerial;
                s.Activate(key.accept,pair.other);
                if(s.waveSerial!=serial) waveFired=s.waveSerial;
                s.guestAction=false;
                SwitchDriver(s);
            }
        }
        if(inviting) remaining=std::max(0.,remaining-dt);
        if(paused || !Ready() || !s.FreeToDuel() || support.health<=0 || support.crash.Active() ||
           (inviting && (remaining<=0. || !RoadSession::Alongside(host,pair.other))))
        {
            inviting=0; remaining=0.; pending=false;
            support.duel.offer=-1; support.duel.seconds=0.;
            return;
        }
        if(pending)
        {
            pending=false;
            Action(s,host,true,key.target,key.accept!=0);
        }
        if(!inviting && s.FreeToDuel())
        {
            // Share the live traffic, with separate invitation cooldowns.
            std::swap(s.duel,support.duel);
            s.Invitations(dt,pair.other);
            std::swap(s.duel,support.duel);
        }
    }
    void Results(const RoadSession& s,double dt)
    {
        receiptLife=std::max(0.,receiptLife-dt);
        if(s.phase!=Phase::Results) settled=false;
        if(s.phase!=Phase::Running && s.phase!=Phase::Results) reported=false;
        if(s.phase==Phase::Running && s.elapsed<=dt*1.01) reported=false;
        if(s.phase==Phase::Results && settled) return;
        const bool duel=s.duel.Active() && (s.duel.Human() || s.duel.guestDriver);
        const bool race=!s.duel.Active() && s.partner.active && s.Racing();
        if(!duel && !race) return;
        if(s.phase!=Phase::Results && !(race && s.partner.finished)) return;
        settled=s.phase==Phase::Results;
        if(reported || (s.result.busted && !s.duel.Human())) return;
        reported=true;
        const int place=duel ? (s.duel.Human() ? (s.result.busted ? 1 : 3-s.result.place) : s.result.place) :
                               s.Position(RoadSession::Friend);
        ++receipt.serial;
        receipt.finishTime=float(s.elapsed+s.penalty);
        receipt.resultPlace=uint8_t(place);
        receipt.resultMedal=uint8_t((race && !s.partner.finished) ? 0 : duel ? (place==1 ? 3 : 0) : std::max(0,4-place));
        receiptLife=6.;
    }
    bool TakeResult(Reward& out)
    {
        const auto& m=frame.match;
        if(pair.host || !m.resultPlace || delivered==m.serial) return false;
        delivered=m.serial;
        out={};
        out.place=m.resultPlace;
        out.medal=m.resultMedal;
        out.seconds=m.finishTime;
        return true;
    }
    RoadObjects SendObjects(const RoadSession& s,const Car& host) const
    {
        RoadObjects out;
        out.lobby=pair.lobby; out.sequence=pair.sent;
        out.wind=objects.wind;
        out.Capture(s);
        out.owner.Capture(host);
        out.visitor.Capture(pair.other);
        return out;
    }
    bool ReadObjects(const RoadObjects& in)
    {
        if(pair.host || !pair.lobby || in.lobby!=pair.lobby || in.signature!=Pair::version ||
           in.sequence<=objects.sequence || in.sequence==queued.sequence || !in.Valid()) return false;
        // Either datagram can arrive first. Do not apply future damage
        // to an older car occupying the same traffic slot.
        if(in.sequence>pair.received)
        {
            if(in.sequence<queued.sequence) return false;
            queued=in;
        }
        else objects=in;
        return true;
    }

    static Car Behind(const RoadSession& run,const Car& leader)
    {
        Car c;
        const auto lane=Lane::Aligned(leader);
        for(int i=0;i<12;++i)
        {
            lane.Ahead(-10.-(i/2)*7.).Place(c,(i%2 ? -1. : 1.)*2.25);
            c.speed=std::max(0.,leader.speed);
            const Point p{c.x,c.y};
            bool free=(p-Point{leader.x,leader.y}).length()>6;
            for(const auto& b:run.bots) if(b.active && (b.Pos()-p).length()<5.6) free=false;
            if(free) break;
        }
        return c;
    }
    Commands SendKeys(const RoadSession& local,const Car& car,Input keys)
    {
        Commands out{};
        out.link=pair.Send(car,keys);
        out.style=DriverStyle::Pack(local.profile);
        if(!pair.host) out.request=key;
        out.lights=uint8_t(lights);
        out.garage=uint8_t(int(!pair.host && wantGarage) | local.profile.police<<1);
        out.boost=uint8_t(keys.nitro);
        out.pedal=uint8_t(std::lround(255.*Limit(keys.pedal,0.,1.)));
        return out;
    }
    bool ReadKeys(const Commands& in)
    {
        const bool initial=pair.received==0;
        if(!pair.host || !in.style.Valid() || in.boost>1 || in.lights>1 || in.garage>3 || !CanDrive((in.garage&2)!=0,in.style.model) || !in.request.Valid() ||
           !pair.Read(in.link,false)) return false;
        wantGarage=(in.garage&1)!=0;
        const bool onDuty=(in.garage&2)!=0;
        peerLights=in.lights!=0;
        if(in.request.serial!=key.serial)
        {
            key=in.request;
            pending=true;
        }
        // A role switch permits exactly one new loadout for that role.
        // Never apply a racer's owned car or upgrades to the police post.
        if(initial || ((awaitingCareer || (parked && !wantGarage)) && support.profile.police==onDuty))
        {
            awaitingCareer=false;
            support.profile.ChangeCareer(onDuty);
            friendStyle=in.style;
            support.profile.selected=friendStyle.model;
            support.profile.Current()=friendStyle.Look();
            support.Refill();
        }
        pair.remote.nitro=in.boost!=0;
        pair.remote.pedal=in.pedal/255.;
        if(!in.pedal) pair.remote.gas=0;
        return true;
    }
    SharedFrame SendWorld(const RoadSession& s,const Car& host,bool paused)
    {
        SharedFrame out{};
        out.time=time;
        out.islandClock=islandClock;
        out.hostBody=AirPose::Pack(s.crash);
        out.pitch=float(support.crash.pitch);
        out.shock=float(Limit(support.impactShake,0.,1.));
        out.sessionClock=float(s.clock);
        auto& m=out.match;
        if(receiptLife>0.) m=receipt;
        m.parked=uint8_t(parked);
        if(s.duel.Active())
        {
            m.rival=int8_t(s.duel.rival);
            m.distance=s.route.length;
            m.survey=s.duel.survey;
            m.visiting=uint8_t(s.duel.guestDriver);
        }
        else if(!paused && s.FreeToDuel())
        {
            m.initiator=int8_t(inviting);
            m.offer=int8_t(inviting ? DuelState::Peer : support.duel.offer);
            m.offerTime=float(inviting ? remaining : support.duel.seconds);
        }
        m.entered=uint8_t(s.partner.active);
        m.finished=uint8_t(s.partner.finished);
        m.gates=uint16_t(s.partner.cleared);
        m.guestProgress=float(s.partner.progress);
        out.driver=SendKeys(s,host,{});
        if(s.crash.Sliding()) out.driver.link.host.edge|=8;
        if(support.crash.Sliding()) out.driver.link.guest.edge|=8;
        out.crashTime=float(support.crash.remaining);
        out.crashForce=float(support.crash.force);
        out.crashSide=float(support.crash.side);
        out.roll=float(support.crash.roll); out.lift=float(support.crash.lift);
        out.originX=float(support.crash.origin.x); out.originY=float(support.crash.origin.y);
        out.incomingX=float(support.crash.incoming.x); out.incomingY=float(support.crash.incoming.y);
        out.tracking=uint8_t(support.crash.tracking);
        out.driver.boost=uint8_t(s.boosting);
        out.condition=uint8_t(255.*Limit(s.health/s.profile.Specs().armour,0.,1.));
        for(int i=0;i<BotCount;++i)
        {
            out.traffic[i]=TrafficPose::Pack(s.bots[i]);
            out.upgrades[i]=uint8_t(s.bots[i].upgradeFloor);
        }
        if(!s.route.spans.empty())
        {
            const auto start=s.route.spans.front().lane;
            out.edge=start.edge; out.origin=start.offset;
        }
        out.groupSize=uint8_t(s.groupSize); out.groupAhead=uint8_t(s.groupAhead);
        out.event=s.event; out.phase=int(s.phase); out.cleared=s.cleared; out.grid=s.grid; out.busts=s.busts;
        out.suspects=uint8_t(s.suspects);
        out.heat=s.DistrictHeat(s.apart); out.score=s.unbanked;
        out.multiplier=s.profile.police ? std::max(1,out.heat) : s.multiplier;
        out.countdown=float(s.countdown); out.elapsed=float(s.elapsed); out.progress=float(s.progress);
        out.penalty=float(s.penalty); out.arrest=float(s.arrest);
        out.escape=float(s.profile.police ? s.lostContact : s.escape);
        out.chaseBanner=float(s.reacquired ? -s.chaseBanner : s.chaseBanner);
        out.health=float(support.health); out.nitro=float(support.nitro);
        out.flags=uint8_t(int(s.profile.police) | (s.apart ? s.remotePursuit : s.pursuit || s.remotePursuit)<<1 | paused<<2 | support.boosting<<3 | s.boosting<<4);
        for(int i=0;i<2;++i) { out.ammo[i]=uint8_t(support.ammo[i]); out.cooldown[i]=float(support.cooldown[i]); }
        out.pulse=float(support.pulse); out.turbo=float(support.turbo);
        out.shield=float(support.shield); out.jammer=float(support.jammer);
        const auto& src=support.noticeTime>0 ? support : s;
        out.message=uint8_t(src.notice); out.noticeTime=float(src.noticeTime);
        return out;
    }
    bool ReadWorld(const SharedFrame& in)
    {
        if(pair.host || !in.Valid()) return false;
        const bool reroute=in.match.survey && (in.match.survey!=frame.match.survey ||
            in.edge!=frame.edge || in.origin!=frame.origin || in.match.distance!=frame.match.distance);
        RaceRoute next;
        if(reroute)
        {
            DuelState duel;
            duel.survey=in.match.survey;
            duel.course.metres=in.match.distance;
            if(!duel.RestorePath(next,Lane{in.edge,in.origin})) return false;
        }
        if(!pair.Read(in.driver.link)) return false;
        if(reroute) alternate=std::move(next);
        if(parked!=bool(in.match.parked)) motion.size=0;
        parked=in.match.parked!=0;
        frame=in;
        if(queued.sequence && queued.sequence<=pair.received) { objects=queued; queued={}; }
        peerLights=frame.driver.lights!=0;
        inviting=uint8_t(frame.match.initiator);
        remaining=inviting ? frame.match.offerTime : 0.;
        motion.Push(in);
        friendStyle=in.driver.style;
        waiting=(frame.flags&4)!=0;
        peerBoost=(frame.flags&16)!=0;
        return true;
    }
    // Swap only per-driver action state during guest collision checks.
    // The host keeps the authoritative traffic, awards and event clock.
    void SwitchDriver(RoadSession& s)
    {
        using std::swap;
        swap(s.profile,support.profile);
        swap(s.health,support.health); swap(s.nitro,support.nitro); swap(s.rail,support.rail);
        swap(s.serviceDelay,support.serviceDelay);
        swap(s.impact,support.impact); swap(s.hitFlash,support.hitFlash);
        swap(s.impactShake,support.impactShake);
        swap(s.ammo,support.ammo); swap(s.cooldown,support.cooldown);
        swap(s.pulseOrigin,support.pulseOrigin); swap(s.pulseRadius,support.pulseRadius);
        swap(s.pulse,support.pulse); swap(s.turbo,support.turbo); swap(s.shield,support.shield);
        swap(s.jammer,support.jammer); swap(s.disabled,support.disabled);
        swap(s.notice,support.notice); swap(s.noticeTime,support.noticeTime); swap(s.value,support.value);
        swap(s.crash,support.crash); swap(s.previous,support.previous); swap(s.arrest,support.arrest);
        swap(s.lockOn,support.lockOn); swap(s.drift,support.drift); swap(s.boosting,support.boosting);
    }
    // The host uses the same contact response for every pair, including
    // two visitors. Their reported collision strengths never enter this path.
    static void ResolveDrivers(RoadSession& s,Car& host,RoadSession& passenger,Car& visitor,double step)
    {
        if(s.health<=0 || passenger.health<=0 || std::abs(host.x-visitor.x)>10. ||
           std::abs(host.y-visitor.y)>10.) return;
        const ContactBody one(host,s.profile.selected,s.profile.police);
        const ContactBody two(visitor,passenger.profile.selected,passenger.profile.police);
        Contact contact;
        if(!Contact::PairImpact(host,s.profile.selected,visitor,passenger.profile.selected,step,&contact,
                                s.profile.police,passenger.profile.police) || contact.closing<=1.5) return;
        const int ram=contact.Rammer(one,two);
        const auto response=contact.Resolve(one,two,two.mass/(one.mass+two.mass));
        s.impactShake=std::max(s.impactShake,Contact::Shake(response.first.length()));
        passenger.impactShake=std::max(passenger.impactShake,Contact::Shake(response.second.length()));
        if(s.impact<=0 && passenger.impact<=0 && s.Mission().ImpactPenalty()>0)
        {
            s.penalty+=s.Mission().ImpactPenalty();
            s.Say(Notice::Penalty,int(s.Mission().ImpactPenalty()*10));
        }
        auto apply=[&](RoadSession& session,Car& car,const ContactBody& self,const ContactBody& other,Point normal)
        {
            if(session.impact>0) return;
            const double hp=session.health;
            session.Damage(contact.Force(one,two,ram)*Contact::VehicleDamage(contact.closing,other.mass/(self.mass+other.mass),ram,false,contact.Broadside(one,two,ram)));
            const double armour=session.profile.Specs().armour;
            car.Dent(normal,contact.Crush((hp-session.health)/armour),Contact::Patch(self,other,normal));
            session.impact=.45;
            if(session.health<=0) session.EndCrash(car);
            else if(session.crash.immunity<=0 && Contact::Major(hp-session.health,armour))
                session.BeginCrash(car,contact.closing,self.velocity);
        };
        if(ram==1 && passenger.impact<=0)
            host.Dent(contact.normal,contact.Crush(0.,true),Contact::Patch(one,two,contact.normal));
        if(ram==-1 && s.impact<=0)
            visitor.Dent(contact.normal*(-1.),contact.Crush(0.,true),Contact::Patch(two,one,contact.normal*(-1.)));
        if(ram!=1) apply(s,host,one,two,contact.normal);
        if(ram!=-1) apply(passenger,visitor,two,one,contact.normal*(-1.));
    }
    void HostStep(RoadSession& s,Car& host,double dt,bool paused)
    {
        time+=dt;
        pair.silence+=dt;
        if(!pair.received) return;
        if(first)
        {
            pair.other=Behind(s,host);
            first=false;
        }
        if(support.profile.police!=s.profile.police)
        {
            support.profile.ChangeCareer(s.profile.police);
            friendStyle=DriverStyle::Pack(support.profile);
            support.Refill();
            awaitingCareer=true;
        }
        // An independent pit stop removes the visitor from contact tests.
        // Only a nearby, same-deck garage can approve it on the host.
        if(!parked && wantGarage && !paused && RoadSession::CanPark(pair.other) && support.health>0 && !support.crash.Active() &&
           s.phase!=Phase::Results)
        {
            garage=NearbyGarage(pair.other,42.+std::min(14.,std::abs(pair.other.speed)*.15),s.profile.police);
            if(garage>=0)
            {
                parked=true;
                if(s.duel.Human() || s.duel.guestDriver) s.Cruise(host);
                s.partner={};
                support.boosting=peerBoost=false;
                pair.other.speed=0.;
            }
        }
        if(parked && !wantGarage && !paused)
        {
            parked=false;
            support.Refill();
            support.crash={};
            pair.other={};
            StartLine(garage,s.profile.police).Place(pair.other,2.1);
        }
        Offers(s,host,dt,paused);
        Results(s,dt);
        if(parked) return;
        if(support.health<=0)
        {
            support.EndCrash(pair.other);
            peerBoost=false;
            return;
        }
        if(paused || s.phase==Phase::Results) return;
        if(s.phase==Phase::Intro && s.groupSize && inGroup)
        {
            auto& v=pair.other;
            v.speed=Approach(v.speed,0.,dt*9.);
            v.steer=Approach(v.steer,0.,dt*3.);
            const auto d=v.Direction()*(v.speed*dt);
            v.x+=d.x; v.y+=d.y; v.Confine(dt,{support.profile.selected,support.profile.police},d);
            v.RollWheels(v.speed*dt,RollingRadius(support.profile.selected));
            peerBoost=false;
            return;
        }
        Input keys=pair.remote;
        if(pair.silence>.35) { keys={}; keys.brake=true; }
        auto& visitor=pair.other;
        if(peerLights && pair.silence<=.35 && !support.crash.Active()) s.ScanPatrol(visitor);
        support.crash.immunity=std::max(0.,support.crash.immunity-dt);
        support.impactShake=std::max(0.,support.impactShake-dt/.46);
        const auto tune=support.profile.Specs().tune;
        const int count=std::max(1,int(std::ceil(dt*60)));
        const double step=dt/count;
        for(int j=0;j<count;++j)
        {
            support.previous={visitor.x,visitor.y};
            for(auto* v:{&support.serviceDelay,&support.impact,&support.noticeTime,&support.disabled,&support.pulse,&support.cooldown[0],&support.cooldown[1]})
                *v=std::max(0.,*v-step);
            const Chassis chassis{support.profile.selected,support.profile.police};
            if(support.crash.Active())
            {
                support.crash.Advance(visitor,chassis,step);
                if(!support.crash.Active()) support.EndCrash(visitor);
            }
            if(!support.crash.Sliding())
                visitor.Update(step,keys.gas,keys.Steering(),keys.brake,
                    visitor.TyreTune(support.Controls(step,keys.nitro && visitor.flatTime<=0,keys.gas,tune)),keys.handbrake,keys.pedal,chassis);
            const int before=s.busts;
            SwitchDriver(s);
            s.Collision(step,visitor);
            visitor.RollTyres(step);
            std::swap(s.guestSeen,waveReceived);
            s.ReceiveWave(visitor,true,waveFired==s.waveSerial);
            std::swap(s.guestSeen,waveReceived);
            s.CrossTraps(step,visitor,s);
            if(!s.crash.Sliding() && s.health>0) s.Service(visitor);
            SwitchDriver(s);
            if(s.busts>before) s.profile.Driver().busts+=s.busts-before;
            if(support.health<=0) { support.EndCrash(visitor); break; }
            ResolveDrivers(s,host,support,visitor,step);
            if(s.health<=0 || support.health<=0) break;
        }
        if(s.phase==Phase::Running && (s.duel.Human() || s.duel.guestDriver))
        {
            if(support.health<=0)
            {
                s.duel.lost=s.duel.guestDriver;
                s.Finish(false,s.duel.lost);
            }
            else s.UpdateDuel(host,&visitor);
            if(s.phase==Phase::Results) Results(s,0.);
        }
        peerBoost=support.boosting;
    }
    void GuestStep(RoadSession& local,Car& guest,Input,double dt)
    {
        pair.silence+=dt;
        if(!pair.received) return;
        const auto& m=frame.match;
        if(parked)
        {
            local.profile.ChangeCareer((frame.flags&1)!=0);
            first=true;
            return;
        }
        const bool change=first || local.event!=frame.event || local.duel.rival!=m.rival ||
            (m.rival>=0 && (local.duel.survey!=m.survey || std::abs(local.route.length-m.distance)>.02));
        first=false;
        local.groupSize=frame.groupSize; local.groupAhead=frame.groupAhead;
        local.event=frame.event; local.phase=Phase(frame.phase); local.profile.ChangeCareer((frame.flags&1)!=0);
        local.pursuit=(frame.flags&2)!=0; local.boosting=(frame.flags&8)!=0;
        local.duel={};
        if(m.rival>=0)
        {
            local.duel.Set(m.rival,Lane{frame.edge,frame.origin},m.distance);
            local.duel.guestDriver=m.visiting!=0;
            local.duel.survey=m.survey;
        }
        else if(!inviting)
        {
            local.duel.offer=m.offer;
            local.duel.seconds=m.offerTime;
        }
        const auto& e=local.Mission();
        if(!e.gates) local.route={};
        else if(change || local.route.spans.empty() || local.route.spans.front().lane.edge!=frame.edge ||
                std::abs(local.route.spans.front().lane.offset-frame.origin)>.001)
        {
            Lane start{frame.edge,frame.origin};
            start.offset=std::min(start.offset,start.Road().length);
            if(m.survey) local.route=alternate;
            else local.route.Build(start,e.metres,e.gates);
        }
        local.cleared=frame.cleared; local.grid=frame.grid; local.busts=frame.busts;
        local.suspects=frame.suspects;
        local.heat=frame.heat; local.unbanked=frame.score; local.multiplier=frame.multiplier;
        local.countdown=frame.countdown; local.elapsed=frame.elapsed; local.progress=frame.progress;
        local.partner={};
        if(m.entered)
        {
            // Local HUD always treats Driver as this device's car and
            // Friend as the other human, regardless of lobby ownership.
            local.partner.active=true;
            local.partner.progress=frame.progress;
            local.partner.cleared=frame.cleared;
            local.partner.finished=frame.cleared==e.gates;
            local.cleared=m.gates;
            local.progress=m.guestProgress;
        }
        local.penalty=frame.penalty; local.arrest=frame.arrest;
        local.lostContact=local.profile.police ? frame.escape : 0.;
        local.escape=local.profile.police ? 0. : frame.escape;
        local.chaseBanner=std::abs(frame.chaseBanner); local.reacquired=frame.chaseBanner<0;
        if(change) local.impactShake=0;
        else if(!waiting) local.impactShake=std::max(
            std::max(0.,local.impactShake-dt/.46),Limit((local.health-frame.health)/78.,0.,1.));
        local.health=frame.health; local.nitro=frame.nitro;
        local.clock=frame.sessionClock+(waiting ? 0. : std::min(.16,pair.silence));
        if(!waiting) local.impactShake=std::max(local.impactShake,double(frame.shock));
        // A visitor's view can lose sight of their own vehicle independently
        // of the host. Only a physical impact may interrupt that local shot.
        if(local.health<=0) local.crash={};
        else if(frame.crashTime>0)
        {
            local.crash.remaining=frame.crashTime; local.crash.force=frame.crashForce; local.crash.side=frame.crashSide;
            local.crash.roll=frame.roll; local.crash.lift=frame.lift; local.crash.pitch=frame.pitch;
            local.crash.origin={frame.originX,frame.originY};
            local.crash.incoming={frame.incomingX,frame.incomingY};
            local.crash.tracking=frame.tracking!=0;
        }
        else if(local.crash.Active())
        {
            if(!waiting) local.crash.remaining=std::max(0.,local.crash.remaining-dt);
            if(!local.crash.tracking || !local.crash.Active())
            {
                local.crash={};
                local.crash.immunity=1.2;
            }
        }
        else if(!waiting) local.crash.immunity=std::max(0.,local.crash.immunity-dt);
        for(int i=0;i<2;++i) { local.ammo[i]=frame.ammo[i]; local.cooldown[i]=frame.cooldown[i]; }
        if(frame.pulse>local.pulse)
        {
            local.pulseOrigin={guest.x,guest.y};
            local.pulseRadius=16.;
        }
        local.pulse=frame.pulse; local.turbo=frame.turbo; local.shield=frame.shield; local.jammer=frame.jammer;
        local.notice=Notice(frame.message); local.noticeTime=frame.noticeTime;
        motion.Sample(dt,pair.other,guest,local);
        if(objects.sequence && pair.received-objects.sequence<4) motion.Details(objects,local,pair.other,guest);
        if(nextEquipment.sequence && nextEquipment.sequence<=pair.received)
        {
            if(nextEquipment.sequence>equipment.sequence) equipment=nextEquipment;
            nextEquipment={};
        }
        if(equipment.sequence && pair.received-equipment.sequence<6) equipment.Apply(local,pair.other,guest);
        local.crash.velocity=guest.Direction()*guest.speed;
        local.crash.spin=guest.yawRate;
    }
};
}
