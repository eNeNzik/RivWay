#include "../Source/RivWay/ScenarioBot.h"
#include "LegacyFleet.h"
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
    for(int frame=0;!bot.done && frame<160000*Destination::DistanceFactor;++frame)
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
    if(bot.error || !bot.done || !checks)
        std::fprintf(stderr,"Replay %d event %d frame %d failed: %s\n",scenario,bot.game.event,bot.frame,
                     bot.error ? bot.error : "incomplete");
    assert(!bot.error && bot.done && checks);
    SaveBlob loaded;
    assert(Read(loaded,Save(bot,300).Encode()));
    assert(loaded.run.phase==bot.game.phase);
}
// Keep the many full fleet copies in separate stack frames on Win64.
static void VerifySnapshot(SaveBlob& saved)
{
    auto bytes=saved.Encode();
    std::printf("Snapshot data %zu bytes\n",bytes.size());
    assert(bytes.size()<SaveBlob::MaxBytes);
    SaveBlob recovered;
    for(bool compact:{false,true})
    {
        auto damaged=saved;
        damaged.run.crash.remaining=1.25;
        damaged.run.crash.pitch=.41;
        damaged.run.crash.pitchRate=-1.8;
        damaged.car.clearance=2.1;
        damaged.car.Dent({0.,1.},.15,{.7,.93});
        damaged.run.bots[CivilCount].backOut=1.2;
        damaged.run.bots[CivilCount].exitLine=-2.;
        damaged.car.dents=0xC3F;
        damaged.car.looseLoad=.312;
        damaged.run.bots[0].body.impactTime=.23;
        damaged.run.bots[0].body.dents=0xC01;
        assert(Read(recovered,compact ? damaged.ForCloud() : damaged.Encode()));
        assert(recovered.Encode()==damaged.Encode());
        assert(recovered.car.impressions[0].shape==damaged.car.impressions[0].shape);
        assert(recovered.car.impressions[0].shape);
        assert(Read(recovered,SaveHistoryFixture::Contact21(damaged,compact)));
        assert(recovered.Encode()==damaged.Encode());
        auto loaded=damaged;
        for(int i=0;i<Car::MaxContacts;++i)
        {
            loaded.car.impressions[i]={-1.92f+.16f*i,.9f,1.5f,.3f,1511};
            for(auto& bot:loaded.run.bots)
            {
                bot.body.wearRevision=25;
                bot.body.impressions[i]=loaded.car.impressions[i];
            }
        }
        const auto crowded=compact ? loaded.ForCloud() : loaded.Encode();
        assert(crowded.size()<SaveBlob::MaxBytes && Read(recovered,crowded));
        assert(recovered.Encode()==loaded.Encode());
        // Profiles preceding the contact shape still retain the dent centre.
        assert(Read(recovered,SaveHistoryFixture::Contact20(damaged,compact)));
        assert(!recovered.car.impressions[0].shape && recovered.car.impressions[0].x==.7f);
        damaged.car.dents=0xFFFF;
        assert(!Read(recovered,compact ? damaged.ForCloud() : damaged.Encode()));
        assert(Read(recovered,SaveHistoryFixture::Original15(saved,compact)));
        assert(recovered.Encode()==saved.Encode());
        // The last AI cooldown must neither invalidate a v14 save nor grant upgrades.
        auto timers=saved;
        timers.run.bots[0].upgradeFloor=7.25;
        timers.run.bots[1].upgradeFloor=1;
        assert(Read(recovered,Fixtures::LegacyFleet(timers,compact,Fixtures::Layout::Original14)));
        assert(recovered.Encode()==bytes);
        assert(!Read(recovered,SaveHistoryFixture::Original15(timers,compact)));
        timers.run.bots[0].upgradeFloor=3;
        assert(Read(recovered,SaveHistoryFixture::Original15(timers,compact)));
        assert(recovered.Encode()==timers.Encode());
    }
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
    {
        auto manoeuvre=saved;
        auto& reverse=manoeuvre.run.bots[0];
        assert(reverse.active);
        reverse.waiting=2.2f;
        reverse.queued=true;
        reverse.held=-TrafficReverse;
        reverse.body.speed=-2.3;
        manoeuvre.run.bots[1].emergency=true;
        assert(Read(recovered,manoeuvre.ForCloud()) && recovered.Encode()==manoeuvre.Encode());
        reverse.body.speed=-TrafficReverse-1;
        assert(!Read(recovered,manoeuvre.Encode()));
    }
}

