#include "../Source/RivWay/RoadSession.h"
#include "../Source/RivWay/Pavement.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>

using namespace RivWay;

void Start(RoadSession& s,Car& c,int id,int slot=-1)
{
    s.profile.ChangeCareer(Events[id].Police());
    if(slot>=0) s.profile.selected=FirstCar(s.profile.police)+slot;
    s.Begin(id,c);
    if(s.phase==Phase::Intro)
    {
        assert(s.countdown>3);
        const auto p=Point{c.x,c.y};
        for(int j=0;j<460 && s.phase==Phase::Intro;++j) s.Tick(1./60,c);
        assert(s.phase==Phase::Running && !s.elapsed && (Point{c.x,c.y}-p).length()==0);
    }
}

void TrafficAudit(const RoadSession& s)
{
    int civilians=0;
    for(const auto& b:s.bots)
    {
        if(!b.active) continue;
        const auto& car=b.body;
        const auto p=b.Pos();
        assert(std::isfinite(car.speed) && car.speed>=-TrafficReverse);
        if(car.speed<0) assert(!b.boosting && b.held>=-TrafficReverse);
        assert(std::isfinite(car.heading));
        const double error=(b.lane.Centre()-p).length();
        // Audit all four sides even on a legal shoulder, inside a station
        // and at overlapping junctions, where lane width is insufficient.
        const auto pavement=DrivingRoad(p,car.mainRoad);
        const Point axis{std::cos(car.heading),std::sin(car.heading)};
        Point normal;
        const auto clearance=Clearance(pavement,p,normal);
        const bool supported=bool(Pavement::Mesh().Find(p,car.mainRoad));
        const auto overlap=RoadsideContact::Find(p,p,axis,{b.model,b.Cop()},car.mainRoad);
        if(error>RecoveryDistance || !supported || overlap.depth>.025)
            std::printf("OFF ROAD role %d edge %d at %.3f %.3f route %.2f clearance %.2f overlap %.3f\n",
                int(b.role),b.lane.edge,p.x,p.y,error,clearance,overlap.depth);
        assert(error<RecoveryDistance && supported && overlap.depth<=.025);
        if(b.role==Role::Civilian)
        {
            ++civilians;
            assert(car.speed<=CivilMax && !b.chasing);
        }
    }
    assert(civilians>=8);
}

