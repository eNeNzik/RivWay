#pragma once

#include <algorithm>
#include <cmath>

namespace RivWay::Weather
{
// Weather is a local presentation setting. A custom render preset, a race
// restart or changing car must not reset the clock or a drying road.
enum Period : int { Cycle, Morning, Afternoon, Sundown, Night, PeriodCount };
// Append only. The integer lives in the local graphics preferences.
enum Forecast : int { Variable, Clear, Windy, Showers, Drizzle, Thunderstorm, Sandstorm, ForecastCount };
struct Choice
{
    int period=Cycle,forecast=Variable;
    void Validate()
    {
        if(period<0 || period>=PeriodCount) period=Cycle;
        if(forecast<0 || forecast>=ForecastCount) forecast=Variable;
    }
    bool operator==(const Choice&) const = default;
};

constexpr double Pi=3.141592653589793;
constexpr double DaySeconds=24.*60.;
inline double Ease(double value)
{
    const double x=std::clamp(value,0.,1.);
    return x*x*(3.-2.*x);
}
inline double Rise(double value,double a,double b) { return Ease((value-a)/(b-a)); }
inline double Pulse(double t,double a,double b,double c,double d)
{
    return Rise(t,a,b)*(1.-Rise(t,c,d));
}

// Spend more time in daylight than in darkness, while keeping the solar
// velocity continuous through midnight and both golden hours.
inline double SolarHour(double seconds)
{
    double hour=std::fmod(15.+seconds*24./DaySeconds,24.);
    hour-=1.51*(std::sin((hour-15.)*Pi/12.+Pi/4.)-std::sin(Pi/4.));
    return std::fmod(hour+24.,24.);
}
inline double Hour(double seconds,int period)
{
    switch(period)
    {
        case Morning: return 6.78;
        case Afternoon: return 15.;
        case Sundown: return 17.67;
        case Night: return 22.45;
        default: return SolarHour(seconds);
    }
}

struct Front
{
    double rain=0.,cloud=0.,wind=1.,storm=0.,loft=0.;
    static Front At(double time,int type)
    {
        if(type==Clear) return {0.,0.,.82};
        const double front=Pulse(std::fmod(time,87.),6.,21.,45.,71.);
        const double squalls=Pulse(std::fmod(time,36.),1.,5.5,11.,19.);
        if(type==Windy) return {0.,.337,1.52,0.,.13+.26*front+.09*squalls};
        if(type==Drizzle) return {.174+.13*front,.59+.17*front,.768+.202*front};
        if(type==Thunderstorm)
            return {.863+.137*squalls,1.,1.468+.275*squalls,.87+.13*front,.39+.46*squalls};
        if(type==Sandstorm)
            return {0.,.153,1.595+.202*front+.161*squalls,0.,.617+.259*front+.124*squalls};
        if(type==Showers) return {1.,1.,1.29};
        const double t=std::fmod(time,791.);
        // The second, shorter front is thin enough for sunlight to break
        // through as it leaves. Cloud arrives first, then a gust, then rain.
        const double squall=Pulse(t,99.,133.,201.,232.);
        const double shower=Pulse(t,538.,559.,593.,622.);
        const double cover=Pulse(t,69.,113.,217.,269.)+.72*Pulse(t,514.,551.,606.,652.);
        const double breeze=Pulse(t,18.,49.,81.,142.)+Pulse(t,314.,344.,388.,438.);
        const double charged=Pulse(t,128.,141.,187.,213.);
        const double dust=Pulse(t,301.,338.,384.,436.);
        const double loft=.95*dust+.53*charged+.31*breeze*(1.-dust);
        return {squall+(.39+.22*front)*shower,cover+.19*breeze*(1.-cover),
                1.+.48*breeze+.31*cover+.19*charged+.207*dust,charged,loft};
    }
    static double Gust(double t)
    {
        return .904+.153*std::sin(t*.731)+.076*std::sin(t*1.916+1.23)+.064*std::sin(t*.337);
    }
};

// The rain shadow starts on the green side of the surveyed arid boundary.
// The two endpoints deliberately precede sand (arid > .52).
inline double RainShare(double arid) { return 1.-Rise(arid,.006,.415); }

struct Illumination
{
    double elevation=33.5,azimuth=133.5;
    double daylight=1.,gold=0.,dawn=0.,moon=0.,moonHeight=0.;
    static Illumination At(double hour)
    {
        Illumination s;
        const double arc=(hour-12.)*(Pi/12.);
        s.elevation=47.37615433949868*std::cos(arc);
        s.azimuth=133.5+(hour-15.)*15.;
        s.daylight=Rise(s.elevation,-9.8,12.);
        s.gold=Pulse(s.elevation,-11.,1.6,6.1,21.);
        s.dawn=1.-Rise(hour,10.,14.);
        s.moon=1.-Rise(s.elevation,-16.,-7.);
        s.moonHeight=std::max(0.,-s.elevation*.78);
        return s;
    }
};

struct Conditions
{
    Illumination sun;
    double rain=0.,cloud=0.,wet=0.,pools=0.,gust=1.,sand=0.;
    double loft=0.,storm=0.,flash=0.,bearing=0.,distance=0.;
    double discharge=-1.;
};

// Queue only a strike that was seen in this world. A teleported camera,
// a settings change or a cut into the middle of a storm cannot play a
// thunderclap from a different place. Muting a sound never stalls the clock.
struct Thunder
{
    double delay=0.,intensity=0.,last=-1.;
    double Advance(double time,double dt,const Conditions& w)
    {
        if(!(dt>0.)) return 0.;
        if(w.storm>.06 && w.discharge>last && time-w.discharge<dt+1.e-7)
        {
            last=w.discharge;
            intensity=w.storm*(.24+596./w.distance);
            delay=w.distance/343.+w.discharge-time+dt;
        }
        if(delay<=0.) return 0.;
        delay-=dt;
        return delay<=0. ? intensity : 0.;
    }
};

// Adhesion on a moving panel and residual water from a wet road. The
// car can emerge from a tunnel still wet without generating new rain there.
struct PanelFilm
{
    double beads=0.,wind=0.;
    void Advance(double dt,double rain,double road,double speed,bool continuous)
    {
        if(!(dt>0.)) return;
        const double flow=Rise(speed,3.,66.);
        const double target=std::clamp(rain*(1.-.28*flow)+.17*road*flow,0.,1.);
        if(!continuous) { beads=target; wind=flow; return; }
        const double rate=target>beads ? 1.73 : .079+.239*flow;
        beads+=(target-beads)*(1.-std::exp(-dt*rate));
        wind+=(flow-wind)*(1.-std::exp(-dt*1.38));
        if(beads<.002 && target==0.) beads=0.;
    }
};

struct System
{
    double seconds=0.,film=0.,basin=0.,drift=0.;
    Front current;
    Choice choice;
    bool started=false;
    void Reset(double stamp,Choice mode)
    {
        choice=mode;
        choice.Validate();
        const double time=std::max(0.,stamp);
        // Reconstruct the previous front when jumping to a gallery shot.
        // Starting a dry instant with empty puddles loses the drying phase.
        const double history=std::min(time,360.);
        seconds=time-history;
        current=Front::At(seconds,choice.forecast);
        film=basin=std::min(1.,current.rain*1.39);
        drift=seconds;
        started=true;
        const int steps=int(std::ceil(history*4.));
        for(int i=0;i<steps;++i) Advance(history/steps,choice);
        seconds=time;
    }
    void Advance(double dt,Choice mode)
    {
        mode.Validate();
        if(!started) Reset(0.,mode);
        choice=mode;
        if(dt<=0.) return;
        seconds+=dt;
        const auto target=Front::At(seconds,choice.forecast);
        const double change=1.-std::exp(-dt*.735);
        current.rain+=(target.rain-current.rain)*change;
        current.cloud+=(target.cloud-current.cloud)*change;
        current.wind+=(target.wind-current.wind)*change;
        current.storm+=(target.storm-current.storm)*change;
        current.loft+=(target.loft-current.loft)*change;
        // Integrate drift, never scale absolute time by the current wind.
        // This avoids a jump in cloud UVs when a gust comes through.
        drift+=dt*current.wind;
        const double evaporation=.61+.39*Illumination::At(Hour(seconds,mode.period)).daylight;
        const double saturation=std::min(1.,current.rain*1.39);
        film+=(saturation-film)*(1.-std::exp(-dt*(saturation>film ? .249 : .021*evaporation)));
        basin+=(film-basin)*(1.-std::exp(-dt*(film>basin ? .113 : .036*evaporation)));
    }
    Conditions Sample(double arid,double canopy=0.) const
    {
        Conditions w;
        w.sun=Illumination::At(Hour(seconds,choice.period));
        const double allowed=RainShare(arid);
        w.cloud=current.cloud*(.067+.933*allowed);
        w.rain=current.rain*allowed*(1.-std::clamp(canopy,0.,1.));
        w.wet=film*allowed;
        w.pools=basin*allowed;
        w.gust=current.wind*Front::Gust(seconds);
        const double blowing=Rise(arid,.42,.82);
        w.sand=.5*blowing*Rise(w.gust,.31,1.5);
        w.loft=.5*blowing*current.loft*(.71+.29*Rise(w.gust,.81,1.94));
        w.storm=current.storm*allowed*Rise(current.rain,.43,.82);
        if(w.storm>.001)
        {
            // A distant, single in-cloud pulse. The cloud and its echo
            // share a world bearing and an onset time, independent of FPS.
            const double cycle=std::floor(seconds/107.);
            const double local=seconds-cycle*107.;
            const int slot=local<6. ? -1 : local<29. ? 0 : local<57. ? 1 : local<76. ? 2 : 3;
            constexpr double onset[]={6.,29.,57.,76.};
            const int i=slot<0 ? 3 : slot;
            w.discharge=cycle*107.+onset[i]-(slot<0 ? 107. : 0.);
            const double age=seconds-w.discharge;
            w.distance=832.+593.*(1.+std::sin(.592*w.discharge));
            w.bearing=std::fmod(w.discharge*.151,2.*Pi);
            w.flash=w.storm*Pulse(age,0.,.142,.186,.793)*(.598+329./w.distance);
        }
        return w;
    }
};
}
