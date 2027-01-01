#include "../Source/RivWay/ScenarioBot.h"
#include "../Source/RivWay/ImpactSurface.h"
#include "../Source/RivWay/CameraRig.h"
#include "../Source/RivWay/ImpactPlume.h"
#include <cassert>
#include <cstdio>
#include <memory>

using namespace RivWay;
namespace FX=RivWay::ImpactFX;

// Run both render-review trajectories without a renderer. Keep all live
// traffic and collisions. A passing gallery alone cannot prove a finish.
static void Replay(ScenarioBot::Passing line)
{
    const bool crash=line==ScenarioBot::Passing::ContactReview;
    auto driver=std::make_unique<ScenarioBot>(1);
    auto& bot=*driver;
    auto& session=bot.game;
    bot.frequency=60;
    FX::Witnesses observer;
    int lastGate=0,body=0,stone=0;
    double lastHeight=0.;
    while(!bot.done && bot.frame<7400)
    {
        bot.Drive(line);
        assert(!bot.error);
        assert(session.cleared>=lastGate && session.cleared<=lastGate+1);
        lastGate=session.cleared;
        if(crash && (bot.frame==6170 || bot.frame==6197)) assert(session.crash.Active());
        if(crash && bot.frame>=6162 && bot.frame<=6221)
        {
            const Point centre{bot.player.x,bot.player.y};
            const auto raw=CameraRig::Track(session.crash,bot.player.heading);
            const auto focus=Surface(centre,bot.player.mainRoad)+.60+session.crash.lift;
            const auto lens=CameraRig::ClearVerge(raw,centre,bot.player.mainRoad,focus);
            if(bot.frame==6162) assert(raw.height==lens.height);
            else assert(std::abs(lens.height-lastHeight)<35.);
            if(bot.frame>=6189) assert(lens.height>180. && lens.height>raw.height+125.);
            lastHeight=lens.height;
        }
        if(crash && bot.frame==6405)
            assert(bot.crashes==1 && lastGate>=24 && !session.crash.Active() && session.phase==Phase::Running);
        observer.Observe(session,bot.player,nullptr,0,1./bot.frequency,[&](const FX::Strike& hit)
        {
            if(hit.owner!=0 && hit.peer!=0) return;
            const bool major=hit.material==FX::Material::Bodywork && hit.speed>80.;
            const bool wall=hit.material==FX::Material::Masonry && hit.speed>10.;
            if(!major && !wall) return;
            const Point player{bot.player.x,bot.player.y};
            const double radius=(hit.origin-player).length();
            assert(crash && session.crash.Active() && radius>1. && radius<3.);
            const FX::Plume dry(hit.material,hit.speed,hit.scrape,0.);
            const FX::Plume wet(hit.material,hit.speed,hit.scrape,1.);
            assert(wet.drops>0 && dry.drops==0 && wet.dust<dry.dust);
            if(major)
            {
                assert(bot.frame==6162 && hit.peer>=2 && body==0);
                assert(dry.glass && dry.flakes && dry.sparks>wet.sparks);
                ++body;
            }
            if(wall)
            {
                assert(bot.frame==6189 && body==1 && stone==0 && hit.peer==-1);
                assert(dry.chunks && dry.grains && !dry.glass && !dry.flakes && !dry.sparks);
                ++stone;
            }
        });
    }
    assert(bot.done && bot.frame==(crash ? 7380 : 6932));
    assert(session.event==1 && lastGate==27 && lastGate==session.Mission().gates);
    assert(session.phase==Phase::Results && !session.result.busted);
    assert(bot.maxPlayer>300. && bot.crashes==int(crash));
    assert(body==int(crash) && stone==int(crash));
    std::printf("RivWay replay PASS | steps=%d gates=%d crashes=%d body=%d masonry=%d\n",
        bot.frame,lastGate,bot.crashes,body,stone);
}

int main()
{
    Replay(ScenarioBot::Passing::HoldClearLane);
    Replay(ScenarioBot::Passing::ContactReview);
}