static void VerifyLegacy(SaveBlob& saved)
{
    SaveBlob recovered;
    const auto bytes=saved.Encode();
    // Version 1 predates the drift controller. Upgrade it in memory while
    // keeping the earlier career, AI state and exact checkpoint.
    auto old=saved;
    for(auto& b:old.run.bots) if(b.active) b.health=b.role==Role::Enforcer ? 125 : b.Cop() ? 85 : 75;
    for(int version=1;version<=9;++version)
    {
        auto legacy=Fixtures::LegacyFleet(old);
        const size_t length[]={0,7440,7464,7496,9212,9224,9235,9363,10579,10583};
        legacy.resize(length[version]);
        legacy[4]=static_cast<unsigned char>(version);
        const auto check=Archive::Check(legacy.data(),legacy.size()-4);
        std::memcpy(legacy.data()+legacy.size()-4,&check,4);
        assert(Read(recovered,legacy) && recovered.Encode()==bytes);
    }
    // Local v12 appends two integers, two flags, twelve doubles and AI memory.
    constexpr int extras=12+6*BotCount;
    static_assert(extras==162); // 1034 -> 1196 floating-point presence bits in the empty cloud fixture.
    for(int version:{10,11,12})
    {
        auto timers=saved;
        timers.run.bots[0].upgradeFloor=4.75;
        auto legacy=Fixtures::LegacyFleet(timers);
        legacy.resize(legacy.size()-(version<12 ? 8*extras+10+BotCount : 0)-(version==10 ? 4 : 0));
        legacy[4]=static_cast<unsigned char>(version);
        const auto check=Archive::Check(legacy.data(),legacy.size()-4);
        std::memcpy(legacy.data()+legacy.size()-4,&check,4);
        assert(Read(recovered,legacy) && recovered.Encode()==bytes);
    }
    // v8 cloud files end the integer stream with an empty vehicle bitset
    // and two fixed-width lists for this fixture. v9 adds a volume just
    // before them. v11 appends one graphics selection after the traffic
    // data. Keep the floating-point bitset and payload unchanged.
    {
        auto empty=saved;
        for(auto& botState:empty.run.bots) botState.active=false;
        auto legacy=Fixtures::LegacyFleet(empty,true);
        uint16_t mask=0,reals=0;
        std::memcpy(&mask,legacy.data()+legacy.size()-8,2);
        std::memcpy(&reals,legacy.data()+legacy.size()-6,2);
        // This fixture's added reals are all zero. Strip their mask bits
        // and the compact v12 flags/integers to reconstruct older payloads.
        const size_t tail=legacy.size()-8-mask-reals;
        const size_t at=tail-17-2-(4+BotCount);
        constexpr auto addedMask=(1196+7)/8-(1034+7)/8;
        legacy.erase(legacy.begin()+tail+mask-addedMask,legacy.begin()+tail+mask);
        legacy.erase(legacy.begin()+at+2,legacy.begin()+tail-17);
        mask-=addedMask;
        std::memcpy(legacy.data()+legacy.size()-8,&mask,2);
        assert(legacy[at]==6 && legacy[at+1]==Graphics::Initial && legacy[at+2]==0);
        auto tenth=legacy;
        tenth.erase(tenth.begin()+at+1);
        tenth[4]=10;
        const auto tenthCheck=Archive::Check(tenth.data(),tenth.size()-4);
        std::memcpy(tenth.data()+tenth.size()-4,&tenthCheck,4);
        assert(Read(recovered,tenth) && recovered.Encode()==empty.Encode());
        legacy.erase(legacy.begin()+at,legacy.begin()+at+2);
        legacy[4]=8;
        const auto check=Archive::Check(legacy.data(),legacy.size()-4);
        std::memcpy(legacy.data()+legacy.size()-4,&check,4);
        assert(Read(recovered,legacy) && recovered.Encode()==empty.Encode());
    }
}

