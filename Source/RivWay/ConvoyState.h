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
    uint8_t serial=0;
    int8_t target=-1;
    uint8_t accept=0;
    static bool Racer(int i) { return i>=CivilCount && i<CivilCount+RivalCount; }
    bool Valid() const
    {
        return (target==-1 || Racer(target) || target==DuelState::Peer) && accept<=1;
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
           resultPlace>RivalCount+2 || resultMedal>3 || !(finishTime>=0 && finishTime<1e8)) return false;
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
// The second datagram cannot hold up movement. A complete snapshot replaces
// its predecessor, including empty trap slots, repairs and replaced traffic.
struct RoadObjects
{
    uint64_t lobby=0;
    uint32_t signature=Pair::version,sequence=0;
    std::array<WheelPose,BotCount> cars{};
    std::array<SharedTrap,6> traps{};
    IslandMotion wind;
    bool Valid() const
    {
        for(const auto& c:cars) if(!c.Valid()) return false;
        for(const auto& t:traps) if(!t.Valid()) return false;
        return wind.Valid();
    }
    void Capture(const RoadSession& s)
    {
        for(int i=0;i<BotCount;++i) cars[i]=WheelPose::Pack(s.bots[i]);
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
