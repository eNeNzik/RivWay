#pragma once

#include "RoadSession.h"
#include <bit>
#include <cstring>
#include <limits>
#include <type_traits>

namespace RivWay
{
namespace Archive
{
// Disk keeps fixed widths. In Cloud v8, small 32-bit fields use unsigned
// varints and a bitmap separates zeroes from the exact float bit patterns.
// Grouping nonzero values avoids interrupting the runs compressed by DEFLATE.
static_assert(sizeof(int)==4 && sizeof(unsigned)==4 && sizeof(double)==8 &&
              std::endian::native==std::endian::little);
using Bytes=std::vector<unsigned char>;

struct Writer
{
    Bytes bytes,present,reals;
    bool packed=false;
    size_t bit=0;
    void Value(bool& b) { bytes.push_back(b ? 1 : 0); }
    template<class T> void Value(T& item)
    {
        static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>);
        if(packed)
        {
            if constexpr(std::is_floating_point_v<T>)
            {
                if(bit%8==0) present.push_back(0);
                if(item!=0 || std::signbit(item))
                {
                    present.back()|=static_cast<unsigned char>(1u<<(bit%8));
                    const auto start=reals.size();
                    reals.resize(start+sizeof(T));
                    std::memcpy(reals.data()+start,&item,sizeof(T));
                }
                ++bit;
                return;
            }
            else if constexpr(sizeof(T)==4)
            {
                auto n=std::bit_cast<uint32_t>(item);
                while(n>=128)
                {
                    bytes.push_back(static_cast<unsigned char>((n&127)|128));
                    n>>=7;
                }
                bytes.push_back(static_cast<unsigned char>(n));
                return;
            }
        }
        const auto offset=bytes.size();
        bytes.resize(offset+sizeof(T));
        std::memcpy(bytes.data()+offset,&item,sizeof(T));
    }
    template<class... T> void operator()(T&... v) { (Value(v),...); }
    void EndPacked()
    {
        packed=false;
        bytes.insert(bytes.end(),present.begin(),present.end());
        bytes.insert(bytes.end(),reals.begin(),reals.end());
        auto maskSize=uint16_t(present.size()),realSize=uint16_t(reals.size());
        Value(maskSize); Value(realSize);
    }
};
struct Reader
{
    const unsigned char* data;
    size_t size;
    size_t offset=0;
    bool good=true;
    const unsigned char* present=nullptr;
    const unsigned char* reals=nullptr;
    size_t bit=0,maskSize=0,remaining=0;
    void BeginPacked()
    {
        if(size<offset+4) { good=false; return; }
        uint16_t masks=0,values=0;
        std::memcpy(&masks,data+size-4,2);
        std::memcpy(&values,data+size-2,2);
        if(size<offset+4+masks+values) { good=false; return; }
        maskSize=masks;
        remaining=values;
        size-=4+maskSize+remaining;
        present=data+size;
        reals=present+maskSize;
    }
    bool Finished() const
    {
        return good && offset==size && !remaining && (bit+7)/8==maskSize;
    }
    void Value(bool& b)
    {
        if(offset>=size || data[offset]>1) { good=false; return; }
        b=data[offset++]!=0;
    }
    template<class T> void Value(T& item)
    {
        static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>);
        if(!good) return;
        if(present && std::is_floating_point_v<T>)
        {
            if(bit/8>=maskSize) { good=false; return; }
            const bool set=(present[bit/8]&(1u<<(bit%8)))!=0;
            ++bit;
            if(!set) { item=T{}; return; }
            if(remaining<sizeof(T)) { good=false; return; }
            std::memcpy(&item,reals,sizeof(T));
            remaining-=sizeof(T); reals+=sizeof(T);
        }
        else if(present && sizeof(T)==4)
        {
            uint32_t n=0;
            for(int shift=0;;shift+=7)
            {
                if(offset>=size || (shift==28 && data[offset]>15)) { good=false; return; }
                const auto next=data[offset++];
                n|=uint32_t(next&127)<<shift;
                if(!(next&128)) break;
            }
            std::memcpy(&item,&n,4);
        }
        else
        {
            if(offset+sizeof(T)>size) { good=false; return; }
            std::memcpy(&item,data+offset,sizeof(T));
            offset+=sizeof(T);
        }
        if constexpr(std::is_floating_point_v<T>)
            if(!std::isfinite(item) || std::abs(item)>1.e9) good=false;
    }
    template<class... T> void operator()(T&... v) { (Value(v),...); }
};
// Checks for truncated files and accidental damage, not a signature.
inline uint32_t Check(const unsigned char* data,size_t count)
{
    unsigned a=1,b=0;
    for(size_t i=0;i<count;++i) { a=(a+data[i])%65521; b=(b+a)%65521; }
    return (b<<16)|a;
}
}
enum class SaveChoice { Fresh, Local, Remote, Same, Conflict };

