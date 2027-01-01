#include "../Source/RivWay/RoadSession.h"
#include <cassert>
#include <cstdio>

using namespace RivWay;

static void GlancingContacts()
{
    using namespace RoadsideContact;
    int brushes=0;
    for(int hz:{30,60,120}) for(double sign:{-1.,1.}) for(double dir:{-1.,1.})
    {
        // A post just clips a corner of the car as the side sweeps past.
        // The bevel can move by a metre along the road in this step, but
        // only 6 mm must be resolved across it. Check reverse travel too.
        const Point travel{dir,0.};
        const Chassis chassis{0,false};
        const auto& hull=Body::Outline(chassis,.836);
        const auto tip=hull.outline[dir>0 ? 3 : 4];
        const Point move=travel*(60./hz);
        const Point end=move*.5-Point{tip.x,0.};
        for(auto kind:{PartKind::Post,PartKind::Barrel,PartKind::Rail,PartKind::Wall,
                       PartKind::Curb,PartKind::Bank,PartKind::Divider,PartKind::Column})
        {
            const Solid object{{0.,sign*(hull.reach[4]+.11-.006)},{1.,0.},.11,.11,.836,false,kind};
            auto hit=Against(object,hull,end,move,{1.,0.});
            assert(hit);
            const bool brush=hit.SlideAlong(end,{1.,0.},travel,chassis);
            assert(std::abs(hit.depth-.006)<1.e-6 && hit.normal.y*sign>.999);
            Car car{end.x,end.y,0.,dir*60.};
            car.Scrape(hit.normal,1./hz,false,{},brush);
            assert(car.contact && !car.railSpeed && !car.impactTime && !car.yawRate);
            assert(dir*car.speed>59. && dir*car.speed<60. && std::abs(car.slip)<.001);
            ++brushes;
        }
        Car creeping{0.,0.,0.,.12*dir};
        creeping.Scrape({dir*.96,sign*.28},1./hz);
        assert(!creeping.railSpeed && std::abs(creeping.slip)<.001 && dir*creeping.speed>=0.);
    }
    std::printf("Grazing contact PASS: %d bumper, post, rail and boundary sweeps\n",brushes);
}

static void ResolveOverlap()
{
    using namespace RoadsideContact;
    // Existing penetration must ease out of the nearest face, without
    // gaining velocity. New travel into that face is always blocked.
    for(const auto& wall:World().blocks)
    {
        if(wall.kind!=PartKind::Rail || wall.length<4.) continue;
        const auto n=wall.axis.normal(),face=wall.middle-n*wall.width;
        const auto& hull=Body::Outline({},wall.height);
        const auto overlap=face-n*(hull.reach[4]-.16);
        const auto start=Find(overlap,overlap,wall.axis,{},wall.upper);
        if(!start || start.surface!=&wall || start.normal.dot(n)<.999) continue;
        for(int hz:{30,60,120})
        {
            Car c{overlap.x,overlap.y,wall.axis.heading()};
            c.mainRoad=wall.upper;
            for(int i=0;i<hz/3;++i)
            {
                const Point before{c.x,c.y};
                c.Confine(1./hz,{}, {},false);
                const auto shift=before-Point{c.x,c.y};
                assert(shift.length()<=1.51/hz && shift.dot(n)>-1.e-8);
                assert(c.speed==0. && !c.railSpeed && !c.impactTime);
            }
            assert(std::abs((face-Point{c.x,c.y}).dot(n)-hull.reach[4])<.0001);
        }
        const auto end=face-n*(hull.reach[0]-.55);
        Car strike{end.x,end.y,n.heading(),84.};
        strike.mainRoad=wall.upper;
        strike.Confine(1./120,{},n*.7,false);
        assert(strike.railSpeed>83. && !strike.speed);
        assert((face-Point{strike.x,strike.y}).dot(n)>=hull.reach[0]-1.e-6);
        return;
    }
    assert(false && "No isolated rail for overlap regression");
}

// Use the actual pedals and steering from the start of the slip road to
// the merge. A trigger-only test would miss a blocked entrance or exit.
static void DriveThrough(const RoadStop& stop,int side,int hz)
{
    const auto& bay=*stop.bay;
    Car car;
    stop.lane.Ahead(-side*118).Place(car,2.4);
    if(side<0) car.heading=std::remainder(car.heading+Pi,2*Pi);
    car.speed=15;
    RoadSession session;
    session.Begin(0,car,true);
    for(auto& b:session.bots) { b.active=false; b.retired=40; }
    const auto tune=session.profile.Specs().tune;
    session.health=50; session.nitro=0; session.ammo={0,0};
    bool serviced=false;
    for(int j=0;j<24*hz;++j)
    {
        const Point p{car.x,car.y};
        const double s=side*bay.Along(p);
        if(s>112)
        {
            assert(serviced && std::abs((p-stop.lane.Ahead(side*s).Centre()).dot(bay.forward.normal()))<bay.edge);
            return;
        }
        const double ahead=s+12;
        const double offset=2.4+(bay.edge+3.6)*Smooth((105-std::abs(ahead))/70);
        const Point goal=stop.lane.Ahead(side*ahead).At(offset);
        const double error=std::remainder((goal-p).heading()-car.Course(),2*Pi);
        session.Drive(car,1./hz,car.speed<15.,Limit(3.7*error,-1.,1.),false,false,tune);
        assert(!car.contact && !session.crash.Active());
        serviced|=session.health>100 && session.ammo[0]==0 && session.nitro>0 && std::abs(s)<9;
    }
    assert(false && "did not merge back onto the main road");
}

