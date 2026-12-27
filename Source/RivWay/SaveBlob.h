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
// Fixed-width little-endian scalars only. No pointers, padding, object
// representations of bool or variable-sized allocations from the file.
static_assert(sizeof(int)==4 && sizeof(unsigned)==4 && sizeof(double)==8 &&
              std::endian::native==std::endian::little);
using Bytes=std::vector<unsigned char>;

struct Writer
{
    Bytes bytes;
    void Value(bool& b) { bytes.push_back(b ? 1 : 0); }
    template<class T> void Value(T& item)
    {
        static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>);
        const auto offset=bytes.size();
        bytes.resize(offset+sizeof(T));
        std::memcpy(bytes.data()+offset,&item,sizeof(T));
    }
    template<class... T> void operator()(T&... v) { (Value(v),...); }
};
struct Reader
{
    const unsigned char* data;
    size_t size;
    size_t offset=0;
    bool good=true;
    void Value(bool& b)
    {
        if(offset>=size || data[offset]>1) { good=false; return; }
        b=data[offset++]!=0;
    }
    template<class T> void Value(T& item)
    {
        static_assert(std::is_arithmetic_v<T> || std::is_enum_v<T>);
        if(offset+sizeof(T)>size) { good=false; return; }
        std::memcpy(&item,data+offset,sizeof(T));
        offset+=sizeof(T);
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
    static constexpr uint32_t Version=3;
    static constexpr size_t MaxBytes=65536;
    uint64_t account=0, stamp=0, token=0, parent=0, number=0;
    RoadSession run;
    Car car;
    bool driving=false, resume=false, highView=false;
    int garage=0;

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
    template<class A> static void CarData(A& f,Car& c)
    {
        f(c.x,c.y,c.heading,c.speed,c.steer,c.wheelAngle,c.contact,c.slip,c.yawRate,
          c.lateralG,c.longitudinalG,c.mainRoad);
    }
    template<class A> void Visit(A& f,Lane& start)
    {
        f(account,stamp,token,parent,number,driving,resume,highView,garage);
        auto& s=run;
        auto& p=s.profile;
        f(p.bank,p.selected,p.police);
        for(auto& c:p.cars)
        {
            f(c.owned,c.paint,c.rims,c.stripe);
            for(auto& v:c.levels) f(v);
            for(auto& v:c.tech) f(v);
            for(auto& v:c.slots) f(v);
            for(auto& v:c.plate) f(v);
        }
        for(auto& d:p.careers)
        {
            f(d.points,d.medals,d.wins,d.busts,d.escapes,d.contract,d.bestSpeed,d.bestZone);
            for(auto& v:d.stars) f(v);
            for(auto& v:d.bestMs) f(v);
        }
        CarData(f,car);
        f(start.edge,start.offset,s.seed,s.refillDelay,s.impact,s.spawnDelay,s.drift,s.fast,s.pursuitClock,
          s.cameraDelay,s.zoneTime,s.zoneDistance,s.serviceDelay,s.empDelay,s.zone,s.rail,s.previous.x,s.previous.y);
        auto& r=s.result;
        f(s.phase,r.medal,r.place,r.payout,r.lost,r.seconds,r.record,r.busted,
          s.event,s.cleared,s.grid,s.busts,s.clock,s.elapsed,s.countdown,s.penalty,s.progress,
          s.health,s.nitro,s.hitFlash,s.pulse,s.turbo,s.shield,s.jammer,s.disabled,s.heat,s.multiplier,s.unbanked,
          s.boosting,s.pursuit,s.lockOn,s.escape,s.arrest,s.grace,s.ammo[0],s.ammo[1],s.cooldown[0],s.cooldown[1],
          s.notice,s.value,s.noticeTime,s.awardTime,s.lastAward,s.bonus);
        for(auto& t:s.traps) f(t.pos.x,t.pos.y,t.remaining,t.level,t.main,t.spikes);
        for(auto& b:s.bots)
        {
            f(b.role,b.lane.edge,b.lane.offset);
            CarData(f,b.body);
            f(b.model,b.paint,b.quarry,b.active,b.competitor,b.chasing,b.finished,b.passed,
              b.progress,b.lateral,b.preferred,b.goal,b.cruise,b.health,b.impact,b.stun,
              b.tech,b.lock,b.decision,b.held,b.retired);
        }
    }

    static bool ValidCar(const Car& c)
    {
        return std::abs(c.x)<25000 && std::abs(c.y)<25000 && std::abs(c.speed)<155 &&
            std::abs(c.heading)<6.4 && std::abs(c.steer)<2 && std::abs(c.wheelAngle)<6.4 &&
            std::abs(c.slip)<4 && std::abs(c.yawRate)<30 && std::abs(c.driftSide)<=1 &&
            c.brakeWindow>=0 && c.brakeWindow<=.26 && c.coastWindow>=0 && c.coastWindow<=.22;
    }
    static bool ValidLane(const Lane& lane)
    {
        return lane.edge>=0 && lane.edge<int(Roads().size())*2 && lane.offset>=-.00001 &&
               lane.offset<lane.Road().length+.0001;
    }
    static bool ValidProfile(const Profile& p)
    {
        if(p.bank<0 || p.bank>999999999 || p.selected<0 || p.selected>=CarCount || !p.Current().owned) return false;
        for(const auto& setup:p.cars)
        {
            if(setup.paint<0 || setup.paint>=PaintCount || setup.rims<0 || setup.rims>=6 ||
               setup.stripe<0 || setup.stripe>=4 || setup.slots[0]==setup.slots[1]) return false;
            for(int level:setup.levels) if(level<0 || level>MaxLevel) return false;
            for(int level:setup.tech) if(level<0 || level>TechLimit) return false;
            for(Gadget id:setup.slots)
                if(int(id)<0 || id>=Gadget::Count || setup.tech[int(id)]==0) return false;
            if(!setup.plate[0] || setup.plate.back()) return false;
            for(char ch:setup.plate) if(ch && !(ch>='A' && ch<='Z') && !(ch>='0' && ch<='9')) return false;
        }
        for(int i=0;i<2;++i)
        {
            const auto& d=p.careers[i];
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
        if(s.crash.remaining<0 || s.crash.remaining>CrashShot::Duration || s.crash.force<0 ||
           s.crash.force>108 || std::abs(s.crash.side)!=1 || s.crash.immunity<0 || s.crash.immunity>2.4) return false;
        if(!ValidProfile(s.profile) || !ValidCar(car) || !ValidLane(start)) return false;
        if(garage<0 || garage>=EventCount || Events[garage].kind!=Event::Cruise ||
           s.event<0 || s.event>=EventCount || !s.Mission().Available(s.profile.police)) return false;
        if(int(s.phase)<0 || s.phase>Phase::Results || int(s.notice)<0 || s.notice>Notice::Cooldown ||
           int(s.bonus)<0 || s.bonus>Notice::Cooldown) return false;
        if(!driving && (s.event!=0 || s.phase!=Phase::Drive)) return false;
        if(s.grid<0 || s.grid>RivalCount || s.cleared<0 || s.cleared>s.Mission().gates ||
           s.progress<0 || s.progress>s.Mission().metres+.01 || s.multiplier<1 || s.multiplier>10 ||
           s.heat<0 || s.heat>10 || s.unbanked<0 || s.unbanked>99999999 ||
           s.clock<0 || s.elapsed<0 || s.countdown<0 || s.countdown>4 || s.penalty<0 || s.busts<0 ||
           s.health<0 || s.health>475 || s.nitro<0 || s.nitro>10.01 ||
           s.result.medal<0 || s.result.medal>3 || s.result.place<0 || s.result.place>RivalCount+1)
            return false;
        if(s.phase==Phase::Running && s.Kind()==Event::Cruise) return false;
        for(int item:s.ammo) if(item<0 || item>TechLimit+2) return false;
        for(const auto& t:s.traps) if(t.level<0 || t.level>TechLimit || t.remaining<0 || t.remaining>30) return false;
        for(int i=0;i<BotCount;++i)
        {
            const auto& b=s.bots[i];
            if(!ValidLane(b.lane) || !ValidCar(b.body) || int(b.role)<0 || b.role>Role::Enforcer ||
                b.paint<0 || b.paint>=PaintCount || b.model<0 ||
                b.model>=CarCount+(b.role==Role::Civilian ? 3 : 0) || std::abs(b.lateral)>24 ||
                b.progress<0 || b.progress>s.Mission().metres+300 ||
                (b.quarry!=-1 && (!b.Cop() || b.quarry<CivilCount || b.quarry>=CivilCount+RivalCount))) return false;
            if(b.active && ((i<CivilCount)!=(b.role==Role::Civilian) ||
                (i>=CivilCount+RivalCount)!=b.Cop() || b.body.speed<0 ||
                (b.role==Role::Civilian && (b.chasing || b.body.speed>CivilMax+.001)) ||
                (b.competitor && (!s.Mission().gates || b.role!=Role::Racer)))) return false;
        }
        return true;
    }
public:
    Archive::Bytes Encode()
    {
        Archive::Writer f;
        f.bytes.reserve(8192);
        auto tag=Magic,version=Version;
        f(tag,version);
        Lane start=run.route.spans.empty() ? Lane{} : run.route.spans.front().lane;
        Visit(f,start);
        f(car.driftSide,car.brakeWindow,car.coastWindow);
        f(run.crash.remaining,run.crash.force,run.crash.side,run.crash.immunity);
        uint32_t crc=Archive::Check(f.bytes.data(),f.bytes.size());
        f(crc);
        return std::move(f.bytes);
    }
    bool Decode(const unsigned char* data,size_t length,uint64_t user)
    {
        if(!data || length<16 || length>MaxBytes) return false;
        uint32_t crc=0;
        std::memcpy(&crc,data+length-4,4);
        if(crc!=Archive::Check(data,length-4)) return false;
        Archive::Reader f{data,length-4};
        uint32_t tag=0,version=0;
        f(tag,version);
        if(tag!=Magic || version<1 || version>Version) return false;
        SaveBlob temp;
        Lane start;
        temp.Visit(f,start);
        if(version>=2) f(temp.car.driftSide,temp.car.brakeWindow,temp.car.coastWindow);
        if(version>=3) f(temp.run.crash.remaining,temp.run.crash.force,temp.run.crash.side,temp.run.crash.immunity);
        if(!f.good || f.offset!=f.size || !temp.Valid(user,start)) return false;
        // Earlier builds issued a free Veneno. Open an untouched old garage
        // on the Cayman. Keep purchases, upgrades and active events intact.
        auto& p=temp.run.profile;
        if(version==1 && !temp.driving && p.selected==9 && p.cars[0].owned &&
           p.Current().levels==Setup{}.levels && p.Current().tech==Setup{}.tech)
        {
            p.selected=0;
            p.cars[9].owned=false;
            temp.run.health=p.Specs().armour;
            temp.run.nitro=p.Specs().nitro;
        }
        const auto& e=temp.run.Mission();
        if(e.gates) temp.run.route.Build(start,e.metres,e.gates);
        temp.run.dirty=false;
        *this=std::move(temp);
        return true;
    }
};
}
