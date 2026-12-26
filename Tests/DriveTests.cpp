#include "../Source/RivWay/PadLayout.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;
int main()
{
    unsigned surfaces=0, cones=0, wheels=0, checkers=0;
    BuildPad([&](Part p){
        assert(p.length>0 && p.width>0 && p.height>0);
        if(p.rgb==0x505b63) {
            ++surfaces;
            assert(p.length==100 && p.width==100 && p.z+p.height*.5==0);
        }
        if(p.kind==2 && p.rgb==0xf65920) ++cones;
        if(p.width==.5 && p.length==.5) ++checkers;
    });
    BuildCar([&](Part p){
        assert(p.hub>=-1 && p.hub<4);
        if(p.hub>=0 && p.rgb==0x142029) {
            assert(p.length==WheelRadius*2);
            wheels |= 1u<<p.hub;
        }
    });
    assert(surfaces==1 && cones==14 && checkers==28 && wheels==15);
    std::puts("PASS: 100 x 100 m, 14 cones, 28 start tiles, 4 wheels");
    Car demo;
    for(int f=0; f<150; ++f)
        demo.Update(1./60, f<90, f>=45 && f<90, f>=90);
    assert(demo.speed==0 && demo.x > -30 && demo.y > .1);
    std::printf("Expected position after engine test: x=%.2f y=%.2f\n",demo.x,demo.y);
    Car a, b;
    for (int i=0; i<60; ++i) a.Update(1./60,1,0,false);
    assert(a.x > -31.1 && a.x < -30.9 && std::abs(a.speed-6.) < 0.001);
    for (int i=0; i<60; ++i) a.Update(1./60,1,1,true);
    assert(a.speed == 0);
    for (int i=0; i<120; ++i) b.Update(1./60,-1,1,false);
    assert(b.x < -34 && b.speed < 0 && b.heading < 0);
    a = Car{};
    for (int i=0; i<1200; ++i) a.Update(1./60,1,0,false);
    assert(a.contact && a.x <= 48 && a.speed == 0);
    a.Update(0.1,-1,0,false);
    assert(!a.contact && a.speed < 0);
    a = b = Car{};
    for (int i=0;i<90;++i) a.Update(1./30,1,-1,false);
    for (int i=0;i<360;++i) b.Update(1./120,1,-1,false);
    assert(std::abs(a.x-b.x) < 1e-6 && std::abs(a.y-b.y)<1e-6 && a.y<0);
    for (int i=0;i<30000;++i)
    {
        a.Update(1./60, (i/310)%2 ? 1 : -1, (i/137)%3-1, false);
        const double c=std::abs(std::cos(a.heading)), s=std::abs(std::sin(a.heading));
        assert(std::abs(a.x)+2*c+.96*s<=50 && std::abs(a.y)+2*s+.96*c<=50);
    }
    std::puts("PASS: throttle, brake, reverse, steering, border, recovery, 30/120 Hz, 30000 bounds checks");
}
