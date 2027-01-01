#pragma once
#include "PursuitSound.h"
#include "RoadSession.h"

namespace RivWay::FX
{
// Game-thread edge detection. Never submit pointers to the traffic array or
// the guest to the procedural wave. Snapshots may repeat between packets.
class Cues
{
    bool ready=false;
    Phase previous=Phase::Drive;
    int event=-1,beat=0;
    double wave=0,elapsed=0;
    unsigned serial=0;
    int masks[BotCount+2]{};
    double burst[BotCount+2]{};
    bool loose[Trap::Count]{},armed[Trap::Count]{};
    double distance[2]{};
public:
    void Suspend() { ready=false; }
    Scene Sample(const RoadSession& run,const Car& car,const Car* guest,double dt)
    {
        Scene out;
        const bool same=ready && event==run.event;
        const int tick=std::clamp(int(std::ceil(run.countdown)),0,4);
        if(run.phase==Phase::Intro && tick>=1 && tick<=3 && (!same || tick<beat))
            out.shots[Countdown].Offer(.86,0);
        if(run.phase==Phase::Running && ((same && previous==Phase::Intro) ||
            (run.elapsed<.32 && ready && (!same || previous==Phase::Drive || elapsed>run.elapsed+.5))))
            out.shots[Launch].Offer(1.,0);

        const Point ear{car.x,car.y},right=car.Direction().normal();
        auto emit=[&](Cue cue,Point where,double range,double amount)
        {
            const auto delta=where-ear;
            const double d=delta.length();
            if(d<range) out.shots[cue].Offer(amount*Smooth(1.-d/range),delta.dot(right)/std::max(3.,d));
        };
        if(same && run.waveTime>0 && (run.waveSerial!=serial || run.waveTime>wave+.001))
            emit(Pressure,run.waveOrigin,92.,1.);
        for(int i=0;i<Trap::Count;++i)
        {
            const auto& t=run.traps[i];
            const bool live=t.remaining>0;
            if(Trap::Aircraft(i))
            {
                const int id=i/Trap::Area;
                const Point delta=t.pos-ear;
                const double d=live ? std::hypot(delta.length(),16.+t.lift) : 0.;
                if(live && d<510.)
                {
                    const double weight=Smooth(1.-d/510.)/(1.+d*.009);
                    if(weight>out.rotor.gain)
                    {
                        out.rotor.Offer(weight,delta.dot(right)/d);
                        if(same && distance[id]>0 && dt>.001)
                            out.doppler=std::clamp(1.+(distance[id]-d)/(dt*395.),.82,1.21);
                    }
                }
                distance[id]=d;
                continue;
            }
            const bool linked=live && t.spikes && t.Age()>=(t.airdrop ? .57 : 0.);
            if(same && linked && !armed[i] && t.Age()<1.2) emit(Strip,t.pos,68.,.77);
            if(same && Trap::Barrier(i) && live && t.loose && !loose[i]) emit(Panel,t.pos,65.,.95);
            armed[i]=linked;
            loose[i]=live && t.loose;
        }
        auto tyres=[&](int id,const Car* vehicle)
        {
            burst[id]=same ? std::max(0.,burst[id]-dt) : 0.;
            const int mask=vehicle ? vehicle->flatMask : 0;
            if(mask)
            {
                const auto delta=Point{vehicle->x,vehicle->y}-ear;
                const double d=delta.length(),speed=std::abs(vehicle->speed);
                const double pan=id ? delta.dot(right)/std::max(2.,d) :
                    (mask&5) && !(mask&10) ? -.56 : (mask&10) && !(mask&5) ? .56 : 0.;
                const double weight=id ? .72*Smooth(1.-d/58.) : 1.;
                // One blowout for an axle pair rolling across a single strip.
                if(same && (mask&~masks[id]) && burst[id]<=0. && vehicle->flatTime>9.4)
                {
                    out.shots[Puncture].Offer(weight,pan);
                    burst[id]=.25;
                }
                const double level=weight*Smooth(speed/12.);
                if(level>out.flat.gain)
                {
                    out.flat.Offer(level,pan);
                    out.wheelHz=speed/2.08;
                }
            }
            masks[id]=mask;
        };
        tyres(0,&car);
        tyres(1,guest);
        for(int i=0;i<BotCount;++i)
            tyres(i+2,run.bots[i].active && !run.Concealed(run.bots[i]) ? &run.bots[i].body : nullptr);
        ready=true;
        event=run.event;
        previous=run.phase;
        elapsed=run.elapsed;
        beat=tick;
        serial=run.waveSerial;
        wave=run.waveTime;
        return out;
    }
};
}
