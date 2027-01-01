#pragma once
#include "DrivePair.h"
#include "RoadSession.h"
#include <type_traits>

namespace RivWay
{
// A challenge is an edge, not a held button. Repeating the same request in
// every controls packet tolerates packet loss without accepting it twice.
struct ChallengeKey
{
    static constexpr int8_t Device=-3;
    uint8_t serial=0;
    int8_t target=-1;
    uint8_t accept=0;
    static bool Racer(int i) { return i>=CivilCount && i<CivilCount+RivalCount; }
    bool Valid() const
    {
        return (target==-1 || target==Device || Racer(target) || target==DuelState::Peer) && accept<=1;
    }
};
struct MatchState
{
    double survey=0.,distance=0.;
    float offerTime=0,guestProgress=0,finishTime=0;
    int8_t rival=-1,offer=-1,initiator=0;
    uint8_t visiting=0,entered=0,finished=0,resultPlace=0,resultMedal=0,parked=0;
    uint16_t gates=0,serial=0;
    bool Valid(int id,int phase,int grid,bool police) const
    {
        const bool duel=rival>=0;
        if(survey!=0. && (!duel || !(survey>distance && survey<=4250.))) return false;
        if(duel)
        {
            if(id || police || (phase!=int(Phase::Running) && phase!=int(Phase::Results)) ||
               !(distance>=DuelState::MinLength && distance<=16000.)) return false;
            if(rival==DuelState::Peer)
            {
                if(grid || visiting || !entered) return false;
            }
            else if(!ChallengeKey::Racer(rival) || grid!=1 || entered) return false;
        }
        else if(rival!=-1 || distance || visiting) return false;
        if(parked>1 || entered>1 || visiting>1 || finished>entered || gates>(duel ? 1 : Events[id].gates) ||
           !(guestProgress>=0 && guestProgress<=(duel ? distance : Events[id].metres)+
               (finished && !duel ? RivalCount+2 : 0)+.01) ||
           resultPlace>100 || resultMedal>3 || !(finishTime>=0 && finishTime<1e8)) return false;
        if(initiator<0 || initiator>2 || !(offerTime>=0 && offerTime<=DuelState::Window)) return false;
        if(initiator || offer!=-1)
            return !police && phase==int(Phase::Drive) && offerTime>0 &&
                (initiator ? offer==DuelState::Peer : ChallengeKey::Racer(offer));
        return offerTime==0.;
    }
};
struct AirPose
{
    float lift=0,roll=0,pitch=0;
    static AirPose Pack(const CrashShot& c)
    {
        return c.Sliding() ? AirPose{float(c.lift),float(c.roll),float(c.pitch)} : AirPose{};
    }
    bool Valid() const
    {
        return std::abs(lift)<=100 && std::abs(roll)<25 && std::abs(pitch)<=1.;
    }
};
struct WheelPose
{
    uint16_t dents=0;
    int16_t angle=0,rear=0;
    int8_t steer=0,slip=0,slide=0,quarry=-1;
    uint8_t flags=0,charge=0;
    static WheelPose Pack(const Motorist& b)
    {
        const auto& c=b.body;
        auto phase=[](double v) { return int16_t(std::lround(10000.*std::remainder(v,2.*Pi))); };
        auto axis=[](double v) { return int8_t(std::lround(127.*Limit(v,-1.,1.))); };
        return {c.dents,phase(c.wheelAngle),phase(c.rearOffset),axis(c.steer),axis(c.slip/Pi),
            axis(c.driftSide),int8_t(b.quarry),uint8_t(int(b.intervening) | b.arrested<<1 |
            b.emergency<<2 | c.Burnout()<<3),uint8_t(std::lround(b.Retained() ? 16.*b.FireLeft() : 25.*Limit(b.nitro,0.,10.)))};
    }
    bool Valid() const
    {
        return dents<=4095 && flags<16 && (quarry==-1 || ChallengeKey::Racer(quarry)) && charge<=250;
    }
    void Apply(Motorist& b) const
    {
        auto& c=b.body;
        if(c.dents!=dents) c.Repair();
        c.dents=dents; c.wheelAngle=angle*.0001; c.rearOffset=rear*.0001;
        c.steer=steer/127.; c.slip=slip*(Pi/127.); c.driftSide=slide/127.; b.quarry=quarry;
        b.intervening=(flags&1)!=0; b.arrested=(flags&2)!=0; b.emergency=(flags&4)!=0;
        c.burnout=(flags&8)!=0;
        if(b.Impounded()) b.retired=1.;
        else if(b.Wreck()) b.retired=1.+std::min(b.FireLeft(),charge/16.);
        else b.nitro=charge*.04;
    }
};
struct SharedTrap
{
    float x=0,y=0,life=0;
    uint8_t level=0,flags=0;
    bool Valid() const
    {
        return std::abs(x)<25000 && std::abs(y)<25000 && life>=0 && life<=30 && flags<4 && level<=TechLimit;
    }
};
struct FlightPath
{
    float x=0,y=0,z=0,heading=0,offset=0,scale=1,age=0,life=0,climb=0;
    int32_t species=0;
    bool Valid() const
    {
        return std::abs(x)<25000 && std::abs(y)<25000 && std::abs(z)<5000 && std::abs(heading)<3.15 &&
            std::abs(offset)<6.4 && scale>.1 && scale<3. && age>=0 && age<=life && life<=16. &&
            std::abs(climb)<2000 && species>=0 && species<4;
    }
};
struct IslandMotion
{
    std::array<FlightPath,4> flock{};
    // World coordinates in metres and the orientation of the rolling brush.
    float x=0,y=0,z=0,pitch=0,yaw=0,roll=0,scale=0;
    double sample=0;
    bool Valid() const
    {
        for(const auto& bird:flock) if(!bird.Valid()) return false;
        return std::abs(x)<25000 && std::abs(y)<25000 && std::abs(z)<5000 && std::abs(pitch)<=181 &&
            std::abs(yaw)<=181 && std::abs(roll)<=181 && scale>=0 && scale<3. && sample>=0 && sample<1.e9;
    }
};
// The movement packet stays small. The independent wheel packet carries
// both drivers' dent loads and one damaged traffic car at a time. Each
// record is self-contained, so a missed update heals on the next lap.
struct PanelPose
{
    struct Load
    {
        int8_t x=0,y=0,angle=0;
        uint8_t depth=0;
        uint16_t shape=0;
    };
    uint32_t revision=0;
    uint16_t mask=0;
    std::array<Load,Car::MaxContacts> loads{};
    void Capture(const Car& c)
    {
        mask=c.dents;
        revision=c.wearRevision;
        if(!revision) return;
        auto quant=[](double v){return int8_t(std::lround(Limit(v,-127.,127.)));};
        for(int i=0;i<Car::MaxContacts;++i)
        {
            const auto& d=c.impressions[i];
            loads[i]={quant(d.x*32.),quant(d.y*64.),quant(d.angle*127./Pi),
                uint8_t(std::lround(d.depth*24.)),d.shape};
        }
    }
    bool Valid() const
    {
        if(mask>4095 || (revision && !mask)) return false;
        if(!revision) return true;
        if(!loads[0].depth) return false;
        for(const auto& p:loads) if(p.depth>252) return false;
        return true;
    }
    void Apply(Car& c) const
    {
        // Wheel/driver masks are authoritative for repair and replacement.
        if(mask!=c.dents || !revision || revision==c.wearRevision) return;
        for(int i=0;i<Car::MaxContacts;++i)
        {
            const auto& p=loads[i];
            c.impressions[i]={p.x/32.f,p.y/64.f,p.depth/24.f,float(p.angle*(Pi/127.)),p.shape};
        }
        c.wearRevision=revision;
    }
};
// Independent, complete snapshots fit the same datagram budget as traffic.
// Host physics owns trajectories and contacts. Never simulate a second hit
// on the guest when an unreliable packet is retransmitted or reordered.
struct DispatchFrame
{
    uint64_t lobby=0;
    uint32_t signature=Pair::version,sequence=0;
    struct Object
    {
        float x=0,y=0,life=0,lift=0,yaw=0,width=1,spin=0,armour=240;
        uint8_t flags=0,level=0;
    };
    struct Wheel { uint8_t mask=0,time=0,level=1; };
    std::array<Object,Trap::Count> equipment{};
    std::array<Wheel,BotCount+2> tyres{};
    float x=0,y=0,radius=0,life=0;
    bool Valid() const
    {
        if(!(std::abs(x)<25000 && std::abs(y)<25000 && radius>=0 && radius<=22 && life>=0 && life<=.681)) return false;
        for(const auto& t:equipment)
            if(!(std::abs(t.x)<25000 && std::abs(t.y)<25000 && t.life>=0 && t.life<=30 &&
                t.lift>=0 && t.lift<=900 && std::abs(t.yaw)<=6.4 && t.width>=.1 && t.width<=2 &&
                std::abs(t.spin)<=16 && t.armour>=0 && t.armour<=240 && t.flags<32 && t.level<=TechLimit)) return false;
        for(auto w:tyres) if(w.mask>15 || w.time>250 || !w.level || w.level>PursuitLimit) return false;
        return true;
    }
    void Capture(const RoadSession& s,const Car& host,const Car& guest)
    {
        x=float(s.waveOrigin.x); y=float(s.waveOrigin.y); radius=float(s.waveRadius); life=float(s.waveTime);
        for(int i=0;i<Trap::Count;++i)
        {
            const auto& t=s.traps[i];
            equipment[i]={float(t.pos.x),float(t.pos.y),float(t.remaining),float(t.lift),float(t.yaw),
                float(t.width),float(t.spin),float(t.armour),
                uint8_t(int(t.main) | t.spikes<<1 | t.loose<<2 | t.departing<<3 | t.airdrop<<4),uint8_t(t.level)};
        }
        auto pack=[](const Car& c){ return Wheel{uint8_t(c.flatMask),uint8_t(std::ceil(c.flatTime*25.)),uint8_t(c.flatLevel)}; };
        tyres[0]=pack(host); tyres[1]=pack(guest);
        for(int i=0;i<BotCount;++i) tyres[i+2]=pack(s.bots[i].body);
    }
    void Apply(RoadSession& s,Car& host,Car& guest) const
    {
        s.waveOrigin={x,y}; s.waveTime=life; s.waveRadius=radius;
        for(int i=0;i<Trap::Count;++i)
        {
            const auto& t=equipment[i];
            auto& out=s.traps[i];
            out={{t.x,t.y},t.life,t.level,bool(t.flags&1),bool(t.flags&2)};
            out.lift=t.lift; out.yaw=t.yaw; out.width=t.width; out.spin=t.spin; out.armour=t.armour;
            out.loose=bool(t.flags&4); out.departing=bool(t.flags&8); out.airdrop=bool(t.flags&16);
        }
        auto apply=[](Car& c,Wheel w){c.flatTime=w.time*.04; c.flatMask=w.mask; c.flatLevel=w.level;};
        apply(host,tyres[0]); apply(guest,tyres[1]);
        for(int i=0;i<BotCount;++i) apply(s.bots[i].body,tyres[i+2]);
    }
};
static_assert(sizeof(DispatchFrame)<1150 && std::is_trivially_copyable_v<DispatchFrame>);

// Every packet still carries all repair masks and all trap slots.
struct RoadObjects
{
    uint64_t lobby=0;
    uint32_t signature=Pair::version,sequence=0;
    std::array<WheelPose,BotCount> cars{};
    std::array<SharedTrap,6> traps{};
    IslandMotion wind;
    PanelPose owner,visitor,traffic;
    int32_t damaged=-1;
    bool Valid() const
    {
        if(damaged< -1 || damaged>=BotCount || !owner.Valid() || !visitor.Valid() || !traffic.Valid()) return false;
        if(damaged>=0 && traffic.mask!=cars[damaged].dents) return false;
        for(const auto& c:cars) if(!c.Valid()) return false;
        for(const auto& t:traps) if(!t.Valid()) return false;
        return wind.Valid();
    }
    void Capture(const RoadSession& s)
    {
        std::array<int,BotCount> bent{};
        unsigned count=0;
        for(int i=0;i<BotCount;++i)
        {
            const auto& b=s.bots[i];
            cars[i]=WheelPose::Pack(b);
            if((b.active || b.Retained()) && b.body.wearRevision) bent[count++]=i;
        }
        damaged=count ? bent[sequence%count] : -1;
        if(damaged>=0) traffic.Capture(s.bots[damaged].body);
        for(int i=0;i<int(traps.size());++i)
        {
            const auto& t=s.traps[i];
            traps[i]={float(t.pos.x),float(t.pos.y),float(t.remaining),uint8_t(t.level),
                      uint8_t(int(t.main) | t.spikes<<1)};
        }
    }
    void ApplyTraps(RoadSession& s) const
    {
        for(int i=0;i<int(traps.size());++i)
        {
            const auto& t=traps[i];
            s.traps[i]={{t.x,t.y},t.life,t.level,(t.flags&1)!=0,(t.flags&2)!=0};
        }
    }
};
static_assert(sizeof(RoadObjects)<1150 && std::is_trivially_copyable_v<RoadObjects>);
}
