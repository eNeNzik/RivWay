#include "../Source/RivWay/SaveBlob.h"
#include "../Source/RivWay/SharedRoad.h"
#include "../Source/RivWay/TrafficPlanner.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;
int main()
{
    RoadSession cop;
    Car player;
    cop.profile.ChangeCareer(true);
    cop.Begin(0,player);
    const auto nearby=cop.NearbyRival(player,100);
    assert(nearby>=0);
    const Lane line=Lane::From(Nearest(MapPosition(360,191)),0);
    line.Place(player,2.1);
    for(auto& bot:cop.bots) bot.retired=30;
    for(int i=0;i<BotCount;++i) cop.bots[i].active=i==nearby || i==nearby+1;
    auto& driver=cop.bots[nearby];
    auto& second=cop.bots[nearby+1];
    driver.lane=line.Ahead(30);
    driver.lane.Place(driver.body,3.1);
    driver.body.speed=cop.SpeedLimit(driver.body);
    second.lane=line.Ahead(61);
    second.lane.Place(second.body,3.1);
    second.body.speed=12;
    const int bank=cop.profile.bank;
    assert(!cop.Siren(player) && !cop.Suspects());
    cop.Tick(1./60,player);
    assert(driver.caution>0 && driver.held<=cop.SpeedLimit(driver.body));
    driver.body.speed=45;
    assert(cop.Siren(player) && cop.Suspect(nearby));
    assert(cop.phase==Phase::Drive && cop.event==0 && cop.chaseBanner==1.);
    assert(cop.Suspects()==1 && cop.profile.bank==bank);
    cop.Tick(1./60,player);
    assert(cop.Suspects()==1);
    second.body.speed=42;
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
    assert(!cop.Suspect(nearby) && !cop.busts);
    for(int k=CivilCount;k<CivilCount+RivalCount;++k) { cop.bots[k].active=false; cop.bots[k].retired=12; }
    cop.Tick(.02,player);
    assert(cop.Suspects()==0);
    RoadSession roam;
    roam.Begin(0,player);
    for(auto& b:roam.bots) { b.active=false; b.retired=120; }
    auto& unit=roam.bots[CivilCount+RivalCount];
    unit.active=true;
    unit.decision=30;
    unit.lane=line;
    unit.lane.Place(unit.body,2.5);
    unit.held=unit.body.speed=0;
    roam.grace=0;
    roam.heat=10;
    line.Ahead(45).Place(player,2.1);
    player.speed=roam.SpeedLimit(player);
    for(int t=0;t<120;++t) roam.Tick(1./60,player);
    assert(!roam.pursuit && !unit.chasing);
    line.Ahead(-80).Place(player,2.1);
    player.speed=43;
    roam.Tick(1./60,player);
    assert(!roam.pursuit && !Traffic::Visible(unit.body,player));
    line.Ahead(-27).Place(player,2.1);
    roam.Tick(1./60,player);
    assert(roam.pursuit && unit.chasing && !roam.reacquired && roam.chaseBanner==1);
    line.Ahead(-80).Place(player,2.1);
    for(int t=0;t<90;++t) roam.Tick(1./60,player);
    assert(roam.EscapeProgress()>.25 && !roam.chaseBanner);
    line.Ahead(52).Place(player,2.1);
    roam.Tick(1./60,player);
    assert(!roam.EscapeProgress() && roam.reacquired && roam.chaseBanner==1);
    line.Ahead(52).Place(player,-2.1);
    player.speed=12;
    assert(Traffic::Violation(player));
    for(int id:{28,4,9})
    {
        roam.Begin(id,player);
        assert(roam.ActivePolice()==roam.Mission().tier);
    }
    roam.Begin(2,player);
    assert(roam.ActivePolice()>=2);
    int ahead=0;
    for(const auto& bot:roam.bots)
        if(bot.active && bot.Cop() && !bot.chasing) ++ahead;
    assert(ahead>=2);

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
    assert(duel.cleared==0 && duel.phase==Phase::Running);
    end.Ahead(1).Place(player,2.1);
    duel.Tick(.016,player);
    assert(duel.cleared==1 && duel.result.medal==3);
    std::puts("Pursuit PASS: legal driving, mirrors, loss and reacquisition, event patrols, network, save, duel");
}
