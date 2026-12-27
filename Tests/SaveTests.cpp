#include "../Source/RivWay/ScenarioBot.h"
#include "../Source/RivWay/SaveBlob.h"
#include <cassert>
#include <cstdio>

using namespace RivWay;
static SaveBlob Save(const ScenarioBot& bot,uint64_t number)
{
    SaveBlob value;
    value.number=number;
    value.parent=1;
    value.token=112+number;
    value.stamp=349577;
    value.account=123;
    value.driving=true;
    value.run=bot.game;
    value.car=bot.player;
    return value;
}
static bool Read(SaveBlob& blob,const Archive::Bytes& bytes)
{
    return blob.Decode(bytes.data(),bytes.size(),123);
}
void RoundTrip(int scenario)
{
    ScenarioBot bot(scenario);
    bot.game.profile.Current().plate={'A','B','4','2',0,0,0,0};
    int checks=0;
    for(int frame=0;!bot.done && frame<160000;++frame)
    {
        if(frame==0 || frame%630==250)
        {
            auto original=Save(bot,200);
            const auto bytes=original.Encode();
            SaveBlob loaded;
            if(!Read(loaded,bytes))
            {
                std::fprintf(stderr,"Snapshot failed case %d step %d\n",scenario,frame);
                assert(false);
            }
            assert(loaded.Encode()==bytes);
            assert(Read(loaded,original.ForCloud()) && loaded.Encode()==bytes);
            ScenarioBot clone=bot;
            clone.game=loaded.run;
            clone.player=loaded.car;
            ++checks;
            for(int j=0;j<49 && !bot.done;++j) { bot.Drive(); clone.Drive(); }
            assert(Save(bot,202).Encode()==Save(clone,202).Encode());
        }
        else bot.Drive();
    }
    assert(!bot.error && bot.done && checks);
    SaveBlob loaded;
    assert(Read(loaded,Save(bot,300).Encode()));
    assert(loaded.run.phase==bot.game.phase);
}
int main()
{
    ScenarioBot bot(5);
    auto saved=Save(bot,77);
    auto bytes=saved.Encode();
    std::printf("Snapshot data %zu bytes\n",bytes.size());
    assert(bytes.size()<SaveBlob::MaxBytes);
    SaveBlob recovered;
    assert(Read(recovered,bytes));
    assert(!recovered.Decode(bytes.data(),bytes.size(),124));
    for(size_t i=0;i<bytes.size();i+=19)
    {
        const auto old=bytes[i];
        assert(!recovered.Decode(bytes.data(),i,123));
        bytes[i]^=17;
        assert(!Read(recovered,bytes));
        bytes[i]=old;
    }
    assert(recovered.Encode()==bytes);
    // Version 1 predates the drift controller. Upgrade it in memory while
    // keeping the earlier career, AI state and exact checkpoint.
    for(int version=1;version<=6;++version)
    {
        auto legacy=bytes;
        const size_t length[]={0,7440,7464,7496,9212,9224,9235};
        legacy.resize(length[version]);
        legacy[4]=static_cast<unsigned char>(version);
        const auto check=Archive::Check(legacy.data(),legacy.size()-4);
        std::memcpy(legacy.data()+legacy.size()-4,&check,4);
        assert(Read(recovered,legacy) && recovered.Encode()==bytes);
    }
    for(int language:{0,1,2}) for(int gps:{-1,5,-2,-1-StationCount,EventCount-1})
    {
        auto preferences=saved;
        preferences.run.profile.settings={language,true,false};
        preferences.gps=gps;
        preferences.showFPS=true;
        assert(Read(recovered,preferences.ForCloud()) && recovered.Encode()==preferences.Encode());
        assert(recovered.run.profile.settings.language==language && recovered.run.profile.settings.miles);
        assert(!recovered.run.profile.settings.glitch && recovered.showFPS && recovered.gps==gps);
    }
    auto invalid=saved;
    invalid.run.profile.settings.language=3;
    assert(!Read(recovered,invalid.Encode()));
    invalid=saved; invalid.gps=-StationCount-2;
    assert(!Read(recovered,invalid.Encode()));
    invalid.gps=EventCount;
    assert(!Read(recovered,invalid.Encode()));
    auto sliding=saved; sliding.car.driftSide=-.82; sliding.car.coastWindow=.18;
    assert(Read(recovered,sliding.Encode()) && recovered.car.driftSide==-.82 && recovered.car.coastWindow==.18);
    auto bad=saved; bad.run.profile.selected=CarCount;
    assert(!Read(recovered,bad.Encode()));
    bad=saved; bad.run.bots[0].lane.edge=999999;
    assert(!Read(recovered,bad.Encode()));
    bad=saved; bad.run.profile.Current().plate[7]='D';
    assert(!Read(recovered,bad.Encode()));
    bad=saved; bad.run.bots[0].quarry=42;
    assert(!Read(recovered,bad.Encode()));
    bad=saved; bad.run.phase=Phase(100);
    assert(!Read(recovered,bad.Encode()));
    bad=saved; bad.car.x=std::numeric_limits<double>::infinity();
    assert(!Read(recovered,bad.Encode()));
    bad=saved; bad.run.profile.Current().slots[0]=Gadget(-1);
    assert(!Read(recovered,bad.Encode()));
    auto a=saved,b=saved;
    assert(SaveBlob::Choose(nullptr,nullptr,0)==SaveChoice::Fresh);
    assert(SaveBlob::Choose(&a,nullptr,0)==SaveChoice::Local);
    assert(SaveBlob::Choose(nullptr,&a,0)==SaveChoice::Remote);
    assert(SaveBlob::Choose(&a,&b,0)==SaveChoice::Same);
    b.token=881;
    assert(SaveBlob::Choose(&a,&b,1)==SaveChoice::Conflict);
    ++b.number; b.parent=a.token;
    assert(SaveBlob::Choose(&a,&b,0)==SaveChoice::Remote);
    assert(SaveBlob::Choose(&b,&a,0)==SaveChoice::Local);
    b.parent=331;
    assert(SaveBlob::Choose(&a,&b,0)==SaveChoice::Conflict);
    assert(SaveBlob::Choose(&a,&b,a.token)==SaveChoice::Remote);
    for(int n=0;n<ScenarioBot::Cases*2;++n) RoundTrip(n);
    std::puts("PASS: 96 event replays, exact resumes, account isolation, bad data and conflicts");
}
