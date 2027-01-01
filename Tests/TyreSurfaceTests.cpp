#include "../Source/RivWay/TyreSurface.h"
#include <cassert>
#include <cstdio>

using namespace RivWay;
using namespace RivWay::WheelFX;

namespace
{
Car Vehicle(Point p,Point forward,bool main,double speed=32.)
{
    Car car;
    car.x=p.x;
    car.y=p.y;
    car.heading=forward.heading();
    car.mainRoad=main;
    car.speed=speed;
    return car;
}

int Count(const Trace& trace,Cover cover)
{
    int count=0;
    for(auto tyre:trace.wheel) count+=tyre.bed==cover;
    return count;
}

void Puddles()
{
    int full=0,drying=0,rings=0;
    for(int i=-60;i<60;++i) for(int j=-56;j<56;++j)
    {
        const Point p{i*.28,j*.23};
        const auto water=Pool(p,1.,0.);
        assert(water>=0 && water<=1. && Pool(p,0.,0.)==0.);
        assert(Pool(p,1.,.12)==0. && Pool(p,1.,.087)<=water);
        assert(water>=Pool(p,.58,0.));
        full+=water>.42;
        Patch wet{p,0.,Cover::Asphalt};
        const auto pool=Drop(wet,1.,1.,.029,.85);
        const auto film=Drop(wet,0.,1.,.029,.85);
        assert(pool.ring>=0. && pool.ring<=water && !film.ring);
        assert(!Drop(wet,1.,0.,.02,.85).crown);
        assert(pool.bead>=film.bead && pool.crown>=film.crown-.005);
        if(water>.42)
        {
            assert(pool.ring>.34 && pool.height>film.height && pool.bead>film.bead);
            ++rings;
        }
        wet.slope=.13;
        assert(!Drop(wet,1.,1.,.05,.85).ring);
        wet.bed=Cover::Gravel;
        wet.slope=0.;
        const auto grit=Drop(wet,1.,1.,.029,.85);
        assert(!grit.ring && !grit.bead && grit.crown>0. && grit.crown<film.crown);
        for(double age:{.0,.016,.041,.092,.153,.171,.172})
        {
            const auto m=Drop({p,0.,Cover::Asphalt},1.,1.,age,1.);
            assert(m.height<=.031 && m.width<=.05 && m.bead<=.036 && m.radius<=.119);
            if(age>=.171) assert(!m.height && !m.crown && !m.bead && m.ring<.001);
        }
        drying+=Pool(p,.58,0.)>.42;
    }
    assert(full>1100 && full<7800 && drying>10 && drying<full);
    int least=99999,most=0;
    for(int hz:{16,30,60,144})
    {
        WaterCrossing tire;
        int bursts=0;
        double rest=0.;
        for(int i=0;i<8*hz;++i)
        {
            Patch road{{-150.+54.*i/hz,18.1},.6,Cover::Asphalt};
            auto wave=tire.Read(road,1.,54.,1./hz,i!=0);
            rest+=1./hz;
            if(!wave.strength) continue;
            assert(i>1 && wave.strength<=1.);
            if(bursts) assert(rest>.16-1./hz);
            assert(Pool(wave.at,1.,0.)>.419 && std::abs(wave.z-.6)<.00001);
            assert(wave.at.x<=road.centre.x+.00001 && wave.at.x>=road.centre.x-54./hz);
            ++bursts;
            rest=0.;
        }
        least=std::min(least,bursts);
        most=std::max(most,bursts);
        for(int i=0;i<500;++i)
        {
            Patch p{{5.+3.*i,9.},.2,Cover::Sand};
            assert(!tire.Read(p,1.,36.,1./hz,true).strength);
            p.bed=Cover::Asphalt;
            assert(!tire.Read(p,1.,36.,1./hz,false).strength);
            assert(!tire.Read(p,1.,0.,1./hz,true).strength);
        }
    }
    assert(least>10 && most-least<=5);
    assert(rings==full && rings>0);
    std::printf("Rain contacts PASS | wet pavement, draining slopes, gravel and ballistic droplets\n");
    std::printf("Puddles: %d wet cores, %d drying, %d..%d splashes in 432 m at 16-144 Hz\n",full,drying,least,most);
}

void SampleRoads()
{
    int gravel=0,soil=0,sand=0,split=0,bridges=0;
    bool logged[5]={};
    for(const auto& s:Roads())
    {
        const Point p=(s.a+s.b)*.5;
        if(s.bridge())
        {
            assert(!Sample(p,s.main()).Loose());
            ++bridges;
        }
        for(int side:{-1,1})
        {
            const auto& rim=EdgeOf(s,side);
            if(rim.Run(.5)<5.) continue;
            const auto sideDir=s.dir.normal()*side;
            const Point edge=p+sideDir*((s.startWidth+s.endWidth)*.5);
            auto splitAxle=Vehicle(edge,s.dir,s.main());
            Observer probe;
            auto roll=probe.Read(splitAxle,0,.02,0,true);
            if(Count(roll,Cover::Asphalt)==2 && roll.wheel[0].Loose()!=roll.wheel[1].Loose()) ++split;
            for(double offset:{.56,3.1})
            {
                const auto pos=edge+sideDir*offset;
                const auto pad=Sample(pos,s.main());
                if(!pad.Loose()) continue;
                assert(std::abs(pad.z-Pavement::Height(pos,s.main()))<1.e-8);
                gravel+=pad.bed==Cover::Gravel;
                soil+=pad.bed==Cover::Soil;
                sand+=pad.bed==Cover::Sand;
                if(3.1!=offset || logged[int(pad.bed)] || rim.Run(.5)<10.) continue;
                Observer track;
                auto start=Vehicle(pos,s.dir,s.main());
                const auto trace=track.Read(start,CarCount+9,.02,0,false);
                if(Count(trace,pad.bed)!=4) continue;
                auto end=Vehicle(pos+s.dir*.64,s.dir,s.main());
                auto next=track.Read(end,CarCount+9,.02,0,false);
                assert(next.LooseDust(2)>0 && !next.Rubber(2) && track.film.amount>0);
                if(pad.bed==Cover::Sand) assert(track.film.sand>.49);
                const auto amount=track.film.amount;
                track.Read(end,CarCount+9,0,0,false);
                assert(track.film.amount==amount);
                auto stop=track.Read(end,CarCount+9,.02,0,false);
                assert(!stop.LooseDust(2) && track.film.amount==amount);
                auto jump=track.Read(Vehicle(pos+s.dir*120.,s.dir,s.main()),CarCount+9,.02,0,false);
                assert(!jump.continuous && track.film.amount==0.);
                logged[int(pad.bed)]=true;
                std::printf("Runoff %d route %d offset %d at %.5f %.5f yaw %.6f main %d\n",
                    int(pad.bed),s.route,side,pos.x,pos.y,start.heading,int(s.main()));
            }
        }
    }
    std::printf("Pads sand %d soil %d gravel %d split %d decks %d\n",sand,soil,gravel,split,bridges);
    assert(gravel>0 && soil>0 && sand>0 && bridges>0 && split>0);
    assert(logged[int(Cover::Sand)] && logged[int(Cover::Soil)]);
}

void StopAndSlide()
{
    const auto& road=Roads()[55];
    const auto p=(road.a+road.b)*.5;
    for(int model=0;model<BodyCount;++model)
    {
        const double width=TreadHalfWidth(model);
        assert(width>.064 && width<.155);
        Observer watch;
        Car car=Vehicle(p,road.dir,road.main(),56.);
        auto high=watch.Read(car,model,.01,0,true);
        assert(Count(high,Cover::Asphalt)==4 && !high.Rubber(0) && high.wake>.5);
        car=Vehicle(p+road.dir*.4,road.dir,road.main(),55.9);
        car.longitudinalG=-1.;
        auto hard=watch.Read(car,model,.01,1,true);
        assert(hard.Rubber(0)>.95 && hard.Rubber(2)>.6 && !hard.LooseDust(0));
        car=Vehicle(p+road.dir*.8,road.dir,road.main(),55.8);
        car.longitudinalG=-1.;
        auto coast=watch.Read(car,model,.01,0,true);
        assert(!coast.Rubber(0));
        car=Vehicle(p+road.dir*1.2,road.dir,road.main(),55.7);
        car.slip=.23;
        auto drift=watch.Read(car,model,.01,0,true);
        assert(drift.Rubber(3)>.96 && drift.Rubber(1)<.4 && watch.film.amount==0);
        assert(!watch.Read(car,BodyCount,.01,1,true).continuous);
    }
}

void Wash()
{
    int washed=0;
    for(const auto& stop:Roadside())
    {
        if(!stop.bay) continue;
        for(int side:{-1,1})
        {
            const auto direction=stop.bay->forward*side;
            auto car=Vehicle(stop.Centre()-direction*9.,direction,stop.lane.Road().main(),90.);
            Observer watch;
            watch.Read(car,0,.1,0,true);
            watch.film.Collect(48.,100.);
            assert(watch.film.amount>.6 && watch.film.sand>.6);
            car=Vehicle(stop.Centre()+direction*9.,direction,car.mainRoad,90.);
            auto run=watch.Read(car,0,.2,0,true);
            assert(run.continuous && !watch.film.amount && !watch.film.sand);
            ++washed;
        }
    }
    assert(washed==StationCount*2);
    for(int hz:{30,60,120})
    {
        Film coat;
        for(int i=0;i<13*hz;i++) coat.Collect(8./hz,15./hz);
        Film reference;
        reference.Collect(104.,195.);
        assert(std::abs(coat.amount-reference.amount)<1.e-10);
        assert(std::abs(coat.sand-reference.sand)<1.e-10);
        coat.Collect(320.,0.);
        assert(coat.sand<.1 && coat.amount>.98);
    }
    std::printf("Car washes %d\n",washed);
}
}

int main()
{
    std::setvbuf(stdout,nullptr,_IONBF,0);
    Puddles();
    SampleRoads();
    StopAndSlide();
    Wash();
    std::puts("Tyre FX PASS: independent wheel surfaces, drift, braking, coasting, dust, distance, pause, jump and repair");
}
