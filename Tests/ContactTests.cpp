#include "../Source/RivWay/VehicleContact.h"
#include "../Source/RivWay/PanelLattice.h"
#include "../Source/RivWay/WreckMotion.h"
#include "../Source/RivWay/SaveBlob.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;

static const Point pad=MapPosition(421,191);
static void Empty(RoadSession& s)
{
    for(auto& b:s.bots) { b.active=false; b.retired=200; }
}
static void Place(RoadSession& s,int id,Car c)
{
    auto& b=s.bots[id];
    b={}; b.role=Role::Civilian; b.active=true; b.model=CarCount;
    b.body=c; b.lane=Lane::Under(c);
    b.lateral=(b.Pos()-b.lane.Centre()).dot(b.lane.Dir().normal());
    b.cruise=b.held=c.speed;
    b.goal=b.preferred=b.lateral; b.decision=1;
}
static void Boxes()
{
    // Cross both centres within a single 50 ms step.
    Car a{pad.x+1,pad.y,0,120},b{pad.x-1,pad.y,Pi,115};
    assert(Contact::PairImpact(a,9,b,8,.05));
    assert(a.x<b.x && b.x-a.x>4.79 && a.speed<5 && b.speed<5);
    a={pad.x,pad.y,0,57}; b={pad.x,pad.y+1.7,0,56};
    assert(Contact::PairImpact(a,9,b,4,1./60));
    assert(b.y-a.y>2 && a.speed>54 && b.speed>54);
    a={CityHub.x,CityHub.y,0,42}; b=a; b.mainRoad=!a.mainRoad;
    assert(!Contact::PairImpact(a,1,b,9,.016));
    // Sweep all pairs, including trucks and hatchbacks, in both directions.
    for(int i=0;i<BodyCount;++i) for(int j=0;j<BodyCount;++j) for(int n=0;n<16;++n)
    {
        const double angle=n*Pi/8;
        a={pad.x,pad.y,angle,92};
        b=a; b.speed=60; b.heading=angle+Pi;
        const auto d=a.Direction();
        b.x+=1.85*d.x; b.y+=1.85*d.y;
        const auto hit=Contact::Sweep(ContactBody(a,i),ContactBody(b,j),1./30.);
        assert(hit && hit.normal.dot(d)>.99 && hit.closing>151);
        assert(Contact::PairImpact(a,i,b,j,1./30.));
        assert(!Contact::Sweep(ContactBody(a,i),ContactBody(b,j),0));
    }
    std::printf("Body contact PASS: %d oriented impacts, low FPS sweep, scrape and bridge separation\n",
                16*BodyCount*BodyCount);
}
static void MeasuredContact()
{
    int bumpers=0,pods=0,below=0;
    for(int i=0;i<BodyCount;++i) for(int j=0;j<BodyCount;++j)
    {
        const auto& nose=Body::Outline({i,false},.5);
        const auto& guard=Body::Outline({i,true},.5);
        const auto& other=Body::Outline({j,false},.5);
        const auto& top=Body::MirrorCuts[i];
        const auto& peer=Body::MirrorCuts[j];
        const auto& trim=Body::Trim(i);
        const auto& trimB=Body::Trim(j);
        for(int n=0;n<16;++n)
        {
            const double heading=(n+.31)*Pi/8;
            Car a{pad.x,pad.y,heading};
            const auto x=a.Direction(),y=x.normal();
            const ContactBody plain(a,i),patrol(a,i,true);
            auto place=[&](double offset,double across){
                const Point p=pad+x*offset+y*across;
                return Car{p.x,p.y,heading};
            };
            // The same gap clears a civilian nose but touches the steel
            // push bar. Test both orientations and reciprocal normals.
            const double offset=(nose.reach[0]+guard.reach[0])*.5+other.reach[8];
            const ContactBody rear(place(offset,0),j);
            assert(!Contact::Sweep(plain,rear,0));
            const auto hit=Contact::Sweep(patrol,rear,0),reverse=Contact::Sweep(rear,patrol,0);
            assert(hit && reverse && !hit.mirror && !reverse.mirror);
            assert(hit.normal.dot(x)>.999 && reverse.normal.dot(x)<-.999);
            assert(std::abs(hit.depth-(guard.reach[0]+other.reach[8]+.004-offset))<1.e-7);
            assert(std::abs(reverse.depth-hit.depth)<1.e-7);
            ++bumpers;

            // Align the two outermost points. Contact is only possible
            // when the two housings are at overlapping heights.
            const double dx=trim.corner[3].x-trimB.corner[3].x;
            const double span=(top.housing[4]+peer.housing[4])*.001;
            const bool same=top.low<peer.high && peer.low<top.high;
            for(int side:{-1,1})
            {
                const ContactBody clear(place(dx,(span+.002)*side),j);
                const ContactBody close(place(dx,(span-.014)*side),j);
                assert(!Contact::Sweep(plain,clear,0));
                const auto m=Contact::Sweep(plain,close,0);
                const auto r=Contact::Sweep(close,plain,0);
                assert(!Contact::Bumpers(plain,close,0));
                if(!same)
                {
                    assert(!m && !r);
                    ++below;
                    continue;
                }
                assert(m && r && m.mirror && r.mirror && m.closing==0.);
                assert(m.depth>.009 && m.depth<.018 && std::abs(m.depth-r.depth)<1.e-7);
                assert(m.normal.dot(y)*side>.999 && m.normal.dot(r.normal)<-.999);
                assert(m.Classify(plain,close)==Contact::Strike::None);
                ++pods;
            }
        }
    }
    assert(pods+below==bumpers*2 && below>0);
    Car a{pad.x,pad.y,0},b{pad.x+4.50,pad.y+1.99,0};
    // The two Challengers' rectangular bounds overlap, but the curved
    // rear and front corners still have daylight between the panels.
    assert(ContactBody(a,0).halfLength*2>b.x-a.x && ContactBody(a,0).halfWidth*2>b.y-a.y);
    assert(!Contact::Sweep(ContactBody(a,0),ContactBody(b,0),0));
    // Independent samples from the rounded corners. Check the shallow
    // hit as well as which way it will push the other car.
    auto corner=[&](int model,double dx,double dy,int plane,double depth) {
        const Car other{pad.x+dx,pad.y+dy,0};
        const auto hit=Contact::Sweep(ContactBody(a,model),ContactBody(other,model),0);
        assert(hit && !hit.mirror && std::abs(hit.normal.dot(Body::Plane[plane])-1.)<1.e-8);
        assert(std::abs(hit.depth-depth)<.008);
    };
    // The reprofiled front and rear returns now clear the old corner
    // samples by 23 and 25 mm. Keep both as separation regressions.
    assert(!Contact::Sweep(ContactBody(a,0),ContactBody({pad.x+4.400,pad.y+1.820,0},0),0));
    assert(!Contact::Sweep(ContactBody(a,2),ContactBody({pad.x+4.080,pad.y+1.485,0},2),0));
    corner(0,4.381,1.774,3,.027);
    corner(0,4.848,1.555,2,.036);
    corner(0,4.916,1.430,1,.033);
    corner(2,4.040,1.445,2,.032);
    // A glancing, rearward-moving pass across the entire minor axis.
    a.speed=95; b={pad.x-6,pad.y+1.31,Pi,103};
    auto catchUp=Contact::Sweep(ContactBody(a,4),ContactBody(b,2),.065);
    assert(catchUp && catchUp.normal.x>.62 && catchUp.closing>126.);
    std::printf("Contours PASS: %d guard contacts, %d mirror contacts, %d vertical clearances\n",
                bumpers,pods,below);
}
static void Scene(int id)
{
    RoadSession s;
    Car car;
    s.Begin(id,car);
    while(s.phase==Phase::Intro) s.Tick(.1,car);
    Empty(s);
    const auto bank=s.profile.bank;
    const int gates=s.cleared;
    if(!id)
    {
        car={pad.x,pad.y,0,86};
        Place(s,0,{pad.x+5.5,pad.y,Pi,16});
        s.bots[0].health=300;
    }
    else car.x=26000;
    s.Drive(car,1./60,1,0,false,false,s.profile.Specs().tune);
    assert(s.crash.Active());
    if(!id)
    {
        assert(car.x<s.bots[0].body.x && car.speed>10);
        assert(s.crash.incoming.x>85 && !s.crash.tumble && !s.crash.vertical);
        // Isolate free motion after the first collision. A second contact
        // with the now stalled traffic car could bring both cars to rest.
        Empty(s);
    }
    else assert(s.crash.tracking && car.speed==0);
    const auto point=Point{car.x,car.y};
    const auto before=s.clock;
    for(int i=0;i<150;++i)
    {
        s.Activate(0,car); s.Recover(car);
        s.Drive(car,1./60,0,0,false,false,s.profile.Specs().tune);
        assert(!s.boosting && s.crash.Active());
    }
    assert(s.clock>=before+2.49);
    if(!id) assert((Point{car.x,car.y}-point).length()>3.);
    SaveBlob save;
    save.token=1234; save.number=4; save.run=s; save.car=car; save.driving=true;
    const auto bytes=save.Encode();
    SaveBlob again;
    assert(again.Decode(bytes.data(),bytes.size(),0) && again.run.crash.remaining==s.crash.remaining);
    const auto after=Point{car.x,car.y};
    while(s.crash.Active()) s.Drive(car,1./60,0,0,false,false,s.profile.Specs().tune);
    assert(s.cleared==gates && s.profile.bank==bank && s.crash.immunity>0);
    assert((Point{car.x,car.y}-after).length()<24.);
    std::printf("Crash PASS: %s, %.2f s real-time camera, %.1f km/h exit\n",id ? "race" : "cruise",
        CrashShot::Duration,car.speed*3.6);
}

