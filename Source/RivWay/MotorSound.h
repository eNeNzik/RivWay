#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include "RecordedSound.h"
#include "PursuitSound.h"

namespace RivWay
{
// Only scalar targets cross into the audio renderer. Distances and velocity
// are in metres and seconds, independently of the HUD's distance units.
struct SoundFrame
{
    double volume=0,engine=0,rpm=900,load=0,speed=0,slip=0,boost=0,shift=0;
    double siren=0,side=0,passSide=0,pass=0,doppler=1;
    int cylinders=6;
    double tone=1;
    // Peaks and impulses survive two or more game updates per audio block.
    double impact=0;
    Field::Scene mix;
    FX::Scene cues;
    bool click=false,open=false,gate=false,repair=false;
    void Merge(const SoundFrame& next)
    {
        const auto last=*this;
        *this=next;
        mix.MergeEvents(last.mix);
        cues.Merge(last.cues);
        impact=std::max(last.impact,next.impact);
        click|=last.click; open|=last.open; gate|=last.gate; repair|=last.repair;
    }
    void ClearEvents()
    {
        impact=0;
        mix.ClearEvents();
        cues.ClearEvents();
        click=open=gate=repair=false;
    }
};

// Field recordings carry the timbre. A quiet, phase-continuous firing
// component follows exact RPM through gear changes and covers a missing bank.
class MotorSound
{
public:
    static constexpr int Rate=Field::OutputRate;
    void Connect(const Field::Bank& bank) { recorded.Connect(bank); }
    void Feed(const SoundFrame& next)
    {
        target=next;
        effects.Feed(next.cues,jitter*4.+wobble);
        recorded.Feed(next.mix,next.repair);
        if(next.impact>0)
        {
            hit=std::max(hit,next.impact);
            crack=next.impact;
            ring=next.impact;
            pitch=1+.12*Noise();
            debris=next.impact;
            after=0;
        }
        if(next.click || next.open)
        {
            tick=next.open ? .9 : .64;
            tapPitch=1+.07*Noise();
            if(next.open) sweep=1;
        }
        if(next.repair || next.gate)
        {
            ping=1;
            service=next.repair;
        }
    }
    void Render(int16_t* out,int frames)
    {
        constexpr int Block=128;
        while(frames>0)
        {
            const int n=std::min(frames,Block);
            Field::Stereo stereo[Block]{};
            recorded.Render(stereo,n);
            RenderBlock(out,n,stereo);
            out+=2*n;
            frames-=n;
        }
    }
private:
    Field::Mixer recorded;
    FX::Mixer effects;
    // Short, decorrelated wall reflections. The music never enters this bus.
    Field::Stereo reflections[3109]{};
    int echo=0;
    float reverb=0;
    void RenderBlock(int16_t* out,int frames,const Field::Stereo* stereo)
    {
        const bool sampled=recorded.Ready();
        for(int i=0;i<frames;++i)
        {
            Follow();
            const auto white=Noise(),width=Noise();
            rumble+=(white-rumble)*.024;
            grit+=(white-grit)*.32;
            rush+=(width-rush)*.08;
            wobble+=(white-wobble)*.003;
            jitter+=(width-jitter)*.00063;
            const auto body=Powertrain(white)*(target.mix.local.model==26 ? 0. : sampled ? .36 : 1.)+
                            Tyres(white)*(sampled ? .47 : 1.)+Transient(white);
            const auto wind=speed*speed*.000009;
            const auto air=wind*(.85*rumble+grit*.6+white*.075);
            const auto thrust=boost*(.115*grit+.009*white+.31*rumble+.028*Wave(cycle*11));
            const double passNoise=pass*(.23*rumble+.112*grit+.022*white);
            const double emergency=sampled ? 0. : Emergency();
            double centre=body+thrust+air+emergency+passNoise;
            double sides=(rush*.44+width*.038)*(wind+.12*boost+slip*.076+pass*.17)
                               +passNoise*passSide*.84+emergency*side*.63;
            effects.Render(target.cues,white,rumble,grit,rush,centre,sides);
            Ease(left,centre-sides,.74);
            Ease(right,centre+sides,.74);
            const float a=float(left)+stereo[i].left,b=float(right)+stereo[i].right;
            reverb+=(recorded.Enclosure()-reverb)*.00016f;
            auto& delayed=reflections[echo];
            const float l=reflections[(echo+911)%3109].right,r=delayed.left;
            delayed={a+.34f*l,b+.31f*r};
            if(++echo==3109) echo=0;
            out[2*i]=PCM(a+.29f*l*reverb);
            out[2*i+1]=PCM(b+.31f*r*reverb);
        }
    }
    static constexpr double Tau=6.283185307179586;
    SoundFrame target;
    uint32_t seed=0x731489f5;
    double left=0,right=0;
    double debris=0,scatter=0;
    int after=Rate;
    double volume=0,engine=0,rpm=900,load=0,speed=0,slip=0,boost=0,shift=0;
    double siren=0,side=0,pass=0,passSide=0,doppler=1;
    double cycle=0,tyre=0,tyre2=0,sirenTime=0,wail=0;
    double rumble=0,grit=0,rush=0,wobble=0,jitter=0;
    double hit=0,ring=0,crack=0,pitch=1,metal=0,boom=0;
    double tick=0,sweep=0,tapPitch=1,tap=0,ping=0,relay=0;
    bool service=false;
    struct Resonator
    {
        double low=0,band=0;
        double Run(double input,double f,double damp)
        {
            low+=f*band;
            band+=f*(input-low-damp*band);
            return band;
        }
    } shell,road,scrub;
    double Noise()
    {
        seed^=seed<<13;
        seed^=seed>>17;
        seed^=seed<<5;
        return (seed>>8)*(2./16777216.)-1.;
    }
    static void Turn(double& phase,double hz)
    {
        phase+=hz/Rate;
        if(phase>=1) phase-=1;
    }
    static double Wave(double phase) { return std::sin(phase*Tau); }
    int16_t PCM(double x) const
    {
        // Soft knees allow a full crash and a boost to coincide without
        // wrapping an int16 or driving the output all the way to full scale.
        const double v=x*volume*.78;
        return int16_t(32767*.745*v/std::sqrt(.57+v*v));
    }
    static void Ease(double& value,double to,double rate)
    {
        value+=(to-value)*rate;
        if(std::abs(value)<1.e-12) value=0;
    }
    void Follow()
    {
        Ease(volume,target.volume,.0022);
        Ease(engine,target.engine,.0015);
        Ease(rpm,target.rpm,.00165);
        Ease(load,target.load,.0011);
        Ease(speed,target.speed,.0015);
        Ease(slip,target.slip,.00078);
        Ease(boost,target.boost,.00093);
        Ease(shift,target.shift,.002);
        Ease(siren,target.siren,.00043);
        Ease(side,target.side,.00064);
        Ease(pass,target.pass,.0012);
        Ease(passSide,target.passSide,.0011);
        Ease(doppler,target.doppler,.00089);
    }
    double Powertrain(double white)
    {
        const double revs=rpm/120.;
        Turn(cycle,revs*(1+jitter*.54+wobble*.09));
        const double firing=cycle*target.cylinders;
        const double bank=Wave(firing*.5+.026*Wave(cycle));
        const double intake=Wave(firing+.028*bank);
        const double squall=Wave(firing*2+.034*bank)+.62*Wave(firing*3)+.27*Wave(firing*5);
        // Vary pressure between the two banks. At each ignition the short
        // broadband edge excites the same exhaust resonances as a downshift.
        const double edge=std::max(.0,intake-.21);
        const double pulse=bank*.25+intake*.37+(.145+.039*load)*squall+
            Wave(cycle*2)*.13+Wave(cycle*3+.07)*.13+white*edge*edge*.32+grit*edge*.38;
        const double exhaust=shell.Run(pulse,.043*target.tone,.53);
        const double torque=.41+.44*load+.22*std::min(1.,rpm/8100.)-.34*shift;
        const double fired=std::tanh((pulse+exhaust*.36+rumble*.7)*(1.62-.31*shift));
        return engine*(fired*(.25*torque)+shift*(rumble*.14+white*.011));
    }
    double Tyres(double white)
    {
        const double sound=road.Run(white,.017+.00023*speed,.66);
        const double hiss=scrub.Run(white,.155+.051*slip+wobble*.11,.074);
        Turn(tyre,687+302*slip+62*Wave(tyre2)+wobble*1270);
        Turn(tyre2,4.75+jitter*141);
        const double gritTone=Wave(tyre+.072*Wave(tyre2))+.43*Wave(tyre*2);
        return sound*std::min(.21,.0026*speed)+slip*(.19*hiss+.095*gritTone+.039*white+.121*grit);
    }
    double Emergency()
    {
        // Missing recordings: five quick sweeps and one slower asymmetric
        // call, with continuous oscillator phase across the change of mode.
        if(siren<.00001 && target.siren<=0) { sirenTime=wail=0; return 0.; }
        const double t=sirenTime*6.7;
        const double p=t<1.9 ? std::fmod(t,.38)/.38 : (t-1.9)/4.8;
        const double rise=t<1.9 ? .49 : .42;
        const double u=p<rise ? p/rise : (1.-p)/(1.-rise);
        const double freq=665+(t<1.9 ? 890 : 1060)*u*(.81+.19*u);
        Turn(sirenTime,doppler/6.7);
        Turn(wail,freq*doppler);
        return siren*(.126*Wave(wail)+.019*Wave(wail*2)+.029*Wave(wail*3)+.011*Wave(wail*5));
    }
    double Transient(double white)
    {
        double y=0;
        if(after<Rate)
        {
            // A dent, then smaller panel and shard impacts as the car rolls.
            ++after;
            if(after==2800 || after==8120 || after==14130 || after==24200)
            {
                const double amplitude=debris*(1.-after/31000.);
                scatter=amplitude;
                crack+=amplitude*.37;
                hit+=amplitude*.41;
                pitch=.7+.35*Noise();
            }
        }
        if(ring>.00001)
        {
            Turn(boom,(53+63*hit)*pitch);
            Turn(metal,(832+121*crack)*pitch);
            const double pressure=Wave(boom)*.49+rumble*2.4;
            const double crunch=grit*.66+(white-grit)*.46;
            const double shard=Wave(metal)+.43*Wave(4*metal);
            y+=crack*crunch+hit*pressure+ring*(.29*grit+.025*shard+.047*white);
            y+=scatter*(.058*Wave(metal*3)+.042*Wave(metal*6)+.21*(white-grit));
            scatter*=.99933;
            hit*=.99976;
            crack*=.99845;
            ring*=.999927;
        }
        if(tick>.00001 || sweep>.00001)
        {
            Turn(tap,453*tapPitch);
            y+=tick*(.134*Wave(tap)+.058*Wave(tap*5)+.157*(white-grit));
            y+=sweep*(.118*(grit-rumble)+.054*Wave(tap));
            tick*=.99725;
            sweep*=.99954;
        }
        if(ping>.00001)
        {
            Turn(relay,service ? 1440-911*ping : 963+340*ping);
            y+=ping*(.091*Wave(relay)+.028*Wave(relay*3)+.08*grit);
            ping*=service ? .99976 : .9994;
        }
        return y;
    }
};
}
