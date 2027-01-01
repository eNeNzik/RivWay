#pragma once
#include "ScenarioBot.h"

namespace RivWay::ContactReplay
{
// The gallery and the native camera test use one deterministic fixture.
// Both drive the same line. Only the collision take introduces an oncoming
// car, instead of relying on a particular random civilian still being there.
// No impact, damage, camera timing or race progress is injected.
constexpr int Approach=6162, BodyHit=6172, WallHit=6208;
constexpr int BodyShot=BodyHit+8, WallShot=WallHit+8, Rejoin=BodyHit+243;
constexpr int CleanFinish=7037, RecoveryFinish=7430;
inline void Drive(ScenarioBot& bot,bool collision)
{
    if(collision && bot.frame==Approach)
    {
        const auto nose=bot.player.Direction();
        const auto pos=Point{bot.player.x,bot.player.y}+nose*19.-nose.normal()*1.22;
        auto& car=bot.game.bots[0];
        car={};
        car.active=true; car.role=Role::Civilian; car.model=CarCount+2;
        car.body={pos.x,pos.y,nose.heading()+Pi,19.};
        car.body.mainRoad=bot.player.mainRoad;
        car.lane=Lane::Aligned(car.body);
        car.lateral=car.preferred=car.goal=(pos-car.lane.Centre()).dot(car.lane.Dir().normal());
        car.health=car.Specs(bot.game.profile).armour;
        car.held=car.cruise=19.;
        car.decision=1.;
    }
    bot.Drive(ScenarioBot::Passing::ContactReview);
}
}
