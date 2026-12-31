#include "../Source/RivWay/SaveBlob.h"
#include "../Source/RivWay/SharedRoad.h"
#include "../Source/RivWay/TrafficPlanner.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;

static void StandingArrest()
{
    // Two units approach at racing speed. The first must have enough
    // braking room to pin even the lightest car, and the second must not
    // keep shoving it out of the arrest zone.
    for(int slot=0;slot<ModelsPerCareer;++slot)
    {
        RoadSession s;
        Car car;
        s.profile.selected=slot;
        s.profile.Current().owned=true;
        s.Begin(4,car);
        s.Tick(RoadSession::IntroDuration,car);
        s.unbanked=1600;
        const auto hp=s.health;
        for(int i=0;i<1200 && s.phase==Phase::Running;++i) s.Tick(1./60,car);
        assert(s.phase==Phase::Results && s.result.busted && s.result.lost==1600);
        assert(s.health>0 && s.health<hp);
    }
}

static void PatrolChanges()
{
    RoadSession s;
    Car car;
    s.profile.ChangeCareer(true);
    s.Begin(0,car);
    const Lane line=Lane::From(Nearest(MapPosition(360,191)),0);
    line.Place(car,2.1);
    for(auto& b:s.bots) { b={}; b.retired=100; }
    auto racer=[&](int id,double metres) -> Motorist& {
        auto& b=s.bots[id];
        b={}; b.role=Role::Racer; b.active=true;
        b.lane=line.Ahead(metres); b.lane.Place(b.body,2.1);
        b.preferred=b.lateral=b.goal=2.1;
        b.held=b.body.speed=45.; b.decision=30.; b.cruise=52.;
        return b;
    };
    const int a=CivilCount,b=a+1;
    s.ScanPatrol(car);
    assert(!s.suspects);
    auto& first=racer(a,43.);
    auto& second=racer(b,89.);
    s.ScanPatrol(car);
    assert(s.Suspects()==2);
    first.body.speed=first.held=second.body.speed=second.held=0.;
    first.decision=second.decision=30.;
    first.lane=line.Ahead(490.); first.lane.Place(first.body,2.1);
    for(int i=0;i<625;++i) s.Tick(1./60,car);
    assert(!s.Suspect(a) && s.Suspect(b) && s.lostContact==0.);
    second.lane=line.Ahead(610.); second.lane.Place(second.body,2.1);
    for(int i=0;i<610;++i) s.Tick(1./60,car);
    assert(!s.Pursuing() && s.notice==Notice::TargetLost);
    auto& boxed=racer(a,-6.2);
    boxed.decision=boxed.held=boxed.body.speed=0.;
    s.suspects=1;
    const auto origin=boxed.Pos();
    for(int i=0;i<85;++i) s.Tick(1./60,car);
    assert(boxed.body.speed<-.5 && (boxed.Pos()-origin).dot(line.Dir())<-.6);
    auto& trapped=racer(a,-6.2);
    trapped.decision=trapped.held=trapped.body.speed=0.;
    auto& behind=racer(b,-11.75);
    behind.body.speed=behind.held=0.;
    s.arrest=0.;
    for(int i=0;i<70;++i) s.Tick(1./60,car);
    assert(trapped.body.speed>=0.);
    for(int i=0;i<140;++i) s.Tick(1./60,car);
    assert(trapped.Impounded() && trapped.health>0 && !trapped.active);
    assert(!trapped.Wreck() && !trapped.FireLeft() && !trapped.body.speed && !trapped.boosting);
    // The impounded car still occupies the lane. Its last queue and reverse
    // commands must have no influence on traffic, even before reloading.
    {
        auto follower=behind;
        follower.lane=line;
        follower.lane.Place(follower.body,2.1);
        follower.lateral=2.1;
        auto debris=trapped;
        debris.lane=line.Ahead(6.5);
        debris.lane.Place(debris.body,2.1);
        debris.queued=true; debris.waiting=8.f; debris.held=-1.;
        const auto spec=follower.Specs(s.profile);
        Traffic::Preview road(follower,spec,20.,nullptr,0);
        Traffic::Survey scan(follower,road,spec,2.1);
        scan.Observe(debris.body,debris.model,&debris);
        assert(scan.frontRoom<4. && !scan.makeRoom && !scan.holdRight);
    }
    const auto at=trapped.Pos();
    for(int i=0;i<930;++i) s.Tick(1./60,car);
    assert(trapped.Impounded() && !trapped.FireLeft() && (trapped.Pos()-at).length()==0.);
    line.Ahead(800.).Place(car,2.1);
    s.Tick(1./60,car);
    assert(!trapped.Retained());
    std::puts("Patrol PASS: simultaneous locks, individual escapes, reverse clearance and wreck lifetime");
}

