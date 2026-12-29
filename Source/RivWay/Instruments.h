#pragma once
#include "Garage.h"

namespace RivWay
{
// Presentation-only transmission. Hysteresis prevents rapid hunting near
// a shift and the tachometer needle takes time to follow each gear change.
struct Instruments
{
    int gear=1, model=-1;
    double rpm=900,shift=0,points=0,boost=1,energy=1,skid=0;
    double notice=0,noticeAge=0,driftHold=0,gateFlash=0,scoreFlash=0;
    int lastGate=0,lastScore=0;

    void Update(double dt,const Car& car,const Profile& profile,double charge,double life,
                int sp,int gate,double noticeRemaining,double slipMeters)
    {
        const auto perf=profile.Specs();
        const bool first=profile.selected!=model;
        const double speed=std::abs(car.speed)*3.6;
        const double fraction=speed/perf.top;
        // Relative speed at each upshift, independent of the display units.
        constexpr double ratios[7]={.234,.372,.514,.647,.777,.903,1.025};
        constexpr double limits[CarCount]={7700,8300,8000,8700,9000,8500,8500,9150,8500,8500};
        model=profile.selected;
        const double redline=limits[model];
        if(first || speed<.5) { gear=1; shift=0; }
        if(car.speed<-.25) gear=-1;
        else
        {
            if(gear<1) gear=1;
            const int prior=gear;
            while(gear<7 && fraction>ratios[gear-1]) ++gear;
            while(gear>1 && fraction<ratios[gear-2]*.84) --gear;
            if(gear!=prior) shift=.18;
        }
        const double ratio=gear<0 ? .18 : ratios[gear-1];
        const double wheel=car.Burnout() ? .84 : Limit(fraction/ratio,0,1.045);
        const double spin=car.Drifting() ? std::abs(car.slip)*1550 : 0.;
        const double target=Limit(900+(redline-900)*wheel+spin,900,redline*1.04);
        shift=std::max(0.,shift-dt);
        auto follow=[dt,first](double& value,double to,double response) {
            value+=(to-value)*(first ? 1. : 1.-std::exp(-response*dt));
        };
        follow(rpm,target,shift>0 ? 22. : 14.);
        follow(boost,Limit(charge/perf.nitro,0,1),18.);
        follow(energy,Limit(life/perf.armour,0,1),16.);
        if(sp<lastScore) points=sp;
        follow(points,double(sp),11.);
        if(std::abs(sp-points)<.65) points=sp;
        scoreFlash=sp>lastScore ? .46 : std::max(0.,scoreFlash-dt);
        gateFlash=gate>lastGate ? .75 : std::max(0.,gateFlash-dt);
        lastScore=sp;
        lastGate=gate;
        noticeAge=noticeRemaining>notice ? 0. : noticeAge+dt;
        notice=noticeRemaining;
        if(slipMeters>.01)
        {
            skid=slipMeters;
            driftHold=1.24;
        }
        else driftHold=std::max(0.,driftHold-dt);
    }
};
}
