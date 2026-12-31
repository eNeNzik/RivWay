#include "../Source/RivWay/RoadSession.h"
#include <cassert>
#include <cstdio>
using namespace RivWay;
struct Reading
{
    double angle=0,speed=0,bearing=0,atRelease=0,settled=0;
};
Reading Turn(int fps,int dir,bool catchIt,int model)
{
    const auto tune=BuildPerformance(model,{}).tune;
    const auto start=MapPosition(421,191);
    Car c{start.x,start.y,0,58.1};
    Reading r;
    double previousRate=0.;
    for(int i=0;i<fps*3;++i)
    {
        // Re-centre the test surface so the same grip and grade can be used
        // for an unbounded arc without the bridge barriers clipping the run.
        c.x=start.x; c.y=start.y;
        const double t=double(i)/fps;
        const bool braking=t<.26;
        const int steer=t<1.2 ? dir : catchIt && t<1.4 ? -dir : 0;
        const double course=c.Course(),heading=c.heading;
        c.Update(1./fps,1,steer,braking,tune,braking);
        assert(!c.contact && std::abs(std::remainder(c.Course()-course,2*Pi))<1.24/fps);
        // The course can stay smooth while the displayed chassis snaps
        // back on grip recovery. Measure both the rate and its change.
        const double rate=std::remainder(c.heading-heading,2*Pi)*fps;
        assert(std::abs(rate)<2.6 && std::abs(rate-previousRate)*fps<50.);
        previousRate=rate;
        r.angle=std::max(r.angle,std::abs(c.slip)*180/Pi);
        if(i==fps/2) assert(c.Drifting() && dir*c.slip<-.25 && c.speed>46);
        if(i==fps*12/10-1) { r.speed=c.speed; r.bearing=c.Course(); r.atRelease=c.slip; }
        if(i==fps*15/10) r.settled=std::abs(c.slip);
        if(i==fps*2) assert(!c.Drifting() && std::abs(c.slip)<.025);
    }
    // The 1.21 g Senna takes a tighter line even with the earlier drift entry.
    if(Fleet[model].handling>1.20)
        assert(dir*r.bearing>1.03 && r.angle>47. && r.angle<49.5);
    else
        assert(dir*r.bearing>.83 && r.angle>=46 && r.angle<=62);
    // Chiron and Divo retain more thrust at 200 km/h. All models must
    // scrub speed despite full throttle throughout the slide.
    if(Fleet[model].top>=380) assert(r.speed>42.5 && r.speed<44.5);
    else assert(r.speed>39. && r.speed<44.5);
    return r;
}
void TapAndHold(int hz,int model,bool hand)
{
    const auto tune=BuildPerformance(model,{}).tune;
    const auto start=MapPosition(421,191);
    Car c{start.x,start.y,0,42.};
    const double dir=hand ? -1. : 1.;
    auto drive=[&](int frames,int gas,double steer,bool pull=false)
    {
        for(int n=0;n<frames;++n)
        {
            c.x=start.x; c.y=start.y;
            c.Update(1./hz,gas,dir*steer,pull,tune,pull);
            assert(!c.contact && !c.spinOut);
        }
    };
    // A 67 ms handbrake pull or a 100 ms brake tap with partial lock.
    const int tap=hand ? hz/15 : hz/10;
    drive(tap,hand ? 1 : -1,.45,hand);
    drive(hz/2-tap,1,.45);
    assert(c.Drifting() && dir*c.slip<-.09);
    // A short opposite input, neutral steering and a throttle lift can
    // each be followed by another turn without touching the brake again.
    drive(hz/5,1,1.);
    drive(hz/30,1,-1.);
    assert(c.Drifting() && c.driftSide*dir>0);
    drive(hz/5,1,1.);
    drive(2*hz/15,1,0.);
    assert(c.Drifting());
    drive(hz/10,1,.55);
    drive(4*hz/15,0,.55);
    drive(hz/5,1,.55);
    assert(c.Drifting() && dir*c.slip<-.09);
    drive(hz/2,1,-1.);
    assert(!c.Drifting() && c.driftSide==0 && c.coastWindow==0);
}
int main()
{
    std::setvbuf(stdout,nullptr,_IONBF,0);
    const auto start=MapPosition(421,191);
    for(int model=0;model<CarCount;++model)
    {
        for(int hz:{30,60,120}) for(bool hand:{false,true}) TapAndHold(hz,model,hand);
        auto a=Turn(30,1,false,model),b=Turn(120,-1,false,model),c=Turn(60,1,true,model);
        assert(std::abs(a.bearing+b.bearing)<.015 && std::abs(a.speed-b.speed)<.16);
        assert(c.settled<a.settled);
        std::printf("%-11s slip %.1f deg, %.1f -> %.1f km/h, %.1f deg course\n",Fleet[model].mesh,
            a.angle,58.1*3.6,a.speed*3.6,a.bearing*180/Pi);
    }
    const auto tune=BuildPerformance(9,{}).tune;
    assert(Tuning::SideLoss(50.,.18)==0.);
    assert(Tuning::SideLoss(50.,Pi*.5)>2.*Tuning::SideLoss(50.,.61));
    assert(Tuning::SideLoss(50.,Pi*.5)==Tuning::SideLoss(-50.,-Pi*.5));
    for(int direction:{-1,1})
    {
        Car broadside{start.x,start.y,0,50.};
        broadside.slip=direction*1.45;
        broadside.Update(.10,1,0,false,tune);
        assert(!broadside.contact && broadside.speed<48.5);
    }
    Car slow{start.x,start.y,0,8};
    slow.Update(.1,1,1,true,tune,true);
    assert(!slow.Drifting() && slow.driftSide==0);
    Car fast{start.x,start.y,0,42};
    fast.Update(.06,1,0,true,tune,true);
    fast.Update(.18,1,1,false,tune);
    assert(!fast.Drifting() && fast.driftSide==0);
    Car ordinary{start.x,start.y,0,42},hand=ordinary;
    ordinary.Update(.075,0,1,true,tune);
    hand.Update(.075,0,1,true,tune,true);
    assert(hand.driftSide>0 && ordinary.driftSide==0);
    assert(std::abs(ordinary.speed-(42-.075*tune.brake))<.01);
    assert(42-hand.speed>(42-ordinary.speed)*1.7);
    for(int i=0;i<24;++i)
    {
        ordinary.x=hand.x=start.x; ordinary.y=hand.y=start.y;
        ordinary.Update(1./120,0,1,true,tune);
        hand.Update(1./120,0,1,true,tune,true);
    }
    assert(hand.Drifting() && std::abs(hand.slip)>std::abs(ordinary.slip)*2);
    Car spin{start.x,start.y,0,60};
    bool unstable=false;
    for(int i=0;i<260;++i)
    {
        spin.x=start.x; spin.y=start.y;
        const double before=spin.speed;
        spin.Update(1./120,1,1,i<32,tune,i<32);
        assert(std::abs(before-spin.speed)<.31);
        if(spin.spinOut!=0)
        {
            assert(std::abs(spin.slip)>1 && !spin.Drifting());
            unstable=true;
            break;
        }
    }
    assert(unstable);
    auto original=tune;
    original.turnFactor=1;
    for(double speed:{3.,20.,80.})
    {
        Car current{start.x,start.y,0,speed},old=current;
        current.Update(.1,1,1,false,tune);
        old.Update(.1,1,1,false,original);
        assert(std::abs(current.yawRate-2*old.yawRate)<.001);
    }
    Car grip{start.x,start.y,0,42};
    grip.Update(.18,1,1,false,tune);
    assert(!grip.Drifting() && std::abs(grip.slip)<.05);
    RoadSession s;
    // Keep the reference run's powertrain independent of garage ordering.
    Tuning referenceTune=BuildPerformance(0,{}).tune;
    referenceTune.top=(355.+6.*5.)*balance.speed;
    referenceTune.acceleration=(100./3.6)/(2.8*.80)*balance.accel;
    Car launch{start.x,start.y};
    // Use a capacity upgrade for the historic 2.82 s boost window.
    s.profile.Current().levels[5]=MaxLevel;
    s.nitro=s.profile.Specs().nitro;
    // Approximate speedometer readings every 0.2 s from the supplied capture
    // at 04:25.55. Isolate launch and boost on a flat bridge.
    constexpr int reference[]={6,13,20,26,37,48,62,73,85,95,104,114,121,128,135,140,144,145,147,150,154,157,158,159,163};
    double error=0;
    std::printf("Reference boost, mph:");
    for(int i=1;i<=120*5;++i)
    {
        launch.x=start.x; launch.y=start.y;
        launch.Update(1./120,1,0,false,s.Controls(1./120,i>82 && i<=420,1,referenceTune));
        if(!(i%24))
        {
            const double mph=launch.speed/.44704;
            const double delta=mph-reference[i/24-1];
            error+=delta*delta;
            std::printf(" %.0f",mph);
        }
    }
    std::printf("  RMSE %.2f mph",std::sqrt(error/25));
    assert(std::sqrt(error/25)<2.6);
    std::puts("\nDrift PASS: brake taps, lift and hold, counter-steer, loss of grip, handbrake, double yaw, 20 cars and 30/60/120 Hz");
}
