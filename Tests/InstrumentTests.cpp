#include "../Source/RivWay/Instruments.h"
#include <cassert>
#include <cstdio>

using namespace RivWay;
int main()
{
    int changes=0;
    double maxJump=0;
    for(int id=0;id<CarCount;++id)
        for(int fps:{30,60,120,240})
        {
            const double dt=1./fps;
            Profile p;
            p.ChangeCareer(InGarage(true,id));
            p.cars[id].owned=true;
            p.selected=id;
            const auto spec=p.Specs();
            Instruments d;
            Car c;
            auto sample=[&](int score,int gates,double drift,double charge) {
                d.Update(dt,c,p,spec.nitro*charge,spec.armour*.82,score,gates,0,drift);
                assert(d.rpm>=900 && d.rpm<=10000 && d.gear>=-1 && d.gear<=7);
                assert(d.energy>=0 && d.energy<=1 && d.boost>=0 && d.boost<=1);
            };
            sample(0,0,0,1.);
            int gear=1;
            for(int i=0;i<=fps*24;++i)
            {
                c.speed=spec.top*i/(3.6*fps*24);
                const double before=d.rpm;
                sample(0,0,0,.25);
                assert(d.gear>=gear && d.gear<=gear+1);
                if(d.gear!=gear) { ++changes; assert(d.shift>0); }
                maxJump=std::max(maxJump,std::abs(d.rpm-before));
                gear=d.gear;
            }
            assert(gear==7 && std::abs(d.boost-.25)<.0001);
            c.speed=spec.top*.90/3.6;
            sample(3500,1,78,1);
            assert(d.gear==7 && d.gateFlash>0 && d.scoreFlash>0 && d.skid==78);
            for(int i=0;i<2*fps;++i) sample(3500,1,0,1);
            assert(d.points==3500 && d.driftHold==0 && d.gateFlash==0 && d.scoreFlash==0);
            c.speed=-1;
            sample(0,0,0,0);
            assert(d.gear==-1 && d.points==0);
            c.speed=0;
            for(int i=0;i<fps;++i) sample(0,0,0,0);
            assert(d.gear==1 && d.rpm<905 && d.boost<.001);
            c={};
            for(int i=0;i<fps;++i)
            {
                c.Update(dt,1,0,true,spec.tune);
                sample(0,0,0,0);
                assert(c.Burnout() && !c.speed && !c.wheelAngle && c.x==-34 && c.y==0);
            }
            // The new garages include V8s with a 6,400 rpm redline.
            // Burnout holds the same fraction of each engine's rev range.
            const double expected=900.+.84*(Fleet[id].redline-900.);
            assert(d.gear==1 && std::abs(d.rpm-expected)<1. && std::abs(c.WheelAngle(2))>.5);
            c.Update(dt,1,0,false,spec.tune);
            assert(!c.Burnout() && c.speed>0);
        }
    assert(changes==CarCount*4*6 && maxJump<2060);
    std::printf("Instruments PASS: %d upshifts at 30-240 fps; max RPM jump %.1f, skid/score/charge/health OK\n",changes,maxJump);
}