int main()
{
    GlancingContacts();
    ResolveOverlap();
    Car c;
    int garages=0,service=0;
    for(const auto& stop:Roadside())
    {
        const auto l=stop.lane;
        const auto p=l.Centre();
        const auto dir=l.Dir();
        const auto right=dir.normal();
        const auto q=Plan(p);
        double dist=1e9;
        for(const auto& other:Roadside())
            if(&other!=&stop) dist=std::min(dist,(stop.Centre()-other.Centre()).length());
        std::printf("Stop %2d at %4.0f %4.0f  nearest %.0f m  tunnel=%d\n",stop.garage,q.x,q.y,dist,int(l.Road().tunnel()));
        l.Place(c,2.5);
        if(stop.garage>=0)
        {
            assert(NearbyGarage(c)==stop.garage);
            ++garages;
        }
        else
        {
            assert(dist>=410 && !l.Road().tunnel() && NearbyGarage(c)==-1);
            const auto& bay=*stop.bay;
            assert(!l.Road().bridge() && (p-stop.Centre()).length()>12);
            for(int sign:{-1,1})
            {
                for(int hz:{30,60,120}) DriveThrough(stop,sign,hz);
                // Both directions, full width of the through lanes. Passing on
                // the main road must never confer a repair through the fence.
                for(double side:{-5.,0.,5.,bay.edge-1.5})
                {
                    const auto at=bay.At(18*sign,side);
                    c.x=at.x; c.y=at.y;
                    assert(!stop.Entered(bay.At(-18*sign,side),c));
                }
                for(double d=-110;d<=110;d+=.5)
                {
                    auto approach=l.Ahead(d*sign);
                    const auto lateral=2.4+(bay.edge+3.6)*Smooth((105-std::abs(d))/70);
                    approach.Place(c,lateral);
                    if(sign<0) c.heading=std::remainder(c.heading+Pi,2*Pi);
                    c.speed=25; c.contact=false;
                    c.Confine(.01);
                    assert(!c.contact && !approach.Road().bridge() && !approach.Road().tunnel());
                }
                // A car driving sideways into the divider stops on its side.
                const auto near=bay.Fence(14.)+bay.forward.normal()*sign*2.15;
                c={near.x,near.y,bay.forward.heading()-sign*Pi/2,30};
                c.mainRoad=l.Road().main();
                c.Confine(.01);
                assert(c.contact && c.railSpeed>25 && c.speed<.1);
                auto a=bay.Pump()-bay.forward*(sign*15),b=bay.Pump()+bay.forward*(sign*15);
                RoadSession s;
                c={a.x,a.y,bay.forward.heading(),61}; c.mainRoad=l.Road().main();
                s.Begin(0,c,true);
                s.health=40; s.ammo={0,0}; s.nitro=0; s.disabled=3;
                c.x=b.x; c.y=b.y;
                s.Tick(1./60,c);
                assert(s.health==s.profile.Specs().armour && s.nitro==s.profile.Specs().nitro);
                assert(s.ammo[0]==0 && !s.disabled && s.notice==Notice::Repaired);
                s.health=100; s.ammo[0]=0;
                c.x=a.x; c.y=a.y;
                s.Tick(1./60,c);
                assert(s.health<=100 && !s.ammo[0] && s.ServiceWait()>11);
            }
            ++service;
        }
        for(double side:{-15.,-13.9,0.,13.9,15.})
        {
            const auto from=p+right*side-dir*19, to=p+right*side+dir*19;
            c.x=to.x; c.y=to.y;
            assert(PassedPoint(from,c,l,14)==(std::abs(side)<=14));
        }
        c.x=p.x; c.y=p.y;
        assert(!PassedPoint(p,c,l,14) && !PassedPoint(p+dir*55,c,l,14));
    }
    assert(garages==GarageCount && service==StationCount);
    int starts=0;
    for(int i=0;i<EventCount;++i)
    {
        const auto& e=Events[i];
        if(e.kind==Event::Cruise) continue;
        const auto& line=StartLine(i);
        RoadSession s;
        s.profile.ChangeCareer(e.Police());
        for(int direction:{-1,1})
        {
            auto approach=line.Ahead(18*direction);
            if(direction==1) approach.Reverse();
            approach.Place(c,2.1);
            assert(s.NearbyEvent(c,80)==i && NearbyGarage(c)<0);
        }
        s.Begin(i,c);
        assert(s.phase==Phase::Intro && s.event==i);
        if(e.kind==Event::Race)
        {
            int patrols=0;
            for(const auto& b:s.bots) patrols+=b.active && b.Cop();
            // Two ambient patrols share a solo district. Neither has
            // received an assignment on a clean race start.
            assert(!s.pursuit && patrols==2 && s.ActivePolice()==0);
        }
        if(e.kind==Event::Pursuit) assert(s.pursuit && s.ActivePolice()>=2);
        if(i>=40)
        {
            assert(!line.Road().tunnel() && !line.Road().bridge());
            assert(line.Dir().dot(line.Ahead(35).Dir())>.97);
        }
        ++starts;
    }
    assert(starts==EventTotal(true)+EventTotal(false));
    const auto deck=Lane::From(Nearest(CityHub,-1,false,1),0);
    deck.Place(c,0);
    assert(DeckRise(deck.Centre())>4);
    c.mainRoad=!c.mainRoad;
    assert(!PassedPoint(deck.Centre()-deck.Dir()*2,c,deck,14));
    std::printf("Roadside PASS: %d garages, %d fixed stations, 264 controlled passes, %d starts in both directions, swept radius, bridge, cooldown\n",garages,service,starts);
}