struct SaveBlob
{
    static constexpr uint32_t Magic=0x53575652; // RVWS
    static constexpr uint32_t Version=25;
    static constexpr uint32_t CompactMagic=0x43575652; // RVWC
    static constexpr size_t MaxBytes=65536;
    uint64_t account=0, stamp=0, token=0, parent=0, number=0;
    RoadSession run;
    Car car;
    bool driving=false, resume=false, highView=false;
    int garage=0,camera=0;
    // Keep service numbers independent of how many event pins the atlas has.
    int gps=-1; // -1 off, 0.. events, -2.. service stations
    bool showFPS=false;

    // All workshops use the neutral drive state. garage remains the
    // district for the next departure. Loading never banks a live haul.
    void OpenInGarage(RoadSession& session,Car& player) const
    {
        session=run;
        player=car;
        if(driving)
        {
            session.Begin(0,player);
            player={};
        }
    }

    static SaveChoice Choose(const SaveBlob* local,const SaveBlob* remote,uint64_t accepted)
    {
        if(!local) return remote ? SaveChoice::Remote : SaveChoice::Fresh;
        if(!remote) return SaveChoice::Local;
        if(local->account!=remote->account) return SaveChoice::Conflict;
        if(local->token==remote->token) return SaveChoice::Same;
        // Trust a known common version over the two machines' wall clocks.
        if(remote->number>local->number && (remote->parent==local->token || accepted==local->token))
            return SaveChoice::Remote;
        if(local->number>remote->number && (local->parent==remote->token || accepted==remote->token))
            return SaveChoice::Local;
        return SaveChoice::Conflict;
    }
private:
    friend struct SaveHistoryFixture;
    template<class A> static void CarData(A& f,Car& c)
    {
        f(c.x,c.y,c.heading,c.speed,c.steer,c.wheelAngle,c.contact,c.slip,c.yawRate,
          c.lateralG,c.longitudinalG,c.mainRoad);
    }
    template<class A> static void GarageData(A& f,Profile& profile,int first)
    {
        for(int i=first;i<first+ModelsPerCareer;++i)
        {
            auto& c=profile.cars[i];
            f(c.owned,c.paint,c.rims,c.stripe);
            for(auto& v:c.levels) f(v);
            for(auto& v:c.tech) f(v);
            for(auto& v:c.slots) f(v);
            for(auto& v:c.plate) f(v);
        }
    }
    template<class A> void PostData(A& f)
    {
        f(run.profile.standby);
        GarageData(f,run.profile,FirstCar(true));
    }
    // The shared garage persisted through the handling-only v13. A paid entitlement stays
    // with the active job at its original price tier. No free duplicate
    // hypercars or extra SP are awarded when switching roles.
    bool MigrateFleet(uint32_t version)
    {
        auto& p=run.profile;
        if(!InGarage(false,p.selected) || !p.Current().owned) return false;
        if(version==1 && !driving && p.selected==9 && p.cars[0].owned &&
           p.Current().levels==Setup{}.levels && p.Current().tech==Setup{}.tech)
        {
            p.selected=0;
            p.cars[9].owned=false;
            run.health=p.Specs().armour;
            run.nitro=p.Specs().nitro;
        }
        if(p.police)
        {
            const Profile fresh;
            p.standby=0;
            p.selected+=ModelsPerCareer;
            for(int i=0;i<ModelsPerCareer;++i)
            {
                p.cars[i+ModelsPerCareer]=p.cars[i];
                p.cars[i]=fresh.cars[i];
            }
        }
        // Old traffic IDs 10..12 used to follow the sole sports list.
        for(auto& b:run.bots)
        {
            if(b.model<0 || b.model>=ModelsPerCareer+(b.role==Role::Civilian ? 3 : 0)) return false;
            if(b.model>=ModelsPerCareer || b.Cop()) b.model+=ModelsPerCareer;
        }
        return true;
    }
    template<class A> void Visit(A& f,Lane& start)
    {
        f(account,stamp,token,parent,number,driving,resume,highView,garage);
        auto& s=run;
        auto& p=s.profile;
        f(p.bank,p.selected,p.police);
        GarageData(f,p,0);
        for(auto& d:p.careers)
        {
            f(d.points,d.medals,d.wins,d.busts,d.escapes,d.contract,d.bestSpeed,d.bestZone);
            for(int i=0;i<24;++i) f(d.stars[i]);
            for(int i=0;i<24;++i) f(d.bestMs[i]);
        }
        CarData(f,car);
        f(start.edge,start.offset,s.seed,s.refillDelay,s.impact,s.spawnDelay,s.drift,s.fast,s.pursuitClock,
          s.zoneDelay,s.zoneTime,s.zoneDistance,s.serviceDelay,s.empDelay,s.zone,s.rail,s.previous.x,s.previous.y);
        auto& r=s.result;
        f(s.phase,r.medal,r.place,r.payout,r.lost,r.seconds,r.record,r.busted,
          s.event,s.cleared,s.grid,s.busts,s.clock,s.elapsed,s.countdown,s.penalty,s.progress,
          s.health,s.nitro,s.hitFlash,s.pulse,s.turbo,s.shield,s.jammer,s.disabled,s.heat,s.multiplier,s.unbanked,
          s.boosting,s.pursuit,s.lockOn,s.escape,s.arrest,s.grace,s.ammo[0],s.ammo[1],s.cooldown[0],s.cooldown[1],
          s.notice,s.value,s.noticeTime,s.awardTime,s.lastAward,s.bonus);
        for(int i=0;i<6;++i)
        {
            auto& t=s.traps[i];
            f(t.pos.x,t.pos.y,t.remaining,t.level,t.main,t.spikes);
        }
        for(auto& b:s.bots)
        {
            f(b.role,b.lane.edge,b.lane.offset);
            CarData(f,b.body);
            f(b.model,b.paint,b.quarry,b.active,b.competitor,b.chasing,b.finished,b.passed,
              b.progress,b.lateral,b.preferred,b.goal,b.cruise,b.health,b.impact,b.stun,
              b.upgradeFloor,b.lock,b.decision,b.held,b.retired);
        }
    }