int main()
{
    PatrolChanges();
    StandingArrest();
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
    assert(cop.notice!=Notice::NoTarget);
    cop.Tick(1./60,player);
    assert(driver.caution>0 && driver.held<=cop.SpeedLimit(driver.body));
    auto& helper=cop.bots[CivilCount+RivalCount];
    helper.active=true;
    helper.lane=line.Ahead(-100);
    helper.lane.Place(helper.body,3.1);
    driver.body.speed=45;
    assert(cop.Siren(player) && cop.Suspect(nearby));
    assert(helper.quarry==nearby && helper.memory>0);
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
    line.Ahead(-65).Place(player,2.1);
    assert(Traffic::Visible(unit.body,player,true) && !Traffic::Visible(unit.body,player));
    roam.Tick(1./60,player);
    assert(roam.pursuit && unit.chasing && !roam.reacquired && roam.chaseBanner==1);
    line.Ahead(-80).Place(player,2.1);
    for(int t=0;t<90;++t) roam.Tick(1./60,player);
    assert(!roam.EscapeProgress() && !roam.chaseBanner);
    line.Ahead(-260).Place(player,2.1);
    for(int t=0;t<90;++t) roam.Tick(1./60,player);
    assert(roam.EscapeProgress()>.13 && roam.EscapeProgress()<.15 && !roam.chaseBanner);
    line.Ahead(-34).Place(player,2.1);
    roam.Tick(1./60,player);
    assert(!roam.EscapeProgress() && roam.reacquired && roam.chaseBanner==1);
    line.Ahead(-260).Place(player,2.1);
    for(int t=0;t<90;++t) roam.Tick(1./60,player);
    assert(roam.EscapeProgress()>.13 && roam.EscapeProgress()<.15);
    // The patrol has moved during both escapes. Put the next sighting in
    // front of its current position, then leave its visual range entirely.
    unit.lane.Ahead(52).Place(player,2.1);
    unit.decision=0;
    player.speed=0;
    roam.Tick(1./60,player);
    assert(!roam.EscapeProgress() && roam.reacquired && roam.chaseBanner==1);
    const auto seen=unit.seen;
    line.Ahead(520).Place(player,2.1);
    for(int i=0;i<120;++i)
    {
        assert(!Traffic::Visible(unit.body,player,true));
        roam.Tick(1./60,player);
    }
    assert(unit.memory>0 && (unit.seen-seen).length()==0 && unit.held>10 && unit.body.speed>4);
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

    RoadSession patrol;
    patrol.profile.ChangeCareer(true);
    patrol.Begin(13,player);
    patrol.Tick(RoadSession::IntroDuration,player);
    auto& assisting=patrol.bots[CivilCount+RivalCount];
    auto& target=patrol.bots[CivilCount];
    assert(assisting.active && assisting.quarry==CivilCount);
    // The rolling start now puts the player's cruiser beside the target.
    // Back out of the arrest radius to exercise only the assisting unit.
    assert((target.Pos()-Point{player.x,player.y}).length()<9.);
    target.lane.Ahead(-48.).Place(player,2.);
    for(auto& b:patrol.bots) if(&b!=&assisting && &b!=&target) { b.active=false; b.retired=60; }
    assisting.lane=target.lane.Ahead(-7.);
    assisting.lane.Place(assisting.body,target.lateral);
    assisting.body.speed=assisting.held=target.body.speed=target.held=0;
    assisting.decision=target.decision=12;
    for(int i=0;i<300;++i) patrol.Tick(1./60,player);
    assert(!patrol.busts && !target.arrested);
    for(int i=0;i<70;++i) patrol.Tick(1./60,player);
    assert(patrol.busts==1 && target.arrested && patrol.result.medal==3);

    RoadSession duel;
    duel.Begin(0,player);
    player.speed=30;
    duel.ammo[0]=0; duel.health=123;
    const int rival=duel.DuelOpponent(player);
    assert(rival>=CivilCount && duel.StartDuel(player,rival));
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