static void VerifyGarageMigration(SaveBlob& saved)
{
    SaveBlob recovered;
    // A v12 purchase survives on its original job, even for police players.
    for(bool onDuty:{false,true}) {
        auto single=saved;
        auto& p=single.run.profile;
        p=Profile{};
        p.ChangeCareer(onDuty);
        p.bank=1000000;
        const int slot=FirstCar(onDuty)+4,other=FirstCar(!onDuty)+4;
        assert(p.Select(slot) && p.Improve(2));
        p.Current().plate={'S','T','A','R',0,0,0,0};
        // The shared garage is available in both jobs, unlike a racer-only event.
        single.run.Begin(0,single.car);
        // Both v13 writers used the same magic. Verify non-default fields
        // from each branch, both careers and live traffic on disk and cloud.
        for(auto layout:{Fixtures::Layout::Handling13,Fixtures::Layout::Garage13}) {
            auto oldSave=single;
            auto& profile=oldSave.run.profile;
            auto& career=profile.Driver();
            career.lists.accepted[0]=layout==Fixtures::Layout::Garage13 ? 3 : 5;
            assert(career.Choose(onDuty,0));
            career.lists.counts[0][1]=.5f;
            career.bestMs[42]=12345;
            oldSave.camera=3;
            if(layout==Fixtures::Layout::Handling13) {
                Fixtures::ClassicTraffic(oldSave);
                oldSave.car.spinOut=1.25;
                oldSave.run.bots[CivilCount].body.driftSide=-.6;
                oldSave.run.bots[CivilCount+RivalCount].intervening=true;
            } else {
                profile.ChangeCareer(!onDuty);
                assert(profile.Select(other) && profile.Improve(4));
                profile.ChangeCareer(onDuty);
                oldSave.run.bots[0].model=BodyCount-1;
            }
            for(bool compact:{false,true}) {
                auto prior=Fixtures::LegacyFleet(oldSave,compact,layout);
                assert(prior[4]==13 && Read(recovered,prior));
                assert(recovered.Encode()==oldSave.Encode());
                assert(Read(recovered,recovered.ForCloud()) && recovered.Encode()==oldSave.Encode());
            }
        }
        for(auto& b:single.run.bots) b.active=false;
        for(bool compact:{false,true}) {
            assert(Read(recovered,Fixtures::LegacyFleet(single,compact)));
            auto& restored=recovered.run.profile;
            assert(restored.selected==slot && restored.bank==p.bank);
            assert(restored.Current().levels[2]==1 && restored.Current().plate==p.Current().plate);
            assert(!restored.cars[other].owned && restored.standby==FirstCar(!onDuty));
            restored.ChangeCareer(!onDuty);
            assert(restored.Select(other) && restored.Current().levels[2]==0 && restored.Improve(3));
            // A patrol tank can now hold more than the racer's maximum.
            // Changing careers in the workshop also resets the active tank.
            recovered.run.nitro=restored.Specs().nitro;
            auto both=recovered;
            assert(Read(recovered,both.ForCloud()) && recovered.Encode()==both.Encode());
            assert(Read(recovered,both.Encode()) && recovered.run.profile.standby==slot);
        }
    }
    std::puts("Migration PASS: v12, handling v13, garage v13, both jobs, disk and cloud");
}

static void VerifyPreferences(SaveBlob& saved)
{
    SaveBlob recovered;
    for(int level=-1;level<=Graphics::Count;++level)
    {
        auto choice=saved;
        choice.run.profile.settings.graphics=level;
        assert(Read(recovered,choice.ForCloud())==Graphics::Valid(level));
        assert(Read(recovered,choice.Encode())==Graphics::Valid(level));
        if(!Graphics::Valid(level)) continue;
        assert(recovered.run.profile.settings.graphics==level);
        assert(recovered.Encode()==choice.Encode());
        const auto plan=Graphics::Select(level);
        if(level==Graphics::Ultra)
            assert(plan.source && !plan.Visible(77000) && plan.InRange(18000,100));
        else
        {
            assert(plan.Visible(77000)==77000*(1<<level));
            assert(plan.ScreenScale()*(1<<level)==1.f);
            assert(!plan.InRange(101*(1<<level),100));
        }
        assert(Graphics::GroundCover(level)==(level>=2));
        const float bias=Graphics::FarMipBias(level);
        assert(bias>=0.f && bias<1.f);
        assert((bias==0.f)==(level>=Graphics::High));
        if(level) assert(bias<=Graphics::FarMipBias(level-1));
    }
    std::puts("Graphics PASS: 4 levels, v10 local and packed migration, corrupt selection rejected");
    static_assert(EventCount==116);
    for(int n=0;n<2;++n)
    {
        auto& d=saved.run.profile.careers[n];
        for(int i=1;i<EventCount;++i) if(Events[i].kind!=Event::Cruise && Events[i].Available(n!=0))
        {
            d.stars[i]=i%3+1;
            d.bestMs[i]=25670+567*i;
        }
    }
    for(bool compact:{false,true})
    {
        auto previous=Fixtures::LegacyFleet(saved,compact,Fixtures::Layout::Original14);
        assert(previous[4]==14 && Read(recovered,previous));
        auto& driver=recovered.run.profile.careers[0];
        assert(driver.PreviousTime(1) && !driver.PreviousTime(4));
        const auto older=driver.bestMs[1];
        const int stars=driver.stars[1];
        SaveBlob restored;
        assert(Read(restored,recovered.ForCloud()) && restored.Encode()==recovered.Encode());
        assert(driver.RecordTime(1,older*3) && !driver.PreviousTime(1));
        assert(!driver.RecordTime(1,older*4) && driver.bestMs[1]==older*3 && driver.stars[1]==stars);
    }
    saved.garage=51;
    assert(Read(recovered,saved.Encode()) && recovered.Encode()==saved.Encode());
    for(int language:{0,1,2}) for(int gps:{-1,5,-2,-1-StationCount,EventCount-1})
    {
        auto preferences=saved;
        preferences.run.profile.settings={language,true,false,language*5};
        preferences.gps=gps;
        preferences.camera=language+1;
        preferences.run.profile.settings.tint=50*language;
        preferences.showFPS=true;
        assert(Read(recovered,preferences.ForCloud()) && recovered.Encode()==preferences.Encode());
        assert(recovered.run.profile.settings.language==language && recovered.run.profile.settings.miles);
        assert(recovered.run.profile.settings.effects==language*5);
        assert(!recovered.run.profile.settings.glitch && recovered.showFPS && recovered.gps==gps);
    }
}

