#pragma once
#include "../Source/RivWay/SaveBlob.h"
#include <cassert>

namespace RivWay
{
struct SaveHistoryFixture
{
    static Archive::Bytes Contact21(SaveBlob& old,bool compact)
    {
        return compact ? old.Cloud(21) : old.Write(nullptr,21);
    }
    static Archive::Bytes Contact20(SaveBlob& old,bool compact)
    {
        return compact ? old.Cloud(20) : old.Write(nullptr,20);
    }
    static Archive::Bytes FullPatrol19(SaveBlob& old,bool compact)
    {
        return compact ? old.Cloud(19) : old.Write(nullptr,19);
    }
    static Archive::Bytes Original15(SaveBlob old,bool compact)
    {
        return compact ? old.Cloud(15) : old.Write(nullptr,15);
    }
};
}
namespace RivWay::Fixtures
{
// Only three civilian IDs were encodable through v12. Use the same
// three base shapes when constructing an expected migrated snapshot.
inline void ClassicTraffic(SaveBlob& snapshot)
{
    for(auto& b:snapshot.run.bots)
        if(b.role==Role::Civilian && b.model>=CarCount)
            b.model=CarCount+(b.model-CarCount)%3;
        else if(b.Cop() && b.model<ModelsPerCareer)
        {
            // Old formats implicitly mapped each patrol to its service variant.
            b.model+=ModelsPerCareer;
            b.nitro=std::min(b.nitro,b.Specs(snapshot.run.profile).nitro);
        }
}

enum class Layout { Shared12, Handling13, Garage13, Original14 };
// Reconstruct both v13 layouts and their shared v12 prefix. The two
// extensions are disjoint, so each can be removed independently.
inline Archive::Bytes LegacyFleet(SaveBlob old,bool compact=false,Layout layout=Layout::Shared12)
{
    auto& p=old.run.profile;
    if(layout!=Layout::Garage13 && layout!=Layout::Original14) {
        ClassicTraffic(old);
        if(p.police) {
            for(int i=0;i<ModelsPerCareer;++i) std::swap(p.cars[i],p.cars[i+ModelsPerCareer]);
            p.selected-=ModelsPerCareer;
        }
        for(auto& b:old.run.bots) if(b.model>=ModelsPerCareer) b.model-=ModelsPerCareer;
    }
    if(layout!=Layout::Handling13 && layout!=Layout::Original14) {
        // Keep the removed floating fields out of the packed real stream.
        old.car.spinOut=0;
        for(auto& b:old.run.bots) b.body.driftSide=0;
    }
    auto bytes=SaveHistoryFixture::Original15(old,compact);
    Archive::Writer extra;
    extra.packed=compact;
    extra(p.standby);
    for(int i=ModelsPerCareer;i<CarCount;++i) {
        auto& c=p.cars[i];
        extra(c.owned,c.paint,c.rims,c.stripe);
        for(auto& v:c.levels) extra(v);
        for(auto& v:c.tech) extra(v);
        for(auto& v:c.slots) extra(v);
        for(auto& v:c.plate) extra(v);
    }
    size_t end=bytes.size()-4;
    if(compact) {
        uint32_t positions=0;
        size_t realCount=1196; // v12 with no active vehicle
        for(int i=0;i<BotCount;++i) {
            auto& b=old.run.bots[i];
            if(!b.active) continue;
            realCount+=5;
            const auto pos=b.lane.At(b.lateral);
            if(pos.x==b.body.x && pos.y==b.body.y) positions|=1u<<i;
        }
        Archive::Writer mask;
        mask.packed=true;
        mask(positions);
        uint16_t bits=0,values=0;
        std::memcpy(&bits,bytes.data()+end-4,2);
        std::memcpy(&values,bytes.data()+end-2,2);
        end-=4+bits+values;
        assert(bits==(realCount+1+BotCount+7)/8);
        if(layout!=Layout::Handling13 && layout!=Layout::Original14) {
            const uint16_t oldBits=uint16_t((realCount+7)/8);
            bytes.erase(bytes.begin()+end+oldBits,bytes.begin()+end+bits);
            std::memcpy(bytes.data()+bytes.size()-8,&oldBits,2);
        }
        end-=mask.bytes.size()+2*sizeof(uint64_t);
    }
    Archive::Writer routes;
    routes.packed=compact;
    for(auto& d:p.careers) for(auto& word:d.shortCourse) routes(word);
    bytes.erase(bytes.begin()+end-routes.bytes.size(),bytes.begin()+end);
    end-=routes.bytes.size();
    const size_t first=end-extra.bytes.size();
    assert(std::equal(extra.bytes.begin(),extra.bytes.end(),bytes.begin()+first));
    if(layout!=Layout::Garage13 && layout!=Layout::Original14) bytes.erase(bytes.begin()+first,bytes.begin()+end);
    if(layout!=Layout::Handling13 && layout!=Layout::Original14) {
        const size_t handling=BotCount+(compact ? 0 : sizeof(double)*(1+BotCount));
        bytes.erase(bytes.begin()+first-handling,bytes.begin()+first);
    }
    bytes[4]=layout==Layout::Shared12 ? 12 : layout==Layout::Original14 ? 14 : 13;
    const auto crc=Archive::Check(bytes.data(),bytes.size()-4);
    std::memcpy(bytes.data()+bytes.size()-4,&crc,4);
    return bytes;
}
}