static void CrashDynamics()
{
    const auto tune=Profile{}.Specs().tune;
    for(double offset:{0.,-1.,1.})
    {
        RoadSession s;
        Car c; s.Begin(0,c); Empty(s);
        c={pad.x,pad.y,0,61};
        // An angled wall should preserve the tangential component, and a
        // square wall should bring forward travel to rest without a flip.
        const Point normal{std::cos(.78*offset),std::sin(.78*offset)};
        c.Scrape(normal,1./120);
        s.Tick(.005,c);
        assert(s.crash.Sliding() && s.health<s.profile.Specs().armour*.75);
        if(offset==0) assert(!s.crash.vertical && !s.crash.spin && !c.speed);
        else
        {
            assert(c.speed>30 && s.crash.spin*offset<0 && s.crash.vertical>0);
            const double rebound=-s.crash.velocity.dot(normal);
            assert(rebound>0 && rebound<1.61);
            s.Drive(c,.1,1,1,false,false,tune);
            assert(c.x>pad.x+1 && offset*(c.y-pad.y)<-1 && s.crash.lift>0 && offset*s.crash.roll>0);
        }
    }
    RoadSession s;
    Car c; s.Begin(0,c); Empty(s);
    c={pad.x,pad.y,0,70};
    c.Scrape({.04,std::sqrt(1-.04*.04)},.01);
    s.Tick(.01,c);
    const double abrasion=s.profile.Specs().armour-s.health;
    assert(!s.crash.Active() && abrasion>0. && abrasion<1. && c.speed>68 && c.speed<69.5);
    s.Tick(.01,c);
    assert(s.profile.Specs().armour-s.health==abrasion);
    const auto before=c;
    s.Offscreen(c);
    assert(s.crash.tracking && s.crash.Active() && c.speed==before.speed && c.heading==before.heading);
    s.Drive(c,.1,1,0,false,false,tune);
    assert(c.x>before.x+6);
    // After a rearward kick the car should roll backwards, not spin to
    // face its velocity as soon as the driver gets control.
    Car struck{pad.x,pad.y,0,6};
    Contact::PushDriver(struck,{},Point{-27,0});
    struck.Update(.1,0,0,false,tune);
    assert(struck.speed<0 && struck.x<pad.x && std::abs(struck.heading)<.01);
}