void Course(int id)
{
    RoadSession s;
    Car car;
    Start(s,car,id);
    const auto& e=s.Mission();
    if(!e.gates) return;
    assert(s.route.gates==e.gates && s.route.At(0).Road().route==e.Line().Road().route);
    const auto& line=s.route;
    const auto goal=line.At(line.length);
    assert(!line.Crossed(goal.Centre()-goal.Dir()*80,car,e.gates));
    Car high;
    goal.Place(high,0);
    assert(line.Crossed(goal.Centre()+goal.Dir()*4,high,e.gates));
    assert(!line.Crossed({high.x,high.y},high,e.gates));
    assert(!line.Crossed(goal.Centre()-goal.Dir()*80,high,e.gates));
    // Sweep a reproducible ideal racing line over every joint. A missed
    // checkpoint or discontinuity on the 54-gate tour is a test failure.
    // The scripted centreline driver cannot dodge oncoming traffic. Keep
    // the route audit deterministic. PhysicsRun exercises live opponents.
    for(auto& bot:s.bots) if(!s.RacePolice()) { bot.active=false; bot.retired=3600; }
    const double step=1./30;
    double s0=0;
    int frames=0;
    int repairs=0,zones=0;
    while(s.phase==Phase::Running && s0<e.metres+110)
    {
        assert(frames<70000*Destination::DistanceFactor);
        if(s.crash.Active())
        {
            const int passed=s.cleared;
            const Point before{car.x,car.y};
            s.Tick(step,car);
            // A physical slide can cross a checkpoint during a crash.
            assert(s.cleared==passed || (s.cleared==passed+1 && line.Crossed(before,car,passed+1)));
            s0=s.progress;
            ++frames;
            continue;
        }
        auto lane=line.At(s0);
        const auto bend=(lane.Dir()-line.At(s0+18).Dir()).length();
        const double speed=std::min(80.,std::sqrt(12*18/std::max(bend,.001)));
        const auto next=line.At(s0+step*speed);
        assert((lane.Centre()-next.Centre()).length()<step*speed+.005);
        lane.Place(car,.3);
        car.speed=speed;
        s.health=s.profile.Specs().armour;
        s.Tick(step,car);
        if(s.notice==Notice::Repaired) ++repairs;
        if(s.notice==Notice::Zone) ++zones;
        if(s.RacePolice() && frames%31==0) TrafficAudit(s);
        s0+=step*speed;
        ++frames;
    }
    // The officer can reach the finish before the racers and wait to
    // intercept them. A police checkpoint cannot end either type of chase.
    if(s.RacePolice())
    {
        car.speed=0;
        const double end=e.kind==Event::Intercept ? e.TimeLimit()+step : 85+e.metres/18.;
        while(s.phase==Phase::Running && s.elapsed<end)
            s.Tick(step,car);
    }
    std::printf("Event %2d   %5.1f km   %2d/%2d gates   %5.1f s   place %d   medal %d   goal %d   grid %d\n",
        id,e.metres/1000,s.cleared,e.gates,s.elapsed,s.result.place,s.result.medal,e.gold,s.grid);
    assert(s.phase==Phase::Results);
    if(!s.RacePolice())
    {
        assert(s.cleared==e.gates);
        assert(s.result.medal>0 && s.profile.Driver().bestMs[id]>0);
        assert(s.result.payout>0 && s.result.record && !s.result.busted);
        const int cash=s.profile.bank+s.unbanked;
        s.Tick(1,car);
        s.Bank(); s.Bank();
        assert(s.profile.bank==cash && !s.unbanked);
    }
    if(id==6) assert(zones>0 && repairs==0 && s.grid==5 && s.cleared==162 && s.route.length==133500);
}