static void VerifyMalformedData(SaveBlob& saved)
{
    SaveBlob recovered;
    // Compact v8 keeps numeric payloads and validity bits separate. Re-sign
    // malformed bodies to exercise length checks independently of the checksum.
    auto sparse=saved;
    sparse.run.profile.careers[0].bestMs[1]=std::numeric_limits<int>::max();
    sparse.car.steer=-0.;
    sparse.car.slip=std::numeric_limits<double>::min();
    const auto packed=sparse.ForCloud();
    assert(Read(recovered,packed) && recovered.Encode()==sparse.Encode());
    auto reject=[&](Archive::Bytes broken)
    {
        const auto check=Archive::Check(broken.data(),broken.size()-4);
        std::memcpy(broken.data()+broken.size()-4,&check,4);
        assert(!Read(recovered,broken));
    };
    for(size_t j=4;j<=7;++j)
    {
        auto damaged=packed;
        damaged[damaged.size()-1-j]^=0x80;
        reject(damaged);
    }
    auto badSize=packed;
    badSize.erase(badSize.end()-10);
    reject(badSize);
    auto longInteger=packed;
    // Header, five uint64 keys and three flags precede the garage index.
    std::fill_n(longInteger.begin()+51,5,uint8_t(0xff));
    reject(longInteger);
    assert(recovered.Encode()==sparse.Encode());
    auto invalid=saved;
    invalid.run.profile.settings.language=3;
    assert(!Read(recovered,invalid.Encode()));
    for(int volume:{-1,11})
    {
        invalid=saved;
        invalid.run.profile.settings.effects=volume;
        assert(!Read(recovered,invalid.ForCloud()));
    }
    invalid=saved; invalid.gps=-StationCount-2;
    assert(!Read(recovered,invalid.Encode()));
    invalid.gps=EventCount;
    assert(!Read(recovered,invalid.Encode()));
    auto sliding=saved; sliding.car.driftSide=-.82; sliding.car.coastWindow=.18;
    assert(Read(recovered,sliding.Encode()) && recovered.car.driftSide==-.82 && recovered.car.coastWindow==.18);
    auto bad=saved; bad.run.profile.selected=CarCount;
    assert(!Read(recovered,bad.Encode()));
    bad=saved; bad.run.profile.standby=CarCount;
    assert(!Read(recovered,bad.ForCloud()));
    auto shared=saved;
    shared.run.profile.standby=shared.run.profile.selected=0;
    shared.run.nitro=9.;
    shared.run.profile.ChangeCareer(false);
    assert(!Read(recovered,shared.ForCloud()));
    for(bool compact:{false,true})
    {
        assert(Read(recovered,SaveHistoryFixture::FullPatrol19(shared,compact)));
        assert(recovered.run.profile.standby==FirstCar(true) && recovered.run.profile.selected==0);
        assert(recovered.run.nitro==recovered.run.profile.Specs().nitro);
        auto police=shared;
        auto& p=police.run.profile;
        p.ChangeCareer(true);
        police.run.Begin(0,police.car);
        p.selected=2;
        p.cars[2].owned=true;
        p.cars[2].levels[0]=3;
        const int patrol=FirstCar(true)+2;
        for(bool bought:{false,true})
        {
            p.cars[patrol].owned=bought;
            assert(Read(recovered,SaveHistoryFixture::FullPatrol19(police,compact)));
            const auto& restored=recovered.run.profile;
            assert(restored.selected==(bought ? patrol : FirstCar(true)) && restored.bank==p.bank);
            assert(restored.cars[patrol].owned==bought && !restored.cars[patrol].levels[0]);
            assert(restored.cars[2].owned && restored.cars[2].levels[0]==3);
        }
    }
    bad=saved; bad.run.profile.cars[FirstCar(true)].owned=false;
    assert(!Read(recovered,bad.Encode()));
    bad=saved; bad.run.bots[0].lane.edge=999999;
    assert(!Read(recovered,bad.Encode()));
    // A sideways impact can strand a unit on the wide gravel beside
    // the highway. The compact and full formats use the driving limit.
    auto verge=saved;
    auto& patrol=verge.run.bots.back();
    patrol.lane=Lane::From(Nearest({4683.,-6170.}),2.65);
    patrol.role=Role::Enforcer; patrol.active=true; patrol.model=FirstCar(true);
    patrol.lateral=-24.949;
    patrol.lane.Place(patrol.body,patrol.lateral);
    assert(Read(recovered,verge.Encode()) && Read(recovered,verge.ForCloud()));
    assert(recovered.Encode()==verge.Encode());
    patrol.lateral=RecoveryDistance+.02;
    patrol.lane.Place(patrol.body,patrol.lateral);
    assert(!Read(recovered,verge.Encode()) && !Read(recovered,verge.ForCloud()));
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
}