static void ContactResponse()
{
    for(int hz:{30,60,120})
    {
        const double dt=1./hz;
        RoadSession s;
        Car driver;
        for(double speed:{16.,25.})
        {
            s.Begin(0,driver); Empty(s);
            driver={pad.x,pad.y,.35,speed};
            driver.Scrape(driver.Direction(),dt);
            s.Tick(dt,driver);
            assert(!s.crash.Active() && s.impactShake>0);
            assert(s.health>s.profile.Specs().armour*.75 && driver.heading==.35);
        }
        for(bool opposing:{true,false})
        {
            s.Begin(0,driver); Empty(s);
            driver={pad.x,pad.y,0,opposing ? 18. : 39.};
            Place(s,CivilCount,{pad.x+4.3,pad.y,opposing ? Pi : 0.,opposing ? 16. : 13.});
            auto& rival=s.bots[CivilCount];
            rival.role=Role::Racer;
            rival.model=1;
            rival.health=300.;
            s.Tick(dt,driver);
            assert(!s.crash.Active() && s.impactShake>.2 && s.impactShake<=1.);
            if(!opposing) {
                assert(s.health==s.profile.Specs().armour && rival.health<300.);
                assert(rival.body.speed>driver.speed+5. && rival.body.speed<driver.speed+5.6 && driver.speed<39.);
            }
        }
        // The tyre reaction dissipates half the lateral shove against
        // a parked car. Account for it without losing tangent momentum.
        Car first{pad.x,pad.y,0.,28.},second{pad.x+3.,pad.y,Pi*.5,0.};
        first.steer=.14;
        const ContactBody a(first,0),b(second,1);
        const auto total=a.velocity*a.mass+b.velocity*b.mass;
        assert(Contact::PairImpact(first,0,second,1,dt));
        const auto after=first.Direction()*(first.speed*a.mass)+second.Direction()*(second.speed*b.mass);
        const auto side=Contact::Sweep(a,b,dt);
        const auto raw=side.Impulse(a,b);
        const double expected=.5*raw.dot(side.normal)*a.mass/(a.mass+b.mass);
        assert(std::abs((after-total).dot(side.normal.normal()))<1.e-5);
        assert(after.dot(side.normal)<total.dot(side.normal));
        assert(std::abs((second.Direction()*second.speed).dot(side.normal)-expected)<1.e-5);
        assert((second.Direction()*second.speed-first.Direction()*first.speed).dot(side.normal)>=-1.e-6);
        assert(second.speed>6.);
        assert(first.heading==0. && first.steer==.14 && second.heading==Pi*.5);
        second.Update(dt,0,0,false,BuildPerformance(1,{}).tune);
        assert(std::abs(second.heading-Pi*.5)<2.5*dt);
    }
    std::puts("Response PASS: frontal cameras, two-body recoil, steering, no camera for the rammer");
}

static void RailPressure()
{
    // The straight at the origin contains several panel seams. Press
    // continuously into both sides and hold throttle across the joints.
    for(int model=0;model<CarCount;++model)
    for(int side:{-1,1})
    for(int hz:{30,60,120})
    for(double speed:{14.,40.,80.})
    {
        Car c{0.,side*9.95,.025*side,speed};
        // The stock Challenger and Charger cannot sustain 288 km/h.
        // Keep the same test speed and isolate rail drag from the limiter.
        Setup setup;
        if(Fleet[model].top<speed*3.6) setup.levels[0]=MaxLevel;
        const auto tune=BuildPerformance(model,setup).tune;
        assert(tune.top>=speed*3.6);
        int contacts=0;
        double abrasion=0.;
        for(int i=0;i<hz*3/2;++i)
        {
            c.Update(1./hz,1,side,false,tune,false,1.,{model});
            contacts+=int(c.contact);
            abrasion+=c.scrapeWear;
            assert(c.railSpeed==0 && c.speed>speed*.55);
            if(c.scrapeWear>0.)
                assert(c.railNormal.y*side>.99 && c.railLocal.y*side>.5);
            assert(c.y*side>9.7 && c.y*side<HighwayHalf);
        }
        assert(contacts>=3 && abrasion>.1 && abrasion<9.);
        if(speed>=80.) assert(c.speed<speed*.94);
    }
    std::puts("Rail PASS: speed loss and minor abrasion without repeated impacts at panel seams");
}

static void Boundary()
{
    // Test the fallback from less than the old map-wide recovery radius,
    // after crossing a natural bank in free roam and an active event.
    for(const auto& s:Roads())
    {
        const auto& form=EdgeOf(s,1);
        if(form.kind!=Margin::Kind::Cliff || form.Run(.5)<1.9) continue;
        const auto p=(MarginEdge(s,1,false)+MarginEdge(s,1,true))*.5+s.dir.normal()*6.5;
        const auto hit=DrivingRoad(p,s.main());
        assert(hit.distance<RecoveryDistance && BeyondBoundary(hit,p));
        for(int id:{0,1})
        {
            RoadSession run;
            Car driver;
            run.Begin(id,driver);
            while(run.phase==Phase::Intro) run.Tick(.05,driver);
            Empty(run);
            if(!id)
            {
                const auto origin=(s.a+s.b)*.5;
                driver={origin.x,origin.y,s.dir.heading()};
                driver.mainRoad=s.main();
                run.Drive(driver,.016,0,0,false,false,run.profile.Specs().tune);
            }
            driver={p.x,p.y,s.dir.heading(),61.};
            driver.mainRoad=s.main();
            const int progress=run.cleared;
            run.Drive(driver,.016,1,0,false,false,run.profile.Specs().tune);
            assert(run.crash.Active() && driver.speed==0);
            run.Tick(run.crash.remaining,driver);
            const auto back=DrivingRoad({driver.x,driver.y},driver.mainRoad);
            assert(!run.crash.Active() && back.distance<3. && run.cleared==progress);
            assert(driver.speed==0. && (Point{driver.x,driver.y}-hit.centre).length()<.1);
        }
        std::puts("Natural boundary PASS: local crash and rejoin inside existing map radius");
        return;
    }
    assert(false);
}