void PhysicsRun(int id,int slot)
{
    RoadSession s;
    Car car;
    // In the full-length pursuit, run the final car with the same
    // upgrade budget as its rivals. The other drives stay stock.
    if(Events[id].kind==Event::Pursuit) s.profile.cars[slot].levels.fill(MaxLevel);
    Start(s,car,id,slot);
    const int carId=s.profile.selected;
    const auto tune=s.profile.Specs().tune;
    const double step=1./60;
    int laneChanges=0;
    double farthest=0;
    for(int frame=0;frame<60*180*Destination::DistanceFactor && s.phase==Phase::Running;++frame)
    {
        const double look=std::max(12.,car.speed*.65);
        // Take the open side of a roadblock rather than blindly driving
        // down the centre through a patrol or spike strip.
        const auto forward=car.Direction();
        const Point driver{car.x,car.y};
        double offset=.1,nearest=std::max(26.,car.speed*1.6);
        auto avoid=[&](Point p,double width)
        {
            const double range=(p-driver).dot(forward);
            if(range<0. || range>=nearest) return;
            const auto road=s.route.At(s.progress+range);
            const double side=(p-road.Centre()).dot(road.Dir().normal());
            if(std::abs(side)>width+1.3) return;
            nearest=range;
            offset=std::copysign(std::min(3.5,road.Road().startWidth-1.6),-side);
        };
        // A passing patrol can engage the test driver during ordinary
        // races too. Keep steering around traffic in every event.
        {
            for(int i=0;i<Trap::Count;++i)
            {
                const auto& t=s.traps[i];
                if(t.remaining<=0 || Trap::Aircraft(i) || Trap::Barrier(i)) continue;
                avoid(t.pos,Trap::Cruiser(i) ? 2.6 : t.Radius());
            }
            // A wreck keeps sliding after a takedown. Pass the shell and
            // slower traffic as well as police, including on the next bend.
            for(const auto& b:s.bots)
                if(b.Retained() || (b.active && (b.Cop() || b.body.speed<car.speed-5.)))
                    avoid(b.Pos(),1.);
            // Aim for the designated breakaway lane, including on a broad
            // carriageway where the exit can be more than 3.5 m off centre.
            if(s.traps[3].remaining && s.traps[6].remaining)
            {
                const auto& post=s.traps[3];
                const double distance=(post.pos-driver).dot(forward);
                if(distance>0 && distance<std::max(55.,car.speed*2.25))
                {
                    const auto at=s.route.At(s.progress+distance);
                    const double side=(post.pos-at.Centre()).dot(at.Dir().normal());
                    offset=std::copysign(std::max(1.,double(at.Road().startWidth)-2.7),-side);
                }
            }
        }
        const Point goal=s.route.At(s.progress+look).At(offset);
        // After a side impact the car travels across its nose. Correct the
        // actual direction of travel before the slide carries it into a rail.
        const double err=std::remainder((goal-Point{car.x,car.y}).heading()-car.Course(),2*Pi);
        const int steer=(err>.009)-(err<-.009);
        double pace=95;
        if(s.Kind()==Event::Pursuit)
        {
            // Leave time to change lanes when the way out is on the far shoulder.
            const auto& gate=s.traps[2];
            if(gate.remaining && !gate.loose && (gate.pos-driver).dot(forward)>0 &&
               (gate.pos-driver).length()<400.) pace=70.;
        }
        // At 95 m/s a 9.5 m/s² stop takes 475 m. Look far enough ahead
        // and reserve the same turn-in interval as ScenarioBot so the test
        // driver can straighten up after a shove before the next bend.
        for(double d=0;d<650;d+=20)
        {
            const Point curve=s.route.At(s.progress+d+20).Dir()-s.route.At(s.progress+d).Dir();
            const double room=std::max(0.,d-std::max(0.,car.speed)*.38);
            pace=std::min(pace,std::sqrt(9.*20/std::max(.001,curve.length())+room*19));
        }
        const int gas=int(car.speed<pace);
        s.Drive(car,step,gas,steer,car.speed>pace+1,car.speed>30,tune);
        if(frame%60==0)
        {
            TrafficAudit(s);
            for(auto& b:s.bots)
                if(b.competitor)
                {
                    if(std::abs(b.lateral-b.preferred)>1.5) ++laneChanges;
                    farthest=std::max(farthest,b.progress);
                }
        }
    }
    std::printf("Physics %d/%s time %.2f s, gates %d/%d, HP %.1f, medal %d, rival %.0f m, evasive samples %d\n",
        id,Fleet[carId].mesh,s.elapsed,s.cleared,s.Mission().gates,s.health,s.result.medal,farthest,laneChanges);
    assert(s.phase==Phase::Results && !s.result.busted && s.cleared==s.Mission().gates);
    if(s.Racing()) assert(farthest>s.route.length*.55 && laneChanges>0);
}

void AmbientChase()
{
    RoadSession s;
    Car c;
    Start(s,c,0);
    const int Suspect=CivilCount,Officer=CivilCount+RivalCount;
    auto& police=s.bots[Officer];
    auto& racer=s.bots[Suspect];
    assert(police.active && racer.active && police.Cop());
    auto here=Lane::Under(c);
    police.lane=here.Ahead(90);
    police.lateral=2;
    police.lane.Place(police.body,2);
    racer.lane=here.Ahead(112);
    racer.lateral=2;
    racer.lane.Place(racer.body,2);
    racer.body.speed=40;
    s.Tick(1./60,c);
    assert(police.quarry==Suspect && police.Responding() && !s.pursuit && s.ActivePolice()==0);
    for(int i=0;i<30;++i) s.Tick(1./60,c);
    assert(!s.pursuit && s.unbanked==0 && police.body.speed>20);
    police.lane.Ahead(35).Place(c,2);
    c.speed=45;
    s.grace=0;
    s.Tick(1./60,c);
    assert(s.pursuit && police.chasing && police.quarry<0);
    std::puts("PASS: independent police chase transfers to speeding player");
}

