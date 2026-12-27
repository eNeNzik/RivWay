#include "../Source/RivWay/Garage.h"
#include <cassert>
#include <cstdio>

using namespace RivWay;

int main()
{
    static_assert(CarCount==10);
    Profile p;
    assert(p.Current().owned && p.selected==0);
    for(int i=1;i<CarCount;++i) assert(!p.cars[i].owned);
    assert(!p.Select(9) && p.bank==25000 && p.selected==0);
    assert(!p.Select(-1) && !p.Select(CarCount));
    assert(!p.Select(8) && p.bank==25000 && p.selected==0);
    assert(p.Select(2) && p.bank==7000 && p.Select(2) && p.bank==7000);
    assert(p.Improve(1) && p.Current().levels[1]==1 && p.bank==5500);
    assert(!p.Improve(6) && !p.Research(7));
    assert(!p.Current().Equip(1,Gadget::Emp) && p.Research(2) && p.bank==3000);
    assert(p.Current().Equip(1,Gadget::Emp) && p.Current().Equip(0,Gadget::Emp));
    assert(p.Current().slots[1]==Gadget::Pulse && !p.Research(2));
    assert(p.Select(0) && p.Current().levels[1]==0 && p.Current().tech[2]==0);
    p=Profile();
    p.bank=5000000;
    for(int i=0;i<CarCount;++i)
    {
        assert(p.Select(i));
        const auto spec=p.Specs();
        // Use the flat lake bridge to isolate the launch from the grade.
        const Point start=MapPosition(421,191);
        Car car{start.x,start.y};
        double secs=0;
        while(car.speed*3.6<100 && secs<7)
        {
            car.Update(1./120,1,0,false,spec.tune);
            secs+=1./120;
        }
        std::printf("%-12s %.2f s   %g km/h\n",Fleet[i].mesh,secs,spec.top);
        std::fflush(stdout);
        assert(std::abs(secs-spec.sprint)<.012);
        car={start.x,start.y,0,100./3.6};
        for(int j=0;j<480 && car.speed>0;++j) car.Update(1./120,0,0,true,spec.tune);
        assert(std::abs(car.x-start.x-spec.stop)<.16);
        assert(std::abs(spec.tune.lateral*(12.8-.032*spec.tune.drift)-spec.handling*9.81)<.001);
        assert(spec.armour>=260);
        double speed=0;
        for(int j=0;j<120*85;++j)
            speed=Approach(speed,spec.top/3.6,spec.tune.Thrust(speed)/120);
        assert(std::abs(speed*3.6-spec.top)<.001);
        for(int part=0;part<StatCount;++part)
        {
            for(int level=1;level<=MaxLevel;++level)
            {
                const Performance before=p.Specs();
                const int cash=p.bank,price=p.Current().Price(part);
                assert(p.Improve(part) && cash-p.bank==price && price>0);
                const auto after=p.Specs();
                for(int j=0;j<StatCount;++j)
                {
                    if(j!=part) assert(before.Stat(j)==after.Stat(j));
                    else assert(before.Bar(j)<after.Bar(j));
                }
                assert(after.tune.brake>=before.tune.brake && after.tune.lateral>=before.tune.lateral);
            }
            const int cash=p.bank;
            assert(!p.Improve(part) && p.bank==cash);
        }
        assert(p.Specs().tune.acceleration>spec.tune.acceleration);
    }
    std::puts("PASS: 10 cars, 300 upgrades, equipment, purchase limits, launch and limiter");
}