static void Traffic()
{
    {
        // A rear corner brushes the rail while backing away from a pile-up.
        const auto lane=Lane::From(Nearest(MapPosition(1222.020311,628.188828)),-3.119);
        Car wedged;
        const auto& s=lane.Road();
        const double t=(lane.edge&1) ? 1-lane.offset/s.length : lane.offset/s.length;
        const auto& margin=EdgeOf(s,(lane.edge&1) ? -1 : 1);
        lane.Place(wedged,s.startWidth+(s.endWidth-s.startWidth)*t+margin.Run(t)-1.34);
        wedged.heading-=.24;
        wedged.speed=-.07;
        wedged.Confine(1./120);
        assert(wedged.contact && wedged.speed<-.04);
        for(int k=0;k<60;++k) wedged.Update(1./120,-1,0,false,Profile{}.Specs().tune);
        assert(wedged.speed<-1.5);
    }
    RoadSession s;
    Car car;
    s.Begin(0,car); Empty(s);
    Place(s,0,{pad.x-5,pad.y,0,19});
    Place(s,1,{pad.x+5,pad.y,Pi,19});
    // Keep the contact in the player's streaming radius. At the cruise
    // start FillRoad would replace both test cars before their first tick.
    s.bots[0].lane.Ahead(74).Place(car,3.);
    const double initial=s.bots[0].health;
    for(int i=0;i<60;++i)
    {
        s.Tick(1./60,car);
        auto& a=s.bots[0]; auto& b=s.bots[1];
        assert(a.active && b.active && a.body.speed<=CivilMax && b.body.speed<=CivilMax);
        assert(Contact::Sweep(ContactBody(a.body,a.model),ContactBody(b.body,b.model),0).depth<.01);
    }
    assert(s.bots[0].health<initial && s.bots[1].health<initial && !s.unbanked);
    s.health=.5; s.unbanked=3200; s.multiplier=4;
    car.contact=true; car.railSpeed=55;
    s.Tick(1./60,car);
    assert(!s.crash.Active() && !s.health && car.speed==0 && s.phase==Phase::Results);
    assert(s.result.busted && s.result.lost==3200 && !s.unbanked && s.multiplier==1);
    std::puts("Traffic contact PASS: two AI cars, terminal rail impact forfeits the haul");
}
static void Wrecks()
{
    for(int id:{0,1,2,13,14,15})
    {
        RoadSession s; Car car;
        s.profile.ChangeCareer(Events[id].Police());
        s.Begin(id,car);
        while(s.phase==Phase::Intro) s.Tick(.1,car);
        const int bank=s.profile.bank;
        const bool wasPursuing=s.Pursuing();
        s.health=0; s.unbanked=12345; s.multiplier=5; s.crash.immunity=1;
        s.Tick(.016,car);
        assert(!s.crash.Active() && s.phase==Phase::Results && !s.health);
        SaveBlob save;
        save.token=1234; save.number=4; save.run=s; save.car=car; save.driving=true;
        const auto bytes=save.Encode();
        SaveBlob restored;
        assert(restored.Decode(bytes.data(),bytes.size(),0));
        auto& loaded=restored.run;
        assert(!loaded.crash.Active() && loaded.phase==Phase::Results && !loaded.health);
        assert(loaded.result.busted && loaded.result.lost==12345 && !loaded.unbanked && !loaded.result.payout);
        assert(!loaded.pursuit && !loaded.result.medal && !loaded.suspects && loaded.multiplier==1);
        assert(loaded.notice==Notice::Wrecked && loaded.value==int(wasPursuing));
        const auto resultBytes=restored.Encode();
        SaveBlob result;
        assert(result.Decode(resultBytes.data(),resultBytes.size(),0));
        assert(result.run.notice==Notice::Wrecked && result.run.value==int(wasPursuing));
        loaded.Tick(1,restored.car);
        loaded.Cruise(restored.car);
        assert(!loaded.health && !loaded.unbanked && loaded.profile.bank==bank);
        assert(!restored.car.speed && loaded.phase==Phase::Results);
    }
    std::puts("Wreck loss PASS: cruise, races and police, instant results, no bounty or immediate retry");
}
static void Strikes()
{
    using Strike=Contact::Strike;
    Car a{pad.x,pad.y,0,47},b{pad.x+4,pad.y,0,26};
    const ContactBody first(a,0),second(b,0);
    auto tap=Contact::Sweep(first,second,.016);
    assert(tap.Classify(first,second)==Strike::Ram && tap.Rotation(first,second,{-10,0})==0);
    assert(Contact::Sweep(second,first,.016).Classify(second,first)==Strike::None);
    b.y+=.65;
    const auto corner=tap.Rotation(first,ContactBody(b,0),{-10,0});
    assert(corner>0 && corner<=1.65);
    b.y-=1.3;
    assert(std::abs(tap.Rotation(first,ContactBody(b,0),{-10,0})+corner)<1e-8);
    for(bool side:{false,true}) for(bool boost:{false,true}) for(bool civilian:{false,true})
    {
        RoadSession s;
        Car car;
        s.Begin(0,car); Empty(s);
        car=a;
        if(side) { car.speed=35.; car.heading=Pi*.5; car.y-=2.93; }
        const int id=civilian ? 0 : CivilCount;
        Place(s,id,{pad.x+(side ? .62 : 3.95),pad.y,0,18});
        auto& rival=s.bots[id];
        if(!civilian) { rival.role=Role::Racer; rival.model=1; }
        // A full-strength hit from the heavier Challenger can destroy a
        // 100 HP placeholder before we can measure its lateral movement.
        const double armour=rival.Specs(s.profile).armour;
        rival.health=armour;
        s.boosting=boost;
        s.Tick(.005,car);
        assert(rival.impact>0 && (s.health<s.profile.Specs().armour)==civilian);
        assert(car.wearRevision && rival.body.wearRevision);
        assert(rival.active && rival.health>0 && rival.health<armour);
        if(civilian) assert(!s.unbanked && !s.lastAward);
        else
        {
            assert(s.lastAward==(side ? 250 : 175)+(boost ? 175 : 0));
            assert(s.bonus==(side ? boost ? Notice::NitroSide : Notice::SideSlam :
                                    boost ? Notice::NitroRam : Notice::Ram));
            if(side) assert(rival.body.slip>0 && rival.body.yawRate<0);
            else assert(rival.body.speed>18);
        }
        const double lateral=rival.lateral;
        const int total=s.unbanked;
        for(int i=0;i<8;++i) s.Tick(.01,car);
        assert(s.unbanked==total && (civilian || !side || rival.lateral>lateral));
        assert(!civilian || rival.body.speed<=CivilMax);
    }
    std::puts("Strikes PASS: centred hit, torque, rear ram, side slam, boost bonus, civilian damage without SP, cooldown");
}
static void RamGeometry()
{
    const Contact oblique{{0,1},.015,26};
    const ContactBody front({0,0,.38,40},0),side({2,2.6,0,10},0);
    assert(oblique.Rammer(front,side)==1);
    assert(oblique.Rammer(ContactBody({0,0,0,32},0),side)==0);
    assert(oblique.Rammer(ContactBody({0,0,.38,-10},0),side)==0);
    assert(oblique.Rammer(front,ContactBody({-2.,2.6,0,10},0))==0);
    const Contact square{{1,0},.015,30};
    assert(square.Rammer(ContactBody({0,0,0,20},0),ContactBody({4,0,Pi,10},0))==0);
    const double oldRam=.146*13.*13.+.95*13.;
    for(int direction:{-1,1})
    {
        assert(std::abs(Contact::VehicleDamage(26,.5,direction)-.70*3.*oldRam)<1.e-9);
        assert(Contact::VehicleDamage(26,.5,direction,true)==Contact::VehicleDamage(26,.5,0,true));
    }
    RoadSession s;
    Car c;
    s.Begin(0,c);
    Empty(s);
    c={pad.x,pad.y,0,0};
    Place(s,CivilCount,{pad.x-3.94,pad.y,0,34});
    auto& rival=s.bots[CivilCount];
    rival.role=Role::Racer; rival.model=1;
    s.Tick(.005,c);
    assert(s.crash.Sliding() && s.health>0 && s.health<s.profile.Specs().armour*.75 && rival.health==100);
    s.Begin(0,c); Empty(s);
    c={pad.x,pad.y,0,30};
    Place(s,0,{pad.x+4.,pad.y,0,0});
    s.bots[0].health=1;
    s.Tick(.005,c);
    const auto at=s.bots[0].Pos();
    assert(s.bots[0].Wreck() && !s.unbanked && s.health<s.profile.Specs().armour);
    for(int i=0;i<600;++i) s.Tick(1./60,c);
    const auto& shell=s.bots[0];
    const auto moved=(shell.Pos()-at).length();
    assert(shell.Wreck() && shell.body.speed==0 && moved>.05 && moved<4.);
    assert(!s.unbanked && shell.body.wearRevision);
    const auto settled=shell.Pos();
    for(int i=0;i<60;++i) s.Tick(1./60,c);
    assert((shell.Pos()-settled).length()<1.e-6);
}
static void WreckGlide()
{
    for(int hz:{30,60,120})
    {
        RoadSession s;
        Car c;
        s.Begin(0,c); Empty(s);
        c={pad.x-50.,pad.y,0,0};
        Place(s,CivilCount,{pad.x,pad.y,0,50.});
        auto& wreck=s.bots[CivilCount];
        wreck.model=1; wreck.role=Role::Racer;
        wreck.body.yawRate=1.2;
        wreck.health=1.;
        s.traps[0]={pad,28.,1,false,true};
        s.Dispatch(.04,c);
        assert(wreck.Wreck() && wreck.body.speed>20.);
        const auto start=wreck.Pos();
        for(int frame=0;frame<hz*3;++frame) s.Tick(1./hz,c);
        const Point delta=wreck.Pos()-start;
        assert(delta.x>12. && delta.x<30. && std::abs(delta.y)<1.5);
        assert(!wreck.body.speed && std::abs(wreck.body.heading)>.07);
        Place(s,0,{pad.x,pad.y,0,16.});
        s.bots[0].health=300.;
        s.traps={};
        c={pad.x-4.,pad.y,0.,105.};
        s.Tick(.005,c);
        assert(s.bots[0].Wreck() && !s.unbanked);
        std::printf("Glide PASS: %d Hz, %.2f m, free shell, civilian wreck\n",hz,delta.x);
    }
}
static void RollingContact()
{
    for(int hz:{30,60,120})
    {
        RoadSession run;
        Car driver;
        run.Begin(0,driver);
        Empty(run);
        driver={pad.x,pad.y,0,12.};
        Place(run,CivilCount,{pad.x+4.8,pad.y,0,0.});
        auto& shell=run.bots[CivilCount];
        shell.role=Role::Racer; shell.model=1;
        shell.active=false; shell.retired=1.; shell.health=0.;
        const auto start=shell.Pos();
        run.Tick(1./hz,driver);
        assert(shell.Wreck() && shell.body.wearRevision && shell.body.speed>0. && shell.body.speed<6.);
        assert(!run.unbanked && !shell.health && !shell.active && driver.speed>0.);
        driver.x-=40.;
        for(int i=0;i<2*hz;++i) run.Tick(1./hz,driver);
        const double roll=(shell.Pos()-start).length();
        assert(shell.Wreck() && !shell.body.speed && roll>.08 && roll<2.);
        std::printf("Wreck push %d Hz: %.3f m before rest\n",hz,roll);
        // A very slow push should neither knock the driver backwards
        // nor generate camera shake. A stopped bot yields under pressure.
        run.Begin(0,driver);
        Empty(run);
        driver={pad.x,pad.y,0,.85};
        Place(run,0,{pad.x+4.78,pad.y,0,0.});
        auto& stopped=run.bots[0];
        const auto rest=stopped.Pos();
        run.Tick(1./hz,driver);
        assert(!run.impactShake && !run.crash.Active() && driver.speed>=0.);
        assert((stopped.Pos()-rest).length()>0. && stopped.body.speed>0. && stopped.body.speed<.85);
    }
    const Contact hit{{0.,1.},.01,6.};
    Car laneChange{0.,0.,0.,33.};
    laneChange.slip=.18;
    const ContactBody a(laneChange,0),b({0.,1.8,0.,33.},1);
    assert(hit.Rammer(a,b)==1 && hit.Classify(a,b)==Contact::Strike::Side);
    const Contact reverse{{0.,-1.},.01,6.};
    assert(reverse.Rammer(b,a)==-1 && reverse.Broadside(b,a,-1));
    // Swapping owner or simulation order cannot change the shove or torque.
    for(int model=0;model<BodyCount;++model) for(double speed:{4.,12.,24.,36.})
    for(double sign:{-1.,1.})
    {
        const ContactBody attacker({.8,-3.*sign,sign*Pi/2.,speed},0);
        const ContactBody victim({0.,0.,0.,26.},model);
        const Contact ab{{0.,sign},.02,speed},ba{{0.,-sign},.02,speed};
        const double split=Contact::Split(attacker,victim);
        const auto impact=ab.Resolve(attacker,victim,split);
        const auto swap=ba.Resolve(victim,attacker,1.-split);
        assert((impact.first-swap.second).length()<1.e-8 && (impact.second-swap.first).length()<1.e-8);
        assert(std::abs(impact.turnA-swap.turnB)<1.e-8 && std::abs(impact.turnB-swap.turnA)<1.e-8);
        const auto raw=ab.Impulse(attacker,victim)*(1.-split);
        assert(std::abs(impact.second.dot(ab.normal)-.5*raw.dot(ab.normal))<1.e-8);
        assert(std::abs(impact.turnB-.5*ab.Rotation(victim,attacker,raw))<1.e-8);
        assert((impact.second-impact.first).dot(ab.normal)>=speed-1.e-8);
    }
    const double fullSide=1.75*Contact::VehicleDamage(6.,.5,1)+1.4*3.;
    assert(std::abs(Contact::VehicleDamage(6.,.5,1,false,true)-.5*fullSide)<1.e-8);
    assert(Contact::VehicleDamage(6.,.5,1,true,true)==Contact::VehicleDamage(6.,.5,0,true));
}