    template<class A> void EquipmentData(A& f,uint32_t version)
    {
        auto wheels=[&](Car& c){ f(c.flatTime,c.flatMask,c.stripContact); if(version>=25 && c.flatTime>0) f(c.flatLevel); };
        if(version>=25)
        {
            for(auto& b:run.bots) if(b.active && b.Cop())
            {
                f(b.freePursuit);
                if(b.freePursuit) f(b.pursuitAim.x,b.pursuitAim.y);
            }
        }
        wheels(car);
        for(auto& b:run.bots)
        {
            wheels(b.body);
            if(b.Cop()) f(b.strips,b.waves,b.deviceDelay);
        }
        for(int j=0;j<Trap::Count;++j)
        {
            auto& t=run.traps[j];
            if(j>=6) f(t.pos.x,t.pos.y,t.remaining,t.level,t.main,t.spikes);
            if(t.remaining>0) f(t.velocity.x,t.velocity.y,t.lift,t.rise,t.yaw,t.spin,t.width,t.armour,t.loose,t.departing,t.airdrop);
        }
        if(version>=25) for(int j:{5,5+Trap::Area})
        {
            auto& t=run.traps[j];
            if(t.remaining>0) f(t.acquired,t.flightAim.x,t.flightAim.y,t.hover.x,t.hover.y,
                                t.airSpeed.x,t.airSpeed.y,t.cruiseBlend);
        }
        f(run.waveTime,run.waveOrigin.x,run.waveOrigin.y,run.waveRadius);
    }

    // A save can interrupt a blast or a turn around a ridge. Resume the
    // existing impulse exactly once, including the time until the next scan.
    template<class A> void MotionData(A& f)
    {
        f(run.waveSerial,run.hostSeen,run.guestSeen,run.waveSource,run.waveMain);
        f(car.blast.x,car.blast.y);
        for(auto& b:run.bots) f(b.body.blast.x,b.body.blast.y);
        for(int i:{5,5+Trap::Area})
        {
            auto& aircraft=run.traps[i];
            if(aircraft.remaining>0.) f(aircraft.probeTime,aircraft.flightFloor,aircraft.flightTurn);
        }
    }

    template<class A> void TrafficData(A& f)
    {
        for(auto& b:run.bots)
            if(b.active) f(b.nitro,b.recharge,b.waiting,b.commit,b.grade,b.boosting,b.queued,b.emergency);
    }

