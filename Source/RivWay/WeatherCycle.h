#pragma once

#include <algorithm>
#include <cmath>

namespace RivWay::Weather
{
// Weather is a local presentation setting. A custom render preset, a race
// restart or changing car must not reset the clock or a drying road.
enum Period : int { Cycle, Morning, Afternoon, Sundown, Night, PeriodCount };
enum Forecast : int { Variable, Clear, Windy, Showers, ForecastCount };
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
    double rain=0.,cloud=0.,wind=1.;
    static Front At(double time,int type)
    {
        if(type==Clear) return {0.,0.,.82};
        if(type==Windy) return {0.,.337,1.52};
        if(type==Showers) return {1.,1.,1.29};
        const double t=std::fmod(time,791.);
        // The second, shorter front is thin enough for sunlight to break
        // through as it leaves. Cloud arrives first, then a gust, then rain.
        const double squall=Pulse(t,99.,133.,201.,232.);
        const double shower=Pulse(t,538.,559.,593.,622.);
        const double cover=Pulse(t,69.,113.,217.,269.)+.72*Pulse(t,514.,551.,606.,652.);
        const double breeze=Pulse(t,18.,49.,81.,142.)+Pulse(t,314.,344.,388.,438.);
        return {squall+.61*shower,cover+.19*breeze*(1.-cover),1.+.48*breeze+.31*cover};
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
        const double history=choice.forecast==Variable ? std::min(time,360.) : 0.;
        seconds=time-history;
        current=Front::At(seconds,choice.forecast);
        film=basin=current.rain;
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
        w.sand=Rise(arid,.31,.82)*Rise(w.gust,.31,1.5);
        return w;
    }
};
}