static void BodyWear()
{
    for(int hz:{30,60,120})
    {
        CoachWear::Suspension spring;
        double previous=0.;
        for(int i=0;i<hz;++i)
        {
            const double current=spring.Step(.85,1./hz);
            assert(current>=previous && current<=1.62);
            previous=current;
        }
        assert(previous>1.61);
        for(int i=0;i<hz;++i)
        {
            const double current=spring.Step(-1.25,1./hz);
            assert(current<=previous && current>=-1.96);
            previous=current;
        }
        assert(previous< -1.94);
    }
    Car door{0,0},nose{0,0};
    nose.heading=-Pi/2; nose.x=-.71; nose.y=3.25;
    const Point towards{0,1};
    auto patch=Contact::Patch({door,0},{nose,1},towards);
    assert(std::abs(patch.x-nose.x)<.1 && patch.y>.8);
    door.Dent(towards,.63,patch);
    assert(door.impressions[0].depth>6.4 && door.impressions[0].depth<7.6);
    nose.x=.77;
    const auto other=Contact::Patch({door,0},{nose,1},towards);
    door.Dent(towards,.04,other);
    assert(door.impressions[1].x>.6 && door.impressions[0].x<-.6);
    for(int k=0;k<50;++k) door.Dent(towards,.9,other);
    assert(door.impressions[1].depth<=10.5);
    CoachWear::History memory;
    assert(memory.Update(door,.16));
    const CoachWear::Surface field(door,memory,0,nullptr,.9f);
    assert(field.data[3]==patch.Shape() && field.data[7]==other.Shape());
    assert(field.data[0]<-60 && field.data[4]>60 && field.data[6]==10.5f && field.data[32]==.9f);
    door.Repair();
    assert(!door.impressions[0].depth && !door.wearRevision && !door.dents);
    for(int i=0;i<8;++i)
    {
        Car car;
        car.heading=i*Pi/4.;
        car.speed=24.;
        const Point axis=car.Direction();
        for(int panel=0;panel<3;++panel) for(int flank=0;flank<2;++flank)
        {
            CoachWear::History wear;
            assert(!wear.Update(car,1.));
            car.railSpeed=8.;
            car.railIncoming=axis*(car.speed+(panel==1 ? 10. : panel==2 ? -10. : 0.))+
                             axis.normal()*(flank ? 6. : -6.);
            assert(wear.Update(car,.98) && wear.depth[panel][flank]==1);
            assert(!wear.Update(car,.98));
            assert(wear.Update(car,.6) && wear.depth[panel][flank]==2);
            for(int model=0;model<BodyCount;++model)
            {
                const auto& skin=CoachWear::Skin[model][panel];
                const double x=panel==0 ? 22.3 : panel==1 ? skin.middle : -skin.middle;
                const double y=(flank ? 1. : -1.)*(panel==0 ? skin.middle : skin.width*.53);
                const CoachWear::Dents shape(model,wear.depth);
                const double depth=shape.Inset(x,y,skin.height);
                assert(std::abs(depth-6.7)<.001);
                assert(shape.Inset(x,-y,skin.height)==0.);
                assert(shape.Inset(x,0.,skin.height)==0.);
                const double rim=shape.Inset(x,y,skin.height+13.);
                assert(0.<rim && rim<depth && shape.Inset(x,y,skin.height+27.)==0.);
                static constexpr CoachWear::Panel donor[][3][2]={
#include "../Source/RivWay/DonorPanels.inl"
                };
                static_assert(std::size(donor)==BodyCount);
                const auto& panelSkin=donor[model][panel][flank];
                const CoachWear::Dents actual(model,wear.depth,donor[model]);
                const double dx=panel==0 ? 22.3 : panel==1 ? panelSkin.middle : -panelSkin.middle;
                const double dy=(flank ? 1. : -1.)*(panel==0 ? panelSkin.middle : panelSkin.width*.53);
                assert(std::abs(actual.Inset(dx,dy,panelSkin.height)-depth)<.001);
                assert(actual.Inset(dx,-dy,panelSkin.height)==0.);
            }
            assert(wear.Update(car,.22) && wear.depth[panel][flank]==3);
            assert(!wear.Update(car,.1));
            assert(wear.Update(car,1.));
            for(const auto& marks:wear.depth) assert(!marks[0] && !marks[1]);
            const CoachWear::Dents fixed(0,wear.depth);
            for(int j=0;j<8;++j) assert(fixed.data[j]==0.f);
        }
        // A rear ram pushes a previously stationary vehicle forward.
        CoachWear::History struck;
        car.railSpeed=car.speed=0.;
        assert(!struck.Update(car,1.));
        car.speed=12.;
        assert(struck.Update(car,.84) && struck.depth[2][0]+struck.depth[2][1]==1);
    }
    std::puts("Body wear PASS: fleet panel displacement, falloff, repeated hits, rear ram and repair");
}
static void CrashClearance()
{
    using namespace RoadsideContact;
    // A real crossing, not a disabled collision layer. At the same XY
    // and speed, a guardrail clears the floor while a column catches it.
    RoadsideContact::Grid walls;
    const Point a{0.,-4.},b{0.,1.},nose{0.,1.};
    walls.Add({{0,0},{1,0},5.,.15,.85,false,PartKind::Rail});
    assert(Find(a,b,nose,{},false,walls,.10));
    assert(!Find(a,b,nose,{},false,walls,1.6));
    walls.Add({{0,0},{1,0},5.,.15,5.,false,PartKind::Column});
    assert(Find(a,b,nose,{},false,walls,1.6).surface->kind==PartKind::Column);
    Car flying{0.,0.,0.,30.},underneath{1.,0.};
    flying.clearance=2.;
    assert(!Contact::Sweep(ContactBody(flying,0),ContactBody(underneath,1),.016));
    flying.clearance=.5;
    assert(Contact::Sweep(ContactBody(flying,0),ContactBody(underneath,1),.016));

    double reference=0;
    for(int hz:{30,60,120})
    {
        RoadSession s;
        Car c;
        s.Begin(0,c);
        Empty(s);
        c={0.,0.,Pi*.5,49.};
        s.crash.remaining=CrashShot::Duration;
        s.crash.incoming={0,51};
        s.crash.vertical=8.2;
        s.crash.force=55;
        const auto tune=s.profile.Specs().tune;
        double maximum=0;
        for(int i=0;i<hz;++i)
        {
            const double y=c.y;
            s.Drive(c,1./hz,0,0,false,false,tune);
            maximum=std::max(maximum,c.clearance);
            assert(c.y>y && c.y-y<51./hz && s.crash.Sliding());
        }
        assert(c.y>RecoveryDistance && maximum>2.5);
        if(reference) assert(std::abs(reference-c.y)<.02);
        reference=c.y;
        while(s.crash.Active()) s.Drive(c,1./hz,0,0,false,false,tune);
        assert(!BeyondBoundary(DrivingRoad({c.x,c.y},c.mainRoad),{c.x,c.y}) && !c.clearance);

        // After a drop onto level tarmac there is a single landing. No
        // trampoline, and a side-on tyre patch dissipates lateral speed.
        c={0.,0.,0.,8.};
        c.slip=Pi*.5;
        c.clearance=2.;
        CrashShot shot;
        shot.remaining=CrashShot::Duration;
        shot.lift=2.;
        bool landed=false;
        for(int i=0;i<hz*2;++i)
        {
            shot.Advance(c,{},1./hz);
            if(landed) assert(c.clearance<.001 && shot.vertical==0.);
            landed|=c.clearance<.001;
        }
        assert(landed && std::abs(c.speed)<.4 && std::abs(c.y)<9.);
    }
    std::puts("Flight PASS: guardrail, column, over-car, off-map recovery, landing and tyre scrub at 30/60/120 Hz");
}
static void TyreForces()
{
    for(int model=0;model<CarCount;++model)
    {
        const auto setup=BuildPerformance(model,{}).tune;
        const double axle=setup.axle;
        const double inertia=.30*axle*axle;
        assert(setup.LoadedGrip(36,0,0,0)>setup.LoadedGrip(36,0,-1,0));
        assert(setup.LoadedGrip(36,0,-1,0)>setup.LoadedGrip(36,0,-1,1));
        assert(setup.LoadedGrip(36,0,-1,0)<setup.LoadedGrip(62,0,-1,0));
        for(double g:{-1.45,0.,1.25}) for(double yaw:{-2.,0.,2.})
        for(double side:{-14.,-.25,.25,14.}) for(int hz:{30,60,120})
        {
            Car body{};
            body.longitudinalG=g;
            body.yawRate=yaw;
            Point velocity{20.,side};
            for(int i=0;i<3*hz;++i)
            {
                const auto energy=[&]{return velocity.dot(velocity)+inertia*body.yawRate*body.yawRate;};
                const double before=energy();
                velocity=body.Tyres(velocity,axle,inertia,1./hz);
                assert(energy()<=before+1.e-7);
                assert(std::abs(velocity.x-20.)<1.e-7);
            }
            assert(std::abs(velocity.y)<.02 && std::abs(body.yawRate)<.02);
        }
    }
    std::puts("Grip PASS: combined braking, ground, downforce, axle torque and energy conservation");
}
static void WreckTimeline()
{
    auto previous=WreckMotion::At(Motorist::FireSeconds);
    assert(!previous.flame && !previous.smoke && !previous.charred && !previous.sag && !previous.travel);
    for(int frame=1;frame<=int(Motorist::FireSeconds*120);++frame)
    {
        const auto m=WreckMotion::At(Motorist::FireSeconds-frame/120.);
        assert(m.charred>=previous.charred && m.charred-previous.charred<.002);
        assert(m.sag>=previous.sag && m.sag-previous.sag<.012);
        assert(m.travel>=previous.travel && m.travel-previous.travel<.018);
        assert(m.bounce>=0. && m.tilt>=0. && m.tilt<=90.);
        assert(std::abs(m.tilt-previous.tilt)<2.);
        assert(std::abs(m.flame-previous.flame)<.008 && std::abs(m.smoke-previous.smoke)<.008);
        if(m.age>2. && m.age<11.) assert(m.flame==1. && m.travel==1. && m.tilt==90.);
        previous=m;
    }
    assert(previous.charred==1. && !previous.flame && !previous.smoke && !previous.bounce);
    std::puts("Wreck timeline PASS: ignition, cooling, carbon, wheel release and rest at 120 Hz");
}
static void ElasticPanels()
{
    using Grid=CoachWear::PanelLattice;
    const float rest[36]{};
    std::vector<unsigned char> pixels(4*Grid::Count);
    for(int model=0;model<BodyCount;++model)
    {
        Car vehicle{};
        const double side=model%2 ? 1. : -1.;
        const double width=HalfWidthCm[model]*.01;
        vehicle.Dent({0.,side},.36,Car::ContactPatch({0.,width*side},.56,.4,0.));
        CoachWear::History history;
        history.Update(vehicle,.64);
        const CoachWear::Surface dent(vehicle,history,model,nullptr,0.f);
        const int edge=int(std::round(width*side*100./Grid::Spacing));
        const int centre=Grid::Index(Grid::X/2,Grid::Y/2+edge,8);
        const int opposite=Grid::Index(Grid::X/2,Grid::Y/2-edge,8);
        Grid body;
        assert(!body.Active() && !body.Strike(dent.data,dent.data));
        assert(body.Strike(rest,dent.data));
        const auto start=body.Offset(centre).y;
        assert(start*side>.55*dent.data[2] && start*side<.7*dent.data[2]);
        assert(body.Offset(centre+1).y*side>0. && !body.Offset(opposite).y);
        body.Encode(pixels.data());
        assert(std::abs((pixels[4*centre+1]-128)/16.f-start)<=.032f);
        assert(pixels[4*opposite]==128 && pixels[4*opposite+2]==128);
        CoachWear::PanelShape shell;
        shell.Form(vehicle,dent);
        assert(shell.Loaded());
        shell.Encode(Grid{},pixels.data());
        const auto settled=pixels;
        const auto inward=[&](int node){ return (128-pixels[4*node+1])*side/4.; };
        assert(inward(centre)>16. && inward(centre)<22. && pixels[4*centre+3]>120);
        assert(inward(centre+11)>.25 && inward(centre+11)<inward(centre+4));
        assert(inward(centre+7*Grid::Layer)>.25 && !inward(opposite));
        assert(!pixels[4*opposite+3]);
        shell.Encode(body,pixels.data());
        assert(inward(centre)>10. && inward(centre)<(128-settled[4*centre+1])*side/4.);
        Grid quick=body,slow=body;
        for(int n=0;n<8;n++) quick.Advance(1./120.);
        for(int n=0;n<2;n++) slow.Advance(1./30.);
        for(int n=0;n<4;n++) body.Advance(1./60.);
        assert(body.Offset(centre).y==quick.Offset(centre).y && body.Offset(centre).y==slow.Offset(centre).y);
        assert(body.Offset(centre).y*side<-.1 && !body.Offset(opposite).y);
        body.Advance(.31);
        assert(std::abs(body.Offset(centre).y)<.05f);
        body.Advance(.08);
        assert(!body.Active() && body.Offset(centre).y==0);
        shell.Encode(body,pixels.data());
        assert(pixels==settled);
        assert(!body.Strike(dent.data,dent.data));
        vehicle.Dent({1.,0.},.21,Car::ContactPatch({HalfLengthCm[model]*.01,0.},.56,.86,.65));
        history.Update(vehicle,.43);
        const CoachWear::Surface again(vehicle,history,model,nullptr,0.f);
        assert(body.Strike(dent.data,again.data));
        const int nose=Grid::Index(Grid::X/2+int(std::round(HalfLengthCm[model]/Grid::Spacing)),Grid::Y/2,8);
        shell.Form(vehicle,again);
        shell.Encode(Grid{},pixels.data());
        assert((128-pixels[4*nose+2])/4.>12.);
        const int hood=nose-5+3*Grid::Layer;
        assert((pixels[4*hood]-128)/4.>5.);
        assert(body.Offset(nose).x>1. && body.Offset(nose).y<0. && !body.Offset(centre).y);
        body.Reset();
        assert(!body.Active() && body.Offset(nose).x==0);
        assert(body.Strike(rest,again.data));
        assert(!body.Advance(0.) && body.Offset(centre).y==start && body.Offset(nose).x>1.);
        assert(!body.Strike(again.data,again.data));
        assert(body.Advance(.05) && body.Offset(centre).y*side<0. && body.Offset(nose).x<0.);
        assert(body.Advance(1.) && !body.Active());
        body.Encode(pixels.data());
        assert(pixels[4*centre+1]==128 && pixels[4*nose+2]==128);
        // Fill the shader's six high-frequency contact slots, then strike
        // the tail. Its shape must survive rebuilding the whole surface.
        for(int i=0;i<4;++i)
            vehicle.Dent({0.,-side},.3,Car::ContactPatch({i*.55-.8,-width*side},.56,.35,0.));
        vehicle.Dent({-1.,0.},.27,Car::ContactPatch({-HalfLengthCm[model]*.01,0.},.56,.6,0.));
        assert(vehicle.impressions[6].depth>4.);
        history.Update(vehicle,.26);
        const CoachWear::Surface battered(vehicle,history,model,nullptr,0.f);
        shell.Form(vehicle,battered,&body);
        assert(body.Active() && body.Advance(.6) && !body.Active());
        shell.Form(vehicle,battered,&body);
        assert(!body.Active());
        shell.Encode(body,pixels.data());
        const int tail=nose-2*int(std::round(HalfLengthCm[model]/Grid::Spacing));
        assert(pixels[4*tail+2]>168 && pixels[4*nose+2]<88 && inward(centre)>7.);
        assert(inward(opposite)<-5.);
        vehicle.Repair();
        history.Update(vehicle,1.);
        shell.Form(vehicle,CoachWear::Surface(vehicle,history,model,nullptr,0.f));
        assert(!shell.Loaded());
    }
    std::printf("Elastic panels PASS: %d bodies, door and nose, rebound, 30/60/120 Hz, map encoding, repair\n",BodyCount);
}
int main()
{
    ElasticPanels();
    WreckTimeline();
    TyreForces();
    CrashClearance();
    ContactResponse();
    BodyWear();
    RamGeometry();
    RollingContact();
    WreckGlide();
    std::setvbuf(stdout,nullptr,_IONBF,0);
    Boxes(); MeasuredContact(); Boundary(); RailPressure(); Scene(0); Scene(2); CrashDynamics(); Traffic(); Wrecks(); Strikes();
}