static void VerifyConflicts(SaveBlob& saved)
{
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
}

static void GarageDepartures()
{
    int checked=0;
    for(bool police:{false,true}) for(int i=0;i<EventCount;++i)
    {
        if(Events[i].kind!=Event::Cruise || !Events[i].Available(police)) continue;
        SaveBlob road;
        road.token=42; road.number=12; road.account=123;
        road.garage=i; road.driving=true;
        road.run.profile.ChangeCareer(police);
        road.run.Begin(i,road.car);
        road.run.unbanked=731;
        SaveBlob loaded;
        assert(Read(loaded,road.Encode()));
        auto menu=loaded;
        loaded.OpenInGarage(menu.run,menu.car);
        menu.driving=false;
        assert(menu.run.event==0 && menu.run.phase==Phase::Drive);
        assert(menu.run.profile.bank==road.run.profile.bank && menu.run.unbanked==731);
        for(bool swap:{false,true})
        {
            if(swap) menu.run.profile.ChangeCareer(!police);
            ++menu.number; ++menu.token;
            for(auto data:{menu.Encode(),menu.ForCloud()})
            {
                SaveBlob recovered;
                assert(Read(recovered,data) && recovered.garage==i && recovered.run.unbanked==731);
                assert(recovered.run.profile.police==(swap!=police));
            }
        }
        ++checked;
    }
    assert(checked>2);
    std::printf("Garage reopen PASS: %d district/role pairs, career switch, disk and cloud\n",checked);
}
int main()
{
    GarageDepartures();
    ScenarioBot bot(5);
    {
        static_assert(CivilCount>=CivilModels);
        auto traffic=Save(bot,76);
        for(int i=0;i<CivilModels;++i)
        {
            auto& vehicle=traffic.run.bots[i];
            vehicle.role=Role::Civilian;
            vehicle.model=CarCount+i;
            vehicle.paint=CivilFleet[i].paint;
        }
        SaveBlob copy;
        assert(Read(copy,traffic.Encode()));
        assert(Read(copy,traffic.ForCloud()) && copy.Encode()==traffic.Encode());
        for(int i=0;i<CivilModels;++i)
        {
            assert(copy.run.bots[i].model==CarCount+i);
            assert(copy.run.bots[i].paint==CivilFleet[i].paint);
        }
        traffic.run.bots[0].model=BodyCount;
        assert(!Read(copy,traffic.Encode()));
    }
    auto saved=Save(bot,77);
    Fixtures::ClassicTraffic(saved);
    VerifySnapshot(saved);
    VerifyLegacy(saved);
    VerifyGarageMigration(saved);
    VerifyPreferences(saved);
    VerifyMalformedData(saved);
    VerifyConflicts(saved);
    for(int n=0;n<ScenarioBot::Cases*2;++n) RoundTrip(n);
    std::printf("PASS: %d event replays, exact resumes, account isolation, bad data and conflicts\n",ScenarioBot::Cases*2);
}
