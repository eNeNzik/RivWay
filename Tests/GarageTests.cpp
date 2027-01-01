#include "../Source/RivWay/Garage.h"
#include <cassert>
#include <cstdio>
#include <string_view>

using namespace RivWay;

int main()
{
    static_assert(ModelsPerCareer==10 && CarCount==20);
    for(int i=0;i<ModelsPerCareer;++i)
    {
        const auto& a=Fleet[i];
        const auto& b=Fleet[i+ModelsPerCareer];
        assert(std::string_view(a.make)==b.make && std::string_view(a.model)!=b.model);
        assert(a.price==b.price && (!i || a.price>Fleet[i-1].price));
        for(int j=0;j<i+ModelsPerCareer;++j)
            assert(std::string_view(Fleet[j].mesh)!=b.mesh);
    }
    for(bool onDuty:{false,true})
    {
        const int first=FirstCar(onDuty),last=GarageCar(onDuty,GarageSize(onDuty)-1);
        int id=first;
        for(int n=0;n<GarageSize(onDuty);++n)
        {
            assert(GarageIndex(onDuty,id)==n && CanDrive(onDuty,id));
            id=BrowseCar(onDuty,id,1);
        }
        assert(BrowseCar(onDuty,first,-1)==first && BrowseCar(onDuty,last,1)==last);
        assert(BrowseCar(onDuty,last,-75)==first && BrowseCar(onDuty,first,50)==last);
        assert(BrowseCar(onDuty,last-1,1)==last && BrowseCar(onDuty,first+1,-1)==first);
    }
    Profile patrol;
    patrol.ChangeCareer(true);
    patrol.bank=10000000;
    for(int slot=0;slot<ModelsPerCareer;++slot)
    {
        const int model=GarageCar(true,slot);
        assert(model==FirstCar(true)+slot && !patrol.Select(slot));
        const int before=patrol.bank;
        assert(patrol.Select(model) && patrol.selected==model && patrol.Current().owned);
        assert(patrol.bank==before-Fleet[model].price && patrol.cars[slot].owned==(slot==0));
    }
    assert(!patrol.Select(CarCount) && !patrol.Select(-1));
    Profile p;
    assert(p.Current().owned && p.selected==0);
    for(int i=0;i<CarCount;++i) assert(p.cars[i].owned==(i%ModelsPerCareer==0));
    assert(!p.Select(9) && p.bank==25000 && p.selected==0);
    assert(!p.Select(-1) && !p.Select(CarCount));
    assert(!p.Select(8) && p.bank==25000 && p.selected==0);
    assert(!p.Select(2));
    p.bank=Fleet[2].price+7000;
    assert(p.Select(2) && p.bank==7000 && p.Select(2) && p.bank==7000);
    assert(p.Improve(1) && p.Current().levels[1]==1 && p.bank==5500);
    assert(!p.Improve(6) && !p.Research(7));
    assert(!p.Current().Equip(1,Gadget::Emp) && !p.Research(2) && !p.Research(0));
    p.ChangeCareer(true);
    assert(p.Research(6) && p.bank==3000 && p.Current().Equip(0,Gadget::Spikes));
    assert(p.Current().slots[1]==Gadget::Pulse && !p.Research(6));
    p.ChangeCareer(false);
    assert(p.Select(0) && p.Current().levels[1]==0 && p.Current().tech[2]==0);
    assert(p.Select(2) && !p.Select(FirstCar(true)));
    p.ChangeCareer(true);
    assert(p.selected==FirstCar(true) && !p.Select(2) && !p.Select(12) && !p.cars[12].owned);
    p.bank=Fleet[12].price+32000;
    assert(p.Select(12) && p.bank==32000 && p.Current().levels[1]==0);
    p.ChangeCareer(false);
    assert(p.selected==2 && p.Current().levels[1]==1);
    p.ChangeCareer(true);
    assert(p.selected==12 && p.Current().levels[1]==0);
    p=Profile();
    p.bank=CarCount*1000000;
    for(int i=0;i<CarCount;++i)
    {
        p.ChangeCareer(i>=ModelsPerCareer);
        assert(p.Select(i));
        const auto spec=p.Specs();
        assert(spec.nitro==Fleet[i].nitro*(InGarage(true,i) ? 1. : .5));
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
                if(part==5) assert(after.nitro==(Fleet[i].nitro+.8*level)*(InGarage(true,i) ? 1. : .5));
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
    std::puts("PASS: 20 cars, 600 upgrades, independent careers, finite browsing, equipment, purchase limits, launch and limiter");
}
