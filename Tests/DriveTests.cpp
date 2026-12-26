#include "../Source/RivWay/PadLayout.h"
#include "../Source/RivWay/DrivePair.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;

// Drive each route end to end using only throttle and steering, including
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
        }
        int frames=0;
        while((s.b-Point{car.x,car.y}).length()>4)
        {
            const Point before{car.x,car.y};
            const double delta=std::remainder((s.b-before).heading()-car.heading,2*Pi);
            car.Update(1./60,car.speed<12,(delta>.025)-(delta<-.025),false);
            const Point pos{car.x,car.y};
            assert(!car.contact && (pos-before).length()<.21);
            distance+=(pos-before).length();
            if(++frames>180) { assert(false && "Route blocked"); return; }
        }
    }
    std::printf("PASS: %d routes, %.1f m driven without contact or teleportation\n",route+1,distance);
}

int main()
{
    unsigned barriers=0, wheels=0, junctions=0;
    double km=0;
    for(const auto& s:Roads())
    {
        km+=s.length/1000;
        assert((s.b-s.a).length()>0);
        assert(s.leftJoin.length()<1.1 && s.rightJoin.length()<1.1);
        if(Nearest(s.a,s.route).distance<1e-5) ++junctions;
        assert(Pose::Pack(Car{s.a.x,s.a.y}).Valid());
    }
    assert(km>9 && junctions>=30);
    BuildPad([&](Part p){
        assert(p.length>0 && p.width>0 && p.height>0);
        if(!p.barrier) return;
        ++barriers;
        const Point axis{std::cos(p.yaw*Pi/180),std::sin(p.yaw*Pi/180)};
        for(double t:{-.5,0.,.5})
        {
            const auto hit=Nearest(Point{p.x,p.y}+axis*(t*p.length));
            assert(hit.distance>RoadHalf-.35 && hit.distance<RoadHalf+1);
        }
    });
    BuildCar([&](Part p){
        assert(p.hub>=0 && p.hub<4);
        if(p.rgb==0x142029) {
            assert(p.length==WheelRadius*2);
            wheels |= 1u<<p.hub;
        }
    });
    assert(barriers>Roads().size() && wheels==15);
    std::printf("PASS: %.2f km, %u barriers clear of intersections, 4 wheels\n",km,barriers);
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
    assert(a.contact && a.y<=RoadHalf-2 && a.speed==0);
    a.Update(.1,-1,0,false);
    assert(!a.contact && a.speed<0);
    a=Car{280,-1200,Pi,48,.2,1,true,.6};
    const auto dest=Nearest({a.x,a.y});
    a.Update(.016,0,0,false);
    assert(a.x==dest.centre.x && a.y==dest.centre.y && a.y<-800);
    assert(a.speed==0 && !a.contact && a.slip==0 && std::cos(a.heading)<0);
    a=Car{110,-40,Pi*.5,15};
    for(int f=0;f<150;f++) a.Update(1./60,1,0,false);
    assert(a.y>-10 && a.x>90); // Can join the outer loop from the interior.
    a=b=Car{};
    for(int i=0;i<90;++i) a.Update(1./30,1,-1,false);
    for(int i=0;i<360;++i) b.Update(1./120,1,-1,false);
    assert(std::abs(a.x-b.x)<1e-6 && std::abs(a.y-b.y)<1e-6);
    for(int i=0;i<5000;++i)
    {
        a.Update(1./60,(i/310)%2 ? 1 : -1,(i/137)%3-1,false);
        assert(Nearest({a.x,a.y}).distance<RoadHalf);
    }
    std::puts("PASS: host/guest, tuning, drift, steering, edge, recovery, junction, 30/120 Hz");
}