int main()
{
    AmbientChase();
    std::setvbuf(stdout,nullptr,_IONBF,0);
    for(int i=0;i<EventCount;++i) Course(i);
    PhysicsRun(1,9);
    PhysicsRun(2,9);
    PhysicsRun(3,0);
    PhysicsRun(14,1);
    RoadSession s;
    Car c;
    Start(s,c,0);
    assert(s.NearbyRival(c,50)>=0);
    TrafficAudit(s);
    int moving=0;
    for(int frame=0;frame<900;++frame)
    {
        s.Tick(1./60,c);
        if(frame%10==0) TrafficAudit(s);
    }
    for(const auto& b:s.bots) if(b.active && b.role==Role::Civilian && b.body.speed>3) ++moving;
    std::printf("Civilian movement %d/%d\n",moving,CivilCount);
    assert(moving>=10 && !s.pursuit);
    Start(s,c,4);
    s.unbanked=1600;
    const int bank=s.profile.bank;
    for(int j=0;j<1200 && s.phase==Phase::Running;++j) s.Tick(1./60,c);
    std::printf("Standing stop arrest %.2f s, lost %d\n",s.arrest,s.result.lost);
    assert(s.phase==Phase::Results && s.result.busted && s.result.lost==1600 && s.profile.bank==bank);
    Start(s,c,4);
    s.Activate(0,c);
    assert(!s.ammo[0] && !s.pulse && !s.cooldown[0]);
    s.Activate(0,c);
    assert(!s.ammo[0]);
    for(auto& b:s.bots) if(b.Cop()) { b.active=false; b.retired=12; }
    for(int j=0;j<360;++j) s.Tick(1./60,c);
    assert(s.pursuit && s.EscapeProgress()>.5 && s.EscapeProgress()<.6);
    for(int j=0;j<310;++j) s.Tick(1./60,c);
    assert(!s.pursuit && s.result.medal==3 && s.profile.Driver().escapes==1);
    Start(s,c,13);
    assert(s.grid==1 && s.profile.police);
    s.profile.Current().tech[2]=4;
    s.profile.Current().Equip(1,Gadget::Emp);
    auto& suspect=s.bots[CivilCount];
    const auto armour=suspect.Specs(s.profile).armour;
    assert(suspect.health==armour);
    s.Activate(1,c);
    assert(suspect.active && suspect.health==armour && suspect.stun==0);
    // A stopped, boxed-in competitor can be detained without equipment.
    suspect.body.speed=0;
    suspect.stun=4;
    suspect.lane.Ahead(-6).Place(c,suspect.lateral);
    for(int i=0;i<150;++i) s.Tick(1./60,c);
    assert(!s.busts && s.phase==Phase::Running);
    for(int i=0;i<60 && s.phase==Phase::Running;++i) s.Tick(1./60,c);
    std::printf("Interception %.2f s, health %.1f, arrests %d\n",s.elapsed,suspect.health,s.busts);
    s.Tick(1./60,c);
    assert(s.busts==1 && s.phase==Phase::Results && s.result.medal==3);
    Start(s,c,14);
    c.contact=true;
    c.railSpeed=8;
    for(int j=0;j<60;++j) s.Tick(1./60,c);
    assert(s.penalty==.5);
    Start(s,c,1);
    const double fuel=s.nitro;
    for(int i=0;i<60;++i) assert(s.Controls(1./60,true,1,s.profile.Specs().tune).boost>0);
    assert(std::abs(s.nitro-fuel+1)<1e-5);
    const auto first=s.route.At(s.route.Gate(1));
    first.Place(c,1);
    s.Tick(1./60,c);
    assert(!s.cleared);
    s.Recover(c);
    assert(s.penalty==3 && !s.cleared);
    std::puts("PASS: traffic, pursuit, arrest, escape, intercept, career, equipment, gates, penalties and nitro");
}
