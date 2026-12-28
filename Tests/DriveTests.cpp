#include "../Source/RivWay/PadLayout.h"
#include "../Source/RivWay/DrivePair.h"
#include "../Source/RivWay/TunnelGeometry.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;

void DriveTo(Car& car,Point target,int route,double& distance)
{
    int frames=0;
    while((target-Point{car.x,car.y}).length()>4)
    {
        const Point before{car.x,car.y};
        const double delta=std::remainder((target-before).heading()-car.heading,2*Pi);
        car.Update(1./60,car.speed<12,(delta>.025)-(delta<-.025),car.speed>13);
        const Point pos{car.x,car.y};
        if(car.contact || (pos-before).length()>=.28)
            std::printf("Blocked on route %d at (%.1f, %.1f), target (%.1f, %.1f), speed %.2f\n",
                route,Plan(before).x,Plan(before).y,Plan(target).x,Plan(target).y,car.speed);
        assert(!car.contact && (pos-before).length()<.28);
        distance+=(pos-before).length();
        if(++frames>180) { assert(false && "Route blocked"); return; }
    }
}

// A through driver can return to the same road using two successive loops
// and the underpass, with no reset or change of layer at the crossing.
void TestTurnaround(double east)
{
    Car car{CityHub.x,CityHub.y+east*DeckOffset,east>0 ? 0. : Pi};
    car.mainRoad=true;
    double distance=0;
    auto straight=[&](Point to) {
        const Point start{car.x,car.y};
        const int n=int(std::ceil((to-start).length()/10));
        for(int i=1;i<=n;++i) DriveTo(car,start+(to-start)*(double(i)/n),-1,distance);
    };
    const auto entry=CityHub+Point{east*9*Scale,east*DeckOffset};
    straight(entry);
    const auto& roads=Roads();
    for(const auto& s:roads)
        if(s.kind==RoadKind::Ramp && (s.a.x-CityHub.x)*east>0 && (s.b.y-CityHub.y)*east>0)
            DriveTo(car,s.b,s.route,distance);
    straight(CityHub+Point{east*DeckOffset,0});
    assert(!car.mainRoad);
    straight(CityHub+Point{east*DeckOffset,-east*9*Scale});
    for(auto it=roads.rbegin();it!=roads.rend();++it)
        if(it->kind==RoadKind::Ramp && (it->a.x-CityHub.x)*east>0 && (it->b.y-CityHub.y)*east<0)
            DriveTo(car,it->a,it->route,distance);
    straight(CityHub-Point{0,east*DeckOffset});
    assert(car.mainRoad && std::cos(car.heading)*east<-.95 && distance>1450);
    std::printf("PASS: %.0f m U-turn over both levels of the interchange\n",distance);
}

void TestSharedDeck()
{
    for(double side:{-1.,1.})
    {
        Car car{CityHub.x-110*side,CityHub.y-side*DeckOffset,
            Point{110*side,side*DeckOffset}.heading()};
        car.mainRoad=true;
        double distance=0;
        for(int i=-10;i<=11;++i)
            DriveTo(car,CityHub+Point{10.*i*side,i*side*DeckOffset/11},-1,distance);
        assert(car.mainRoad && distance>215 && (car.y-CityHub.y)*side>14);
        Car nose{CityHub.x+side*(SharedSpan*Scale-4),CityHub.y,side>0?0.:Pi,20};
        nose.mainRoad=true;
        nose.Update(.2,1,0,false);
        assert(nose.contact && nose.speed==0 && std::abs(nose.x-CityHub.x)<SharedSpan*Scale);
    }
    int joined=0;
    for(const auto& s:Roads())
    {
        if(!s.sharedDeck()) continue;
        const int inner=s.a.y>CityHub.y?-1:1;
        for(bool end:{false,true})
        {
            assert(std::abs(s.edge(inner,end).y-CityHub.y)<.001);
            assert(std::abs(std::abs(s.edge(-inner,end).y-CityHub.y)-SharedDeckHalf)<.001);
        }
        ++joined;
    }
    assert(joined>0);
    std::puts("PASS: continuous deck, both diagonal lane changes");
}

// Drive each route end to end using throttle, brakes and steering, including
// the last bend back into the first point of the coastal loop.
void TestRoutes()
{
    Car car;
    int route=-1;
    double distance=0;
    for(const auto& s:Roads())
    {
        if(route!=s.route)
        {
            route=s.route;
            car=Car{s.a.x,s.a.y,s.dir.heading()};
            car.mainRoad=s.main();
        }
        DriveTo(car,s.b,route,distance);
    }
    std::printf("PASS: %d routes, %.1f m driven without contact or teleportation\n",route+1,distance);
}

