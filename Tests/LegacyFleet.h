#pragma once
#include "../Source/RivWay/SaveBlob.h"
#include <cassert>

namespace RivWay::Fixtures
{
// Only three civilian IDs were encodable through v12. Use the same
// three base shapes when constructing an expected migrated snapshot.
inline void ClassicTraffic(SaveBlob& snapshot)
{
    for(auto& b:snapshot.run.bots)
        if(b.role==Role::Civilian && b.model>=CarCount)
            b.model=CarCount+(b.model-CarCount)%3;
}

// Encode the pre-split ten-slot layout. The v13 suffix contains no
// floating point values, so the packed presence map keeps its alignment.
inline Archive::Bytes LegacyFleet(SaveBlob old,bool compact=false)
{
    ClassicTraffic(old);
    auto& p=old.run.profile;
    if(p.police) {
        for(int i=0;i<ModelsPerCareer;++i) std::swap(p.cars[i],p.cars[i+ModelsPerCareer]);
        p.selected-=ModelsPerCareer;
    }
    for(auto& b:old.run.bots) if(b.model>=ModelsPerCareer) b.model-=ModelsPerCareer;
    auto bytes=compact ? old.ForCloud() : old.Encode();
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
        // All traffic is inactive in the compact legacy fixture.
        for(auto& b:old.run.bots) assert(!b.active);
        uint16_t bits=0,values=0;
        std::memcpy(&bits,bytes.data()+end-4,2);
        std::memcpy(&values,bytes.data()+end-2,2);
        end-=4+bits+values+1+2*sizeof(uint64_t);
    }
    const size_t first=end-extra.bytes.size();
    assert(std::equal(extra.bytes.begin(),extra.bytes.end(),bytes.begin()+first));
    bytes.erase(bytes.begin()+first,bytes.begin()+end);
    bytes[4]=12;
    const auto crc=Archive::Check(bytes.data(),bytes.size()-4);
    std::memcpy(bytes.data()+bytes.size()-4,&crc,4);
    return bytes;
}
}
