#include "../Source/RivWay/SaveBlob.h"
#include "../Source/RivWay/SharedRoad.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;
int main()
{
    RoadSession cop;
    Car player;
    cop.profile.police=true;
    cop.Begin(0,player);
    const auto nearby=cop.NearbyRival(player,100);
    assert(nearby>=0);
    const auto driver=cop.bots[nearby];
    const int balance=cop.profile.bank;
    assert(cop.Siren(player) && cop.Suspect(nearby));
    assert(cop.phase==Phase::Drive && cop.clock==0 && cop.event==0);
    assert(cop.bots[nearby].body.x==driver.body.x && cop.bots[nearby].health==driver.health);
    assert(cop.Suspects()==1 && cop.profile.bank==balance);
    auto& second=cop.bots[nearby+1];
    second.lane=Lane::Under(player).Ahead(61);
    second.lane.Place(second.body,second.lateral);
    cop.Tick(1./60,player);
    assert(cop.Suspects()==2);
    SaveBlob data,restored; data.account=11; data.token=8; data.number=1;
    data.run=cop; data.car=player; data.driving=true;
    auto buf=data.ForCloud();
    assert(restored.Decode(buf.data(),buf.size(),11) && restored.run.Suspects()==2);
    Convoy host(17,true);
    const auto frame=host.SendWorld(cop,player,false);
    assert(frame.Valid() && frame.suspects==cop.suspects);
    assert(cop.Siren(player) && !cop.Suspects());
    auto& racer=cop.bots[nearby];
    racer.lane=Lane::Under(player).Ahead(4.1);
    racer.goal=racer.lateral=racer.preferred=2.1;
    racer.lane.Place(racer.body,racer.lateral); racer.body.speed=1;
    player.speed=14;
    cop.Tick(.01,player);
    assert(cop.Suspect(nearby));
    for(int k=CivilCount;k<CivilCount+RivalCount;++k) { cop.bots[k].active=false; cop.bots[k].retired=12; }
    cop.Tick(.02,player);
    assert(cop.Suspects()==0);
    RoadSession duel;
    duel.Begin(0,player);
    player.speed=30;
    duel.ammo[0]=0; duel.health=123;
    duel.Begin(5,player,true);
    assert(duel.phase==Phase::Running && duel.grid==1 && duel.Mission().gates==1);
    assert(duel.ammo[0]==0 && duel.health==123 && player.speed==30);
    const auto end=duel.route.At(duel.route.length);
    end.Ahead(-20).Place(player,2.1);
    duel.Tick(.016,player);
    assert(duel.cleared==0 && duel.phase==Phase::Running);
    end.Ahead(-13).Place(player,2.1);
    duel.Tick(.016,player);
    assert(duel.cleared==1 && duel.result.medal==3);
    std::puts("Pursuit PASS: siren and impact, second suspect, network state, save, open-route duel");
}
