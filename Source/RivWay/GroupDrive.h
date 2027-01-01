#pragma once
#include "SharedRoad.h"

namespace RivWay::Group
{
constexpr int DefaultSeats=10,Capacity=100;
inline bool CanEnter(const RoadSession& run,int id,const Car& car)
{
    return run.AtStart(id,car) && !RoadSession::TooFastToStart(car);
}

// Reliable commands are separate from the unreliable pose channel. A guest
// supplies only the intent. Steam supplies the identity and the host the ID.
enum class Kind : uint8_t { Text, Invite, Accept, Decline, Start, Clear };
struct Message
{
    uint64_t room=0,author=0;
    uint32_t serial=0,signature=Pair::version;
    int32_t event=0;
    Kind kind=Kind::Text;
    char text[512]{};
    bool Valid(uint64_t lobby) const
    {
        if(!room || room!=lobby || signature!=Pair::version || kind>Kind::Clear || text[511]) return false;
        if(kind==Kind::Text) return text[0]!=0;
        return event>0 && event<EventCount && Events[event].kind!=Event::Cruise;
    }
};
struct Invite
{
    uint64_t sender=0;
    int event=0;
    uint32_t serial=0;
    double until=0.;
    std::array<uint64_t,Capacity> going{};
    int count=0;
    bool Has(uint64_t id) const
    {
        return id && std::find(going.begin(),going.begin()+count,id)!=going.begin()+count;
    }
    bool Respond(const Message& msg,double now)
    {
        if(!msg.author || sender==msg.author || msg.event!=event || serial!=msg.serial || now>=until ||
           (msg.kind!=Kind::Accept && msg.kind!=Kind::Decline)) return false;
        if(msg.kind==Kind::Decline) { Remove(msg.author); return true; }
        if(count>=Capacity-1 || Has(msg.author)) return false;
        going[count++]=msg.author;
        return true;
    }
    void Remove(uint64_t id)
    {
        if(id==sender) { *this={}; return; }
        if(Has(id)) count=int(std::remove(going.begin(),going.begin()+count,id)-going.begin());
    }
};

// Neighbour packets only convey cars other than the local driver and host.
// Sequence is per driver so a dropped batch does not invalidate other batches.
struct Neighbour
{
    uint64_t id=0;
    Pose pose{};
    DriverStyle style{};
    uint8_t flags=0,condition=0,mask=0,flat=0;
    bool Valid() const { return id && pose.Valid() && style.Valid() && flags<4 && mask<=15 && flat<=250; }
};
struct Batch
{
    uint64_t room=0;
    uint32_t signature=Pair::version,seq=0;
    uint8_t count=0;
    Neighbour cars[12]{};
    size_t Bytes() const { return offsetof(Batch,cars)+sizeof(Neighbour)*count; }
    bool Valid(uint64_t lobby,size_t bytes) const
    {
        return room && room==lobby && signature==Pair::version && count && count<=12 && Bytes()==bytes;
    }
};
static_assert(sizeof(Batch)<1200);

inline void Track(RacePartner& racer,const RoadSession& run,const Car& car)
{
    const auto& route=run.route;
    const int next=racer.cleared+1, gates=run.Mission().gates;
    if(!racer.active || racer.finished || !gates) return;
    if(run.phase==Phase::Running)
    {
        if(next<gates && route.Crossed(racer.previous,car,next)) ++racer.cleared;
        else if(next==gates && route.FinishFraction(racer.previous,car)<=1.)
        {
            racer.finished=true;
            ++racer.cleared;
            racer.progress=route.length+.01;
        }
        if(!racer.finished) racer.progress=Limit(route.Progress(car,racer.cleared),0.,route.length);
    }
    racer.previous={car.x,car.y};
}
}
