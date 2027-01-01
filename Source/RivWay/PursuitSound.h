#pragma once
#include "RecordedSound.h"
#include <algorithm>
#include <cmath>

namespace RivWay::FX
{
enum Cue { Puncture, Pressure, Strip, Panel, Countdown, Launch, Count };
struct Source
{
    double gain=0,pan=0;
    void Offer(double level,double side)
    {
        if(level>gain) { gain=level; pan=std::clamp(side,-1.,1.); }
    }
};

struct Scene
{
    Source shots[Count]{},rotor,flat;
    double doppler=1,wheelHz=0;
    void Merge(const Scene& prev)
    {
        for(int i=0;i<Count;++i) shots[i].Offer(prev.shots[i].gain,prev.shots[i].pan);
    }
    void ClearEvents() { for(auto& s:shots) s={}; }
};

// Phase-continuous 48 kHz bus. Voices borrow the engine mixer's noise
// bands and join its stereo mix before tunnel reflections and master gain.
class Mixer
{
    static constexpr double rate=Field::OutputRate;
    struct Voice
    {
        double level=0,side=0,age=0,key=1;
    } voices[Count];
    double chop=0,turbine=0,hum=0,pan=0,ratio=1,throb=0,side=0,roll=0;
    double waveBass=0,blast=0;
    static double Sin(double cycles) { return std::sin(6.283185307179586*cycles); }
    static void Advance(double& p,double hz) { p+=hz/rate; if(p>=1.) p-=1.; }
    static double Ramp(double v) { return std::clamp(v,0.,1.); }
    static void Mix(double x,double pos,double& mid,double& spread) { mid+=x; spread+=x*pos*.65; }
public:
    void Feed(const Scene& scene,double variation)
    {
        for(int i=0;i<Count;++i) if(scene.shots[i].gain>0.)
        {
            auto& v=voices[i];
            if(v.age<.12 && v.level>scene.shots[i].gain) continue;
            v={scene.shots[i].gain,scene.shots[i].pan,0.,i>=Countdown ? 1. : 1.+.064*variation};
        }
    }
    void Render(const Scene& scene,double white,double low,double midNoise,double air,
                double& mid,double& spread)
    {
        if(scene.rotor.gain>0 || hum>.00001)
        {
            hum+=(scene.rotor.gain-hum)*.00056;
            pan+=(scene.rotor.pan-pan)*.001;
            ratio+=(scene.doppler-ratio)*.00074;
            // Four individual blade slaps per main rotor turn, with a
            // quieter shrouded fan, turbine whine and turbulent downwash.
            Advance(chop,2360./360.*ratio);
            Advance(turbine,(1534.+13.*Sin(chop))*ratio);
            const double blade=Sin(chop*4.+.014*Sin(chop));
            const double beat=std::max(0.,blade);
            const double slap=beat*beat*(.85+.15*Sin(chop));
            const double whine=.012*Sin(turbine)+.005*Sin(turbine*2.);
            const double blades=.065*blade+.075*Sin(8*chop)+.033*Sin(12*chop)+.021*Sin(16*chop);
            const double wash=low*(.45+1.38*slap)+air*(.08+.44*slap)+midNoise*(.023+.135*slap);
            Mix(hum*(blades+wash+whine),pan,mid,spread);
        }
        if(scene.flat.gain>0 || throb>.00001)
        {
            throb+=(scene.flat.gain-throb)*.0015;
            side+=(scene.flat.pan-side)*.002;
            Advance(roll,std::max(2.,scene.wheelHz));
            const double knock=std::max(0.,Sin(roll));
            Mix(throb*knock*knock*(.65*low+.21*midNoise+.035*Sin(roll*5)),side,mid,spread);
        }
        for(int i=0;i<Count;++i)
        {
            auto& v=voices[i];
            if(!v.level) continue;
            const double t=v.age;
            const double u=t*v.key;
            double sample=0,duration=0;
            switch(i)
            {
            case Puncture:
                duration=.86;
                sample=(.43*(white-midNoise)+.51*midNoise)*std::exp(-u*125.)+
                       .24*Sin(91.*u+.87*(1.-std::exp(-u*69.)))*std::exp(-u*30.)+
                       (.18*(midNoise-air)+.064*white)*Ramp(u*76.)*std::exp(-u*4.4);
                break;
            case Pressure:
                duration=1.13;
                waveBass+=(low-waveBass)*.014;
                blast+=(air-blast)*(.025+.26*Ramp(1.-u*2.1));
                // Shock front, dropping low-frequency boom and reflected report.
                sample=.53*Sin(37.*u+1.8*(1.-std::exp(-u*65.)))*std::exp(-u*7.)+
                       (.44*midNoise+.57*white)*std::exp(-u*96.)+
                       (.92*low+.53*midNoise)*std::exp(-u*10.)+
                       (1.25*blast+2.28*waveBass)*Ramp(t*37.)*std::exp(-u*3.4);
                if(u>.091) sample+=(1.29*low+.26*midNoise)*Ramp((u-.091)*190.)*std::exp(-12.*(u-.091));
                sample=.9*std::tanh(sample*1.37);
                break;
            case Strip:
            {
                duration=.53;
                // Successive links lock as the strip uncoils.
                const double tick=std::fmod(u+.49*u*u,.054);
                sample=(.31*(white-midNoise)+.14*Sin(tick*2050.)+.18*Sin(tick*843.))*
                       std::exp(-tick*147.)+.075*(midNoise-low);
                break;
            }
            case Panel:
            {
                duration=.7;
                const double bounce=std::fmod(u,.158);
                sample=(.46*midNoise+.31*Sin(bounce*138.)+.19*Sin(bounce*397.)+.12*white)*
                       std::exp(-bounce*30.-u*4.5);
                break;
            }
            case Countdown:
                duration=.12;
                sample=(.16*Sin(t*700.)+.042*Sin(t*1400.)+.042*midNoise)*std::exp(-t*17.);
                break;
            case Launch:
                duration=.54;
                sample=(.23*Sin(t*1120.)+.055*Sin(t*2240.))*std::exp(-t*7.)
                      +(.31*Sin(69.*t)+.65*air+.18*midNoise)*std::exp(-t*9.);
                break;
            }
            Mix(sample*v.level*Ramp(t*1200.)*Ramp((duration-t)*32.),v.side,mid,spread);
            v.age+=1./rate;
            if(v.age>=duration) v.level=0;
        }
    }
};
}