    template<class A> void Lists(A& f)
    {
        for(auto& d:run.profile.careers)
        {
            for(int i=24;i<40;++i) f(d.stars[i],d.bestMs[i]);
            f(d.lists.active);
            for(auto& row:d.lists.counts) for(auto& v:row) f(v);
        }
        f(run.taskTime,run.listPrize);
    }
    template<class A> void TaskVersions(A& f)
    {
        for(auto& d:run.profile.careers)
            for(auto& rule:d.lists.accepted) f(rule);
        f(run.cleanMetres);
    }
    // Preserve the v1..v7 byte layout even as more routes are appended.
    template<class A> void IslandRecords(A& f)
    {
        for(auto& d:run.profile.careers)
        {
            for(int i=40;i<RecordCount;++i) f(d.stars[i]);
            for(int i=40;i<RecordCount;++i) f(d.bestMs[i]);
        }
    }
    template<class A> void DrivingData(A& f)
    {
        auto& shot=run.crash;
        f(camera,run.profile.settings.tint,run.chaseBanner,run.reacquired,shot.tracking,
          shot.origin.x,shot.origin.y,shot.incoming.x,shot.incoming.y,shot.velocity.x,shot.velocity.y,
          shot.lift,shot.roll,shot.spin,shot.vertical,shot.tumble);
        for(auto& b:run.bots)
            f(b.seen.x,b.seen.y,b.seenVelocity.x,b.seenVelocity.y,b.memory,b.caution,b.arrested);
    }
    template<class A> void HandlingData(A& f)
    {
        f(car.spinOut);
        for(auto& b:run.bots) f(b.body.driftSide,b.intervening);
    }
    template<class A> void ImpactData(A& f)
    {
        f(run.crash.pitch,run.crash.pitchRate,car.clearance);
        auto wheel=[&](Car& c) { f(c.dents,c.impactTime,c.looseLoad); };
        wheel(car);
        for(auto& b:run.bots) wheel(b.body);
    }
    template<class A> void DuelData(A& f)
    {
        auto& match=run.duel;
        f(match.rival,match.offer,match.seconds,match.cooldown);
        if(match.Active())
            f(match.course.metres,match.lost,run.partner.previous.x,run.partner.previous.y);
    }
    template<class A> void ContactData(A& f,uint32_t version)
    {
        f(run.arrestTarget);
        auto skin=[&](Car& c)
        {
            f(c.wearRevision);
            if(!c.wearRevision) return;
            // v19–21 serialized six marks in fixed order. The packed
            // archive still elides zero floats on unoccupied grid loads.
            const int count=version>=22 ? Car::MaxContacts : Car::DetailContacts;
            for(int i=0;i<count;++i)
            {
                auto& d=c.impressions[i];
                if(version>=22)
                {
                    f(d.depth);
                    if(d.depth>0.f) f(d.x,d.y,d.angle,d.shape);
                }
                else
                {
                    f(d.x,d.y,d.depth,d.angle);
                    if(version>=21 && d.depth>0) f(d.shape);
                }
            }
        };
        skin(car);
        for(auto& b:run.bots)
        {
            skin(b.body);
            f(b.backOut,b.exitLine);
        }
    }
    static bool ValidCar(const Car& c)
    {
        for(const auto& d:c.impressions)
            if(!(std::abs(d.x)<=4. && std::abs(d.y)<=2. && d.depth>=0. && d.depth<=10.5 &&
                 std::abs(d.angle)<10.)) return false;
        return c.blast.length()<=26. && std::abs(c.x)<25000 && std::abs(c.y)<25000 && std::abs(c.speed)<155 &&
            std::abs(c.heading)<6.4 && std::abs(c.steer)<2 && std::abs(c.wheelAngle)<6.4 &&
            std::abs(c.spinOut)<=4.25 && std::abs(c.slip)<4 && std::abs(c.yawRate)<30 && std::abs(c.driftSide)<=1 &&
            c.dents<4096 && c.impactTime>=0 && c.impactTime<=1 && c.looseLoad>=0 && c.looseLoad<=1 &&
            c.clearance>=0 && c.clearance<=100 &&
            c.brakeWindow>=0 && c.brakeWindow<=.26 && c.coastWindow>=0 && c.coastWindow<=.22;
    }
    static bool ValidLane(const Lane& lane)
    {
        return lane.edge>=0 && lane.edge<int(Roads().size())*2 && lane.offset>=-.00001 &&
               lane.offset<lane.Road().length+.0001;
    }
    static bool ValidProfile(const Profile& p)
    {
        if(p.settings.tint<0 || p.settings.tint>100) return false;
        if(p.settings.language<0 || p.settings.language>2) return false;
        if(!Graphics::Valid(p.settings.graphics)) return false;
        if(p.settings.effects<0 || p.settings.effects>10) return false;
        if(p.bank<0 || p.bank>999999999 || !CanDrive(p.police,p.selected) || !CanDrive(!p.police,p.standby) ||
           !p.Current().owned || !p.cars[p.standby].owned || !p.cars[0].owned || !p.cars[FirstCar(true)].owned) return false;
        for(const auto& setup:p.cars)
        {
            if(setup.paint<0 || setup.paint>=PaintCount || setup.rims<0 || setup.rims>=6 ||
               setup.stripe<0 || setup.stripe>=4 || setup.slots[0]==setup.slots[1]) return false;
            for(int level:setup.levels) if(level<0 || level>MaxLevel) return false;
            for(int level:setup.tech) if(level<0 || level>TechLimit) return false;
            for(Gadget id:setup.slots)
                if(int(id)<0 || id>=Gadget::Count || (!PursuitItem(int(id)) && setup.tech[int(id)]==0)) return false;
            if(!setup.plate[0] || setup.plate.back()) return false;
            for(char ch:setup.plate) if(ch && !(ch>='A' && ch<='Z') && !(ch>='0' && ch<='9')) return false;
        }
        for(int i=0;i<2;++i)
        {
            const auto& d=p.careers[i];
            if(!d.lists.Valid(i!=0) || (d.lists.active>=0 &&
                d.lists.Card(i!=0,d.lists.active).event!=d.contract)) return false;
            if(d.contract<0 || d.contract>=EventCount || (d.contract && (!Events[d.contract].Available(i!=0) ||
               Events[d.contract].kind==Event::Cruise))) return false;
            for(int value:{d.points,d.medals,d.wins,d.busts,d.escapes,d.bestSpeed,d.bestZone})
                if(value<0 || value>999999999) return false;
            for(int stars:d.stars) if(stars<0 || stars>3) return false;
            for(int ms:d.bestMs) if(ms<0) return false;
        }
        return true;
    }
    bool Valid(uint64_t user,const Lane& start) const
    {
        if(account!=user || !token || token==parent || number==0 || number>=1000000000000ull ||
           stamp>3155378975999999999ull || (driving && resume)) return false;
        const auto& s=run;
        const auto& shot=s.crash;
        if(camera<0 || camera>3 || s.chaseBanner<0 || s.chaseBanner>1 ||
           std::abs(shot.origin.x)>25000 || std::abs(shot.origin.y)>25000 ||
           shot.incoming.length()>155 || shot.velocity.length()>155 || std::abs(shot.lift)>100 ||
           std::abs(shot.pitch)>.72 || std::abs(shot.pitchRate)>20 || (car.clearance>0 && !shot.Sliding()) ||
           std::abs(shot.roll)>25 || std::abs(shot.spin)>20 || std::abs(shot.vertical)>42 || std::abs(shot.tumble)>20)
            return false;
        if(s.cleanMetres<0 || s.cleanMetres>1.e7) return false;
        if(gps>=EventCount || gps< -StationCount-1) return false;
        if(s.arrestTarget!=-1 && (s.arrestTarget<CivilCount || s.arrestTarget>=CivilCount+RivalCount)) return false;
        if(s.suspects<0 || s.suspects>=(1<<RivalCount) || s.lostContact<0 || s.lostContact>RoadSession::LostTime ||
           (s.suspects && (!s.profile.police || s.phase!=Phase::Drive))) return false;
        if(s.taskTime<0 || s.taskTime>5 || s.listPrize<0 || s.listPrize>25000) return false;
        if(s.crash.remaining<0 || s.crash.remaining>CrashShot::Duration || s.crash.force<0 ||
           s.crash.force>108 || std::abs(s.crash.side)!=1 || s.crash.immunity<0 || s.crash.immunity>2.4) return false;
        if(!ValidProfile(s.profile) || !ValidCar(car) || !ValidLane(start)) return false;
        const auto& match=s.duel;
        const auto racer=[](int i) { return i>=CivilCount && i<CivilCount+RivalCount; };
        if(match.cooldown<0. || match.cooldown>360. || match.seconds<0. || match.seconds>DuelState::Window ||
           (match.offer!=-1 && (!racer(match.offer) || match.seconds==0. || s.phase!=Phase::Drive)) ||
           match.rival< -1) return false;
        if(match.Active() && (s.event!=0 || !racer(match.rival) || s.grid!=1 || !driving ||
           s.profile.police || (s.phase!=Phase::Running && s.phase!=Phase::Results) ||
           !s.bots[match.rival].competitor || match.course.metres<DuelState::MinLength || match.course.metres>16000. ||
           s.partner.previous.length()>35000.)) return false;
        if(garage<0 || garage>=EventCount || Events[garage].kind!=Event::Cruise ||
           s.event<0 || s.event>=EventCount || !s.Mission().Available(s.profile.police)) return false;
        if(int(s.phase)<0 || s.phase>Phase::Results || int(s.notice)<0 || s.notice>Notice::NitroSide ||
           int(s.bonus)<0 || s.bonus>Notice::NitroSide) return false;
        if(!driving && (s.event!=0 || s.phase!=Phase::Drive)) return false;
        if(s.grid<0 || s.grid>RivalCount || s.cleared<0 || s.cleared>s.Mission().gates ||
           s.progress<0 || s.progress>s.Mission().metres+.01 || s.multiplier<1 || s.multiplier>10 ||
           s.heat<0 || s.heat>10 || s.unbanked<0 || s.unbanked>99999999 ||
           s.clock<0 || s.elapsed<0 || s.countdown<0 || s.countdown>RoadSession::IntroDuration || s.penalty<0 || s.busts<0 ||
           s.health<0 || s.health>475 || s.nitro<0 || s.nitro>10.01 ||
           s.result.medal<0 || s.result.medal>3 || s.result.place<0 || s.result.place>RivalCount+2)
            return false;
        if(s.phase==Phase::Running && s.Kind()==Event::Cruise) return false;
        for(int item:s.ammo) if(item<0 || item>TechLimit+2) return false;
        auto tyres=[](const Car& c){return c.flatLevel>=1 && c.flatLevel<=PursuitLimit && c.flatTime>=0 && c.flatTime<=10 && unsigned(c.flatMask)<16 && unsigned(c.stripContact)<(1u<<Trap::Count);};
        if(s.waveSource<RoadSession::Friend || s.waveSource>=BotCount) return false;
        for(int i:{5,5+Trap::Area})
        {
            const auto& aircraft=s.traps[i];
            if(!(aircraft.probeTime>=0. && aircraft.probeTime<=.12 && aircraft.flightFloor>=0. &&
                 aircraft.flightFloor<5000. && std::abs(aircraft.flightTurn)<=1.08 &&
                 aircraft.cruiseBlend>=0. && aircraft.cruiseBlend<=1. && aircraft.airSpeed.length()<500. &&
                 aircraft.hover.length()<1.e6 && aircraft.flightAim.length()<1.e6)) return false;
        }
        if(!tyres(car) || s.waveTime<0 || s.waveTime>.68 || s.waveRadius<0 || s.waveRadius>22) return false;
        for(const auto& b:s.bots) if(!tyres(b.body) || unsigned(b.strips)>2 || unsigned(b.waves)>2 ||
            b.deviceDelay<0 || b.deviceDelay>18) return false;
        for(const auto& t:s.traps) if(t.width<.1 || t.width>2. || t.armour<0 || t.armour>240 ||
            t.lift<0 || t.lift>900 || t.velocity.length()>150 || std::abs(t.spin)>16 || std::abs(t.rise)>30 ||
            t.level<0 || t.level>TechLimit || t.remaining<0 || t.remaining>30) return false;
        for(int i=0;i<BotCount;++i)
        {
            const auto& b=s.bots[i];
            if(b.freePursuit && !(b.pursuitAim.length()<1.e6)) return false;
            if(b.upgradeFloor!=0 && b.upgradeFloor!=1 && b.upgradeFloor!=3) return false;
            if(!(std::abs(b.backOut)<=2.1 && std::abs(b.exitLine)<=4.)) return false;
            if(b.memory>60 || b.caution>60 || b.seen.length()>35000 || b.seenVelocity.length()>155) return false;
            if(!ValidLane(b.lane) || !ValidCar(b.body) || int(b.role)<0 || b.role>Role::Enforcer ||
                b.paint<0 || b.paint>=PaintCount || b.model<0 ||
                b.model>=CarCount+(b.role==Role::Civilian ? CivilModels : 0) || std::abs(b.lateral)>RecoveryDistance ||
                b.progress<(b.competitor ? -300. : 0.) || b.progress>s.Mission().metres+300 ||
                (b.quarry!=-1 && (!b.Cop() || b.quarry<CivilCount || b.quarry>=CivilCount+RivalCount))) return false;
            if(b.active && ((i<CivilCount ? b.competitor : b.role==Role::Civilian) ||
                (!Motorist::Reserve(i) && (i>=CivilCount+RivalCount)!=b.Cop()) || b.body.speed< -TrafficReverse-.001 ||
                (b.role==Role::Civilian && (b.chasing || b.body.speed>CivilMax+.001)) ||
                b.nitro<0 || b.nitro>10.01 || b.recharge<0 || b.recharge>2.0 ||
               b.waiting<0 || b.waiting>60 || b.commit<0 || b.commit>8 || std::abs(b.grade)>1.0 ||
               (b.competitor && (!s.Mission().gates || b.role!=Role::Racer)))) return false;
        }
        return true;
    }
    struct Masks { uint32_t vehicles=0; uint64_t completed[2]{}; };
    Archive::Bytes Write(Masks* masks,uint32_t version)
    {
        Archive::Writer f;
        f.bytes.reserve(11264);
        auto tag=masks ? CompactMagic : Magic;
        f(tag,version);
        f.packed=masks!=nullptr;
        Lane start=run.route.spans.empty() ? Lane{} : run.route.spans.front().lane;
        Visit(f,start);
        f(car.driftSide,car.brakeWindow,car.coastWindow);
        f(run.crash.remaining,run.crash.force,run.crash.side,run.crash.immunity);
        Lists(f);
        f(run.suspects,run.lostContact);
        auto& prefs=run.profile.settings;
        f(prefs.language,prefs.miles,prefs.glitch,gps,showFPS);
        TaskVersions(f);
        IslandRecords(f);
        f(prefs.effects);
        TrafficData(f);
        f(prefs.graphics);
        DrivingData(f);
        HandlingData(f);
        PostData(f);
        for(auto& career:run.profile.careers)
            for(auto& word:career.shortCourse) f(word);
        if(version>=16) ImpactData(f);
        if(version>=17) DuelData(f);
        if(version>=18 && run.duel.Active()) f(run.duel.survey);
        if(version>=19) ContactData(f,version);
        if(version>=23) EquipmentData(f,version);
        if(version>=24) MotionData(f);
        if(masks)
        {
            f(masks->vehicles,masks->completed[0],masks->completed[1]);
            f.EndPacked();
        }
        uint32_t crc=Archive::Check(f.bytes.data(),f.bytes.size());
        f(crc);
        return std::move(f.bytes);
    }
    // Steam's shared development AppID has a small per-user quota. Remove
    // deterministic duplicate values before DEFLATE. Never quantize a timer,
    // abandon a goal, or drop even a single bot to fit the slot.
    Archive::Bytes Cloud(uint32_t version) const
    {
        SaveBlob copy=*this;
        static_assert(BotCount<=32 && Speedlist::Count<=64);
        Masks masks;
        for(int i=0;i<BotCount;++i)
        {
            auto& b=copy.run.bots[i];
            if(!b.active || !ValidLane(b.lane)) continue;
            const auto pos=b.lane.At(b.lateral);
            if(b.body.x!=pos.x || b.body.y!=pos.y) continue;
            masks.vehicles|=1u<<i;
            b.body.x=b.body.y=0;
        }
        for(int c=0;c<2;++c)
        {
            auto& lists=copy.run.profile.careers[c].lists;
            for(int i=0;i<Speedlist::Count;++i)
                if(lists.Done(c!=0,i))
                {
                    masks.completed[c]|=uint64_t(1)<<i;
                    lists.counts[i]={};
                }
        }
        return copy.Write(&masks,version);
    }
public:
    Archive::Bytes Encode() { return Write(nullptr,Version); }
    Archive::Bytes ForCloud() const { return Cloud(Version); }
    bool Decode(const unsigned char* data,size_t length,uint64_t user)
    {
        if(!data || length<16 || length>MaxBytes) return false;
        uint32_t crc=0;
        std::memcpy(&crc,data+length-4,4);
        if(crc!=Archive::Check(data,length-4)) return false;
        Archive::Reader f{data,length-4};
        uint32_t tag=0,version=0;
        f(tag,version);
        const bool compact=tag==CompactMagic && version>=4;
        if((tag!=Magic && !compact) || version<1 || version>Version) return false;
        if(compact && version>=8) f.BeginPacked();
        SaveBlob temp;
        Lane start;
        temp.Visit(f,start);
        if(version>=2) f(temp.car.driftSide,temp.car.brakeWindow,temp.car.coastWindow);
        if(version>=3) f(temp.run.crash.remaining,temp.run.crash.force,temp.run.crash.side,temp.run.crash.immunity);
        if(version>=4) temp.Lists(f);
        if(version>=5) f(temp.run.suspects,temp.run.lostContact);
        if(version>=6)
        {
            auto& prefs=temp.run.profile.settings;
            f(prefs.language,prefs.miles,prefs.glitch,temp.gps,temp.showFPS);
        }
        if(version>=7) temp.TaskVersions(f);
        else if(version>=4)
        {
            for(auto& career:temp.run.profile.careers)
            {
                auto& lists=career.lists;
                for(int i=0;i<Speedlist::Count;++i)
                    if(i==lists.active || lists.counts[i]!=Speedlist::Row{}) lists.accepted[i]=1;
            }
        }
        if(version>=8) temp.IslandRecords(f);
        if(version>=9) f(temp.run.profile.settings.effects);
        if(version>=10) temp.TrafficData(f);
        if(version>=11) f(temp.run.profile.settings.graphics);
        if(version>=12) temp.DrivingData(f);
        else
        {
            temp.camera=int(temp.highView);
            auto& s=temp.run;
            s.shield=s.jammer=s.pulse=s.turbo=s.disabled=s.lockOn=0;
            s.traps={}; s.ammo={}; s.cooldown={};
        }
        if(!f.good) return false;
        // Two independent v13 releases appended different data after v12.
        // Handling added one double per car and one flag per bot, whereas
        // the second garage added integers only. The cloud bitmap includes
        // all doubles, even those elided because they are zero.
        constexpr size_t handlingReals=1+BotCount;
        const bool handlingOnly=version==13 && (compact ?
            f.maskSize==(f.bit+handlingReals+7)/8 :
            f.size-f.offset==handlingReals*sizeof(double)+BotCount);
        if(version>=14 || handlingOnly) temp.HandlingData(f);
        if(version>=13 && !handlingOnly) temp.PostData(f);
        else if(!f.good || !temp.MigrateFleet(version)) return false;
        // Before v15 this slot held an AI cooldown, even when it was 1 or 3.
        if(version<15) for(auto& b:temp.run.bots) b.upgradeFloor=0;
        for(auto& career:temp.run.profile.careers)
        {
            if(version>=15)
            {
                for(auto& word:career.shortCourse) f(word);
                if(!f.good || (career.shortCourse.back()>>(RecordCount%32))) return false;
                for(int i=0;i<RecordCount;++i)
                    if(career.PreviousTime(i) && (!Events[i].gates || !career.bestMs[i])) return false;
            }
            else for(int i=0;i<RecordCount;++i)
                if(Events[i].gates && career.bestMs[i]) career.shortCourse[i/32]|=1u<<(i%32);
        }
        if(version>=16) temp.ImpactData(f);
        if(version>=17)
        {
            temp.DuelData(f);
            if(version>=18 && temp.run.duel.Active()) f(temp.run.duel.survey);
            if(!f.good || !ValidLane(start)) return false;
            if(temp.run.duel.Active())
            {
                temp.run.duel.course.start=start.Centre();
                temp.run.duel.course.heading=start.Dir().heading();
            }
        }
        if(version>=19) temp.ContactData(f,version);
        if(version>=23) temp.EquipmentData(f,version);
        else temp.run.traps[3]={}; // The old second plastic panel was never a parked car.
        if(version>=24) temp.MotionData(f);
        // An old one-on-one in progress must not acquire several dozen
        // missing gates and four extra cars when the pin becomes a race.
        if(version<17 && temp.run.grid==1 &&
           (temp.run.event==5 || (temp.run.event>=79 && temp.run.event<=84)))
        {
            if(!ValidLane(start)) return false;
            const double distance=Events[temp.run.event].metres;
            temp.run.duel.Set(CivilCount,start,distance);
            temp.run.event=0;
            temp.run.partner.previous=temp.run.bots[CivilCount].Pos();
            if(temp.run.phase==Phase::Intro)
            {
                temp.run.phase=Phase::Running;
                temp.run.countdown=0.;
            }
        }
        if(version<5 && temp.run.duel.Active() && temp.run.cleared>=0 && temp.run.cleared<=6)
            temp.run.cleared=temp.run.cleared==6 ? 1 : 0;
        if(compact)
        {
            uint32_t vehicles=0;
            uint64_t completed[2]{};
            f(vehicles,completed[0],completed[1]);
            if(!f.good || vehicles>>BotCount) return false;
            for(int i=0;i<BotCount;++i)
            {
                if(!(vehicles&(1u<<i))) continue;
                auto& b=temp.run.bots[i];
                if(!b.active || !ValidLane(b.lane) || std::abs(b.lateral)>RecoveryDistance) return false;
                const auto pos=b.lane.At(b.lateral);
                b.body.x=pos.x; b.body.y=pos.y;
            }
            for(int c=0;c<2;++c)
            {
                if(completed[c]>>Speedlist::Count) return false;
                auto& lists=temp.run.profile.careers[c].lists;
                for(int i=0;i<Speedlist::Count;++i)
                    if(completed[c]&(uint64_t(1)<<i))
                    {
                        if(version<7) lists.accepted[i]=1;
                        const auto task=lists.Card(c!=0,i);
                        for(int g=0;g<3;++g) lists.counts[i][g]=float(task.goals[g].amount);
                    }
            }
        }
        if(version<4)
        {
            if(temp.run.notice==Notice::Legacy) temp.run.notice=Notice::None;
            if(temp.run.bonus==Notice::Legacy) temp.run.bonus=Notice::None;
            for(int i=0;i<2;++i)
            {
                auto& d=temp.run.profile.careers[i];
                for(int j=0;j<3;++j)
                    if(d.contract==Speedlist::Get(i!=0,j).event) { d.Choose(i!=0,j); break; }
            }
        }
        if(!f.Finished()) return false;
        if(version==19)
        {
            // Only v19 allowed choosing a racer as the patrol car. Its
            // original purchase stays with the racer. Never unlock a twin.
            auto& p=temp.run.profile;
            auto& patrol=p.police ? p.selected : p.standby;
            if(InGarage(false,patrol) && p.cars[patrol].owned)
            {
                const int paired=FirstCar(true)+patrol;
                patrol=p.cars[paired].owned ? paired : FirstCar(true);
            }
            for(auto& b:temp.run.bots)
                if(b.Cop() && InGarage(false,b.model)) b.model+=FirstCar(true);
        }
        if(!temp.Valid(user,start)) return false;
        if(version<10)
        {
            // Carry damage over as a fraction of the old durability pool.
            for(auto& b:temp.run.bots) if(b.active)
            {
                const auto specs=b.Specs(temp.run.profile);
                const double prior=b.role==Role::Enforcer ? 125 : b.Cop() ? 85 : 75;
                b.health=Limit(b.health/prior,0.,1.)*specs.armour;
                b.nitro=specs.nitro;
            }
        }
        if(version==19 && temp.run.profile.police)
            temp.run.health=std::min(temp.run.health,temp.run.profile.Specs().armour);
        // Earlier builds could save twice the present reservoir.
        for(int i=FirstCar(true);i<CarCount;++i) temp.run.profile.cars[i].PatrolKit();
        temp.run.nitro=std::min(temp.run.nitro,temp.run.profile.Specs().nitro);
        for(auto& b:temp.run.bots) if(b.active)
            b.nitro=std::min(b.nitro,b.Specs(temp.run.profile).nitro);
        const auto& e=temp.run.Mission();
        if(temp.run.duel.Active())
        {
            if(!temp.run.duel.RestorePath(temp.run.route,start)) return false;
        }
        else if(e.gates) temp.run.route.Build(start,e.metres,e.gates);
        temp.run.dirty=false;
        *this=std::move(temp);
        return true;
    }
};
}