int main()
{
    double tunnels[7]{}, climbing=0, circles=0, bridges=0;
    int entrances=0;
    const Point circle=MapPosition(504,256);
    std::setvbuf(stdout,nullptr,_IONBF,0);
    unsigned barriers=0, wheels=0, junctions=0;
    double km=0, bottom=10000, summit=0, grade=0;
    const auto junction=MapPosition(502,473);
    Point closedSide{};
    for(const auto& s:Roads())
    {
        km+=s.length/1000;
        bottom=std::min(bottom,Elevation(s.a));
        summit=std::max(summit,Elevation(s.a));
        grade=std::max(grade,std::abs(Gradient(s.a,s.main()).dot(s.dir)));
        assert((s.b-s.a).length()>0);
        if(s.tunnel()) tunnels[s.tunnel()]+=s.length;
        if(s.kind==RoadKind::Pass) climbing+=std::abs(Elevation(s.b)-Elevation(s.a));
        if(s.kind==RoadKind::Ramp)
        {
            assert(Surface(s.a,true)-Elevation(s.a)>20);
            assert(std::abs(Gradient(s.a,true).dot(s.dir.normal()))<.055);
        }
        if(s.kind==RoadKind::Circle)
        {
            circles+=s.length;
            if((s.a-circle).length()<155 && Nearest(s.a,s.route).distance<.01) ++entrances;
        }
        if(s.bridge()) bridges+=s.length;
        if(s.route==1 && (s.a-junction).length()<.001)
        {
            const Point offset=s.leftJoin*s.startWidth;
            closedSide=junction+(offset.y<0 ? offset : offset*(-1));
        }
        for(double side:{-1.,0.,1.})
        {
            const auto p=s.a+s.leftJoin*(s.startWidth*side);
            assert(Ground(p)<Elevation(p) && Elevation(p)>SeaLevel);
            if(s.kind==RoadKind::Pass) assert(Ground(p)<Surface(p,false));
        }
        assert(s.leftJoin.length()<1.1 && s.rightJoin.length()<1.1);
        if(Nearest(s.a,s.route).distance<1e-5) ++junctions;
        assert(Pose::Pack(Car{s.a.x,s.a.y}).Valid());
    }

    std::printf("PASS: %.0f m relief, maximum grade %.1f%%\n",summit-bottom,grade*100);
    std::printf("PASS: pass elevation changes %.0f m, circles %.0f m, bridges %.0f m, tunnels %.0f %.0f %.0f %.0f %.0f %.0f m\n",
        climbing,circles,bridges,tunnels[1],tunnels[2],tunnels[3],tunnels[4],tunnels[5],tunnels[6]);
    assert(km>205 && junctions>=90 && summit-bottom>850 && grade<.23);
    assert(climbing>470 && circles>4200 && bridges>4800);
    assert(entrances==5 && Nearest(circle).distance>125);
    const auto farm=Nearest(MapPosition(1365,612.8));
    assert(farm.main() && farm.halfWidth>=HighwayHalf);
    assert(Nearest(farm.centre,farm.segment->route).distance>100);
    const auto coast=Nearest(MapPosition(527,112));
    assert(coast.segment->route==0 && coast.main() && coast.halfWidth>=HighwayHalf);
    assert(Nearest(coast.centre,0).distance>145);
    for(double x:{-DeckOffset,DeckOffset})
    for(double y:{-DeckOffset,DeckOffset})
    {
        const Point crossing=CityHub+Point{x,y};
        const auto high=DrivingRoad(crossing,true),low=DrivingRoad(crossing,false);
        assert(high.segment->sharedDeck() && high.halfWidth==SharedDeckHalf);
        assert(high.centre.y==CityHub.y && std::abs(high.distance-DeckOffset)<.01);
        assert(low.distance<.01 && low.segment->kind==RoadKind::LowerDeck);
        assert(LowerRise(crossing)>22 && DeckRise(crossing)>34);
    }
    assert(Elevation(PassSummit)>975 && climbing>1200);
    const auto west=Nearest(MapPosition(47,474));
    assert(west.segment->route==0 && west.main() && west.halfWidth>=HighwayHalf);
    assert(Nearest(west.centre,0).distance>230);
    for(auto p:{MapPosition(69,470),MapPosition(92,497),MapPosition(117,479)})
        assert(Nearest(p,Nearest(p).segment->route).distance<.01);
    assert(Nearest(MapPosition(104.5,488)).segment->tunnel()==6);
    assert(TunnelHills().size()==6);
    for(int i=1;i<=6;++i) assert(tunnels[i]>200);
    int riverBanks=0;
    for(const auto& hill:TunnelHills())
    {
        const auto mid=(hill.entrance+hill.exit)*.5;
        assert(TunnelRelief(mid)>80);
        // Ground is the valley floor. The actual roof over the road is
        // generated separately, including where the river cuts the ridge.
        const auto& bore=*Nearest(mid).segment;
        assert(bore.tunnel());
        const auto crown=Bores::SurveyRing(bore,false,false,Bores::Slices/2);
        assert(crown.outer.z>crown.inner.z+60.);
        const auto axis=hill.exit-hill.entrance;
        for(double side:{-1.,1.})
        {
            const auto outward=axis.normal()*(side/axis.length());
            auto slope=mid+outward*125.;
            assert(TunnelRelief(slope)>40.);
            if(RiverDistance(slope)<65.)
            {
                // One transect crosses the channel. Check both its bed
                // and the dry bank 75 m farther along the same transect.
                assert(bore.tunnel()==1);
                const double depth=RiverLevel(slope)-Ground(slope);
                assert(depth>1. && depth<18.);
                slope=mid+outward*200.;
                assert(RiverDistance(slope)>100. && Ground(slope)>RiverLevel(slope));
                ++riverBanks;
            }
            assert(Ground(slope)>Elevation(slope)+10);
        }
    }
    assert(riverBanks==1);
    for(auto p:Overpasses)
    {
        const auto deck=DrivingRoad(p,true), under=DrivingRoad(p,false);
        assert(deck.main() && !under.main() && deck.distance<.01 && under.distance<.01);
        assert(Surface(p,true)-Elevation(p)>15);
        Car car{p.x,p.y,deck.dir.heading()};
        car.mainRoad=true;
        assert(Pose::Pack(car).Unpack().mainRoad);
        car.ResetToRoad();
        assert(car.mainRoad);
    }
    for(int i=0;i<100;i++)
    {
        const Point p{std::sin(i*21.)*9000,-8000+9500*std::cos(i*105.)};
        double distance=1e30;
        for(const auto& s:Roads()) distance=std::min(distance,(p-s.project(p)).length());
        assert(std::abs(Nearest(p).distance-distance)<1e-6);
    }
    double gap=1e6;
    BuildPad([&](Part p){
        assert(p.length>0 && p.width>0 && p.height>0);
        if(!p.barrier) return;
        ++barriers;
        const Point axis{std::cos(p.yaw*Pi/180),std::sin(p.yaw*Pi/180)};
        const Point delta=closedSide-Point{p.x,p.y};
        const double radius=p.length*.5*std::cos(p.pitch*Pi/180);
        gap=std::min(gap,(delta-axis*Limit(delta.dot(axis),-radius,radius)).length());
        for(double t:{-.5,0.,.5})
        {
            const Point sample=Point{p.x,p.y}+axis*(t*p.length*std::cos(p.pitch*Pi/180));
            const bool upper=p.z-Surface({p.x,p.y},false)>DeckRise({p.x,p.y})*.5;
            const auto hit=DrivingRoad(sample,upper);
            // The closest centre line may belong to a narrower arm at a junction.
            const auto* bay=ServiceAt(*hit.segment);
            const auto* apron=DrivewayAt(*hit.segment);
            const double limit=hit.segment->kind==RoadKind::Flyover ? SharedDeckHalf+.4 :
                apron ? hit.halfWidth+apron->Extra(apron->Along(sample))+.4 :
                std::max(HighwayHalf+3,hit.halfWidth+MarginAt(hit,sample)+.41)+(bay ? ServiceBay::Width : 0);
            Point outward;
            if(Clearance(hit,sample,outward)>=.4 || hit.distance>=limit)
                std::printf("Rail at %.3f %.3f, route %d distance %.2f width %.2f\n",
                    sample.x-CityHub.x,sample.y-CityHub.y,hit.segment->route,hit.distance,hit.halfWidth);
            assert(Clearance(hit,sample,outward)<.4 && hit.distance<limit);
        }
    });
    BuildCar([&](Part p){
        assert(p.hub>=0 && p.hub<4);
        if(p.rgb==0x142029) {
            assert(p.length==WheelRadius*2);
            wheels |= 1u<<p.hub;
        }
    });
    assert(barriers>Roads().size() && wheels==15 && gap<.1);
    std::printf("PASS: %.2f km, %u barriers clear of intersections, 4 wheels\n",km,barriers);
    assert(Ground(Lake)<LakeLevel-10);
    const auto lakeDeck=MapPosition(421,191);
    assert(Nearest(lakeDeck).segment->kind==RoadKind::LakeBridge && Ground(lakeDeck)<LakeLevel);
    assert(Elevation(lakeDeck)-LakeLevel>15);
    TestSharedDeck();
    TestTurnaround(1);
    TestTurnaround(-1);
    TestRoutes();
    assert(TestPair());
    Car demo;
    for(int f=0; f<150; ++f)
        demo.Update(1./60, f<90, f>=45 && f<90, f>=90);
    assert(demo.speed==0 && demo.x > -30 && demo.y > .1);
    std::printf("Expected position after engine test: x=%.2f y=%.2f\n",demo.x,demo.y);

    Car a,b;
    Tuning tune;
    tune.top=36;
    for(int f=0;f<180;f++) a.Update(1./60,1,0,false,tune);
    assert(a.speed==10 && a.x>-20);
    for(int f=0;f<60;f++) a.Update(1./60,0,0,true);
    assert(a.speed==0);
    for(int f=0;f<60;f++) b.Update(1./60,-1,1,false);
    assert(b.x<-34 && b.speed<0 && b.heading<0);
    a=b=Car{};
    tune.drift=0;
    a.Update(.25,1,1,false,tune);
    b.Update(.25,1,1,false);
    assert(a.slip==0 && b.slip<0 && b.y<a.y);

    a=Car{0,0,Pi*.5,80};
    a.Update(.25,1,0,false);
    assert(a.contact && a.y<=HighwayHalf-2 && a.speed==0);
    a.Update(.1,-1,0,false);
    assert(!a.contact && a.speed<0);
    a=Car{0,9.9,.18,40};
    a.Update(.05,1,0,false);
    assert(a.contact && std::abs(a.heading-.18)<.05 && a.speed>34 && a.x>1.8 && a.y>9);
    // A guardrail scrape and a small jump never trigger full recovery.
    assert(!FarFromRoad(Nearest({0,8}),Elevation({0,0})+6));
    assert(!FarFromRoad(Nearest({0,25}),Elevation({0,0})));
    assert(FarFromRoad(Nearest({0,30}),Elevation({0,0})));
    assert(FarFromRoad(Nearest({0,2}),Elevation({0,0})-13));
    a=Car{280,-18200,Pi,48,.2,1,true,.6};
    const auto dest=Nearest({a.x,a.y});
    a.Update(.016,0,0,false);
    assert(a.x==dest.centre.x && a.y==dest.centre.y && a.y<-800);
    assert(a.speed==0 && !a.contact && a.slip==0 && std::cos(a.heading)<0);
    const Point top=MapPosition(320,288);
    const auto peak=Nearest(top);
    a=Car{peak.centre.x+2,peak.centre.y+2,peak.dir.heading()+.1,31};
    const auto here=Nearest({a.x,a.y});
    a.ResetToRoad();
    assert(a.x==here.centre.x && a.y==here.centre.y && a.speed==0 && Elevation({a.x,a.y})>500);
    assert(std::abs(std::sin(a.heading-here.dir.heading()))<1e-6);
    Pair host(12,true);
    a=Car{top.x+3,top.y-2,0,50};
    const auto local=Nearest({a.x,a.y});
    host.Step(a,{1,0,false,true},.016);
    assert(a.x==local.centre.x && a.y==local.centre.y && a.speed==0);
    a=Car{-30,0,0,15}; b=Car{-30,0,Pi,15};
    a.Update(.25,0,0,false); b.Update(.25,0,0,false);
    assert(b.speed>a.speed);
    a=Car{0,0,0,55};
    a.Update(.2,1,1,false);
    assert(a.heading>0 && a.heading<.06 && a.lateralG>0);
    a=b=Car{};
    for(int i=0;i<90;++i) a.Update(1./30,1,-1,false);
    for(int i=0;i<360;++i) b.Update(1./120,1,-1,false);
    assert(std::abs(a.x-b.x)<1e-6 && std::abs(a.y-b.y)<1e-6);
    for(int i=0;i<5000;++i)
    {
        a.Update(1./60,(i/310)%2 ? 1 : -1,(i/137)%3-1,false);
        assert(Nearest({a.x,a.y}).distance<HighwayHalf+2.4);
    }
    std::puts("PASS: host/guest, tuning, drift, steering, edge, recovery, junction, 30/120 Hz");
}
